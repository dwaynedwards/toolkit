//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/core/utils.hpp"
#include "tk/memory/arena.hpp"

#include <new>

#include "bench_common.hpp"

namespace
{
  struct ArenaBenchNode
  {
    tk::u64 id;
    tk::f32 transform[12];
    tk::u64 flags;
  };

  void
  BM_Arena_PushWarm(benchmark::State& state)
  {
    const auto      alloc_bytes   = static_cast<tk::usize>(state.range(0));
    const tk::usize reserve_bytes = tk::MB(64);
    const tk::usize batch_count   = reserve_bytes / tk::align_up(alloc_bytes, tk::internal::DefaultAlignment);

    tk::Arena arena = tk::arena_create({
        .reserve_size = reserve_bytes,
        .commit_size  = reserve_bytes,
    });

    while (state.KeepRunningBatch(static_cast<tk::i64>(batch_count)))
    {
      for (tk::usize i = 0; i < batch_count; ++i)
      {
        void* ptr = tk::arena_push(arena, alloc_bytes);
        benchmark::DoNotOptimize(ptr);
      }

      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_Arena_PushZeroedWarm(benchmark::State& state)
  {
    const auto      alloc_bytes   = static_cast<tk::usize>(state.range(0));
    const tk::usize reserve_bytes = tk::MB(64);
    const tk::usize batch_count   = reserve_bytes / tk::align_up(alloc_bytes, tk::internal::DefaultAlignment);

    tk::Arena arena = tk::arena_create({
        .reserve_size = reserve_bytes,
        .commit_size  = reserve_bytes,
    });

    while (state.KeepRunningBatch(static_cast<tk::i64>(batch_count)))
    {
      for (tk::usize i = 0; i < batch_count; ++i)
      {
        void* ptr = tk::arena_push_zeroed(arena, alloc_bytes);
        benchmark::DoNotOptimize(ptr);
      }

      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_Arena_PushZeroedFresh(benchmark::State& state)
  {
    const auto      alloc_bytes   = static_cast<tk::usize>(state.range(0));
    const tk::usize reserve_bytes = tk::MB(64);
    const tk::usize batch_count   = reserve_bytes / tk::align_up(alloc_bytes, tk::internal::DefaultAlignment);

    tk::Arena arena = tk::arena_create({
        .reserve_size = reserve_bytes,
        .commit_size  = reserve_bytes,
    });

    while (state.KeepRunningBatch(static_cast<tk::i64>(batch_count)))
    {
      for (tk::usize i = 0; i < batch_count; ++i)
      {
        void* ptr = tk::arena_push_zeroed(arena, alloc_bytes);
        benchmark::DoNotOptimize(ptr);
      }

      state.PauseTiming();
      arena.offset_         = 0;
      arena.highest_offset_ = 0;
      state.ResumeTiming();
    }

    tk::arena_destroy(arena);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_Arena_ScratchScopeCycle(benchmark::State& state)
  {
    tk::Arena arena = tk::arena_create({
        .reserve_size = tk::MB(16),
        .commit_size  = tk::KB(64),
    });

    for (auto _: state)
    {
      tk::ArenaScratch scratch{arena};
      for (tk::usize i = 0; i < 8; ++i)
      {
        void* ptr = tk::arena_push(arena, 256);
        benchmark::DoNotOptimize(ptr);
      }
    }

    tk::arena_destroy(arena);
  }

  void
  BM_Heap_NewDeleteBaseline(benchmark::State& state)
  {
    const auto alloc_bytes = static_cast<tk::usize>(state.range(0));

    for (auto _: state)
    {
      void* ptr = ::operator new(alloc_bytes, std::align_val_t{tk::internal::DefaultAlignment});
      benchmark::DoNotOptimize(ptr);
      ::operator delete(ptr, std::align_val_t{tk::internal::DefaultAlignment});
    }

    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_Allocator_ArenaPushWarm(benchmark::State& state)
  {
    const auto      alloc_bytes   = static_cast<tk::usize>(state.range(0));
    const tk::usize reserve_bytes = tk::MB(64);
    const tk::usize batch_count   = reserve_bytes / tk::align_up(alloc_bytes, tk::internal::DefaultAlignment);

    tk::Arena     arena = tk::arena_create({
        .reserve_size = reserve_bytes,
        .commit_size  = reserve_bytes,
    });
    tk::Allocator alloc = tk::arena_as_allocator(arena);

    while (state.KeepRunningBatch(static_cast<tk::i64>(batch_count)))
    {
      for (tk::usize i = 0; i < batch_count; ++i)
      {
        void* ptr = tk::alloc_bytes(alloc, alloc_bytes);
        benchmark::DoNotOptimize(ptr);
      }

      tk::alloc_reset(alloc);
    }

    tk::arena_destroy(arena);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_Arena_ReallocGrowInPlace(benchmark::State& state)
  {
    const tk::usize reserve_bytes = tk::MB(16);
    tk::Arena       arena         = tk::arena_create({
        .reserve_size = reserve_bytes,
        .commit_size  = reserve_bytes,
    });

    for (auto _: state)
    {
      tk::usize capacity = 64;
      void*     ptr      = tk::arena_push(arena, capacity);

      // Simulate geometric 2x container growth from 64 B up to 1 MiB (14 doublings)
      while (capacity < tk::MB(1))
      {
        const tk::usize next_capacity = capacity * 2;
        bool            ok            = tk::arena_realloc(arena, ptr, capacity, next_capacity);
        benchmark::DoNotOptimize(ok);
        capacity = next_capacity;
      }

      benchmark::DoNotOptimize(ptr);
      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
  }

  void
  BM_Arena_PushAndReset(benchmark::State& state)
  {
    const auto count = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena = tk::arena_create({
        .reserve_size = tk::MB(64),
        .commit_size  = tk::MB(16),
    });

    for (auto _: state)
    {
      for (tk::usize i = 0; i < count; ++i)
      {
        auto* node = tk::arena_push_struct<ArenaBenchNode>(arena);
        benchmark::DoNotOptimize(node);
      }

      tk::arena_reset(arena, false);
    }

    tk::arena_destroy(arena);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(count));
  }

  void
  BM_Arena_PushZeroedSingleSlot(benchmark::State& state)
  {
    const auto bytes = static_cast<tk::usize>(state.range(0));
    tk::Arena  arena = tk::arena_create({
        .reserve_size = tk::MB(16),
        .commit_size  = tk::MB(1),
    });

    // Warm highest_offset_ once so subsequent push_zeroed calls exercise the memset path in L1 cache
    void* warmup = tk::arena_push_zeroed(arena, bytes);
    benchmark::DoNotOptimize(warmup);
    tk::arena_pop_to(arena, 0);

    for (auto _: state)
    {
      void* ptr = tk::arena_push_zeroed(arena, bytes);
      benchmark::DoNotOptimize(ptr);
      tk::arena_pop_to(arena, 0);
    }

    tk::arena_destroy(arena);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(bytes));
  }
} // namespace

TK_BENCHMARK("memory::arena", BM_Arena_PushWarm)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::arena", BM_Arena_PushZeroedWarm)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::arena", BM_Arena_PushZeroedFresh)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::arena", BM_Arena_ScratchScopeCycle);
TK_BENCHMARK("memory::arena", BM_Heap_NewDeleteBaseline)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::arena", BM_Allocator_ArenaPushWarm)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::arena", BM_Arena_ReallocGrowInPlace);
TK_BENCHMARK("memory::arena", BM_Arena_PushAndReset)->Arg(1000)->Arg(10000);
TK_BENCHMARK("memory::arena", BM_Arena_PushZeroedSingleSlot)->Arg(64)->Arg(256)->Arg(4096);
