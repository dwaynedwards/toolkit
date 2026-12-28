//
// Created by Dwayne Edwards on 2026-12-28.
//

#include "tk/container/list.hpp"
#include "tk/memory/arena.hpp"
#include "tk/memory/heap.hpp"
#include "tk/memory/pool.hpp"

#include <algorithm>
#include <random>

#include "bench_common.hpp"

namespace
{
  struct PoolBenchNode
  {
    tk::u64 id;
    tk::f32 transform[12];
    tk::u64 flags;
  };

  void
  BM_Pool_AllocFreeCycle(benchmark::State& state)
  {
    const auto slot_bytes = static_cast<tk::usize>(state.range(0));
    tk::Pool   pool       = tk::pool_create({
        .slot_bytes   = slot_bytes,
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(1),
    });

    void* warmup = tk::pool_alloc(pool);
    tk::pool_free(pool, warmup);

    for (auto _: state)
    {
      void* ptr = tk::pool_alloc(pool);
      benchmark::DoNotOptimize(ptr);
      tk::pool_free(pool, ptr);
    }

    tk::pool_destroy(pool);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(slot_bytes));
  }

  void
  BM_Allocator_PoolAllocFreeCycle(benchmark::State& state)
  {
    const auto    slot_bytes = static_cast<tk::usize>(state.range(0));
    tk::Pool      pool       = tk::pool_create({
        .slot_bytes   = slot_bytes,
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(1),
    });
    tk::Allocator alloc      = tk::pool_as_allocator(pool);

    void* warmup = tk::alloc_bytes(alloc, slot_bytes);
    tk::dealloc_bytes(alloc, warmup, slot_bytes);

    for (auto _: state)
    {
      void* ptr = tk::alloc_bytes(alloc, slot_bytes);
      benchmark::DoNotOptimize(ptr);
      tk::dealloc_bytes(alloc, ptr, slot_bytes);
    }

    tk::pool_destroy(pool);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(slot_bytes));
  }

  void
  BM_Pool_BatchAllocAndFree(benchmark::State& state)
  {
    const auto count         = static_cast<tk::usize>(state.range(0));
    tk::Arena  harness_arena = tk::arena_create({
        .reserve_size = tk::MB(4),
        .commit_size  = tk::MB(1),
    });
    auto       nodes         = tk::list_create<PoolBenchNode*>(tk::arena_as_allocator(harness_arena), count);
    (void)tk::list_resize(nodes, count);

    tk::Pool pool = tk::pool_create({
        .slot_bytes   = sizeof(PoolBenchNode),
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(16),
    });

    for (auto _: state)
    {
      for (tk::usize i = 0; i < count; ++i)
      {
        nodes[i] = tk::pool_alloc_struct<PoolBenchNode>(pool);
      }

      for (tk::usize i = count; i > 0; --i)
      {
        tk::pool_free(pool, nodes[i - 1]);
      }

      benchmark::DoNotOptimize(nodes.items_);
    }

    tk::pool_destroy(pool);
    tk::arena_destroy(harness_arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(count));
  }

  void
  BM_Heap_BatchAllocAndFree(benchmark::State& state)
  {
    const auto count         = static_cast<tk::usize>(state.range(0));
    tk::Arena  harness_arena = tk::arena_create({
        .reserve_size = tk::MB(4),
        .commit_size  = tk::MB(1),
    });
    auto       nodes         = tk::list_create<PoolBenchNode*>(tk::arena_as_allocator(harness_arena), count);
    (void)tk::list_resize(nodes, count);

    tk::Heap heap = tk::heap_create("BatchBenchHeap");

    for (auto _: state)
    {
      for (tk::usize i = 0; i < count; ++i)
      {
        nodes[i] = static_cast<PoolBenchNode*>(tk::heap_alloc(heap, sizeof(PoolBenchNode), alignof(PoolBenchNode)));
      }

      for (tk::usize i = count; i > 0; --i)
      {
        tk::heap_dealloc(heap, nodes[i - 1], sizeof(PoolBenchNode), alignof(PoolBenchNode));
      }

      benchmark::DoNotOptimize(nodes.items_);
    }

    tk::heap_destroy(heap);
    tk::arena_destroy(harness_arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(count));
  }

  void
  BM_Pool_SteadyStateChurn(benchmark::State& state)
  {
    constexpr tk::usize TotalSlots = 10000;
    constexpr tk::usize ChurnCount = 2500;

    tk::Arena     harness_arena = tk::arena_create({
        .reserve_size = tk::MB(4),
        .commit_size  = tk::MB(1),
    });
    tk::Allocator harness_alloc = tk::arena_as_allocator(harness_arena);

    tk::Pool pool = tk::pool_create({
        .slot_bytes   = sizeof(PoolBenchNode),
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(4),
    });

    auto active = tk::list_create<PoolBenchNode*>(harness_alloc, TotalSlots);
    (void)tk::list_resize(active, TotalSlots);
    for (tk::usize i = 0; i < TotalSlots; ++i)
    {
      active[i] = tk::pool_alloc_struct<PoolBenchNode>(pool);
    }

    auto indices = tk::list_create<tk::usize>(harness_alloc, TotalSlots);
    (void)tk::list_resize(indices, TotalSlots);
    for (tk::usize i = 0; i < TotalSlots; ++i)
    {
      indices[i] = i;
    }

    std::mt19937 rng(1337u);
    std::shuffle(indices.begin(), indices.end(), rng);
    (void)tk::list_resize(indices, ChurnCount);

    for (auto _: state)
    {
      for (tk::usize idx: indices)
      {
        tk::pool_free(pool, active[idx]);
      }

      for (tk::usize idx: indices)
      {
        active[idx] = tk::pool_alloc_struct<PoolBenchNode>(pool);
      }

      benchmark::DoNotOptimize(active.items_);
    }

    tk::pool_destroy(pool);
    tk::arena_destroy(harness_arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(ChurnCount));
  }

  void
  BM_Heap_SteadyStateChurn(benchmark::State& state)
  {
    constexpr tk::usize TotalSlots = 10000;
    constexpr tk::usize ChurnCount = 2500;

    tk::Arena     harness_arena = tk::arena_create({
        .reserve_size = tk::MB(4),
        .commit_size  = tk::MB(1),
    });
    tk::Allocator harness_alloc = tk::arena_as_allocator(harness_arena);

    tk::Heap heap = tk::heap_create("ChurnBenchHeap");

    auto active = tk::list_create<PoolBenchNode*>(harness_alloc, TotalSlots);
    (void)tk::list_resize(active, TotalSlots);
    for (tk::usize i = 0; i < TotalSlots; ++i)
    {
      active[i] = static_cast<PoolBenchNode*>(tk::heap_alloc(heap, sizeof(PoolBenchNode), alignof(PoolBenchNode)));
    }

    auto indices = tk::list_create<tk::usize>(harness_alloc, TotalSlots);
    (void)tk::list_resize(indices, TotalSlots);
    for (tk::usize i = 0; i < TotalSlots; ++i)
    {
      indices[i] = i;
    }

    std::mt19937 rng(1337u);
    std::shuffle(indices.begin(), indices.end(), rng);
    (void)tk::list_resize(indices, ChurnCount);

    for (auto _: state)
    {
      for (tk::usize idx: indices)
      {
        tk::heap_dealloc(heap, active[idx], sizeof(PoolBenchNode), alignof(PoolBenchNode));
      }

      for (tk::usize idx: indices)
      {
        active[idx] = static_cast<PoolBenchNode*>(tk::heap_alloc(heap, sizeof(PoolBenchNode), alignof(PoolBenchNode)));
      }

      benchmark::DoNotOptimize(active.items_);
    }

    for (PoolBenchNode* ptr: active)
    {
      tk::heap_dealloc(heap, ptr, sizeof(PoolBenchNode), alignof(PoolBenchNode));
    }

    tk::heap_destroy(heap);
    tk::arena_destroy(harness_arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(ChurnCount));
  }

  void
  BM_Pool_BumpAndReset(benchmark::State& state)
  {
    const auto count = static_cast<tk::usize>(state.range(0));
    tk::Pool   pool  = tk::pool_create({
        .slot_bytes   = sizeof(PoolBenchNode),
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(16),
    });

    for (auto _: state)
    {
      for (tk::usize i = 0; i < count; ++i)
      {
        void* ptr = tk::pool_alloc(pool);
        benchmark::DoNotOptimize(ptr);
      }

      tk::pool_reset(pool, false);
    }

    tk::pool_destroy(pool);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(count));
  }

  void
  BM_Pool_AllocZeroedRecycled(benchmark::State& state)
  {
    const auto slot_bytes = static_cast<tk::usize>(state.range(0));
    tk::Pool   pool       = tk::pool_create({
        .slot_bytes   = slot_bytes,
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(1),
    });

    void* warmup = tk::pool_alloc(pool);
    tk::pool_free(pool, warmup);

    for (auto _: state)
    {
      void* ptr = tk::pool_alloc_zeroed(pool);
      benchmark::DoNotOptimize(ptr);
      tk::pool_free(pool, ptr);
    }

    tk::pool_destroy(pool);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(slot_bytes));
  }
} // namespace

TK_BENCHMARK("memory::pool", BM_Pool_AllocFreeCycle)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::pool", BM_Allocator_PoolAllocFreeCycle)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::pool", BM_Pool_BatchAllocAndFree)->Arg(1000)->Arg(10000);
TK_BENCHMARK("memory::pool", BM_Heap_BatchAllocAndFree)->Arg(1000)->Arg(10000);
TK_BENCHMARK("memory::pool", BM_Pool_SteadyStateChurn);
TK_BENCHMARK("memory::pool", BM_Heap_SteadyStateChurn);
TK_BENCHMARK("memory::pool", BM_Pool_BumpAndReset)->Arg(1000)->Arg(10000);
TK_BENCHMARK("memory::pool", BM_Pool_AllocZeroedRecycled)->Arg(64)->Arg(256)->Arg(4096);
