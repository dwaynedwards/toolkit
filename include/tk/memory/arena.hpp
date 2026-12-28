//
// Created by Dwayne Edwards on 2026-12-26.
//

#pragma once

#include "tk/core/assert.hpp"
#include "tk/core/defines.hpp"
#include "tk/core/types.hpp"
#include "tk/core/utils.hpp"
#include "tk/memory/allocator.hpp"
#include "tk/memory/vmem.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <type_traits>

namespace tk
{
  namespace internal
  {
    inline constexpr usize DefaultArenaReserveSize     = MB(64);
    inline constexpr usize DefaultArenaCommitChunkSize = KB(64); // 4 OS pages (16 KiB each on Apple Silicon)
  } // namespace internal

  struct ArenaDesc
  {
    usize            reserve_size      = internal::DefaultArenaReserveSize;
    usize            commit_size       = 0;
    usize            commit_chunk_size = internal::DefaultArenaCommitChunkSize;
    std::string_view name              = "Arena";
  };

  struct Arena
  {
    byte* base_           = nullptr;
    usize offset_         = 0;
    usize highest_offset_ = 0;
    usize reserved_       = 0;
    usize committed_      = 0;
    usize commit_chunk_   = 0;
    bool  owns_memory_    = false;
#if TK_STATS_ENABLED
    AllocatorStats stats = {};
#endif
  };

  [[nodiscard]]
  Allocator
  arena_as_allocator(Arena& arena) noexcept;

  [[nodiscard]]
  Arena
  arena_create(ArenaDesc desc = {}) noexcept;

  [[nodiscard]]
  Arena
  arena_from_buffer(std::span<byte> buffer, [[maybe_unused]] std::string_view name = "BufferArena") noexcept;

  void
  arena_destroy(Arena& arena) noexcept;

  void
  arena_pop_to(Arena& arena, usize new_offset) noexcept;

  void
  arena_reset(Arena& arena, bool decommit = false) noexcept;

  [[nodiscard]]
  bool
  arena_realloc(Arena& arena, void*& ptr, usize old_bytes, usize new_bytes,
                usize alignment = internal::DefaultAlignment) noexcept;

  namespace internal
  {
    [[nodiscard]]
    bool
    arena_commit_to_(Arena& arena, usize required_offset) noexcept;
  } // namespace internal

  [[nodiscard]]
  inline void*
  arena_push(Arena& arena, usize bytes, usize alignment = internal::DefaultAlignment) noexcept
  {
    TK_ASSERT(arena.base_ != nullptr, "arena.base_ must have memory allocated.");
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");

    if (bytes == 0) [[unlikely]]
    {
      return nullptr;
    }

    const uptr  curr_addr         = reinterpret_cast<uptr>(arena.base_) + arena.offset_;
    const uptr  curr_addr_aligned = align_up(curr_addr, alignment);
    const auto  padding           = static_cast<usize>(curr_addr_aligned - curr_addr);
    const usize remaining         = arena.reserved_ - arena.offset_;
    if (bytes > remaining || padding > remaining - bytes) [[unlikely]]
    {
      (void)internal::arena_commit_to_(arena, arena.reserved_ + 1);
      return nullptr;
    }

    const usize new_offset = arena.offset_ + bytes + padding;
    if (new_offset > arena.committed_) [[unlikely]]
    {
      if (!internal::arena_commit_to_(arena, new_offset)) [[unlikely]]
      {
        return nullptr;
      }
    }

    void* ptr = reinterpret_cast<void*>(curr_addr_aligned);
    internal::unpoison_memory_region_(ptr, bytes);
    arena.offset_         = new_offset;
    arena.highest_offset_ = std::max(arena.highest_offset_, new_offset);
#if TK_STATS_ENABLED
    arena.stats.alloc_count += 1;
    arena.stats.bytes_allocated = arena.offset_;
    arena.stats.total_bytes_allocated += bytes;
    arena.stats.peak_bytes_allocated = std::max(arena.stats.peak_bytes_allocated, arena.offset_);
#endif
    return ptr;
  }

  template <typename T>
  [[nodiscard]]
  inline T*
  arena_push_struct(Arena& arena) noexcept
  {
    static_assert(std::is_trivially_destructible_v<T>, "arena_push_struct<T> requires a trivially destructible type.");
    return static_cast<T*>(arena_push(arena, sizeof(T), alignof(T)));
  }

  template <typename T>
  [[nodiscard]]
  inline T*
  arena_push_array(Arena& arena, usize count = 1) noexcept
  {
    static_assert(std::is_trivially_destructible_v<T>, "arena_push_array<T> requires a trivially destructible type.");
    TK_ASSERT(count <= std::numeric_limits<usize>::max() / sizeof(T),
              "array size overflow: count=[{}], element_size=[{}].", count, sizeof(T));
    return static_cast<T*>(arena_push(arena, count * sizeof(T), alignof(T)));
  }

  [[nodiscard]]
  inline void*
  arena_push_zeroed(Arena& arena, usize bytes, usize alignment = internal::DefaultAlignment) noexcept
  {
    const usize prev_highest_offset = arena.highest_offset_;
    void*       ptr                 = arena_push(arena, bytes, alignment);
    if (ptr == nullptr)
    {
      return nullptr;
    }

    const auto start_offset = static_cast<usize>(static_cast<byte*>(ptr) - arena.base_);
    if (start_offset < prev_highest_offset)
    {
      std::memset(ptr, 0, std::min(bytes, prev_highest_offset - start_offset));
    }

    return ptr;
  }

  template <typename T>
  [[nodiscard]]
  inline T*
  arena_push_zeroed_struct(Arena& arena) noexcept
  {
    static_assert(std::is_trivially_destructible_v<T>,
                  "arena_push_zeroed_struct<T> requires a trivially destructible type.");
    static_assert(std::is_trivially_copyable_v<T>, "arena_push_zeroed_struct<T> requires a trivially copyable type.");
    return static_cast<T*>(arena_push_zeroed(arena, sizeof(T), alignof(T)));
  }

  template <typename T>
  [[nodiscard]]
  inline T*
  arena_push_zeroed_array(Arena& arena, usize count = 1) noexcept
  {
    static_assert(std::is_trivially_destructible_v<T>,
                  "arena_push_zeroed_array<T> requires a trivially destructible type.");
    static_assert(std::is_trivially_copyable_v<T>, "arena_push_zeroed_array<T> requires a trivially copyable type.");
    TK_ASSERT(count <= std::numeric_limits<usize>::max() / sizeof(T),
              "array size overflow: count=[{}], element_size=[{}].", count, sizeof(T));
    return static_cast<T*>(arena_push_zeroed(arena, count * sizeof(T), alignof(T)));
  }

  struct ArenaScratch
  {
    Arena& arena_;
    usize  offset_ = 0;

    constexpr explicit ArenaScratch(Arena& arena) noexcept : arena_(arena), offset_(arena.offset_)
    {
    }

    constexpr ArenaScratch(ArenaScratch&& other) noexcept : arena_(other.arena_), offset_(other.offset_)
    {
      other.offset_ = other.arena_.offset_;
    }

    ~ArenaScratch() noexcept
    {
      if (arena_.base_ == nullptr || offset_ >= arena_.offset_)
      {
        return;
      }

      arena_pop_to(arena_, offset_);
    }

    ArenaScratch(const ArenaScratch&) = delete;
    ArenaScratch&
    operator=(const ArenaScratch&) = delete;

    ArenaScratch&
    operator=(ArenaScratch&&) = delete;

    [[nodiscard]]
    constexpr
    operator Arena&() noexcept
    {
      return arena_;
    }
  };

  [[nodiscard]]
  ArenaScratch
  arena_get_scratch(std::span<Arena* const> conflicts = {}) noexcept;

  [[nodiscard]]
  inline ArenaScratch
  arena_get_scratch(Arena& conflict) noexcept
  {
    Arena* conflicts[] = {&conflict};
    return arena_get_scratch(conflicts);
  }
} // namespace tk
