//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/utils.hpp"
#include "tk/memory/vmem.hpp"

#include "bench_common.hpp"

namespace
{
  void
  BM_Vmem_ReserveAndRelease(benchmark::State& state)
  {
    const auto reserve_bytes = static_cast<tk::usize>(state.range(0));

    for (auto _: state)
    {
      void* ptr = tk::internal::vmem_reserve_(reserve_bytes);
      benchmark::DoNotOptimize(ptr);
      tk::internal::vmem_release_(ptr, reserve_bytes);
    }
  }

  void
  BM_Vmem_CommitAndDecommit(benchmark::State& state)
  {
    const auto      commit_bytes  = static_cast<tk::usize>(state.range(0));
    const tk::usize reserve_bytes = tk::MB(64);
    void*           base          = tk::internal::vmem_reserve_(reserve_bytes);

    for (auto _: state)
    {
      bool committed = tk::internal::vmem_commit_(base, commit_bytes);
      benchmark::DoNotOptimize(committed);

      bool decommitted = tk::internal::vmem_decommit_(base, commit_bytes);
      benchmark::DoNotOptimize(decommitted);
    }

    tk::internal::vmem_release_(base, reserve_bytes);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(commit_bytes));
  }

  void
  BM_Vmem_CommitAndFirstTouch(benchmark::State& state)
  {
    const auto      commit_bytes  = static_cast<tk::usize>(state.range(0));
    const tk::usize page_size     = tk::internal::vmem_pagesize_();
    const tk::usize reserve_bytes = tk::MB(256);
    const tk::usize batch_count   = reserve_bytes / commit_bytes;

    void* base  = tk::internal::vmem_reserve_(reserve_bytes);
    auto* bytes = static_cast<volatile tk::byte*>(base);

    while (state.KeepRunningBatch(static_cast<tk::i64>(batch_count)))
    {
      for (tk::usize i = 0; i < batch_count; ++i)
      {
        const tk::usize chunk_offset = i * commit_bytes;
        bool committed = tk::internal::vmem_commit_(static_cast<tk::byte*>(base) + chunk_offset, commit_bytes);
        benchmark::DoNotOptimize(committed);

        for (tk::usize offset = 0; offset < commit_bytes; offset += page_size)
        {
          bytes[chunk_offset + offset] = tk::byte{0x1};
        }
      }
      benchmark::ClobberMemory();

      state.PauseTiming();
      tk::internal::vmem_release_(base, reserve_bytes);
      base  = tk::internal::vmem_reserve_(reserve_bytes);
      bytes = static_cast<volatile tk::byte*>(base);
      state.ResumeTiming();
    }

    tk::internal::vmem_release_(base, reserve_bytes);
    state.SetBytesProcessed(state.iterations() * static_cast<tk::i64>(commit_bytes));
  }
} // namespace

TK_BENCHMARK("memory::vmem", BM_Vmem_ReserveAndRelease)->Arg(tk::KB(64))->Arg(tk::MB(16))->Arg(tk::GB(1));
TK_BENCHMARK("memory::vmem", BM_Vmem_CommitAndDecommit)->Arg(tk::KB(16))->Arg(tk::KB(64))->Arg(tk::MB(1));
TK_BENCHMARK("memory::vmem", BM_Vmem_CommitAndFirstTouch)->Arg(tk::KB(16))->Arg(tk::KB(64))->Arg(tk::MB(1));
