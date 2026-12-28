//
// Created by Dwayne Edwards on 2026-12-28.
//

#include "tk/memory/pool.hpp"

#include "tk/core/defines.hpp"
#include "tk/core/log.hpp"
#include "tk/core/utils.hpp"
#include "tk/memory/vmem.hpp"

#include <array>
#include <cstring>
#include <vector>

#include "test_common.hpp"

namespace
{
  struct ScopedPool
  {
    tk::Pool pool{};

    ~ScopedPool() noexcept
    {
      tk::pool_destroy(pool);
    }
  };

  struct ScopedSilenceLogs
  {
    tk::LogConfig previous = tk::get_log_config();

    ScopedSilenceLogs() noexcept
    {
      tk::set_log_level(tk::LogLevel::Off);
    }

    ~ScopedSilenceLogs() noexcept
    {
      tk::set_log_config(previous);
    }
  };

  struct alignas(64) CacheAlignedSlot
  {
    tk::u64 id;
    tk::f64 transform[4];
  };
} // namespace

TK_TEST_CASE("memory::pool", "pool_create, pool_alloc, and pool_free manage slots, stride, and recycling",
             "[memory][pool]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();

  SECTION("invalid zero slot_bytes fails safely")
  {
    ScopedSilenceLogs silence;
    tk::Pool          pool = tk::pool_create({.slot_bytes = 0});
    REQUIRE(pool.base_ == nullptr);
  }

  SECTION("enforces slot_alignment and computes slot_stride properly")
  {
    ScopedPool guard{tk::pool_create({
        .slot_bytes        = 40,
        .slot_alignment    = 64,
        .reserve_size      = page_size * 4,
        .commit_size       = 0,
        .commit_chunk_size = page_size,
        .name              = "AlignedPool",
    })};
    tk::Pool&  pool = guard.pool;

    REQUIRE(pool.base_ != nullptr);
    REQUIRE(pool.slot_bytes_ == 40);
    REQUIRE(pool.slot_alignment_ == 64);
    REQUIRE(pool.slot_stride_ == 64);
    REQUIRE(pool.committed_ == 0);
    REQUIRE(pool.active_count_ == 0);

    void* a = tk::pool_alloc(pool);
    void* b = tk::pool_alloc(pool);
    void* c = tk::pool_alloc(pool);

    REQUIRE(a != nullptr);
    REQUIRE(b != nullptr);
    REQUIRE(c != nullptr);

    REQUIRE(tk::is_ptr_aligned(a, 64));
    REQUIRE(tk::is_ptr_aligned(b, 64));
    REQUIRE(tk::is_ptr_aligned(c, 64));

    REQUIRE(static_cast<tk::byte*>(b) - static_cast<tk::byte*>(a) == 64);
    REQUIRE(static_cast<tk::byte*>(c) - static_cast<tk::byte*>(b) == 64);
    REQUIRE(pool.active_count_ == 3);
    REQUIRE(pool.highest_offset_ == 192);
    REQUIRE(pool.committed_ == page_size);

#if TK_STATS_ENABLED
    REQUIRE(pool.stats.name == "AlignedPool");
    REQUIRE(pool.stats.alloc_count == 3);
    REQUIRE(pool.stats.bytes_allocated == 192);
    REQUIRE(pool.stats.peak_bytes_allocated == 192);
    REQUIRE(pool.stats.total_bytes_allocated == 192);
#endif

    // Free b and c; intrusive free list recycles them without advancing highest_offset_
    tk::pool_free(pool, nullptr); // null is a safe no-op
    tk::pool_free(pool, b);
    tk::pool_free(pool, c);
    REQUIRE(pool.active_count_ == 1);

    if constexpr (tk::has_asan)
    {
      REQUIRE(tk::internal::is_poisoned_(b, 40));
      REQUIRE(tk::internal::is_poisoned_(c, 40));
    }

    void* recycled_1 = tk::pool_alloc(pool);
    void* recycled_2 = tk::pool_alloc(pool);
    REQUIRE(recycled_1 == c);
    REQUIRE(recycled_2 == b);
    REQUIRE(pool.active_count_ == 3);
    REQUIRE(pool.highest_offset_ == 192);

#if TK_STATS_ENABLED
    REQUIRE(pool.stats.alloc_count == 5);
    REQUIRE(pool.stats.dealloc_count == 2);
    REQUIRE(pool.stats.bytes_allocated == 192);
    REQUIRE(pool.stats.total_bytes_allocated == 320);
#endif
  }
}

TK_TEST_CASE("memory::pool", "pool_alloc_zeroed, pool_alloc_struct, and pool_reset behave consistently",
             "[memory][pool]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();
  ScopedPool      guard{tk::pool_create({
      .slot_bytes        = sizeof(CacheAlignedSlot),
      .slot_alignment    = alignof(CacheAlignedSlot),
      .reserve_size      = page_size * 4,
      .commit_size       = 0,
      .commit_chunk_size = page_size,
  })};
  tk::Pool&       pool = guard.pool;

  // Fresh page slot is zeroed
  auto* first = tk::pool_alloc_zeroed_struct<CacheAlignedSlot>(pool);
  REQUIRE(first != nullptr);
  REQUIRE(tk::is_ptr_aligned(first, 64));
  REQUIRE(first->id == 0u);
  REQUIRE(first->transform[3] == 0.0);

  // Dirty the slot, free it, and verify recycled zeroed allocation clears all bytes (including free_head_ pointer)
  first->id           = 0xDEADBEEFULL;
  first->transform[0] = 42.5;
  first->transform[3] = 99.25;
  tk::pool_free(pool, first);

  auto* recycled = tk::pool_alloc_zeroed_struct<CacheAlignedSlot>(pool);
  REQUIRE(recycled == first);
  REQUIRE(recycled->id == 0u);
  REQUIRE(recycled->transform[0] == 0.0);
  REQUIRE(recycled->transform[3] == 0.0);

  // Reset without decommit retains committed pages and clears active slots
  tk::pool_reset(pool, false);
  REQUIRE(pool.active_count_ == 0);
  REQUIRE(pool.highest_offset_ == 0);
  REQUIRE(pool.free_head_ == nullptr);
  REQUIRE(pool.committed_ == page_size);

  auto* after_reset = tk::pool_alloc_zeroed_struct<CacheAlignedSlot>(pool);
  REQUIRE(after_reset == first);
  REQUIRE(after_reset->id == 0u);

  // Reset with decommit releases committed pages back to 0
  tk::pool_reset(pool, true);
  REQUIRE(pool.committed_ == 0);
  REQUIRE(pool.active_count_ == 0);
}

TK_TEST_CASE("memory::pool", "pool_from_buffer aligns unaligned buffers and enforces exact slot capacity",
             "[memory][pool]")
{
  alignas(64) std::array<tk::byte, 256> backing{};
  std::memset(backing.data(), 0xFF, backing.size());

  // Pass a deliberately unaligned slice starting at offset +3 (253 bytes remaining)
  std::span<tk::byte> unaligned_slice{backing.data() + 3, backing.size() - 3};

  // Alignment 32 rounds base up by +29 bytes -> 224 bytes left -> 7 slots of 32 bytes
  tk::Pool pool = tk::pool_from_buffer(unaligned_slice, {
                                                            .slot_bytes     = 24,
                                                            .slot_alignment = 32,
                                                            .name           = "StackPool",
                                                        });

  REQUIRE(pool.base_ != nullptr);
  REQUIRE_FALSE(pool.owns_memory_);
  REQUIRE(tk::is_ptr_aligned(pool.base_, 32));
  REQUIRE(pool.slot_stride_ == 32);
  REQUIRE(pool.reserved_ == 224);

  std::vector<void*> slots;
  for (tk::usize i = 0; i < 7; ++i)
  {
    void* ptr = tk::pool_alloc_zeroed(pool);
    REQUIRE(ptr != nullptr);
    REQUIRE(tk::is_ptr_aligned(ptr, 32));
    // Verify pool_alloc_zeroed cleared the 0xFF bytes from the dirty backing buffer
    REQUIRE(static_cast<tk::byte*>(ptr)[0] == tk::byte{0});
    REQUIRE(static_cast<tk::byte*>(ptr)[23] == tk::byte{0});
    slots.push_back(ptr);
  }

  // 8th allocation hits OOM cleanly
  {
    ScopedSilenceLogs silence;
    REQUIRE(tk::pool_alloc(pool) == nullptr);
  }

  // Freeing a slot lets an 8th allocation succeed
  tk::pool_free(pool, slots[3]);
  void* reused = tk::pool_alloc(pool);
  REQUIRE(reused == slots[3]);

  tk::pool_destroy(pool);
  REQUIRE(pool.base_ == nullptr);
}

TK_TEST_CASE("memory::pool", "pool_as_allocator routes generic Allocator calls through Pool", "[memory][pool]")
{
  ScopedPool    guard{tk::pool_create({
      .slot_bytes     = 64,
      .slot_alignment = 32,
  })};
  tk::Allocator alloc = tk::pool_as_allocator(guard.pool);

  REQUIRE(alloc.is_valid());
  REQUIRE(alloc.context == &guard.pool);
  REQUIRE(alloc.realloc == nullptr);

  void* p1 = tk::alloc_bytes(alloc, 48, 32);
  void* p2 = tk::alloc_bytes(alloc, 64, 16);
  REQUIRE(p1 != nullptr);
  REQUIRE(p2 != nullptr);
  REQUIRE(guard.pool.active_count_ == 2);

  tk::dealloc_bytes(alloc, p1, 48, 32);
  REQUIRE(guard.pool.active_count_ == 1);

  void* p3 = tk::alloc_bytes(alloc, 32, 32);
  REQUIRE(p3 == p1);
  REQUIRE(guard.pool.active_count_ == 2);

  tk::alloc_reset(alloc);
  REQUIRE(guard.pool.active_count_ == 0);
}
