//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/memory/arena.hpp"

#include "tk/core/log.hpp"
#include "tk/memory/vmem.hpp"

#include <algorithm>
#include <cstring>

namespace tk
{
  namespace
  {
    [[nodiscard]]
    void*
    arena_alloc_callback_(void* context, usize bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Arena context cannot be null.");
      return arena_push(*static_cast<Arena*>(context), bytes, alignment);
    }

    [[nodiscard]]
    bool
    arena_realloc_callback_(void* context, void*& ptr, usize old_bytes, usize new_bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Arena context cannot be null.");
      return arena_realloc(*static_cast<Arena*>(context), ptr, old_bytes, new_bytes, alignment);
    }

    void
    arena_reset_callback_(void* context, usize offset) noexcept
    {
      TK_ASSERT(context != nullptr, "Arena context cannot be null.");
      arena_pop_to(*static_cast<Arena*>(context), offset);
    }

    struct ThreadScratchPool
    {
      Arena arenas[2] = {};

      ~ThreadScratchPool() noexcept
      {
        for (Arena& arena: arenas)
        {
          arena_destroy(arena);
        }
      }
    };

    [[nodiscard]]
    Arena&
    get_thread_scratch_arena_(usize index) noexcept
    {
      thread_local ThreadScratchPool pool  = {};
      Arena&                         arena = pool.arenas[index];
      if (arena.base_ == nullptr)
      {
        arena = arena_create({.name = "ThreadScratch"});
      }
      return arena;
    }
  } // namespace

  [[nodiscard]]
  Allocator
  arena_as_allocator(Arena& arena) noexcept
  {
    return Allocator{
        .context = &arena,
        .alloc   = &arena_alloc_callback_,
        .realloc = &arena_realloc_callback_,
        .dealloc = nullptr,
        .reset   = &arena_reset_callback_,
    };
  }

  [[nodiscard]]
  Arena
  arena_create(ArenaDesc desc) noexcept
  {
    if (desc.reserve_size == 0)
    {
      TK_LOG_WARNING("Memory", "Arena [{}] reserve_size must be greater than 0. Setting to default [{}] bytes.",
                     desc.name, internal::DefaultArenaReserveSize);
      desc.reserve_size = internal::DefaultArenaReserveSize;
    }

    if (desc.commit_chunk_size == 0)
    {
      TK_LOG_WARNING("Memory", "Arena [{}] commit_chunk_size must be greater than 0. Setting to default [{}] bytes.",
                     desc.name, internal::DefaultArenaCommitChunkSize);
      desc.commit_chunk_size = internal::DefaultArenaCommitChunkSize;
    }

    if (desc.reserve_size < desc.commit_size)
    {
      desc.reserve_size = desc.commit_size;
    }

    desc.commit_size       = align_up(desc.commit_size, internal::vmem_pagesize_());
    desc.reserve_size      = align_up(desc.reserve_size, internal::vmem_pagesize_());
    desc.commit_chunk_size = align_up(desc.commit_chunk_size, internal::vmem_pagesize_());

    void* ptr = internal::vmem_reserve_(desc.reserve_size);
    if (ptr == nullptr)
    {
      TK_LOG_ERROR("Memory", "Arena [{}] memory reservation failed: requested [{}] bytes.", desc.name,
                   desc.reserve_size);
      return Arena{};
    }

    if (desc.commit_size > 0)
    {
      if (!internal::vmem_commit_(ptr, desc.commit_size))
      {
        TK_LOG_ERROR("Memory", "Arena [{}] memory commit failed: requested [{}] bytes.", desc.name, desc.commit_size);
        internal::vmem_release_(ptr, desc.reserve_size);
        return Arena{};
      }
    }

    byte* base = static_cast<byte*>(ptr);
    internal::poison_memory_region_(base, desc.commit_size);

    return Arena{
        .base_           = base,
        .offset_         = 0,
        .highest_offset_ = 0,
        .reserved_       = desc.reserve_size,
        .committed_      = desc.commit_size,
        .commit_chunk_   = desc.commit_chunk_size,
        .owns_memory_    = true,
#if TK_STATS_ENABLED
        .stats = {.name = desc.name},
#endif
    };
  }

  Arena
  arena_from_buffer(std::span<byte> buffer, [[maybe_unused]] std::string_view name) noexcept
  {
    if (buffer.empty())
    {
      return Arena{};
    }

    internal::poison_memory_region_(buffer.data(), buffer.size_bytes());

    return Arena{
        .base_           = buffer.data(),
        .offset_         = 0,
        .highest_offset_ = buffer.size_bytes(),
        .reserved_       = buffer.size_bytes(),
        .committed_      = buffer.size_bytes(),
        .commit_chunk_   = 0,
        .owns_memory_    = false,
#if TK_STATS_ENABLED
        .stats = {.name = name},
#endif
    };
  }

  void
  arena_destroy(Arena& arena) noexcept
  {
    if (arena.base_ == nullptr)
    {
      return;
    }

    internal::unpoison_memory_region_(arena.base_, arena.committed_);

    if (arena.owns_memory_)
    {
      internal::vmem_release_(arena.base_, arena.reserved_);
    }

    arena = {};
  }

  void
  arena_pop_to(Arena& arena, usize new_offset) noexcept
  {
    TK_ASSERT(arena.base_ != nullptr, "arena.base_ must have memory allocated.");
    TK_ASSERT(new_offset <= arena.offset_, "new_offset must be <= arena.offset_.");
    if (new_offset == arena.offset_)
    {
      return;
    }

    internal::poison_memory_region_(arena.base_ + new_offset, arena.offset_ - new_offset);
    arena.offset_ = new_offset;
#if TK_STATS_ENABLED
    arena.stats.dealloc_count += 1;
    arena.stats.bytes_allocated = arena.offset_;
#endif
  }

  void
  arena_reset(Arena& arena, bool decommit) noexcept
  {
    arena_pop_to(arena, 0);
    if (!decommit || !arena.owns_memory_ || arena.committed_ == 0)
    {
      return;
    }

    internal::unpoison_memory_region_(arena.base_, arena.committed_);

    if (!internal::vmem_decommit_(arena.base_, arena.committed_))
    {
      internal::poison_memory_region_(arena.base_, arena.committed_);
#if TK_STATS_ENABLED
      TK_LOG_WARNING("Memory", "Arena [{}] failed to decommit [{}] bytes.", arena.stats.name, arena.committed_);
#else
      TK_LOG_WARNING("Memory", "Arena failed to decommit [{}] bytes.", arena.committed_);
#endif
      return;
    }

    arena.highest_offset_ = 0;
    arena.committed_      = 0;
  }

  bool
  arena_realloc(Arena& arena, void*& ptr, usize old_bytes, usize new_bytes, usize alignment) noexcept
  {
    TK_ASSERT(arena.base_ != nullptr, "Arena must have memory allocated.");
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");

    if (new_bytes == 0)
    {
      if (ptr != nullptr)
      {
        byte* byte_ptr = static_cast<byte*>(ptr);
        if (byte_ptr + old_bytes == arena.base_ + arena.offset_)
        {
          arena_pop_to(arena, arena.offset_ - old_bytes);
        }
        else
        {
          internal::poison_memory_region_(ptr, old_bytes);
        }
        ptr = nullptr;
      }
      return true;
    }

    if (ptr == nullptr)
    {
      ptr = arena_push(arena, new_bytes, alignment);
      return ptr != nullptr;
    }

    byte*      byte_ptr      = static_cast<byte*>(ptr);
    const bool is_last_alloc = (byte_ptr + old_bytes == arena.base_ + arena.offset_) && is_ptr_aligned(ptr, alignment);

    // Non-top allocation: allocate new block and copy
    if (!is_last_alloc)
    {
      void* new_ptr = arena_push(arena, new_bytes, alignment);
      if (new_ptr == nullptr)
      {
        return false;
      }

      std::memcpy(new_ptr, ptr, std::min(old_bytes, new_bytes));
      internal::poison_memory_region_(ptr, old_bytes);
#if TK_STATS_ENABLED
      arena.stats.realloc_count += 1;
#endif
      ptr = new_ptr;
      return true;
    }

    // Top allocation shrink in place
    if (new_bytes <= old_bytes)
    {
      const usize shrink_bytes = old_bytes - new_bytes;
      internal::poison_memory_region_(byte_ptr + new_bytes, shrink_bytes);
      arena.offset_ -= shrink_bytes;
#if TK_STATS_ENABLED
      arena.stats.realloc_count += 1;
      arena.stats.bytes_allocated = arena.offset_;
#endif
      return true;
    }

    // Top allocation grow in place
    const usize grow_bytes = new_bytes - old_bytes;
    if (grow_bytes > arena.reserved_ - arena.offset_)
    {
#if TK_STATS_ENABLED
      TK_LOG_ERROR("Memory", "Arena [{}] out of memory during realloc: requested [{}] bytes, available [{}] bytes.",
                   arena.stats.name, grow_bytes, arena.reserved_ - arena.offset_);
#else
      TK_LOG_ERROR("Memory", "Arena out of memory during realloc: requested [{}] bytes, available [{}] bytes.",
                   grow_bytes, arena.reserved_ - arena.offset_);
#endif
      return false;
    }

    const usize new_offset = arena.offset_ + grow_bytes;
    if (!internal::arena_commit_to_(arena, new_offset))
    {
      return false;
    }

    internal::unpoison_memory_region_(byte_ptr + old_bytes, grow_bytes);
    arena.offset_         = new_offset;
    arena.highest_offset_ = std::max(arena.highest_offset_, new_offset);
#if TK_STATS_ENABLED
    arena.stats.realloc_count += 1;
    arena.stats.bytes_allocated = arena.offset_;
    arena.stats.total_bytes_allocated += grow_bytes;
    arena.stats.peak_bytes_allocated = std::max(arena.stats.peak_bytes_allocated, arena.offset_);
#endif
    return true;
  }

  ArenaScratch
  arena_get_scratch(std::span<Arena* const> conflicts) noexcept
  {
    for (usize i = 0; i < 2; ++i)
    {
      Arena& candidate   = get_thread_scratch_arena_(i);
      bool   in_conflict = false;

      for (Arena* conflict: conflicts)
      {
        if (conflict == &candidate)
        {
          in_conflict = true;
          break;
        }
      }

      if (!in_conflict)
      {
        return ArenaScratch{candidate};
      }
    }

    TK_ASSERT(false, "No non-conflicting thread-local scratch arena available.");
    return ArenaScratch{get_thread_scratch_arena_(0)};
  }

  namespace internal
  {
    [[nodiscard]]
    bool
    arena_commit_to_(Arena& arena, usize required_offset) noexcept
    {
      if (required_offset > arena.reserved_)
      {
#if TK_STATS_ENABLED
        TK_LOG_ERROR("Memory", "Arena [{}] out of memory: requested offset [{}], reserved [{}] bytes.",
                     arena.stats.name, required_offset, arena.reserved_);
#else
        TK_LOG_ERROR("Memory", "Arena out of memory: requested offset [{}], reserved [{}] bytes.", required_offset,
                     arena.reserved_);
#endif
        return false;
      }

      if (required_offset <= arena.committed_)
      {
        return true;
      }

      const usize target_commit = std::min(align_up(required_offset, arena.commit_chunk_), arena.reserved_);
      const usize commit_bytes  = target_commit - arena.committed_;
      if (!vmem_commit_(arena.base_ + arena.committed_, commit_bytes))
      {
#if TK_STATS_ENABLED
        TK_LOG_ERROR("Memory", "Arena [{}] page commit failed: requested bytes [{}].", arena.stats.name, commit_bytes);
#else
        TK_LOG_ERROR("Memory", "Arena page commit failed: requested bytes [{}].", commit_bytes);
#endif
        return false;
      }

      poison_memory_region_(arena.base_ + arena.committed_, commit_bytes);
      arena.committed_ = target_commit;
      return true;
    }
  } // namespace internal
} // namespace tk
