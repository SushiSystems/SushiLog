/**************************************************************************/
/* log_writer.cpp                                                         */
/**************************************************************************/
/*                          This file is part of:                         */
/*                                SushiLog                                */
/*                https://github.com/SushiSystems/SushiLog                */
/*                         https://sushisystems.io                        */
/**************************************************************************/
/* Copyright (c) 2026-present Mustafa Garip & Sushi Systems               */
/*                                                                        */
/* Licensed under the Apache License, Version 2.0 (the "License"); you    */
/* may not use this file except in compliance with the License. You may   */
/* obtain a copy of the License at                                        */
/*                                                                        */
/*     https://www.apache.org/licenses/LICENSE-2.0                        */
/*                                                                        */
/* Unless required by applicable law or agreed to in writing, software    */
/* distributed under the License is distributed on an "AS IS" BASIS,      */
/* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or        */
/* implied. See the License for the specific language governing           */
/* permissions and limitations under the License.                         */
/**************************************************************************/

/**
 * @file log_writer.cpp
 * @brief Defines LogWriter, which chooses when and on which thread a record is delivered.
 * @author Mustafa Garip
 * @see modules/foundation/log/README.md
 */

#include "log_writer.hpp"

#include <cstdio>
#include <deque>
#include <memory>
#include <exception>
#include <string>
#include <system_error>
#include <utility>

#include <SushiLog/log/log_level.hpp>

#include "process_exit.hpp"
#include "stderr_line.hpp"

namespace SushiLog::Detail
{
    LogWriter::LogWriter(LogQueue& queue, SinkHolder& sink) noexcept : queue_(queue), sink_(sink)
    {

    }

    void LogWriter::write(QueuedRecord&& record)
    {
        // Once set, abandoned_ stays set; it is set only while the process is ending.
        if (abandoned_.load(std::memory_order_acquire))
            return;
        if (record.level == LogLevel::Fatal)
        {
            write_fatal(record);
            return;
        }

        std::size_t dropped = 0;
        bool queued = false;
        std::shared_ptr<const LogExecutor> poster;
        {
            WriterLock lock(mutex_, std::defer_lock);
            if (!is_locked(lock))
                return;
            if (!synchronous_ && !stopping_ && (executor_ || is_worker_running()))
            {
                queued = true;
                if (queue_.push(std::move(record)))
                {
                    if (executor_)
                        poster = claim_post();
                    else
                        work_ready_.notify_one();
                }
            }
            else
            {
                dropped = queue_.take_dropped();
            }
        }
        if (queued)
        {
            post(poster);
            return;
        }
        deliver_after_report(dropped, record);
    }

    void LogWriter::set_synchronous(bool synchronous)
    {
        if (SinkHolder::is_delivering())
        {
            write_stderr_line("[SushiLog] a sink set the delivery mode from inside its own "
                              "call; the mode is unchanged.");
            return;
        }
        if (abandoned_.load(std::memory_order_acquire))
            return;

        WriterLock lock(mutex_, std::defer_lock);
        if (!is_locked(lock))
            return;
        synchronous_ = synchronous;
        if (!synchronous)
            return;

        // The system may have ended the logger's thread, which would never empty the queue.
        if (is_process_ending())
        {
            if (executor_ && !delivering_)
                drain_locked(lock);
            return;
        }

        if (executor_)
        {
            // No thread of ours empties the queue, so this one does.
            idle_.wait(lock, [this]()
            {
                return stopping_ || !delivering_;
            });
            drain_locked(lock);
            return;
        }

        idle_.wait(lock, [this]()
        {
            return stopping_ || (queue_.is_empty() && !delivering_);
        });
    }

    void LogWriter::set_executor(LogExecutor executor)
    {
        if (abandoned_.load(std::memory_order_acquire))
            return;
        std::shared_ptr<const LogExecutor> poster;
        std::shared_ptr<const LogExecutor> replaced =
            executor ? std::make_shared<const LogExecutor>(std::move(executor)) : nullptr;
        {
            // The old executor leaves in replaced and dies after the lock is released.
            WriterLock lock(mutex_, std::defer_lock);
            if (!is_locked(lock))
                return;
            std::swap(executor_, replaced);
            scheduled_ = false;
            if (executor_ && !queue_.is_empty())
                poster = claim_post();
            else if (!executor_ && !queue_.is_empty() && !synchronous_ && !stopping_)
                static_cast<void>(is_worker_running());
        }
        work_ready_.notify_all();
        post(poster);
    }

    bool LogWriter::is_synchronous()
    {
        if (abandoned_.load(std::memory_order_acquire))
            return true;
        WriterLock lock(mutex_, std::defer_lock);
        if (!is_locked(lock))
            return true;
        return synchronous_;
    }

    void LogWriter::shut_down(ShutDownPath path) noexcept
    {
        if (path == ShutDownPath::Explicit && SinkHolder::is_delivering())
        {
            write_stderr_line("[SushiLog] a sink shut the logger down from inside its own call; "
                              "the logger is unchanged.");
            return;
        }
        if (shut_down_.exchange(true, std::memory_order_acq_rel))
            return;

        const ShutDownPolicy policy = shut_down_policy(path);
        WriterLock lock(mutex_, std::defer_lock);
        if (!is_reached_within(lock, policy, []()
        {
            return true;
        }))
        {
            abandon(policy.reports);
            return;
        }
        stopping_ = true;
        lock.unlock();
        work_ready_.notify_all();
        idle_.notify_all();

        // A thread the system ended never leaves run(), so only a live one is waited for.
        const bool idle = is_reached_within(lock, policy, [this, &policy]()
        {
            const bool thread_left = !worker_.joinable() ||
                                     worker_done_.load(std::memory_order_acquire);
            return !policy.waits_for_thread || (!delivering_ && thread_left);
        });
        if (!lock.owns_lock())
        {
            abandon(policy.reports);
            return;
        }
        if (!idle && policy.reports)
            write_stderr_line("[SushiLog] the logger's thread did not finish within the "
                              "shut-down wait; what it left queued follows without it.");

        std::thread worker;
        if (policy.joins_thread && worker_done_.load(std::memory_order_acquire))
            worker = std::move(worker_);
        // A path that may not join lets the thread end on its own rather than leave it unjoined.
        else if (!policy.joins_thread && worker_.joinable())
            worker_.detach();
        std::deque<QueuedRecord> remaining = queue_.take_all();
        const std::size_t dropped = queue_.take_dropped();
        lock.unlock();

        if (worker.joinable())
            worker.join();
        hand_on(remaining, dropped, policy.output);
    }

    bool LogWriter::is_locked(WriterLock& lock)
    {
        if (is_acquired_within(lock, &is_process_ending, K_SHUT_DOWN_WAIT))
            return true;
        abandoned_.store(true, std::memory_order_release);
        return false;
    }

    template <typename Predicate>
    bool LogWriter::is_reached_within(WriterLock& lock, const ShutDownPolicy& policy,
                                      Predicate done)
    {
        const std::chrono::steady_clock::time_point deadline =
            std::chrono::steady_clock::now() + policy.wait;
        while (is_acquired_within(lock, &is_process_ending,
                                  std::chrono::duration_cast<std::chrono::milliseconds>(
                                      deadline - std::chrono::steady_clock::now())))
        {
            if (done())
                return true;
            if (std::chrono::steady_clock::now() >= deadline)
                return false;
            lock.unlock();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return false;
    }

    void LogWriter::abandon(bool reports) noexcept
    {
        abandoned_.store(true, std::memory_order_release);
        if (reports)
            write_stderr_line("[SushiLog] the logger's lock stayed held through the shut-down "
                              "wait; queued and later records are lost.");
    }

    void LogWriter::hand_on(const std::deque<QueuedRecord>& remaining, std::size_t dropped,
                            ExitOutput output) noexcept
    {
        if (output == ExitOutput::Nothing)
            return;
        const bool to_sink = output == ExitOutput::Sink && !sink_.abandon_if_busy();
        if (dropped > 0)
        {
            try
            {
                const QueuedRecord report = make_drop_report(dropped, queue_.capacity());
                if (to_sink)
                    sink_.deliver(report);
                else
                    write_stderr_line(report.text);
            }
            catch (const std::exception&)
            {
                write_stderr_line("[SushiLog] records were dropped, and the report of it failed.");
            }
        }
        for (const QueuedRecord& record : remaining)
        {
            if (to_sink)
                sink_.deliver(record);
            else
                write_stderr_line(record.text);
        }
    }

    void LogWriter::write_fatal(const QueuedRecord& record)
    {
        // A static destructor may log FATAL after the system ended the logger's thread.
        if (is_process_ending())
        {
            std::size_t dropped = 0;
            {
                WriterLock lock(mutex_, std::defer_lock);
                if (is_locked(lock))
                    dropped = queue_.take_dropped();
            }
            hand_on(std::deque<QueuedRecord>{record}, dropped, ExitOutput::Sink);
            return;
        }

        std::size_t dropped = 0;
        {
            WriterLock lock(mutex_, std::defer_lock);
            if (!is_locked(lock))
                return;
            // From inside the sink the thread is this one, and waiting for it would never end.
            if (!SinkHolder::is_delivering() && executor_)
            {
                idle_.wait(lock, [this]()
                {
                    return !delivering_;
                });
                drain_locked(lock);
            }
            else if (!SinkHolder::is_delivering())
            {
                idle_.wait(lock, [this]()
                {
                    return stopping_ || !worker_.joinable() ||
                           (queue_.is_empty() && !delivering_);
                });
            }
            dropped = queue_.take_dropped();
        }
        deliver_after_report(dropped, record);
        std::fflush(nullptr);
    }

    void LogWriter::deliver_after_report(std::size_t dropped, const QueuedRecord& record) noexcept
    {
        if (dropped > 0)
        {
            try
            {
                sink_.deliver(make_drop_report(dropped, queue_.capacity()));
            }
            catch (const std::exception& error)
            {
                write_stderr_line("[SushiLog] records were dropped, and the report of it "
                                  "failed; the record after them follows.");
                write_stderr_line(error.what());
            }
        }
        sink_.deliver(record);
    }

    void LogWriter::drain()
    {
        WriterLock lock(mutex_, std::defer_lock);
        if (!is_locked(lock))
            return;
        scheduled_ = false;
        if (delivering_)
            return;
        drain_locked(lock);
    }

    void LogWriter::drain_locked(WriterLock& lock)
    {
        while (!queue_.is_empty())
        {
            QueuedRecord record = queue_.pop();
            const std::size_t dropped = queue_.take_dropped();
            delivering_ = true;
            lock.unlock();

            deliver_after_report(dropped, record);

            if (!is_locked(lock))
                return;
            delivering_ = false;
        }
        idle_.notify_all();
    }

    std::shared_ptr<const LogExecutor> LogWriter::claim_post()
    {
        if (!executor_ || scheduled_)
            return nullptr;
        scheduled_ = true;
        return executor_;
    }

    void LogWriter::post(const std::shared_ptr<const LogExecutor>& executor)
    {
        if (!executor)
            return;
        try
        {
            (*executor)(LogTask([this]()
            {
                drain();
            }));
        }
        catch (const std::exception& error)
        {
            write_stderr_line(std::string("[SushiLog] the log executor failed (") +
                              error.what() + "); the records are delivered on the calling "
                              "thread.");
            drain();
        }
    }

    bool LogWriter::is_worker_running()
    {
        if (worker_.joinable())
            return true;

        try
        {
            worker_ = std::thread(&LogWriter::run, this);
            return true;
        }
        catch (const std::system_error& error)
        {
            write_stderr_line(std::string("[SushiLog] the log thread did not start (") +
                              error.what() + "); records are delivered on the calling thread.");
            synchronous_ = true;
            return false;
        }
    }

    void LogWriter::run()
    {
        // A thread the system ended no longer runs, so this thread's own locks need no bound.
        WriterLock lock(mutex_);
        while (true)
        {
            work_ready_.wait(lock, [this]()
            {
                return stopping_ || (!executor_ && !queue_.is_empty());
            });

            if (queue_.is_empty())
            {
                worker_done_.store(true, std::memory_order_release);
                return;
            }

            QueuedRecord record = queue_.pop();
            const std::size_t dropped = queue_.take_dropped();
            delivering_ = true;
            lock.unlock();

            deliver_after_report(dropped, record);

            lock.lock();
            delivering_ = false;
            if (queue_.is_empty())
                idle_.notify_all();
        }
    }
} // namespace SushiLog::Detail
