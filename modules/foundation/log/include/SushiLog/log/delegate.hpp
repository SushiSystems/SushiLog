/**************************************************************************/
/* delegate.hpp                                                           */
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
 * @file delegate.hpp
 * @brief Declares Delegate, a move-only callable stored inline without a heap allocation.
 * @author Mustafa Garip
 * @see modules/foundation/log/README.md
 */

#pragma once

#include <cassert>
#include <cstddef>
#include <new>
#include <type_traits>
#include <utility>

namespace SushiLog
{
    /**
     * @brief Stores a move-only callable inline, with no heap allocation.
     * @tparam Sig The call signature, written as R(Args...).
     * @tparam Capacity Inline storage in bytes for the erased callable.
     */
    template <class Sig, std::size_t Capacity = 64>
    class Delegate;

    /**
     * @brief Says whether a callable of type @p F fits a Delegate of @p Capacity bytes: no
     *        larger than the storage, aligned no stricter than it, and nothrow-movable.
     */
    template <class F, std::size_t Capacity>
    inline constexpr bool delegate_fits_v = sizeof(F) <= Capacity &&
                                            alignof(F) <= alignof(std::max_align_t) &&
                                            std::is_nothrow_move_constructible_v<F>;

    /**
     * @brief Stores a move-only callable of signature R(Args...) in Capacity bytes.
     */
    template <class R, class... Args, std::size_t Capacity>
    class Delegate<R(Args...), Capacity> final
    {
        public:
            /** @brief Says whether a callable of type @p F fits this Delegate's storage. */
            template <class F>
            static constexpr bool fits = delegate_fits_v<std::decay_t<F>, Capacity>;

            /** @brief Constructs an empty Delegate that holds no callable. */
            Delegate() noexcept = default;

            /** @brief Constructs an empty Delegate from a null pointer. */
            Delegate(std::nullptr_t) noexcept
            {

            }

            /**
             * @brief Erases @p f into the inline storage without allocating.
             * @tparam F A callable invocable as R(Args...) for which fits is true; any other
             *         type does not take part in overload resolution.
             */
            template <class F,
                      class DF = std::decay_t<F>,
                      std::enable_if_t<!std::is_same_v<DF, Delegate> &&
                                       std::is_invocable_r_v<R, DF&, Args...> &&
                                       delegate_fits_v<DF, Capacity>, int> = 0>
            Delegate(F&& f)
            {
                ::new (static_cast<void*>(&storage_)) DF(std::forward<F>(f));
                vtable_ = vtable_for<DF>();
            }

            /** @brief Takes @p other's callable, leaving it empty. */
            Delegate(Delegate&& other) noexcept
            {
                take(other);
            }

            /** @brief Destroys this callable, then takes @p other's. */
            Delegate& operator=(Delegate&& other) noexcept
            {
                if (this != &other)
                {
                    reset();
                    take(other);
                }
                return *this;
            }

            Delegate(const Delegate&) = delete;
            Delegate& operator=(const Delegate&) = delete;

            /** @brief Destroys the held callable, if any. */
            ~Delegate()
            {
                reset();
            }

            /** @brief Drops the held callable, leaving the Delegate empty. */
            Delegate& operator=(std::nullptr_t) noexcept
            {
                reset();
                return *this;
            }

            /**
             * @brief Invokes the held callable.
             * @pre The Delegate is not empty.
             */
            R operator()(Args... args) const
            {
                assert(vtable_ && "Delegate: called while empty.");
                return vtable_->invoke(const_cast<Storage*>(&storage_),
                                       std::forward<Args>(args)...);
            }

            /** @brief Returns whether the Delegate holds a callable. */
            explicit operator bool() const noexcept
            {
                return vtable_ != nullptr;
            }

        private:
            /// @brief The inline buffer type of the erased callable.
            struct alignas(std::max_align_t) Storage
            {
                /// @brief The bytes the callable is constructed in.
                std::byte bytes[Capacity];
            };

            /**
             * @brief Holds the three operations type erasure needs: call, relocate, destroy.
             */
            struct VTable
            {
                R (*invoke)(Storage*, Args...);                    /**< Calls the callable. */
                void (*move)(Storage* dst, Storage* src) noexcept; /**< Relocates it. */
                void (*destroy)(Storage*) noexcept;                /**< Destroys it. */
            };

            /**
             * @brief Calls the callable stored at @p s.
             * @tparam F The callable type stored at @p s.
             */
            template <class F>
            static R invoke_impl(Storage* s, Args... args)
            {
                if constexpr (std::is_void_v<R>)
                    (*reinterpret_cast<F*>(s))(std::forward<Args>(args)...);
                else
                    return (*reinterpret_cast<F*>(s))(std::forward<Args>(args)...);
            }

            /**
             * @brief Move-constructs the callable at @p src into @p dst, then destroys it.
             * @tparam F The callable type stored at @p src.
             */
            template <class F>
            static void move_impl(Storage* dst, Storage* src) noexcept
            {
                ::new (static_cast<void*>(dst)) F(std::move(*reinterpret_cast<F*>(src)));
                reinterpret_cast<F*>(src)->~F();
            }

            /**
             * @brief Destroys the callable stored at @p s in place.
             * @tparam F The callable type stored at @p s.
             */
            template <class F>
            static void destroy_impl(Storage* s) noexcept
            {
                reinterpret_cast<F*>(s)->~F();
            }

            /**
             * @brief Returns the one vtable of the callable type @p F.
             * @tparam F The callable type.
             */
            template <class F>
            static const VTable* vtable_for() noexcept
            {
                static constexpr VTable K_VTABLE{&invoke_impl<F>, &move_impl<F>,
                                                 &destroy_impl<F>};
                return &K_VTABLE;
            }

            /** @brief Moves @p other's callable into this empty Delegate. */
            void take(Delegate& other) noexcept
            {
                if (other.vtable_ == nullptr)
                    return;
                other.vtable_->move(&storage_, &other.storage_);
                vtable_ = other.vtable_;
                other.vtable_ = nullptr;
            }

            /** @brief Destroys the held callable, if any, and leaves the Delegate empty. */
            void reset() noexcept
            {
                if (vtable_ == nullptr)
                    return;
                vtable_->destroy(&storage_);
                vtable_ = nullptr;
            }

            /// @brief The inline buffer of the erased callable.
            Storage storage_;
            /// @brief The operations of the held callable; null when the Delegate is empty.
            const VTable* vtable_ = nullptr;
    };
} // namespace SushiLog
