/**************************************************************************/
/* shut_down_policy.hpp                                                   */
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
 * @file shut_down_policy.hpp
 * @brief Declares ShutDownPolicy and is_acquired_within, the logger's bounded wait for a lock.
 * @author Mustafa Garip
 * @see modules/foundation/log/README.md
 */

#pragma once

#include <chrono>
#include <cstdint>
#include <thread>

namespace SushiLog::Detail
{
    /// @brief The longest the writer waits for its lock or its thread on the exit path.
    inline constexpr std::chrono::milliseconds K_SHUT_DOWN_WAIT{2000};

    /** @brief Names who ends the writer. */
    enum class ShutDownPath : std::uint8_t
    {
        Explicit,          /**< A host's call from main(), with every thread alive. */
        StaticDestruction, /**< The library's statics die with every thread alive. */
        ProcessEnding      /**< The system already ended every other thread. */
    };

    /** @brief Names where the records a shut-down finds still queued go. */
    enum class ExitOutput : std::uint8_t
    {
        Sink,   /**< The sink, unless a dead or stuck thread holds it; then stderr. */
        Stderr, /**< stderr, one line per record. */
        Nothing /**< Nowhere: a dead thread may hold the stderr stream's lock. */
    };

    /** @brief Holds what a shut-down of the writer may do. */
    struct ShutDownPolicy
    {
        std::chrono::milliseconds wait; /**< The longest wait for a lock or the thread. */
        bool waits_for_thread;          /**< Whether the logger's thread is waited for. */
        bool joins_thread;              /**< Whether the thread is joined; if not, it is detached. */
        ExitOutput output;              /**< Where the records left queued go. */
        bool reports;                   /**< Whether a timeout is written to stderr. */
    };

    /** @brief Returns what a shut-down along @p path may do. */
    [[nodiscard]] constexpr ShutDownPolicy shut_down_policy(ShutDownPath path) noexcept
    {
        switch (path)
        {
            case ShutDownPath::Explicit:
                return {K_SHUT_DOWN_WAIT, true, true, ExitOutput::Sink, true};
            case ShutDownPath::StaticDestruction:
                return {K_SHUT_DOWN_WAIT, true, false, ExitOutput::Stderr, true};
            case ShutDownPath::ProcessEnding:
                break;
        }
        return {std::chrono::milliseconds(0), false, false, ExitOutput::Nothing, false};
    }

    /**
     * @brief Takes @p lock's mutex: one try, then a plain lock() unless @p is_ending says the
     *        process is ending, when it tries until @p wait passes; the one way the logger locks.
     * @tparam Lock A std::unique_lock that does not own its mutex yet.
     * @tparam EndingQuery A callable returning bool, asked only when the first try fails.
     * @return Whether @p lock owns the mutex; false only while the process is ending.
     */
    template <typename Lock, typename EndingQuery>
    [[nodiscard]] bool is_acquired_within(Lock& lock, EndingQuery is_ending,
                                          std::chrono::milliseconds wait)
    {
        if (lock.try_lock())
            return true;
        if (!is_ending())
        {
            lock.lock();
            return true;
        }
        const std::chrono::steady_clock::time_point deadline =
            std::chrono::steady_clock::now() + wait;
        while (std::chrono::steady_clock::now() < deadline)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            if (lock.try_lock())
                return true;
        }
        return false;
    }
} // namespace SushiLog::Detail
