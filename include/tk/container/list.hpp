//
// Created by Dwayne Edwards on 2026-12-27.
//

#pragma once

#include "tk/core/assert.hpp"
#include "tk/core/log.hpp"
#include "tk/core/types.hpp"
#include "tk/memory/allocator.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <span>
#include <type_traits>
#include <utility>

namespace tk
{
  namespace internal
  {
    inline constexpr usize DefaultListInitialCapacity = 4;
    inline constexpr usize DefaultListGrowFactor      = 2;
  } // namespace internal

  template <typename T>
  struct List
  {
    static_assert(std::is_trivially_destructible_v<T>, "List<T> requires a trivially destructible type.");
    static_assert(std::is_trivially_copyable_v<T>, "List<T> requires a trivially copyable type.");

    T*        items_     = nullptr;
    usize     count_     = 0;
    usize     cap_       = 0;
    Allocator allocator_ = {};

    [[nodiscard]]
    constexpr bool
    empty() const noexcept
    {
      return items_ == nullptr || count_ == 0;
    }

    [[nodiscard]]
    constexpr T&
    first() noexcept
    {
      TK_ASSERT(!empty(), "List must not be empty.");
      return items_[0];
    }

    [[nodiscard]]
    constexpr const T&
    first() const noexcept
    {
      TK_ASSERT(!empty(), "List must not be empty.");
      return items_[0];
    }

    [[nodiscard]]
    constexpr T&
    last() noexcept
    {
      TK_ASSERT(!empty(), "List must not be empty.");
      return items_[count_ - 1];
    }

    [[nodiscard]]
    constexpr const T&
    last() const noexcept
    {
      TK_ASSERT(!empty(), "List must not be empty.");
      return items_[count_ - 1];
    }

    [[nodiscard]]
    constexpr T*
    begin() noexcept
    {
      return items_;
    }

    [[nodiscard]]
    constexpr const T*
    begin() const noexcept
    {
      return items_;
    }

    [[nodiscard]]
    constexpr T*
    end() noexcept
    {
      return items_ + count_;
    }

    [[nodiscard]]
    constexpr const T*
    end() const noexcept
    {
      return items_ + count_;
    }

    [[nodiscard]]
    constexpr T&
    operator[](usize index) noexcept
    {
      TK_ASSERT(index < count_, "index must be less than count_ [{}]: provided index [{}].", count_, index);
      return items_[index];
    }

    [[nodiscard]]
    constexpr const T&
    operator[](usize index) const noexcept
    {
      TK_ASSERT(index < count_, "index must be less than count_ [{}]: provided index [{}].", count_, index);
      return items_[index];
    }

    [[nodiscard]]
    constexpr std::span<T>
    span() noexcept
    {
      return {items_, count_};
    }

    [[nodiscard]]
    constexpr std::span<const T>
    span() const noexcept
    {
      return {items_, count_};
    }

    [[nodiscard]]
    constexpr
    operator std::span<T>() noexcept
    {
      return {items_, count_};
    }

    [[nodiscard]]
    constexpr
    operator std::span<const T>() const noexcept
    {
      return {items_, count_};
    }
  };

  template <typename T>
  [[nodiscard]]
  inline List<T>
  list_create(Allocator allocator, usize initial_cap = internal::DefaultListInitialCapacity) noexcept
  {
    TK_ASSERT(initial_cap <= std::numeric_limits<usize>::max() / sizeof(T),
              "list size overflow: initial_cap=[{}], element_size=[{}].", initial_cap, sizeof(T));

    T* items = static_cast<T*>(alloc_bytes(allocator, initial_cap * sizeof(T), alignof(T)));
    if (items == nullptr && initial_cap > 0)
    {
      TK_LOG_WARNING("List", "failed to allocate items with capacity [{}]", initial_cap);
      initial_cap = 0;
    }

    return List<T>{
        .items_     = items,
        .cap_       = initial_cap,
        .allocator_ = allocator,
    };
  }

  template <typename T>
  inline void
  list_destroy(List<T>& list) noexcept
  {
    dealloc_bytes(list.allocator_, list.items_, list.cap_ * sizeof(T), alignof(T));
    list = {};
  }

  template <typename T>
  inline void
  list_clear(List<T>& list) noexcept
  {
    list.count_ = 0;
  }

  template <typename T>
  [[nodiscard]]
  inline bool
  list_reserve(List<T>& list, usize new_cap) noexcept
  {
    if (new_cap <= list.cap_)
    {
      return true;
    }

    TK_ASSERT(list.cap_ <= std::numeric_limits<usize>::max() / sizeof(T),
              "list size overflow: list.cap_=[{}], element_size=[{}].", list.cap_, sizeof(T));
    TK_ASSERT(new_cap <= std::numeric_limits<usize>::max() / sizeof(T),
              "list size overflow: new_cap=[{}], element_size=[{}].", new_cap, sizeof(T));

    auto ptr = static_cast<void*>(list.items_);
    if (!realloc_bytes(list.allocator_, ptr, list.cap_ * sizeof(T), new_cap * sizeof(T), alignof(T)))
    {
      return false;
    }

    list.items_ = static_cast<T*>(ptr);
    list.cap_   = new_cap;
    return true;
  }

  template <typename T>
  [[nodiscard]]
  inline bool
  list_resize(List<T>& list, usize new_count) noexcept
  {
    if (new_count == list.count_)
    {
      return true;
    }

    TK_ASSERT(list.count_ <= std::numeric_limits<usize>::max() / sizeof(T),
              "list size overflow: list.count_=[{}], element_size=[{}].", list.count_, sizeof(T));
    TK_ASSERT(new_count <= std::numeric_limits<usize>::max() / sizeof(T),
              "list size overflow: new_count=[{}], element_size=[{}].", new_count, sizeof(T));

    if (new_count > list.cap_ && !list_reserve(list, new_count))
    {
      return false;
    }

    if (new_count > list.count_)
    {
      std::memset(list.items_ + list.count_, 0, (new_count - list.count_) * sizeof(T));
    }

    list.count_ = new_count;
    return true;
  }

  template <typename T>
  [[nodiscard]]
  inline bool
  list_push(List<T>& list, const T& item) noexcept
  {
    if (list.count_ == list.cap_ &&
        !list_reserve(list, std::max<usize>(list.cap_, 1) * internal::DefaultListGrowFactor))
    {
      return false;
    }

    list.items_[list.count_++] = item;
    return true;
  }

  template <typename T>
  inline bool
  list_pop(List<T>& list) noexcept
  {
    if (list.empty())
    {
      return false;
    }
    --list.count_;
    return true;
  }

  template <typename T>
  inline T
  list_pop_return(List<T>& list) noexcept
  {
    TK_ASSERT(!list.empty(), "cannot pop an empty list.");
    return std::move(list.items_[--list.count_]);
  }

  template <typename T>
  inline bool
  list_swap_remove(List<T>& list, usize index) noexcept
  {
    if (index >= list.count_)
    {
      return false;
    }

    list.items_[index] = list.items_[--list.count_];
    return true;
  }

} // namespace tk
