/**************************************************************************/
/* test_shut_down_policy.cpp                                              */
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
 * @file test_shut_down_policy.cpp
 * @brief Tests shut_down_policy and is_acquired_within, the bounded wait every lock goes through.
 * @author Mustafa Garip
 * @see tests/foundation/log/README.md
 */

#include <SushiLog/log/shut_down_policy.hpp>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <gtest/gtest.h>

namespace
{
    using SushiLog::Detail::ExitOutput;
    using SushiLog::Detail::ShutDownPath;
    using SushiLog::Detail::ShutDownPolicy;

    /** @brief Holds one path and the policy the design gives it. */
    struct PolicyRow
    {
        ShutDownPath path;     /**< The path asked about. */
        ShutDownPolicy expect; /**< What it may do. */
    };

    /** @brief Holds every path with its policy, written from the design, not the code. */
    constexpr PolicyRow K_POLICY_ROWS[] = {
        {ShutDownPath::Explicit,
         {std::chrono::milliseconds(2000), true, true, ExitOutput::Sink, true}},
        {ShutDownPath::StaticDestruction,
         {std::chrono::milliseconds(2000), true, false, ExitOutput::Stderr, true}},
        {ShutDownPath::ProcessEnding,
         {std::chrono::milliseconds(0), false, false, ExitOutput::Nothing, false}},
    };

    /// @brief The wait a held lock is given in these tests.
    constexpr std::chrono::milliseconds K_TEST_WAIT{50};

    /// @brief The longest a refused acquire may take, far above K_TEST_WAIT.
    constexpr std::chrono::seconds K_TEST_BOUND{5};

    /** @brief Holds a timed mutex on its own thread until it is destroyed. */
    class HeldMutex final
    {
        public:
            HeldMutex() : holder_([this]()
            {
                std::unique_lock<std::mutex> held(mutex);
                std::unique_lock<std::mutex> lock(gate_);
                taken_ = true;
                changed_.notify_all();
                changed_.wait(lock, [this]()
                {
                    return released_;
                });
            })
            {
                std::unique_lock<std::mutex> lock(gate_);
                changed_.wait(lock, [this]()
                {
                    return taken_;
                });
            }

            HeldMutex(const HeldMutex&) = delete;
            HeldMutex& operator=(const HeldMutex&) = delete;
            HeldMutex(HeldMutex&&) = delete;
            HeldMutex& operator=(HeldMutex&&) = delete;

            ~HeldMutex()
            {
                {
                    std::lock_guard<std::mutex> lock(gate_);
                    released_ = true;
                }
                changed_.notify_all();
                holder_.join();
            }

            /// @brief The mutex the holder thread keeps locked.
            std::mutex mutex;

        private:
            /// @brief Guards taken_ and released_.
            std::mutex gate_;
            /// @brief Wakes either side when a flag changes.
            std::condition_variable changed_;
            /// @brief True once the holder thread owns mutex.
            bool taken_ = false;
            /// @brief True once the test lets the holder go.
            bool released_ = false;
            /// @brief The thread that holds mutex; declared last, so it starts last.
            std::thread holder_;
    };
} // namespace

TEST(Small_ShutDownPolicy, EachPathWaitsJoinsAndWritesAsDesigned)
{
    for (const PolicyRow& row : K_POLICY_ROWS)
    {
        const ShutDownPolicy policy = SushiLog::Detail::shut_down_policy(row.path);
        EXPECT_EQ(policy.wait, row.expect.wait);
        EXPECT_EQ(policy.waits_for_thread, row.expect.waits_for_thread);
        EXPECT_EQ(policy.joins_thread, row.expect.joins_thread);
        EXPECT_EQ(policy.output, row.expect.output);
        EXPECT_EQ(policy.reports, row.expect.reports);
    }
}

TEST(Small_ShutDownPolicy, AcquireTakesAFreeMutexWhileTheProcessRuns)
{
    std::mutex mutex;
    std::unique_lock<std::mutex> lock(mutex, std::defer_lock);

    EXPECT_TRUE(SushiLog::Detail::is_acquired_within(lock, []()
    {
        return false;
    }, std::chrono::milliseconds(0)));
}

TEST(Medium_ShutDownPolicy, AcquireOfAHeldMutexWhileTheProcessEndsGivesUpWithinTheBound)
{
    HeldMutex held;
    std::unique_lock<std::mutex> lock(held.mutex, std::defer_lock);
    const auto start = std::chrono::steady_clock::now();

    EXPECT_FALSE(SushiLog::Detail::is_acquired_within(lock, []()
    {
        return true;
    }, K_TEST_WAIT));
    EXPECT_LT(std::chrono::steady_clock::now() - start, K_TEST_BOUND);
}
