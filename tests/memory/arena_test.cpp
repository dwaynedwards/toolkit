//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/memory/arena.hpp"

#include "tk/core/defines.hpp"
#include "tk/core/log.hpp"
#include "tk/core/utils.hpp"
#include "tk/memory/vmem.hpp"

#include <array>
#include <cstring>

#include "test_common.hpp"

namespace
{
  struct ScopedArena
  {
    tk::Arena arena{};

    ~ScopedArena() noexcept
    {
      tk::arena_destroy(arena);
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

  struct TestVertex
  {
    tk::f32 position[3];
    tk::f32 uv[2];
    tk::u32 color;
  };
} // namespace

TK_TEST_CASE("memory::arena", "arena_create initializes virtual reservation and optional pre-commit", "[memory][arena]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();

  SECTION("default descriptor reserves 64 MiB with lazy 0-byte initial commit")
  {
    ScopedArena guard{tk::arena_create()};
    tk::Arena&  arena = guard.arena;

    REQUIRE(arena.base_ != nullptr);
    REQUIRE(tk::is_ptr_aligned(arena.base_, page_size));
    REQUIRE(arena.offset_ == 0);
    REQUIRE(arena.highest_offset_ == 0);
    REQUIRE(arena.reserved_ == tk::internal::DefaultArenaReserveSize);
    REQUIRE(arena.committed_ == 0);
    REQUIRE(arena.commit_chunk_ == tk::internal::DefaultArenaCommitChunkSize);
    REQUIRE(arena.owns_memory_);

#if TK_STATS_ENABLED
    REQUIRE(arena.stats.name == "Arena");
    REQUIRE(arena.stats.alloc_count == 0);
    REQUIRE(arena.stats.bytes_allocated == 0);
    REQUIRE(arena.stats.peak_bytes_allocated == 0);
    REQUIRE(arena.stats.total_bytes_allocated == 0);
#endif
  }

  SECTION("custom commit_size pre-commits aligned pages and clamps reserve_size if smaller")
  {
    ScopedArena guard{tk::arena_create({
        .reserve_size      = tk::KB(4),
        .commit_size       = tk::KB(20),
        .commit_chunk_size = tk::KB(32),
        .name              = "CustomArena",
    })};
    tk::Arena&  arena = guard.arena;

    REQUIRE(arena.base_ != nullptr);
    REQUIRE(arena.highest_offset_ == 0);
    REQUIRE(arena.committed_ == tk::align_up(tk::KB(20), page_size));
    REQUIRE(arena.reserved_ == arena.committed_);
    REQUIRE(arena.commit_chunk_ == tk::align_up(tk::KB(32), page_size));
    if constexpr (tk::has_asan)
    {
      REQUIRE(tk::internal::is_poisoned_(arena.base_, arena.committed_));
    }

#if TK_STATS_ENABLED
    REQUIRE(arena.stats.name == "CustomArena");
#endif
  }
}

TK_TEST_CASE("memory::arena", "arena_from_buffer wraps caller storage without taking ownership", "[memory][arena]")
{
  alignas(64) std::array<tk::byte, 4096> storage{};
  storage.fill(tk::byte{0xCC});

  {
    ScopedArena guard{tk::arena_from_buffer(storage, "StackScratch")};
    tk::Arena&  arena = guard.arena;

    REQUIRE(arena.base_ == storage.data());
    REQUIRE(arena.offset_ == 0);
    REQUIRE(arena.highest_offset_ == storage.size());
    REQUIRE(arena.reserved_ == storage.size());
    REQUIRE(arena.committed_ == storage.size());
    REQUIRE(arena.commit_chunk_ == 0);
    REQUIRE_FALSE(arena.owns_memory_);
    if constexpr (tk::has_asan)
    {
      REQUIRE(tk::internal::is_poisoned_(storage.data(), storage.size()));
    }

    // Must still zero-fill caller storage even on first push because highest_offset_ == storage.size()
    auto* values = tk::arena_push_zeroed_array<tk::u32>(arena, 16);
    REQUIRE(values != nullptr);
    if constexpr (tk::has_asan)
    {
      REQUIRE_FALSE(tk::internal::is_poisoned_(values, sizeof(tk::u32) * 16));
    }
    for (tk::usize i = 0; i < 16; ++i)
    {
      REQUIRE(values[i] == 0u);
    }
    values[0] = 0xDEADBEEFu;
    REQUIRE(values[0] == 0xDEADBEEFu);

    // Exceeding fixed buffer capacity returns nullptr cleanly
    ScopedSilenceLogs silence;
    REQUIRE(tk::arena_push(arena, storage.size()) == nullptr);
  }

  // arena_destroy must unpoison the stack buffer without releasing it
  if constexpr (tk::has_asan)
  {
    REQUIRE_FALSE(tk::internal::is_poisoned_(storage.data(), storage.size()));
  }
}

TK_TEST_CASE("memory::arena", "arena_push handles alignment, lazy commits, typed helpers, and OOM", "[memory][arena]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();
  ScopedArena     guard{tk::arena_create({
      .reserve_size      = page_size * 4,
      .commit_size       = 0,
      .commit_chunk_size = page_size,
  })};
  tk::Arena&      arena = guard.arena;

  SECTION("zero-byte push returns nullptr without advancing offset")
  {
    REQUIRE(tk::arena_push(arena, 0) == nullptr);
    REQUIRE(arena.offset_ == 0);
    REQUIRE(arena.highest_offset_ == 0);
    REQUIRE(arena.committed_ == 0);
  }

  SECTION("enforces alignment padding and commits lazily in chunks")
  {
    void* p1 = tk::arena_push(arena, 3, 1);
    REQUIRE(p1 == arena.base_);
    REQUIRE(arena.offset_ == 3);
    REQUIRE(arena.highest_offset_ == 3);
    REQUIRE(arena.committed_ == page_size);

    void* p2 = tk::arena_push(arena, 16, 64);
    REQUIRE(tk::is_ptr_aligned(p2, 64));
    REQUIRE(p2 == arena.base_ + 64);
    REQUIRE(arena.offset_ == 80);
    REQUIRE(arena.highest_offset_ == 80);

    // Cross into second commit chunk
    void* p3 = tk::arena_push(arena, page_size, 16);
    REQUIRE(p3 != nullptr);
    REQUIRE(arena.committed_ == page_size * 2);
    REQUIRE(arena.highest_offset_ == arena.offset_);
  }

  SECTION("typed struct and zeroed array helpers initialize properly")
  {
    auto* vtx = tk::arena_push_zeroed_struct<TestVertex>(arena);
    REQUIRE(vtx != nullptr);
    REQUIRE(tk::is_ptr_aligned(vtx, alignof(TestVertex)));
    REQUIRE(vtx->position[0] == 0.0f);
    REQUIRE(vtx->uv[1] == 0.0f);
    REQUIRE(vtx->color == 0u);

    vtx->color = 0x11223344u;

    auto* arr = tk::arena_push_array<tk::u64>(arena, 8);
    REQUIRE(arr != nullptr);
    REQUIRE(tk::is_ptr_aligned(arr, alignof(tk::u64)));
    for (tk::usize i = 0; i < 8; ++i)
    {
      arr[i] = i * 10;
    }
    REQUIRE(arr[7] == 70);
  }

  SECTION("arena_push_zeroed zeroes reused pages and straddling allocations across highest_offset_")
  {
    auto* dirty = static_cast<tk::byte*>(tk::arena_push(arena, 128, 16));
    REQUIRE(dirty != nullptr);
    std::memset(dirty, 0xFF, 128);
    REQUIRE(arena.highest_offset_ == 128);

    // Reset without decommitting preserves highest_offset_
    tk::arena_reset(arena, false);
    REQUIRE(arena.offset_ == 0);
    REQUIRE(arena.highest_offset_ == 128);
    REQUIRE(arena.committed_ == page_size);

    // Push 256 bytes straddling old highest_offset_ (128 dirty bytes + 128 fresh OS-zeroed bytes)
    auto* clean = static_cast<tk::byte*>(tk::arena_push_zeroed(arena, 256, 16));
    REQUIRE(clean == dirty);
    REQUIRE(arena.highest_offset_ == 256);
    for (tk::usize i = 0; i < 256; ++i)
    {
      REQUIRE(clean[i] == tk::byte{0x00});
    }
  }

  SECTION("returns nullptr when allocation exceeds reserved capacity")
  {
    ScopedSilenceLogs silence;
    REQUIRE(tk::arena_push(arena, arena.reserved_ + 1) == nullptr);
    REQUIRE(arena.offset_ == 0);
    REQUIRE(arena.highest_offset_ == 0);
  }
}

TK_TEST_CASE("memory::arena", "arena_pop_to, arena_reset, and ArenaScratch manage lifetime and ASan shadow",
             "[memory][arena]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();
  ScopedArena     guard{tk::arena_create({
      .reserve_size      = page_size * 4,
      .commit_size       = 0,
      .commit_chunk_size = page_size,
  })};
  tk::Arena&      arena = guard.arena;

  auto* persistent = tk::arena_push_zeroed_array<tk::u32>(arena, 4);
  REQUIRE(persistent != nullptr);
  persistent[0]               = 12345;
  const tk::usize mark_offset = arena.offset_;

  {
    tk::ArenaScratch scratch{arena};
    auto*            temp = tk::arena_push_array<tk::byte>(arena, page_size + 64);
    REQUIRE(temp != nullptr);
    REQUIRE(arena.offset_ > mark_offset);
    REQUIRE(arena.committed_ == page_size * 2);
    if constexpr (tk::has_asan)
    {
      REQUIRE_FALSE(tk::internal::is_poisoned_(temp, page_size + 64));
    }
  }

  // Scratch exit rewinds offset and re-poisons popped region while preserving persistent data and highest_offset_
  REQUIRE(arena.offset_ == mark_offset);
  REQUIRE(arena.highest_offset_ > mark_offset);
  REQUIRE(persistent[0] == 12345);
  if constexpr (tk::has_asan)
  {
    REQUIRE_FALSE(tk::internal::is_poisoned_(persistent, sizeof(tk::u32) * 4));
  }
  if constexpr (tk::has_asan)
  {
    REQUIRE(tk::internal::is_poisoned_(arena.base_ + mark_offset, arena.committed_ - mark_offset));
  }

  // arena_reset with decommit=true releases physical pages and resets highest_offset_ back to 0
  tk::arena_reset(arena, true);
  REQUIRE(arena.offset_ == 0);
  REQUIRE(arena.highest_offset_ == 0);
  REQUIRE(arena.committed_ == 0);
  if constexpr (tk::has_asan)
  {
    REQUIRE_FALSE(tk::internal::is_poisoned_(arena.base_, page_size * 2));
  }

#if TK_STATS_ENABLED
  REQUIRE(arena.stats.alloc_count == 2);
  REQUIRE(arena.stats.dealloc_count == 2);
  REQUIRE(arena.stats.bytes_allocated == 0);
  REQUIRE(arena.stats.peak_bytes_allocated > page_size);
  REQUIRE(arena.stats.total_bytes_allocated == (sizeof(tk::u32) * 4) + page_size + 64);
#endif
}

TK_TEST_CASE("memory::arena", "arena_realloc handles in-place growth, shrinking, relocation, and edge cases",
             "[memory][arena]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();
  ScopedArena     guard{tk::arena_create({
      .reserve_size      = page_size * 4,
      .commit_size       = 0,
      .commit_chunk_size = page_size,
  })};
  tk::Arena&      arena = guard.arena;

  SECTION("null ptr and zero new_bytes edge cases")
  {
    void* ptr = nullptr;

    // nullptr with new_bytes == 0 succeeds without advancing offset
    REQUIRE(tk::arena_realloc(arena, ptr, 0, 0));
    REQUIRE(ptr == nullptr);
    REQUIRE(arena.offset_ == 0);

    // nullptr with new_bytes > 0 allocates fresh memory
    REQUIRE(tk::arena_realloc(arena, ptr, 0, 64, 16));
    REQUIRE(ptr != nullptr);
    REQUIRE(tk::is_ptr_aligned(ptr, 16));
    REQUIRE(arena.offset_ == 64);

    // Top allocation with new_bytes == 0 reclaims tail and resets ptr to nullptr
    REQUIRE(tk::arena_realloc(arena, ptr, 64, 0));
    REQUIRE(ptr == nullptr);
    REQUIRE(arena.offset_ == 0);
  }

  SECTION("grows and shrinks top allocation in place without moving pointer")
  {
    void* ptr = tk::arena_push(arena, 64, 16);
    REQUIRE(ptr != nullptr);
    std::memset(ptr, 0xAB, 64);

    void* const original_ptr = ptr;

    // Grow top allocation in place across commit chunk boundary
    REQUIRE(tk::arena_realloc(arena, ptr, 64, page_size + 128, 16));
    REQUIRE(ptr == original_ptr);
    REQUIRE(arena.offset_ == page_size + 128);
    REQUIRE(arena.highest_offset_ == page_size + 128);
    REQUIRE(arena.committed_ == page_size * 2);

    auto* bytes = static_cast<tk::byte*>(ptr);
    REQUIRE(bytes[0] == tk::byte{0xAB});
    REQUIRE(bytes[63] == tk::byte{0xAB});

    // Shrink top allocation in place and re-poison trimmed tail
    REQUIRE(tk::arena_realloc(arena, ptr, page_size + 128, 32, 16));
    REQUIRE(ptr == original_ptr);
    REQUIRE(arena.offset_ == 32);
    REQUIRE(bytes[0] == tk::byte{0xAB});
    REQUIRE(bytes[31] == tk::byte{0xAB});

    if constexpr (tk::has_asan)
    {
      REQUIRE(tk::internal::is_poisoned_(bytes + 32, (page_size + 128) - 32));
    }
  }

  SECTION("relocates non-top allocation and copies existing contents")
  {
    void* first = tk::arena_push(arena, 64, 16);
    REQUIRE(first != nullptr);
    std::memset(first, 0x5A, 64);

    // Interleave another allocation so `first` is no longer at the top
    void* second = tk::arena_push(arena, 32, 16);
    REQUIRE(second != nullptr);
    std::memset(second, 0xEF, 32);

    void* const old_first = first;
    REQUIRE(tk::arena_realloc(arena, first, 64, 256, 16));
    REQUIRE(first != old_first);
    REQUIRE(first != second);

    auto* first_bytes = static_cast<tk::byte*>(first);
    REQUIRE(first_bytes[0] == tk::byte{0x5A});
    REQUIRE(first_bytes[63] == tk::byte{0x5A});

    if constexpr (tk::has_asan)
    {
      REQUIRE(tk::internal::is_poisoned_(old_first, 64));
    }
  }

  SECTION("preserves existing pointer and data when OOM occurs during realloc")
  {
    void* ptr = tk::arena_push(arena, 64, 16);
    REQUIRE(ptr != nullptr);
    std::memset(ptr, 0x77, 64);

    void* const original_ptr = ptr;

    ScopedSilenceLogs silence;
    REQUIRE_FALSE(tk::arena_realloc(arena, ptr, 64, arena.reserved_ + 1, 16));
    REQUIRE(ptr == original_ptr);
    REQUIRE(static_cast<tk::byte*>(ptr)[0] == tk::byte{0x77});
  }
}

TK_TEST_CASE("memory::arena", "arena_as_allocator routes generic Allocator operations through Arena", "[memory][arena]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();
  ScopedArena     guard{tk::arena_create({
      .reserve_size      = page_size * 4,
      .commit_size       = 0,
      .commit_chunk_size = page_size,
  })};
  tk::Arena&      arena = guard.arena;

  tk::Allocator alloc = tk::arena_as_allocator(arena);
  REQUIRE(alloc.is_valid());
  REQUIRE(alloc.context == &arena);

  // Allocate via generic interface
  void* ptr = tk::alloc_bytes(alloc, 128, 32);
  REQUIRE(ptr != nullptr);
  REQUIRE(tk::is_ptr_aligned(ptr, 32));
  REQUIRE(arena.offset_ == 128);
  std::memset(ptr, 0x33, 128);

  const tk::usize checkpoint = arena.offset_;

  // Realloc top allocation in place via generic interface
  void* const original_ptr = ptr;
  REQUIRE(tk::realloc_bytes(alloc, ptr, 128, 256, 32));
  REQUIRE(ptr == original_ptr);
  REQUIRE(arena.offset_ == 256);
  REQUIRE(static_cast<tk::byte*>(ptr)[0] == tk::byte{0x33});
  REQUIRE(static_cast<tk::byte*>(ptr)[127] == tk::byte{0x33});

  // dealloc_bytes is a safe no-op for Arena
  tk::dealloc_bytes(alloc, ptr, 256);
  REQUIRE(arena.offset_ == 256);

  // alloc_reset rewinds offset back to checkpoint
  tk::alloc_reset(alloc, checkpoint);
  REQUIRE(arena.offset_ == checkpoint);

  // alloc_reset with default offset=0 resets entire arena
  tk::alloc_reset(alloc);
  REQUIRE(arena.offset_ == 0);
}

TK_TEST_CASE("memory::arena", "arena_get_scratch resolves conflicts across nested calls and preserves output arenas",
             "[memory][arena]")
{
  ScopedArena guard{tk::arena_create()};
  tk::Arena&  output_arena = guard.arena;

  SECTION("preserves output arena allocations while rewinding scratch arena on exit")
  {
    tk::u32*   result      = nullptr;
    tk::Arena* scratch_ptr = nullptr;

    {
      tk::ArenaScratch scratch = tk::arena_get_scratch(output_arena);
      scratch_ptr              = &scratch.arena_;
      REQUIRE(scratch_ptr != &output_arena);
      REQUIRE(scratch.arena_.offset_ == 0);

      auto* temp = tk::arena_push_array<tk::u64>(scratch, 32);
      REQUIRE(temp != nullptr);
      temp[0] = 0xCAFEBABEULL;
      REQUIRE(scratch.arena_.offset_ > 0);

      result = tk::arena_push_zeroed_array<tk::u32>(output_arena, 4);
      REQUIRE(result != nullptr);
      result[0] = 42u;
      result[3] = 99u;
    }

    // Scratch arena rewinds cleanly while output_arena keeps the returned data
    REQUIRE(scratch_ptr->offset_ == 0);
    REQUIRE(output_arena.offset_ >= sizeof(tk::u32) * 4);
    REQUIRE(result[0] == 42u);
    REQUIRE(result[3] == 99u);
  }

  SECTION("nested scratch calls pick non-conflicting thread-local scratch arena")
  {
    tk::ArenaScratch outer_scratch = tk::arena_get_scratch(output_arena);
    REQUIRE(&outer_scratch.arena_ != &output_arena);

    auto* outer_prefix = tk::arena_push_zeroed_array<tk::u32>(outer_scratch, 2);
    REQUIRE(outer_prefix != nullptr);
    outer_prefix[0] = 100u;

    tk::u32*   inner_result      = nullptr;
    tk::Arena* inner_scratch_ptr = nullptr;

    {
      // Pass outer_scratch as the output arena; inner scratch must select the other thread-local arena
      tk::ArenaScratch inner_scratch = tk::arena_get_scratch(outer_scratch.arena_);
      inner_scratch_ptr              = &inner_scratch.arena_;
      REQUIRE(inner_scratch_ptr != &outer_scratch.arena_);
      REQUIRE(inner_scratch_ptr != &output_arena);

      auto* inner_temp = tk::arena_push_array<tk::byte>(inner_scratch, 512);
      REQUIRE(inner_temp != nullptr);
      REQUIRE(inner_scratch.arena_.offset_ >= 512);

      // Write inner result into outer_scratch
      inner_result = tk::arena_push_zeroed_array<tk::u32>(outer_scratch, 2);
      REQUIRE(inner_result != nullptr);
      inner_result[0] = 200u;
      inner_result[1] = 300u;
    }

    // Inner scratch rewound, while outer_scratch retains both outer_prefix and inner_result
    REQUIRE(inner_scratch_ptr->offset_ == 0);
    REQUIRE(outer_prefix[0] == 100u);
    REQUIRE(inner_result[0] == 200u);
    REQUIRE(inner_result[1] == 300u);
  }

  SECTION("moving ArenaScratch transfers ownership without double-rewinding")
  {
    tk::ArenaScratch first  = tk::arena_get_scratch(output_arena);
    tk::Arena&       target = first.arena_;

    auto* a = tk::arena_push_array<tk::u32>(first, 8);
    REQUIRE(a != nullptr);
    const tk::usize after_a = target.offset_;
    REQUIRE(after_a > 0);

    {
      tk::ArenaScratch second = std::move(first);
      auto*            b      = tk::arena_push_array<tk::u32>(second, 8);
      REQUIRE(b != nullptr);
      REQUIRE(target.offset_ > after_a);
    }

    // second's destructor rewound all the way back to 0
    REQUIRE(target.offset_ == 0);
  }
}
