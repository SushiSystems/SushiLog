/**************************************************************************/
/* test_shut_down.cpp                                                     */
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
 * @file test_shut_down.cpp
 * @brief Tests shut_down_logging() and the bounded waits of a logger whose thread is stuck.
 * @author Mustafa Garip
 * @see tests/foundation/log/README.md
 */

#include <SushiLog/log/log_calls.hpp>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#include <mutex>

#include <gtest/gtest.h>

#include "delivery_mode_guard.hpp"
#include "sample_front.hpp"

namespace
{
    constexpr SushiLog::LogProject K_SHUT_DOWN_PROJECT{"shutdowntest", "SHUTDOWNTEST_LOG_LEVEL"};
    constexpr SushiLog::LogCategory K_SHUT_DOWN_LOG_CATEGORY =
        SushiLog::make_log_category(K_SHUT_DOWN_PROJECT, "shutdown");

    /// @brief The longest a call with the thread stuck may take; the logger waits two seconds.
    constexpr std::chrono::seconds K_SHUT_DOWN_BOUND{5};

    /** @brief Writes each record's message on stderr after "sink: ". */
    void stderr_sink(const SushiLog::LogRecord& record)
    {
        std::fprintf(stderr, "sink: %.*s\n", static_cast<int>(record.message.size()),
                     record.message.data());
    }

    /** @brief Tells the main thread when the stuck sink was entered; it never returns. */
    struct StuckGate
    {
        std::mutex mutex;                /**< Guards entered. */
        std::condition_variable changed; /**< Wakes the main thread. */
        bool entered = false;            /**< True once the sink waits for ever. */
    };

    /// @brief The gate of one death test's child; never destroyed, since a thread waits on it.
    StuckGate& g_stuck = *new StuckGate;

    /** @brief Opens g_stuck, then never returns, keeping the sink's lock held. */
    void stuck_sink(const SushiLog::LogRecord&)
    {
        std::unique_lock<std::mutex> lock(g_stuck.mutex);
        g_stuck.entered = true;
        g_stuck.changed.notify_all();
        g_stuck.changed.wait(lock, []()
        {
            return false;
        });
    }

    /** @brief Leaves the logger's thread inside stuck_sink() with two records queued behind it. */
    void strand_the_logger_thread()
    {
        SushiLog::set_log_sink(SushiLog::LogSink(&stuck_sink));
        SushiLog::set_log_synchronous(false);
        for (int i = 1; i <= 3; ++i)
            SAMPLE_LOG_ERROR(K_SHUT_DOWN_LOG_CATEGORY, "stranded {}", i);
        std::unique_lock<std::mutex> lock(g_stuck.mutex);
        g_stuck.changed.wait(lock, []()
        {
            return g_stuck.entered;
        });
    }

    /** @brief Queues three records on the logger's thread, shuts down, then exits. */
    [[noreturn]] void shut_down_with_records_queued()
    {
        SushiLog::set_log_sink(SushiLog::LogSink(&stderr_sink));
        SushiLog::set_log_synchronous(false);
        for (int i = 1; i <= 3; ++i)
            SAMPLE_LOG_ERROR(K_SHUT_DOWN_LOG_CATEGORY, "queued {}", i);
        SushiLog::shut_down_logging();
        std::_Exit(0);
    }

    /** @brief Shuts down with the logger's thread stuck; exits 0 within the bound. */
    [[noreturn]] void shut_down_with_the_thread_stuck()
    {
        strand_the_logger_thread();
        const auto start = std::chrono::steady_clock::now();
        SushiLog::shut_down_logging();
        const bool in_time = std::chrono::steady_clock::now() - start < K_SHUT_DOWN_BOUND;
        std::_Exit(in_time ? 0 : 1);
    }

    /** @brief Exits with the logger's thread stuck. */
    [[noreturn]] void exit_with_the_thread_stuck()
    {
        strand_the_logger_thread();
        std::exit(0);
    }

    /** @brief Shuts down twice, logs once more, then exits. */
    [[noreturn]] void shut_down_twice()
    {
        SushiLog::set_log_sink(SushiLog::LogSink(&stderr_sink));
        SushiLog::shut_down_logging();
        SushiLog::shut_down_logging();
        SAMPLE_LOG_ERROR(K_SHUT_DOWN_LOG_CATEGORY, "after the second");
        std::_Exit(0);
    }

    /** @brief Shuts down, logs once, then exits without any exit handler. */
    [[noreturn]] void log_after_shut_down()
    {
        SushiLog::set_log_sink(SushiLog::LogSink(&stderr_sink));
        SushiLog::set_log_synchronous(false);
        SushiLog::shut_down_logging();
        SAMPLE_LOG_ERROR(K_SHUT_DOWN_LOG_CATEGORY, "after shut down");
        std::_Exit(0);
    }
    /** @brief Holds a sink's first delivery until another thread releases it. */
    struct SlowGate
    {
        std::mutex mutex;                  /**< Guards every field. */
        std::condition_variable changed;   /**< Wakes a waiter on any change. */
        bool entered = false;              /**< True once the first delivery waits. */
        bool released = false;             /**< True once the releaser lets it go. */
        std::vector<std::string> messages; /**< Every message the sink received. */
    };

    /// @brief The delay before the releaser lets the first delivery go; far below the bound.
    constexpr std::chrono::milliseconds K_SLOW_DELAY{100};
} // namespace

TEST(Medium_LogShutDown, ALogCallBehindASlowSinkIsDeliveredToTheSink)
{
    SlowGate gate;
    const SushiLogTests::DeliveryModeGuard mode(true);
    const SushiLogTests::SinkGuard sink(SushiLog::LogSink([&gate](const SushiLog::LogRecord& record)
    {
        std::unique_lock<std::mutex> lock(gate.mutex);
        gate.messages.emplace_back(record.message);
        gate.entered = true;
        gate.changed.notify_all();
        gate.changed.wait(lock, [&gate]()
        {
            return gate.released;
        });
    }));
    std::thread first([]()
    {
        SAMPLE_LOG_ERROR(K_SHUT_DOWN_LOG_CATEGORY, "slow first");
    });
    {
        std::unique_lock<std::mutex> lock(gate.mutex);
        gate.changed.wait(lock, [&gate]()
        {
            return gate.entered;
        });
    }
    std::thread releaser([&gate]()
    {
        std::this_thread::sleep_for(K_SLOW_DELAY);
        std::lock_guard<std::mutex> lock(gate.mutex);
        gate.released = true;
        gate.changed.notify_all();
    });

    SAMPLE_LOG_ERROR(K_SHUT_DOWN_LOG_CATEGORY, "behind the slow sink");
    releaser.join();
    first.join();

    const std::vector<std::string> expected{"slow first", "behind the slow sink"};
    EXPECT_EQ(gate.messages, expected);
}

TEST(Medium_LogShutDown, ShutDownDeliversWhatIsQueuedBeforeReturning)
{
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(shut_down_with_records_queued(), testing::ExitedWithCode(0),
                "sink: queued 1\nsink: queued 2\nsink: queued 3");
}

TEST(Medium_LogShutDown, ShutDownWithTheThreadStuckInTheSinkReturnsWithinTheBound)
{
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(shut_down_with_the_thread_stuck(), testing::ExitedWithCode(0), "");
}

TEST(Medium_LogShutDown, ExitWithTheThreadStuckInTheSinkEndsTheProcess)
{
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(exit_with_the_thread_stuck(), testing::ExitedWithCode(0), "");
}

TEST(Medium_LogShutDown, ShutDownTwiceLeavesLoggingWorking)
{
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(shut_down_twice(), testing::ExitedWithCode(0), "sink: after the second");
}

TEST(Medium_LogShutDown, ACallAfterShutDownIsDeliveredBeforeItReturns)
{
    GTEST_FLAG_SET(death_test_style, "threadsafe");

    EXPECT_EXIT(log_after_shut_down(), testing::ExitedWithCode(0), "sink: after shut down");
}
