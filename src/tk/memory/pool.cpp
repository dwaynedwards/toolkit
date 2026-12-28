//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/memory/pool.hpp"

namespace tk
{
  namespace
  {
    [[nodiscard]]
    void*
    pool_alloc_callback_(void* context, usize bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Pool context cannot be null.");

      Pool& pool = *static_cast<Pool*>(context);

      TK_ASSERT(bytes <= pool.slot_bytes_, "requested bytes [{}] exceeds Pool slot_bytes_ [{}].", bytes,
                pool.slot_bytes_);
      TK_ASSERT(alignment <= pool.slot_alignment_, "requested alignment [{}] exceeds Pool slot_alignment_ [{}].",
                alignment, pool.slot_alignment_);

      return pool_alloc(pool);
    }

    void
    pool_dealloc_callback_(void* context, void* ptr, usize bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Pool context cannot be null.");

      Pool& pool = *static_cast<Pool*>(context);

      TK_ASSERT(bytes <= pool.slot_bytes_, "deallocated bytes [{}] exceeds Pool slot_bytes_ [{}].", bytes,
                pool.slot_bytes_);
      TK_ASSERT(alignment <= pool.slot_alignment_, "deallocated alignment [{}] exceeds Pool slot_alignment_ [{}].",
                alignment, pool.slot_alignment_);

      pool_free(pool, ptr);
    }

    void
    pool_reset_callback_(void* context, [[maybe_unused]] usize offset) noexcept
    {
      TK_ASSERT(context != nullptr, "Pool context cannot be null.");
      TK_ASSERT(offset == 0, "Pool reset only supports offset 0.");

      pool_reset(*static_cast<Pool*>(context), false);
    }
  } // namespace

  [[nodiscard]]
  Allocator
  pool_as_allocator(Pool& pool) noexcept
  {
    return Allocator{
        .context = &pool,
        .alloc   = &pool_alloc_callback_,
        .realloc = nullptr,
        .dealloc = &pool_dealloc_callback_,
        .reset   = &pool_reset_callback_,
    };
  }

  [[nodiscard]]
  Pool
  pool_create(PoolDesc desc) noexcept
  {
    if (desc.slot_bytes == 0)
    {
      TK_LOG_ERROR("Memory", "Pool [{}] slot_bytes must be greater than 0.", desc.name);
      return Pool{};
    }

    TK_ASSERT(is_power_of_two(desc.slot_alignment), "slot_alignment must be a power of two.");
    desc.slot_alignment     = std::max<usize>(desc.slot_alignment, alignof(void*));
    const usize slot_stride = align_up(std::max<usize>(desc.slot_bytes, sizeof(void*)), desc.slot_alignment);

    if (desc.reserve_size == 0)
    {
      TK_LOG_WARNING("Memory", "Pool [{}] reserve_size must be greater than 0. Setting to default [{}] bytes.",
                     desc.name, internal::DefaultPoolReserveSize);
      desc.reserve_size = internal::DefaultPoolReserveSize;
    }

    if (desc.commit_chunk_size == 0)
    {
      TK_LOG_WARNING("Memory", "Pool [{}] commit_chunk_size must be greater than 0. Setting to default [{}] bytes.",
                     desc.name, internal::DefaultPoolCommitChunkSize);
      desc.commit_chunk_size = internal::DefaultPoolCommitChunkSize;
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
      TK_LOG_ERROR("Memory", "Pool [{}] memory reservation failed: requested [{}] bytes.", desc.name,
                   desc.reserve_size);
      return Pool{};
    }

    if (desc.commit_size > 0)
    {
      if (!internal::vmem_commit_(ptr, desc.commit_size))
      {
        TK_LOG_ERROR("Memory", "Pool [{}] memory commit failed: requested [{}] bytes.", desc.name, desc.commit_size);
        internal::vmem_release_(ptr, desc.reserve_size);
        return Pool{};
      }
    }

    byte* base = static_cast<byte*>(ptr);
    internal::poison_memory_region_(base, desc.commit_size);

    return Pool{
        .base_           = base,
        .free_head_      = nullptr,
        .slot_bytes_     = desc.slot_bytes,
        .slot_alignment_ = desc.slot_alignment,
        .slot_stride_    = slot_stride,
        .highest_offset_ = 0,
        .reserved_       = desc.reserve_size,
        .committed_      = desc.commit_size,
        .commit_chunk_   = desc.commit_chunk_size,
        .active_count_   = 0,
        .owns_memory_    = true,
#if TK_STATS_ENABLED
        .stats = {.name = desc.name},
#endif
    };
  }

  [[nodiscard]]
  Pool
  pool_from_buffer(std::span<byte> buffer, BufferPoolDesc desc) noexcept
  {
    if (buffer.empty())
    {
      return Pool{};
    }

    if (desc.slot_bytes == 0)
    {
      TK_LOG_ERROR("Memory", "Pool [{}] slot_bytes must be greater than 0.", desc.name);
      return Pool{};
    }

    TK_ASSERT(is_power_of_two(desc.slot_alignment), "slot_alignment must be a power of two.");

    desc.slot_alignment     = std::max<usize>(desc.slot_alignment, alignof(void*));
    const usize slot_stride = align_up(std::max<usize>(desc.slot_bytes, sizeof(void*)), desc.slot_alignment);

    const uptr addr         = reinterpret_cast<uptr>(buffer.data());
    const uptr aligned_addr = align_up(addr, desc.slot_alignment);
    const auto padding      = static_cast<usize>(aligned_addr - addr);

    if (padding >= buffer.size_bytes())
    {
      return Pool{};
    }

    const usize usable_bytes = ((buffer.size_bytes() - padding) / slot_stride) * slot_stride;
    if (usable_bytes == 0)
    {
      return Pool{};
    }

    byte* base = reinterpret_cast<byte*>(aligned_addr);
    internal::poison_memory_region_(base, usable_bytes);

    return Pool{
        .base_           = base,
        .free_head_      = nullptr,
        .slot_bytes_     = desc.slot_bytes,
        .slot_alignment_ = desc.slot_alignment,
        .slot_stride_    = slot_stride,
        .highest_offset_ = 0,
        .reserved_       = usable_bytes,
        .committed_      = usable_bytes,
        .commit_chunk_   = 0,
        .active_count_   = 0,
        .owns_memory_    = false,
#if TK_STATS_ENABLED
        .stats = {.name = desc.name},
#endif
    };
  }

  void
  pool_destroy(Pool& pool) noexcept
  {
    if (pool.base_ == nullptr)
    {
      return;
    }

    internal::unpoison_memory_region_(pool.base_, pool.committed_);

    if (pool.owns_memory_)
    {
      internal::vmem_release_(pool.base_, pool.reserved_);
    }

    pool = {};
  }

  void
  pool_reset(Pool& pool, bool decommit) noexcept
  {
    TK_ASSERT(pool.base_ != nullptr, "pool.base_ must have memory allocated.");

    if (pool.committed_ > 0)
    {
      internal::poison_memory_region_(pool.base_, pool.committed_);
    }

    pool.free_head_      = nullptr;
    pool.highest_offset_ = 0;
    pool.active_count_   = 0;

#if TK_STATS_ENABLED
    pool.stats.bytes_allocated = 0;
#endif

    if (!decommit || !pool.owns_memory_ || pool.committed_ == 0)
    {
      return;
    }

    internal::unpoison_memory_region_(pool.base_, pool.committed_);

    if (!internal::vmem_decommit_(pool.base_, pool.committed_))
    {
      internal::poison_memory_region_(pool.base_, pool.committed_);
#if TK_STATS_ENABLED
      TK_LOG_WARNING("Memory", "Pool [{}] failed to decommit [{}] bytes.", pool.stats.name, pool.committed_);
#else
      TK_LOG_WARNING("Memory", "Pool failed to decommit [{}] bytes.", pool.committed_);
#endif
      return;
    }

    pool.committed_ = 0;
  }

  namespace internal
  {
    [[nodiscard]]
    bool
    pool_commit_to_(Pool& pool, usize required_offset) noexcept
    {
      if (required_offset > pool.reserved_)
      {
#if TK_STATS_ENABLED
        TK_LOG_ERROR("Memory", "Pool [{}] out of memory: requested offset [{}], reserved [{}] bytes.", pool.stats.name,
                     required_offset, pool.reserved_);
#else
        TK_LOG_ERROR("Memory", "Pool out of memory: requested offset [{}], reserved [{}] bytes.", required_offset,
                     pool.reserved_);
#endif
        return false;
      }

      if (required_offset <= pool.committed_)
      {
        return true;
      }

      const usize target_commit = std::min(align_up(required_offset, pool.commit_chunk_), pool.reserved_);
      const usize commit_bytes  = target_commit - pool.committed_;
      if (!vmem_commit_(pool.base_ + pool.committed_, commit_bytes))
      {
#if TK_STATS_ENABLED
        TK_LOG_ERROR("Memory", "Pool [{}] page commit failed: requested bytes [{}].", pool.stats.name, commit_bytes);
#else
        TK_LOG_ERROR("Memory", "Pool page commit failed: requested bytes [{}].", commit_bytes);
#endif
        return false;
      }

      poison_memory_region_(pool.base_ + pool.committed_, commit_bytes);
      pool.committed_ = target_commit;
      return true;
    }
  } // namespace internal
} // namespace tk
