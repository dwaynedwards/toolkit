//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/memory/heap.hpp"

#include "tk/core/assert.hpp"

#include <algorithm>
#include <cstring>
#include <new>

namespace tk
{
  namespace
  {
    [[nodiscard]]
    void*
    heap_alloc_callback_(void* context, usize bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Heap context cannot be null.");
      return heap_alloc(*static_cast<Heap*>(context), bytes, alignment);
    }

    [[nodiscard]]
    bool
    heap_realloc_callback_(void* context, void*& ptr, usize old_bytes, usize new_bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Heap context cannot be null.");
      return heap_realloc(*static_cast<Heap*>(context), ptr, old_bytes, new_bytes, alignment);
    }

    void
    heap_dealloc_callback_(void* context, void* ptr, usize bytes, usize alignment) noexcept
    {
      TK_ASSERT(context != nullptr, "Heap context cannot be null.");
      heap_dealloc(*static_cast<Heap*>(context), ptr, bytes, alignment);
    }
  } // namespace

  [[nodiscard]]
  Allocator
  heap_as_allocator(Heap& heap) noexcept
  {
    return Allocator{
        .context = &heap,
        .alloc   = &heap_alloc_callback_,
        .realloc = &heap_realloc_callback_,
        .dealloc = &heap_dealloc_callback_,
        .reset   = nullptr,
    };
  }

  [[nodiscard]]
  Heap
  heap_create([[maybe_unused]] std::string_view name) noexcept
  {
    return Heap{
#if TK_STATS_ENABLED
        .stats = {.name = name}
#endif
    };
  }

  void
  heap_destroy(Heap& heap) noexcept
  {
#if TK_STATS_ENABLED
    TK_ASSERT(heap.stats.bytes_allocated == 0,
              "Heap [{}] destroyed with [{}] bytes still allocated across [{}] active allocations!", heap.stats.name,
              heap.stats.bytes_allocated, heap.stats.alloc_count - heap.stats.dealloc_count);
#endif
    heap = {};
  }

  [[nodiscard]]
  void*
  heap_alloc([[maybe_unused]] Heap& heap, usize bytes, usize alignment) noexcept
  {
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");

    if (bytes == 0) [[unlikely]]
    {
      return nullptr;
    }

    void* ptr = ::operator new(bytes, std::align_val_t{alignment}, std::nothrow);

#if TK_STATS_ENABLED
    if (ptr != nullptr)
    {
      heap.stats.alloc_count += 1;
      heap.stats.bytes_allocated += bytes;
      heap.stats.total_bytes_allocated += bytes;
      heap.stats.peak_bytes_allocated = std::max(heap.stats.peak_bytes_allocated, heap.stats.bytes_allocated);
    }
#endif

    return ptr;
  }

  [[nodiscard]]
  bool
  heap_realloc([[maybe_unused]] Heap& heap, void*& ptr, usize old_bytes, usize new_bytes, usize alignment) noexcept
  {
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");
    TK_ASSERT(ptr == nullptr || old_bytes > 0, "old_bytes must be greater than 0 when ptr is non-null.");

    if (new_bytes == 0)
    {
      heap_dealloc(heap, ptr, old_bytes, alignment);
      ptr = nullptr;
      return true;
    }

    if (ptr == nullptr)
    {
      ptr = heap_alloc(heap, new_bytes, alignment);
      return ptr != nullptr;
    }

    if (old_bytes == new_bytes && is_ptr_aligned(ptr, alignment))
    {
      return true;
    }

    void* new_ptr = ::operator new(new_bytes, std::align_val_t{alignment}, std::nothrow);
    if (new_ptr == nullptr)
    {
      return false;
    }

    std::memcpy(new_ptr, ptr, std::min(old_bytes, new_bytes));
    ::operator delete(ptr, old_bytes, std::align_val_t{alignment});
    ptr = new_ptr;

#if TK_STATS_ENABLED
    heap.stats.realloc_count += 1;
    heap.stats.bytes_allocated = (heap.stats.bytes_allocated - old_bytes) + new_bytes;
    if (new_bytes > old_bytes)
    {
      heap.stats.total_bytes_allocated += (new_bytes - old_bytes);
    }
    heap.stats.peak_bytes_allocated = std::max(heap.stats.peak_bytes_allocated, heap.stats.bytes_allocated);
#endif

    return true;
  }

  void
  heap_dealloc([[maybe_unused]] Heap& heap, void* ptr, usize bytes, usize alignment) noexcept
  {
    TK_ASSERT(is_power_of_two(alignment), "alignment must be a power of two.");

    if (ptr == nullptr || bytes == 0)
    {
      return;
    }

    ::operator delete(ptr, bytes, std::align_val_t{alignment});

#if TK_STATS_ENABLED
    heap.stats.dealloc_count += 1;
    heap.stats.bytes_allocated -= bytes;
#endif
  }
} // namespace tk
