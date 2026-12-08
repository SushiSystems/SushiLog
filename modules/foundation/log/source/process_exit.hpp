/**************************************************************************/
/* process_exit.hpp                                                       */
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
 * @file process_exit.hpp
 * @brief Declares is_process_ending, whether the system already ended the other threads.
 * @author Mustafa Garip
 * @see modules/foundation/log/README.md
 */

#pragma once

#include <SushiLog/log/shut_down_policy.hpp>

namespace SushiLog::Detail
{
    /**
     * @brief Returns whether the process is exiting and the system has already ended every
     *        thread but the calling one; true on Windows during a DLL's detach at exit.
     */
    [[nodiscard]] bool is_process_ending() noexcept;

    /** @brief Returns ProcessEnding when is_process_ending() holds, else @p alive. */
    [[nodiscard]] ShutDownPath shut_down_path_now(ShutDownPath alive) noexcept;
} // namespace SushiLog::Detail
