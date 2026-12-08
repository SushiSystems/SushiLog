/**************************************************************************/
/* process_exit.cpp                                                       */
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
 * @file process_exit.cpp
 * @brief Defines is_process_ending and shut_down_path_now, the platform's answer at exit.
 * @author Mustafa Garip
 * @see modules/foundation/log/README.md
 */

#include "process_exit.hpp"

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

namespace SushiLog::Detail
{
    bool is_process_ending() noexcept
    {
        #ifdef _WIN32
            // ntdll is always loaded, and both calls are kernel32's, safe under the loader lock.
            using ShutdownQuery = BOOLEAN(NTAPI*)();
            const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
            if (ntdll == nullptr)
                return false;
            const auto query = reinterpret_cast<ShutdownQuery>(
                reinterpret_cast<void*>(GetProcAddress(ntdll, "RtlDllShutdownInProgress")));
            return query != nullptr && query() != 0;
        #else
            // exit() runs static destructors while every thread is still alive.
            return false;
        #endif
    }

    ShutDownPath shut_down_path_now(ShutDownPath alive) noexcept
    {
        return is_process_ending() ? ShutDownPath::ProcessEnding : alive;
    }
} // namespace SushiLog::Detail
