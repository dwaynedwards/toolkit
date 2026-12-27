//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/container/list.hpp"

#include "tk/core/log.hpp"
#include "tk/core/utils.hpp"
#include "tk/memory/arena.hpp"

#include <span>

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

  struct alignas(64) CacheAlignedNode
  {
    tk::u64 id;
    tk::f32 weight;
  };
} // namespace

TK_TEST_CASE("container::list", "list_create and list_destroy manage buffer lifecycle and alignment",
             "[container][list]")
{
  ScopedArena   guard{tk::arena_create()};
  tk::Allocator alloc = tk::arena_as_allocator(guard.arena);

  SECTION("default list_create allocates default initial capacity")
  {
    auto list = tk::list_create<tk::u32>(alloc);
    REQUIRE(list.items_ != nullptr);
    REQUIRE(list.count_ == 0);
    REQUIRE(list.cap_ == tk::internal::DefaultListInitialCapacity);
    REQUIRE(list.empty());
    REQUIRE(list.begin() == list.end());

    tk::list_destroy(list);
    REQUIRE(list.items_ == nullptr);
    REQUIRE(list.count_ == 0);
    REQUIRE(list.cap_ == 0);
  }

  SECTION("zero initial capacity creates valid empty list that grows on first push")
  {
    auto list = tk::list_create<tk::u32>(alloc, 0);
    REQUIRE(list.items_ == nullptr);
    REQUIRE(list.count_ == 0);
    REQUIRE(list.cap_ == 0);
    REQUIRE(list.empty());

    REQUIRE(tk::list_push(list, 42u));
    REQUIRE(list.items_ != nullptr);
    REQUIRE(list.count_ == 1);
    REQUIRE(list.cap_ >= 1);
    REQUIRE(list.first() == 42u);
    REQUIRE(list.last() == 42u);

    tk::list_destroy(list);
  }

  SECTION("preserves over-alignment across initial allocation and reallocation")
  {
    auto list = tk::list_create<CacheAlignedNode>(alloc, 2);
    REQUIRE(list.items_ != nullptr);
    REQUIRE(tk::is_ptr_aligned(list.items_, 64));

    for (tk::u64 i = 0; i < 16; ++i)
    {
      REQUIRE(tk::list_push(list, CacheAlignedNode{.id = i, .weight = static_cast<tk::f32>(i)}));
    }

    REQUIRE(tk::is_ptr_aligned(list.items_, 64));
    REQUIRE(list.count_ == 16);
    REQUIRE(list[15].id == 15u);

    tk::list_destroy(list);
  }
}

TK_TEST_CASE("container::list", "list_push, list_reserve, list_resize, and iteration work properly",
             "[container][list]")
{
  ScopedArena   guard{tk::arena_create()};
  tk::Allocator alloc = tk::arena_as_allocator(guard.arena);

  auto list = tk::list_create<tk::i32>(alloc, 2);
  REQUIRE(list.cap_ == 2);

  // Geometric growth past initial capacity
  for (tk::i32 i = 0; i < 10; ++i)
  {
    REQUIRE(tk::list_push(list, i * 10));
  }

  REQUIRE(list.count_ == 10);
  REQUIRE(list.cap_ >= 10);
  REQUIRE_FALSE(list.empty());
  REQUIRE(list.first() == 0);
  REQUIRE(list.last() == 90);

  // Range-based for loop and const accessors
  const tk::List<tk::i32>& const_list = list;
  tk::i32                  sum        = 0;
  for (tk::i32 val: const_list)
  {
    sum += val;
  }
  REQUIRE(sum == 450);
  REQUIRE(const_list.first() == 0);
  REQUIRE(const_list.last() == 90);
  REQUIRE(const_list[3] == 30);

  // Implicit and explicit std::span conversions
  std::span<tk::i32>       mut_span   = list;
  std::span<const tk::i32> const_span = const_list;
  REQUIRE(mut_span.size() == 10);
  REQUIRE(const_span.size() == 10);
  REQUIRE(list.span().data() == list.items_);

  // list_reserve ignores smaller/equal capacities and grows for larger ones
  const tk::usize prev_cap = list.cap_;
  REQUIRE(tk::list_reserve(list, 4));
  REQUIRE(list.cap_ == prev_cap);
  REQUIRE(tk::list_reserve(list, 64));
  REQUIRE(list.cap_ == 64);
  REQUIRE(list.count_ == 10);

  // list_resize grows count_ and zero-initializes new elements
  list[5] = 999;
  REQUIRE(tk::list_resize(list, 15));
  REQUIRE(list.count_ == 15);
  REQUIRE(list[5] == 999);
  for (tk::usize i = 10; i < 15; ++i)
  {
    REQUIRE(list[i] == 0);
  }

  // list_resize shrinks count_ without reducing capacity
  REQUIRE(tk::list_resize(list, 3));
  REQUIRE(list.count_ == 3);
  REQUIRE(list.cap_ == 64);
  REQUIRE(list.last() == 20);

  tk::list_destroy(list);
}

TK_TEST_CASE("container::list", "list_pop, list_pop_return, list_swap_remove, and list_clear update count_",
             "[container][list]")
{
  ScopedArena   guard{tk::arena_create()};
  tk::Allocator alloc = tk::arena_as_allocator(guard.arena);

  auto list = tk::list_create<tk::u32>(alloc);
  REQUIRE_FALSE(tk::list_pop(list));
  REQUIRE_FALSE(tk::list_swap_remove(list, 0));

  for (tk::u32 i = 1; i <= 5; ++i)
  {
    REQUIRE(tk::list_push(list, i * 100u));
  }
  // [100, 200, 300, 400, 500]

  REQUIRE(tk::list_pop(list));
  REQUIRE(list.count_ == 4);
  REQUIRE(list.last() == 400u);

  const tk::u32 popped = tk::list_pop_return(list);
  REQUIRE(popped == 400u);
  REQUIRE(list.count_ == 3);
  // [100, 200, 300]

  // Swap-remove middle element (index 0 -> replaced by last element 300)
  REQUIRE(tk::list_swap_remove(list, 0));
  REQUIRE(list.count_ == 2);
  REQUIRE(list[0] == 300u);
  REQUIRE(list[1] == 200u);

  // Swap-remove last element (index 1)
  REQUIRE(tk::list_swap_remove(list, 1));
  REQUIRE(list.count_ == 1);
  REQUIRE(list[0] == 300u);

  // Out-of-bounds swap-remove fails safely
  REQUIRE_FALSE(tk::list_swap_remove(list, 1));
  REQUIRE(list.count_ == 1);

  // list_clear resets count_ while preserving allocated capacity
  const tk::usize cap_before_clear = list.cap_;
  tk::list_clear(list);
  REQUIRE(list.empty());
  REQUIRE(list.count_ == 0);
  REQUIRE(list.cap_ == cap_before_clear);

  tk::list_destroy(list);
}

TK_TEST_CASE("container::list", "list handles OOM gracefully without corrupting existing items", "[container][list]")
{
  ScopedArena   guard{tk::arena_create({
      .reserve_size = tk::KB(16),
      .commit_size  = tk::KB(16),
  })};
  tk::Allocator alloc = tk::arena_as_allocator(guard.arena);

  auto list = tk::list_create<tk::u64>(alloc, 4);
  REQUIRE(tk::list_push(list, 111ULL));
  REQUIRE(tk::list_push(list, 222ULL));

  const tk::usize valid_count = list.count_;
  const tk::usize valid_cap   = list.cap_;

  ScopedSilenceLogs silence;
  REQUIRE_FALSE(tk::list_reserve(list, tk::MB(1)));
  REQUIRE(list.count_ == valid_count);
  REQUIRE(list.cap_ == valid_cap);
  REQUIRE(list[0] == 111ULL);
  REQUIRE(list[1] == 222ULL);

  tk::list_destroy(list);
}
