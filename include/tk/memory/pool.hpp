//
// Created by Dwayne Edwards on 2026-12-27.
//

#pragma once

#include "tk/core/assert.hpp"
#include "tk/core/defines.hpp"
#include "tk/core/log.hpp"
#include "tk/core/types.hpp"
#include "tk/memory/allocator.hpp"
#include "tk/memory/vmem.hpp"

#include <algorithm>
#include <cstring>
#include <span>
#include <string_view>
#include <type_traits>

namespace tk
{
  namespace internal
  {
    inline constexpr usize DefaultPoolReserveSize     = MB(64);
    inline constexpr usize DefaultPoolCommitChunkSize = KB(64); // 4 OS pages (16 KiB each on Apple Silicon)
  } // namespace internal

  struct PoolDesc
  {
    usize            slot_bytes        = 0;
    usize            slot_alignment    = internal::DefaultAlignment;
    usize            reserve_size      = internal::DefaultPoolReserveSize;
    usize            commit_size       = 0;
    usize            commit_chunk_size = internal::DefaultPoolCommitChunkSize;
    std::string_view name              = "Pool";
  };

  struct BufferPoolDesc
  {
    usize            slot_bytes     = 0;
    usize            slot_alignment = internal::DefaultAlignment;
    std::string_view name           = "BufferPool";
  };

  struct Pool
  {
    byte* base_           = nullptr;
    byte* free_head_      = nullptr;
    usize slot_bytes_     = 0;
    usize slot_alignment_ = 0;
    usize slot_stride_    = 0; // align_up(std::max(slot_bytes_, sizeof(void*)), slot_alignment_)
    usize highest_offset_ = 0;
    usize reserved_       = 0;
    usize committed_      = 0;
    usize commit_chunk_   = 0;
    usize active_count_   = 0; // Live allocated slots (great for pool_capacity / pool_remaining / stats!)
    bool  owns_memory_    = false;
#if TK_STATS_ENABLED
    AllocatorStats stats = {};
#endif
  };

  [[nodiscard]]
  Allocator
  pool_as_allocator(Pool& pool) noexcept;

  [[nodiscard]]
  Pool
  pool_create(PoolDesc desc = {}) noexcept;

  [[nodiscard]]
  Pool
  pool_from_buffer(std::span<byte> buffer, BufferPoolDesc desc = {}) noexcept;

  void
  pool_destroy(Pool& pool) noexcept;

  void
  pool_reset(Pool& pool, bool decommit = false) noexcept;

  inline void
  pool_free(Pool& pool, void* ptr) noexcept
  {
    if (ptr == nullptr)
    {
      return;
    }

    auto slot = static_cast<byte*>(ptr);
    TK_ASSERT(pool.base_ <= slot && slot < pool.base_ + pool.highest_offset_, "pointer does not belong to this Pool.");
    TK_ASSERT((static_cast<usize>(slot - pool.base_)) % pool.slot_stride_ == 0,
              "pointer is not aligned to this Pool slot boundary.");
    TK_ASSERT(!internal::is_poisoned_(slot, pool.slot_bytes_), "double free detected in Pool.");

    std::memcpy(slot, &pool.free_head_, sizeof(uptr));
    pool.free_head_ = slot;

    internal::poison_memory_region_(slot, pool.slot_bytes_);

    pool.active_count_ -= 1;
#if TK_STATS_ENABLED
    pool.stats.dealloc_count += 1;
    pool.stats.bytes_allocated -= pool.slot_stride_;
#endif
  }

  namespace internal
  {
    [[nodiscard]]
    bool
    pool_commit_to_(Pool& arena, usize required_offset) noexcept;
  } // namespace internal

  [[nodiscard]]
  inline void*
  pool_alloc(Pool& pool) noexcept
  {
    if (pool.free_head_ != nullptr)
    {
      byte* slot = pool.free_head_;
      internal::unpoison_memory_region_(slot, sizeof(void*));

      byte* next = nullptr;
      std::memcpy(&next, slot, sizeof(void*));
      pool.free_head_ = next;

      internal::unpoison_memory_region_(slot, pool.slot_bytes_);

      pool.active_count_ += 1;

#if TK_STATS_ENABLED
      pool.stats.alloc_count += 1;
      pool.stats.bytes_allocated += pool.slot_stride_;
      pool.stats.total_bytes_allocated += pool.slot_stride_;
#endif

      return slot;
    }

    if (pool.slot_stride_ > pool.reserved_ - pool.highest_offset_)
    {
      TK_LOG_ERROR("Pool", "Pool out of memory.");
      return nullptr;
    }

    const usize next_offset = pool.highest_offset_ + pool.slot_stride_;
    if (next_offset > pool.committed_ && !internal::pool_commit_to_(pool, next_offset))
    {
      return nullptr;
    }

    byte* slot = pool.base_ + pool.highest_offset_;

    pool.highest_offset_ = next_offset;
    internal::unpoison_memory_region_(slot, pool.slot_bytes_);

    pool.active_count_ += 1;

#if TK_STATS_ENABLED
    pool.stats.alloc_count += 1;
    pool.stats.bytes_allocated += pool.slot_stride_;
    pool.stats.total_bytes_allocated += pool.slot_stride_;
    pool.stats.peak_bytes_allocated = std::max(pool.stats.peak_bytes_allocated, pool.highest_offset_);
#endif

    return slot;
  }

  template <typename T>
  [[nodiscard]]
  inline T*
  pool_alloc_struct(Pool& pool) noexcept
  {
    static_assert(std::is_trivially_destructible_v<T>, "pool_alloc_struct<T> requires a trivially destructible type.");
    static_assert(std::is_trivially_copyable_v<T>, "pool_alloc_struct<T> requires a trivially copyable type.");

    TK_ASSERT(sizeof(T) <= pool.slot_bytes_, "sizeof(T) [{}] exceeds pool.slot_bytes_ [{}].", sizeof(T),
              pool.slot_bytes_);
    TK_ASSERT(alignof(T) <= pool.slot_alignment_, "alignof(T) [{}] exceeds pool.slot_alignment_ [{}].", alignof(T),
              pool.slot_alignment_);

    return static_cast<T*>(pool_alloc(pool));
  }

  [[nodiscard]]
  inline void*
  pool_alloc_zeroed(Pool& pool) noexcept
  {
    const usize prev_highest_offset = pool.highest_offset_;
    void*       ptr                 = pool_alloc(pool);

    if (ptr == nullptr)
    {
      return nullptr;
    }

    if (!pool.owns_memory_ || static_cast<usize>(static_cast<byte*>(ptr) - pool.base_) < prev_highest_offset)
    {
      std::memset(ptr, 0, pool.slot_bytes_);
    }

    return ptr;
  }

  template <typename T>
  [[nodiscard]]
  inline T*
  pool_alloc_zeroed_struct(Pool& pool) noexcept
  {
    static_assert(std::is_trivially_destructible_v<T>,
                  "pool_alloc_zeroed_struct<T> requires a trivially destructible type.");
    static_assert(std::is_trivially_copyable_v<T>, "pool_alloc_zeroed_struct<T> requires a trivially copyable type.");

    TK_ASSERT(sizeof(T) <= pool.slot_bytes_, "sizeof(T) [{}] exceeds pool.slot_bytes_ [{}].", sizeof(T),
              pool.slot_bytes_);
    TK_ASSERT(alignof(T) <= pool.slot_alignment_, "alignof(T) [{}] exceeds pool.slot_alignment_ [{}].", alignof(T),
              pool.slot_alignment_);

    return static_cast<T*>(pool_alloc_zeroed(pool));
  }
} // namespace tk
