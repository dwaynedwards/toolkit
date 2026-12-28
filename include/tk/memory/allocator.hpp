//
// Created by Dwayne Edwards on 2026-12-26.
//

#pragma once

#include "tk/core/assert.hpp"
#include "tk/core/defines.hpp"
#include "tk/core/types.hpp"
#include "tk/core/utils.hpp"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace tk
{
  namespace internal
  {
    inline constexpr usize DefaultAlignment = alignof(std::max_align_t);
  }

#if TK_STATS_ENABLED
  struct AllocatorStats
  {
    std::string_view name;
    usize            alloc_count           = 0;
    usize            realloc_count         = 0;
    usize            dealloc_count         = 0;
    usize            bytes_allocated       = 0;
    usize            peak_bytes_allocated  = 0;
    usize            total_bytes_allocated = 0;
  };
#endif

  using AllocFn      = void*(void* context, usize bytes, usize alignment) noexcept;
  using ReallocFn    = bool(void* context, void*& ptr, usize old_bytes, usize new_bytes, usize alignment) noexcept;
  using DeallocFn    = void(void* context, void* ptr, usize bytes, usize alignment) noexcept;
  using AllocResetFn = void(void* context, usize offset) noexcept;

  struct Allocator
  {
    void*         context = nullptr;
    AllocFn*      alloc   = nullptr;
    ReallocFn*    realloc = nullptr;
    DeallocFn*    dealloc = nullptr;
    AllocResetFn* reset   = nullptr;

    [[nodiscard]]
    constexpr bool
    is_valid() const noexcept
    {
      return alloc != nullptr;
    }
  };

  inline void
  dealloc_bytes(Allocator allocator, void* ptr, usize bytes, usize alignment = internal::DefaultAlignment) noexcept
  {
    if (ptr == nullptr || bytes == 0 || allocator.dealloc == nullptr)
    {
      return;
    }

    allocator.dealloc(allocator.context, ptr, bytes, alignment);
  }

  [[nodiscard]]
  inline void*
  alloc_bytes(Allocator allocator, usize bytes, usize alignment = internal::DefaultAlignment) noexcept
  {
    TK_ASSERT(allocator.is_valid(), "Allocator is not initialized.");
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");

    if (bytes == 0) [[unlikely]]
    {
      return nullptr;
    }

    return allocator.alloc(allocator.context, bytes, alignment);
  }

  [[nodiscard]]
  inline bool
  realloc_bytes(Allocator allocator, void*& ptr, usize old_bytes, usize new_bytes,
                usize alignment = internal::DefaultAlignment) noexcept
  {
    TK_ASSERT(allocator.is_valid(), "Allocator is not initialized.");
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");
    TK_ASSERT(ptr == nullptr || old_bytes > 0, "old_bytes must be greater than 0 when ptr is non-null.");

    if (new_bytes == 0)
    {
      dealloc_bytes(allocator, ptr, old_bytes, alignment);
      ptr = nullptr;
      return true;
    }

    if (ptr == nullptr)
    {
      ptr = alloc_bytes(allocator, new_bytes, alignment);
      return ptr != nullptr;
    }

    if (old_bytes == new_bytes && is_ptr_aligned(ptr, alignment))
    {
      return true;
    }

    if (allocator.realloc != nullptr)
    {
      return allocator.realloc(allocator.context, ptr, old_bytes, new_bytes, alignment);
    }

    void* new_ptr = alloc_bytes(allocator, new_bytes, alignment);
    if (new_ptr == nullptr)
    {
      return false;
    }

    std::memcpy(new_ptr, ptr, std::min(old_bytes, new_bytes));
    dealloc_bytes(allocator, ptr, old_bytes, alignment);
    ptr = new_ptr;
    return true;
  }

  inline void
  alloc_reset(Allocator allocator, usize offset = 0) noexcept
  {
    if (allocator.reset == nullptr)
    {
      return;
    }

    allocator.reset(allocator.context, offset);
  }
} // namespace tk
