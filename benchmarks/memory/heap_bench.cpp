//
// Created by Dwayne Edwards on 2026-12-27.
//

#include "tk/container/list.hpp"
#include "tk/memory/heap.hpp"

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
  BM_Heap_AllocDealloc(benchmark::State& state)
  {
    const auto alloc_bytes = static_cast<tk::usize>(state.range(0));
    tk::Heap   heap        = tk::heap_create("BenchHeap");

    for (auto _: state)
    {
      void* ptr = tk::heap_alloc(heap, alloc_bytes);
      benchmark::DoNotOptimize(ptr);
      tk::heap_dealloc(heap, ptr, alloc_bytes);
    }

    tk::heap_destroy(heap);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_Allocator_HeapAllocDealloc(benchmark::State& state)
  {
    const auto    alloc_bytes = static_cast<tk::usize>(state.range(0));
    tk::Heap      heap        = tk::heap_create("BenchHeap");
    tk::Allocator alloc       = tk::heap_as_allocator(heap);

    for (auto _: state)
    {
      void* ptr = tk::alloc_bytes(alloc, alloc_bytes);
      benchmark::DoNotOptimize(ptr);
      tk::dealloc_bytes(alloc, ptr, alloc_bytes);
    }

    tk::heap_destroy(heap);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(alloc_bytes));
  }

  void
  BM_List_HeapPushUnreserved(benchmark::State& state)
  {
    const auto    item_count = static_cast<tk::usize>(state.range(0));
    tk::Heap      heap       = tk::heap_create("ListBenchHeap");
    tk::Allocator alloc      = tk::heap_as_allocator(heap);

    for (auto _: state)
    {
      auto list = tk::list_create<BenchEntity>(alloc, 0);
      for (tk::usize i = 0; i < item_count; ++i)
      {
        bool ok = tk::list_push(list, BenchEntity{.id = i});
        benchmark::DoNotOptimize(ok);
      }

      benchmark::DoNotOptimize(list.items_);
      tk::list_destroy(list);
    }

    tk::heap_destroy(heap);
    state.SetItemsProcessed(state.iterations() * static_cast<tk::i64>(item_count));
  }

  void
  BM_Heap_ReallocGrow(benchmark::State& state)
  {
    tk::Heap heap = tk::heap_create("ReallocBenchHeap");

    for (auto _: state)
    {
      tk::usize capacity = 64;
      void*     ptr      = tk::heap_alloc(heap, capacity);

      // 14 geometric 2x doublings from 64 B up to 1 MiB (matching BM_Arena_ReallocGrowInPlace)
      while (capacity < tk::MB(1))
      {
        const tk::usize next_capacity = capacity * 2;
        bool            ok            = tk::heap_realloc(heap, ptr, capacity, next_capacity);
        benchmark::DoNotOptimize(ok);
        capacity = next_capacity;
      }

      benchmark::DoNotOptimize(ptr);
      tk::heap_dealloc(heap, ptr, capacity);
    }

    tk::heap_destroy(heap);
  }

  void
  BM_Heap_OverAlignedAllocDealloc(benchmark::State& state)
  {
    const auto alignment = static_cast<tk::usize>(state.range(0));
    tk::Heap   heap      = tk::heap_create("AlignedBenchHeap");

    for (auto _: state)
    {
      void* ptr = tk::heap_alloc(heap, 256, alignment);
      benchmark::DoNotOptimize(ptr);
      tk::heap_dealloc(heap, ptr, 256, alignment);
    }

    tk::heap_destroy(heap);
    state.SetBytesProcessed(state.iterations() * 256);
  }
} // namespace

TK_BENCHMARK("memory::heap", BM_Heap_AllocDealloc)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::heap", BM_Allocator_HeapAllocDealloc)->Arg(16)->Arg(64)->Arg(256)->Arg(4096);
TK_BENCHMARK("memory::heap", BM_List_HeapPushUnreserved)->Arg(1000)->Arg(10000)->Arg(100000);

TK_BENCHMARK("memory::heap", BM_Heap_ReallocGrow);
TK_BENCHMARK("memory::heap", BM_Heap_OverAlignedAllocDealloc)->Arg(64)->Arg(256);
