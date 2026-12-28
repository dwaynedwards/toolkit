//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/memory/heap.hpp"

#include "tk/container/list.hpp"
#include "tk/core/defines.hpp"
#include "tk/core/utils.hpp"

#include <cstring>

#include "test_common.hpp"

namespace
{
  struct ScopedHeap
  {
    tk::Heap heap{};

    ~ScopedHeap() noexcept
    {
      tk::heap_destroy(heap);
    }
  };

  struct alignas(64) CacheAlignedRecord
  {
    tk::u64 key;
    tk::u64 value;
  };
} // namespace

TK_TEST_CASE("memory::heap", "heap_create, heap_alloc, and heap_dealloc enforce alignment and track stats",
             "[memory][heap]")
{
  ScopedHeap guard{tk::heap_create("TestHeap")};
  tk::Heap&  heap = guard.heap;

#if TK_STATS_ENABLED
  REQUIRE(heap.stats.name == "TestHeap");
  REQUIRE(heap.stats.alloc_count == 0);
  REQUIRE(heap.stats.dealloc_count == 0);
  REQUIRE(heap.stats.bytes_allocated == 0);
  REQUIRE(heap.stats.peak_bytes_allocated == 0);
  REQUIRE(heap.stats.total_bytes_allocated == 0);
#endif

  SECTION("zero-byte allocation and null/zero deallocation are safe no-ops")
  {
    REQUIRE(tk::heap_alloc(heap, 0) == nullptr);
    tk::heap_dealloc(heap, nullptr, 64);

    void* ptr = tk::heap_alloc(heap, 32);
    REQUIRE(ptr != nullptr);
    tk::heap_dealloc(heap, ptr, 0); // zero bytes is a no-op
    tk::heap_dealloc(heap, ptr, 32);
  }

  SECTION("honors arbitrary power-of-two alignments")
  {
    void* p16  = tk::heap_alloc(heap, 24, 16);
    void* p64  = tk::heap_alloc(heap, 40, 64);
    void* p256 = tk::heap_alloc(heap, 128, 256);

    REQUIRE(p16 != nullptr);
    REQUIRE(p64 != nullptr);
    REQUIRE(p256 != nullptr);

    REQUIRE(tk::is_ptr_aligned(p16, 16));
    REQUIRE(tk::is_ptr_aligned(p64, 64));
    REQUIRE(tk::is_ptr_aligned(p256, 256));

#if TK_STATS_ENABLED
    REQUIRE(heap.stats.alloc_count == 3);
    REQUIRE(heap.stats.bytes_allocated == 24 + 40 + 128);
    REQUIRE(heap.stats.peak_bytes_allocated == 24 + 40 + 128);
    REQUIRE(heap.stats.total_bytes_allocated == 24 + 40 + 128);
#endif

    tk::heap_dealloc(heap, p256, 128, 256);
    tk::heap_dealloc(heap, p64, 40, 64);
    tk::heap_dealloc(heap, p16, 24, 16);

#if TK_STATS_ENABLED
    REQUIRE(heap.stats.dealloc_count == 3);
    REQUIRE(heap.stats.bytes_allocated == 0);
    REQUIRE(heap.stats.peak_bytes_allocated == 24 + 40 + 128);
#endif
  }
}

TK_TEST_CASE("memory::heap", "heap_realloc grows, shrinks, and handles null/zero edge cases", "[memory][heap]")
{
  ScopedHeap guard{tk::heap_create("ReallocHeap")};
  tk::Heap&  heap = guard.heap;

  void* ptr = nullptr;

  // nullptr with new_bytes == 0 succeeds without allocating
  REQUIRE(tk::heap_realloc(heap, ptr, 0, 0, 32));
  REQUIRE(ptr == nullptr);

  // nullptr with new_bytes > 0 allocates aligned memory
  REQUIRE(tk::heap_realloc(heap, ptr, 0, 64, 64));
  REQUIRE(ptr != nullptr);
  REQUIRE(tk::is_ptr_aligned(ptr, 64));
  std::memset(ptr, 0xAB, 64);

  // Same size and alignment is a fast no-op
  void* const same_ptr = ptr;
  REQUIRE(tk::heap_realloc(heap, ptr, 64, 64, 64));
  REQUIRE(ptr == same_ptr);

  // Grow allocation preserves existing bytes and alignment
  REQUIRE(tk::heap_realloc(heap, ptr, 64, 256, 64));
  REQUIRE(ptr != nullptr);
  REQUIRE(tk::is_ptr_aligned(ptr, 64));
  auto* bytes = static_cast<tk::byte*>(ptr);
  REQUIRE(bytes[0] == tk::byte{0xAB});
  REQUIRE(bytes[63] == tk::byte{0xAB});

  // Shrink allocation preserves prefix bytes
  REQUIRE(tk::heap_realloc(heap, ptr, 256, 32, 64));
  REQUIRE(ptr != nullptr);
  REQUIRE(tk::is_ptr_aligned(ptr, 64));
  bytes = static_cast<tk::byte*>(ptr);
  REQUIRE(bytes[0] == tk::byte{0xAB});
  REQUIRE(bytes[31] == tk::byte{0xAB});

#if TK_STATS_ENABLED
  REQUIRE(heap.stats.alloc_count == 1);
  REQUIRE(heap.stats.realloc_count == 2);
  REQUIRE(heap.stats.bytes_allocated == 32);
  REQUIRE(heap.stats.peak_bytes_allocated == 256);
  REQUIRE(heap.stats.total_bytes_allocated == 256);
#endif

  // Realloc with new_bytes == 0 frees block and sets ptr to nullptr
  REQUIRE(tk::heap_realloc(heap, ptr, 32, 0, 64));
  REQUIRE(ptr == nullptr);

#if TK_STATS_ENABLED
  REQUIRE(heap.stats.dealloc_count == 1);
  REQUIRE(heap.stats.bytes_allocated == 0);
#endif
}

TK_TEST_CASE("memory::heap", "heap_as_allocator backs List<T> with over-aligned types and clean teardown",
             "[memory][heap][container]")
{
  ScopedHeap    guard{tk::heap_create("ListHeap")};
  tk::Allocator alloc = tk::heap_as_allocator(guard.heap);

  REQUIRE(alloc.is_valid());
  REQUIRE(alloc.context == &guard.heap);
  REQUIRE(alloc.reset == nullptr);

  // alloc_reset is a safe no-op for Heap
  tk::alloc_reset(alloc);

  auto list = tk::list_create<CacheAlignedRecord>(alloc, 2);
  REQUIRE(list.items_ != nullptr);
  REQUIRE(tk::is_ptr_aligned(list.items_, 64));

  for (tk::u64 i = 0; i < 32; ++i)
  {
    REQUIRE(tk::list_push(list, CacheAlignedRecord{.key = i, .value = i * 100}));
  }

  REQUIRE(list.count_ == 32);
  REQUIRE(tk::is_ptr_aligned(list.items_, 64));
  REQUIRE(list.first().key == 0u);
  REQUIRE(list.last().value == 3100u);

  tk::list_destroy(list);
  REQUIRE(list.items_ == nullptr);

#if TK_STATS_ENABLED
  REQUIRE(guard.heap.stats.bytes_allocated == 0);
  REQUIRE(guard.heap.stats.alloc_count == 1);
  REQUIRE(guard.heap.stats.dealloc_count == 1);
  REQUIRE(guard.heap.stats.realloc_count > 0);
#endif
}
