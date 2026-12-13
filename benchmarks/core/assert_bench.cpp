//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "bench_common.hpp"
#include "tk/core/assert.hpp"

namespace
{
  void
  BM_Assert_PassingHotPath(benchmark::State& state)
  {
    int x = 42;

    for (auto _ : state)
    {
      benchmark::DoNotOptimize(x);
      TK_ASSERT(x == 42, "x={} must equal 42", x);
      benchmark::DoNotOptimize(x);
    }
  }
} // namespace

TK_BENCHMARK("core::assert", BM_Assert_PassingHotPath);
