/**************************************************************************/
/* log_writer.hpp                                                         */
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
 * @file log_writer.hpp
 * @brief Declares LogWriter, which chooses when and on which thread a record is delivered.
 * @author Mustafa Garip
 * @see modules/foundation/log/README.md
 */

#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include <SushiLog/log/log_executor.hpp>
#include <SushiLog/log/shut_down_policy.hpp>

#include "log_queue.hpp"
#include "record_format.hpp"
#include "sink_holder.hpp"

namespace SushiLog::Detail
{
    /**
     * @brief Runs the logger's thread over the queue, or delivers on the calling thread in
     *        synchronous mode, for FATAL and after shut_down().
     */
    class LogWriter final
    {
        public:
            /** @brief Delivers through @p sink the records it keeps in @p queue. */
            LogWriter(LogQueue& queue, SinkHolder& sink) noexcept;

            LogWriter(const LogWriter&) = delete;
            LogWriter& operator=(const LogWriter&) = delete;
            LogWriter(LogWriter&&) = delete;
            LogWriter& operator=(LogWriter&&) = delete;
            ~LogWriter() = default;

            /**
             * @brief Queues @p record for the thread, or delivers it on this thread in
             *        synchronous mode and after shut_down().
             *
             * A FATAL record is delivered on this thread after every queued one, then every
             * output stream is flushed.
             */
            void write(QueuedRecord&& record);

            /**
             * @brief Sets the delivery mode; entering synchronous mode waits for the queue.
             *
             * From inside the sink it changes nothing and says so on stderr.
             */
            void set_synchronous(bool synchronous);

            /** @brief Returns whether each record is delivered on the thread that wrote it. */
            [[nodiscard]] bool is_synchronous();

            /**
             * @brief Makes @p executor run the delivery in place of the thread; an empty one
             *        restores the thread. Queued records are scheduled on the new executor.
             */
            void set_executor(LogExecutor executor);

            /**
             * @brief Stops the thread through its stop predicate and hands on what it left
             *        queued, as shut_down_policy(@p path) allows; only the first call acts.
             *
             * A lock still held at the bound while the process is ending abandons the writer,
             * and every later record is dropped.
             */
            void shut_down(ShutDownPath path) noexcept;

        private:
            /** @brief Takes @p lock by trying, until @p deadline; returns whether it holds it. */
            /// @brief The lock every member function holds mutex_ through.
            using WriterLock = std::unique_lock<std::mutex>;

            /**
             * @brief Takes @p lock through is_acquired_within(), which only gives up while the
             *        process is ending; giving up abandons the writer.
             * @return Whether @p lock owns mutex_.
             */
            [[nodiscard]] bool is_locked(WriterLock& lock);

            /**
             * @brief Waits, at most as long as @p policy allows, until @p done holds; returns
             *        whether it does, holding @p lock either way.
             * @return False also when the lock was never taken; @p lock then does not own it.
             */
            template <typename Predicate>
            [[nodiscard]] bool is_reached_within(WriterLock& lock,
                                                 const ShutDownPolicy& policy, Predicate done);

            /** @brief Marks the writer abandoned and, when @p reports, says so on stderr. */
            void abandon(bool reports) noexcept;

            /** @brief Hands @p remaining, after the report of @p dropped, to @p output. */
            void hand_on(const std::deque<QueuedRecord>& remaining, std::size_t dropped,
                         ExitOutput output) noexcept;

            /** @brief Delivers @p record on this thread after the queue is empty, then flushes. */
            void write_fatal(const QueuedRecord& record);

            /** @brief Delivers the drop report of @p dropped records, then @p record. */
            void deliver_after_report(std::size_t dropped, const QueuedRecord& record) noexcept;

            /**
             * @brief Delivers every queued record on this thread, oldest first, when no
             *        delivery runs; it is the task the executor is given.
             */
            void drain();

            /**
             * @brief Delivers every queued record on this thread, oldest first.
             * @pre mutex_ is held through @p lock and delivering_ is false.
             */
            void drain_locked(WriterLock& lock);

            /**
             * @brief Returns the executor to post to when none is scheduled, and marks one
             *        scheduled; null when there is no executor or one is already scheduled.
             * @pre mutex_ is held.
             */
            [[nodiscard]] std::shared_ptr<const LogExecutor> claim_post();

            /** @brief Gives drain() to @p executor, or runs it here if the executor throws. */
            void post(const std::shared_ptr<const LogExecutor>& executor);

            /**
             * @brief Returns whether the thread exists, starting it on the first call.
             * @pre mutex_ is held.
             */
            [[nodiscard]] bool is_worker_running();

            /** @brief Delivers queued records until shut_down() finds the queue empty. */
            void run();

            /// @brief The records waiting for the thread.
            LogQueue& queue_;
            /// @brief The sink every record goes through.
            SinkHolder& sink_;
            /// @brief Guards queue_, worker_, executor_, scheduled_, synchronous_, stopping_ and delivering_.
            std::mutex mutex_;
            /// @brief Wakes the thread when a record arrives or shut_down() runs.
            std::condition_variable work_ready_;
            /// @brief Wakes a waiter when the queue is empty and delivered.
            std::condition_variable idle_;
            /// @brief The executor that delivers in asynchronous mode; null for the thread.
            std::shared_ptr<const LogExecutor> executor_;
            /// @brief True from a post to the executor until its task starts.
            bool scheduled_ = false;
            /// @brief The thread that delivers in asynchronous mode.
            std::thread worker_;
            /// @brief True while each log call delivers its own record.
            bool synchronous_ = false;
            /// @brief True from shut_down() on; no record is queued after it.
            bool stopping_ = false;
            /// @brief True while the thread is inside a delivery.
            bool delivering_ = false;
            /// @brief Set by the thread as the last step of run().
            std::atomic<bool> worker_done_{false};
            /// @brief Set by the first shut_down(); later calls return at once.
            std::atomic<bool> shut_down_{false};
            /// @brief Set when mutex_ stayed held while the process was ending; nothing locks after it.
            std::atomic<bool> abandoned_{false};
    };
} // namespace SushiLog::Detail
