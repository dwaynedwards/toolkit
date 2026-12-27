//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/container/list.hpp"
#include "tk/memory/arena.hpp"

#include <array>
#include <vector>

#include "bench_common.hpp"

namespace
{
  struct BenchEntity
  {
    tk::u64 id;
    tk::f32 position[3];
    tk::f32 velocity[3];
  };

  void
  BM_List_ArenaPushUnreserved(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena      = tk::arena_create({
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(16),
    });

    for (auto _: state)
    {
      auto list = tk::list_create<BenchEntity>(tk::arena_as_allocator(arena), 0);
      for (tk::usize i = 0; i < item_count; ++i)
      {
        bool ok = tk::list_push(list, BenchEntity{.id = i});
        benchmark::DoNotOptimize(ok);
      }

      benchmark::DoNotOptimize(list.items_);
      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_List_ArenaPushReserved(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena      = tk::arena_create({
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(16),
    });

    for (auto _: state)
    {
      auto list = tk::list_create<BenchEntity>(tk::arena_as_allocator(arena), item_count);
      for (tk::usize i = 0; i < item_count; ++i)
      {
        bool ok = tk::list_push(list, BenchEntity{.id = i});
        benchmark::DoNotOptimize(ok);
      }

      benchmark::DoNotOptimize(list.items_);
      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_StdVector_PushUnreserved(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));

    for (auto _: state)
    {
      std::vector<BenchEntity> vec;
      for (tk::usize i = 0; i < item_count; ++i)
      {
        vec.push_back(BenchEntity{.id = i});
      }

      benchmark::DoNotOptimize(vec.data());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_StdVector_PushReserved(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));

    for (auto _: state)
    {
      std::vector<BenchEntity> vec;
      vec.reserve(item_count);
      for (tk::usize i = 0; i < item_count; ++i)
      {
        vec.push_back(BenchEntity{.id = i});
      }

      benchmark::DoNotOptimize(vec.data());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_List_ArenaResize(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena      = tk::arena_create({
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(16),
    });

    for (auto _: state)
    {
      auto list = tk::list_create<BenchEntity>(tk::arena_as_allocator(arena), 0);
      bool ok   = tk::list_resize(list, item_count);
      benchmark::DoNotOptimize(ok);
      benchmark::DoNotOptimize(list.items_);
      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_StdVector_Resize(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));

    for (auto _: state)
    {
      std::vector<BenchEntity> vec;
      vec.resize(item_count);
      benchmark::DoNotOptimize(vec.data());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_List_SwapRemoveAll(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena      = tk::arena_create({
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(4),
    });

    auto list = tk::list_create<BenchEntity>(tk::arena_as_allocator(arena), item_count);

    for (auto _: state)
    {
      state.PauseTiming();
      tk::list_clear(list);
      for (tk::usize i = 0; i < item_count; ++i)
      {
        (void)tk::list_push(list, BenchEntity{.id = i});
      }
      state.ResumeTiming();

      while (!list.empty())
      {
        bool ok = tk::list_swap_remove(list, 0);
        benchmark::DoNotOptimize(ok);
      }
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_StdVector_EraseFrontAll(benchmark::State& state)
  {
    const auto               item_count = static_cast<tk::usize>(state.range(0));
    std::vector<BenchEntity> vec;
    vec.reserve(item_count);

    for (auto _: state)
    {
      state.PauseTiming();
      vec.clear();
      for (tk::usize i = 0; i < item_count; ++i)
      {
        vec.push_back(BenchEntity{.id = i});
      }
      state.ResumeTiming();

      while (!vec.empty())
      {
        vec.erase(vec.begin());
      }
      benchmark::DoNotOptimize(vec.data());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_List_InterleavedGrowth(benchmark::State& state)
  {
    constexpr tk::usize NumLists       = 8;
    const auto          items_per_list = static_cast<tk::usize>(state.range(0));
    tk::Arena           arena          = tk::arena_create({
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(32),
    });

    for (auto _: state)
    {
      tk::Allocator alloc = tk::arena_as_allocator(arena);

      std::array<tk::List<BenchEntity>, NumLists> lists{};
      for (auto& list: lists)
      {
        list = tk::list_create<BenchEntity>(alloc, 0);
      }

      for (tk::usize i = 0; i < items_per_list; ++i)
      {
        for (auto& list: lists)
        {
          bool ok = tk::list_push(list, BenchEntity{.id = i});
          benchmark::DoNotOptimize(ok);
        }
      }

      benchmark::DoNotOptimize(lists[0].items_);
      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(NumLists * items_per_list));
  }

  void
  BM_List_DedicatedArenasGrowth(benchmark::State& state)
  {
    constexpr tk::usize NumLists       = 8;
    const auto          items_per_list = static_cast<tk::usize>(state.range(0));

    std::array<tk::Arena, NumLists> arenas{};
    for (auto& arena: arenas)
    {
      arena = tk::arena_create({
          .reserve_size = tk::MB(4),
          .commit_size  = tk::MB(1),
      });
    }

    for (auto _: state)
    {
      std::array<tk::List<BenchEntity>, NumLists> lists{};
      for (tk::usize idx = 0; idx < NumLists; ++idx)
      {
        lists[idx] = tk::list_create<BenchEntity>(tk::arena_as_allocator(arenas[idx]), 0);
      }

      for (tk::usize i = 0; i < items_per_list; ++i)
      {
        for (auto& list: lists)
        {
          bool ok = tk::list_push(list, BenchEntity{.id = i});
          benchmark::DoNotOptimize(ok);
        }
      }

      benchmark::DoNotOptimize(lists[0].items_);
      for (auto& arena: arenas)
      {
        tk::arena_reset(arena, false);
      }
    }

    for (auto& arena: arenas)
    {
      tk::arena_destroy(arena);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(NumLists * items_per_list));
  }

  void
  BM_StdVector_InterleavedGrowth(benchmark::State& state)
  {
    constexpr tk::usize NumLists       = 8;
    const auto          items_per_list = static_cast<tk::usize>(state.range(0));

    for (auto _: state)
    {
      std::array<std::vector<BenchEntity>, NumLists> vecs{};

      for (tk::usize i = 0; i < items_per_list; ++i)
      {
        for (auto& vec: vecs)
        {
          vec.push_back(BenchEntity{.id = i});
        }
      }

      benchmark::DoNotOptimize(vecs[0].data());
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(NumLists * items_per_list));
  }

  void
  BM_List_IterateSum(benchmark::State& state)
  {
    const auto item_count = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena      = tk::arena_create({
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(16),
    });

    auto list = tk::list_create<BenchEntity>(tk::arena_as_allocator(arena), item_count);
    for (tk::usize i = 0; i < item_count; ++i)
    {
      (void)tk::list_push(list, BenchEntity{.id = i});
    }

    for (auto _: state)
    {
      tk::u64 sum = 0;
      for (const auto& item: list)
      {
        sum += item.id;
      }
      benchmark::DoNotOptimize(sum);
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_StdVector_IterateSum(benchmark::State& state)
  {
    const auto               item_count = static_cast<tk::usize>(state.range(0));
    std::vector<BenchEntity> vec;
    vec.reserve(item_count);
    for (tk::usize i = 0; i < item_count; ++i)
    {
      vec.push_back(BenchEntity{.id = i});
    }

    for (auto _: state)
    {
      tk::u64 sum = 0;
      for (const auto& item: vec)
      {
        sum += item.id;
      }
      benchmark::DoNotOptimize(sum);
    }

    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }
} // namespace

TK_BENCHMARK("container::list", BM_List_ArenaPushUnreserved)->Arg(1000)->Arg(10000)->Arg(100000);
TK_BENCHMARK("container::list", BM_List_ArenaPushReserved)->Arg(1000)->Arg(10000)->Arg(100000);
TK_BENCHMARK("container::list", BM_StdVector_PushUnreserved)->Arg(1000)->Arg(10000)->Arg(100000);
TK_BENCHMARK("container::list", BM_StdVector_PushReserved)->Arg(1000)->Arg(10000)->Arg(100000);

TK_BENCHMARK("container::list", BM_List_ArenaResize)->Arg(10000)->Arg(100000);
TK_BENCHMARK("container::list", BM_StdVector_Resize)->Arg(10000)->Arg(100000);

TK_BENCHMARK("container::list", BM_List_SwapRemoveAll)->Arg(1000)->Arg(10000);
TK_BENCHMARK("container::list", BM_StdVector_EraseFrontAll)->Arg(1000)->Arg(10000);

TK_BENCHMARK("container::list", BM_List_InterleavedGrowth)->Arg(10000);
TK_BENCHMARK("container::list", BM_List_DedicatedArenasGrowth)->Arg(10000);
TK_BENCHMARK("container::list", BM_StdVector_InterleavedGrowth)->Arg(10000);

TK_BENCHMARK("container::list", BM_List_IterateSum)->Arg(100000);
TK_BENCHMARK("container::list", BM_StdVector_IterateSum)->Arg(100000);
