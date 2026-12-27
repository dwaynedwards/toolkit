//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/utils.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <format>

#include "bench_common.hpp"

namespace
{
  void
  BM_FormatToBuffer_StaticString(benchmark::State& state)
  {
    std::array<char, tk::KB(1)> buf{};
    tk::usize                   total_bytes = 0;

    for (auto _: state)
    {
      const auto sv = tk::internal::format_to_buffer_(buf, "Static diagnostic message");
      total_bytes += sv.size();
      benchmark::DoNotOptimize(sv.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_FormatToN_StaticString(benchmark::State& state)
  {
    std::array<char, tk::KB(1)> buf{};
    tk::usize                   total_bytes = 0;

    for (auto _: state)
    {
      const auto res = std::format_to_n(buf.data(), static_cast<std::iter_difference_t<char*>>(buf.size()),
                                        "Static diagnostic message");
      total_bytes += static_cast<tk::usize>(res.out - buf.data());
      benchmark::DoNotOptimize(buf.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_Snprintf_StaticString(benchmark::State& state)
  {
    std::array<char, tk::KB(1)> buf{};
    tk::usize                   total_bytes = 0;

    for (auto _: state)
    {
      const int written = std::snprintf(buf.data(), buf.size(), "%s", "Static diagnostic message");
      if (written > 0)
      {
        total_bytes += std::min(static_cast<tk::usize>(written), buf.size() - 1);
      }
      benchmark::DoNotOptimize(buf.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_FormatToBuffer_ThreeArgs(benchmark::State& state)
  {
    std::array<char, tk::KB(1)> buf{};

    tk::u32 frame = 1024;
    tk::f64 dt    = 0.0166;
    tk::u64 ptr   = 0xdeadbeefULL;

    tk::usize total_bytes = 0;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(frame);
      benchmark::DoNotOptimize(dt);
      benchmark::DoNotOptimize(ptr);

      const auto sv = tk::internal::format_to_buffer_(buf, "frame={} dt={:.4f} ptr={:#x}", frame, dt, ptr);
      total_bytes += sv.size();
      benchmark::DoNotOptimize(sv.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_FormatToN_ThreeArgs(benchmark::State& state)
  {
    std::array<char, tk::KB(1)> buf{};

    tk::u32 frame = 1024;
    tk::f64 dt    = 0.0166;
    tk::u64 ptr   = 0xdeadbeefULL;

    tk::usize total_bytes = 0;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(frame);
      benchmark::DoNotOptimize(dt);
      benchmark::DoNotOptimize(ptr);

      const auto res = std::format_to_n(buf.data(), static_cast<std::iter_difference_t<char*>>(buf.size()),
                                        "frame={} dt={:.4f} ptr={:#x}", frame, dt, ptr);
      total_bytes += static_cast<tk::usize>(res.out - buf.data());
      benchmark::DoNotOptimize(buf.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_Snprintf_ThreeArgs(benchmark::State& state)
  {
    std::array<char, tk::KB(1)> buf{};

    tk::u32 frame = 1024;
    tk::f64 dt    = 0.0166;
    tk::u64 ptr   = 0xdeadbeefULL;

    tk::usize total_bytes = 0;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(frame);
      benchmark::DoNotOptimize(dt);
      benchmark::DoNotOptimize(ptr);

      const int written = std::snprintf(buf.data(), buf.size(), "frame=%u dt=%.4f ptr=%#llx", frame, dt, ptr);
      if (written > 0)
      {
        total_bytes += std::min(static_cast<tk::usize>(written), buf.size() - 1);
      }
      benchmark::DoNotOptimize(buf.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_FormatToBuffer_Truncated(benchmark::State& state)
  {
    std::array<char, 16> buf{};

    tk::u32 frame = 1024;
    tk::f64 dt    = 0.0166;
    tk::u64 ptr   = 0xdeadbeefULL;

    tk::usize total_bytes = 0;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(frame);
      benchmark::DoNotOptimize(dt);
      benchmark::DoNotOptimize(ptr);

      const auto sv = tk::internal::format_to_buffer_(buf, "frame={} dt={:.4f} ptr={:#x}", frame, dt, ptr);
      total_bytes += sv.size();
      benchmark::DoNotOptimize(sv.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_FormatToN_Truncated(benchmark::State& state)
  {
    std::array<char, 16> buf{};

    tk::u32 frame = 1024;
    tk::f64 dt    = 0.0166;
    tk::u64 ptr   = 0xdeadbeefULL;

    tk::usize total_bytes = 0;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(frame);
      benchmark::DoNotOptimize(dt);
      benchmark::DoNotOptimize(ptr);

      const auto res = std::format_to_n(buf.data(), static_cast<std::iter_difference_t<char*>>(buf.size()),
                                        "frame={} dt={:.4f} ptr={:#x}", frame, dt, ptr);
      total_bytes += static_cast<tk::usize>(res.out - buf.data());
      benchmark::DoNotOptimize(buf.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }

  void
  BM_Snprintf_Truncated(benchmark::State& state)
  {
    std::array<char, 16> buf{};

    tk::u32 frame = 1024;
    tk::f64 dt    = 0.0166;
    tk::u64 ptr   = 0xdeadbeefULL;

    tk::usize total_bytes = 0;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(frame);
      benchmark::DoNotOptimize(dt);
      benchmark::DoNotOptimize(ptr);

      tk::usize cap = buf.size();
      benchmark::DoNotOptimize(cap);

      const int written = std::snprintf(buf.data(), cap, "frame=%u dt=%.4f ptr=%#llx", frame, dt, ptr);
      if (written > 0)
      {
        total_bytes += std::min(static_cast<tk::usize>(written), buf.size() - 1);
      }
      benchmark::DoNotOptimize(buf.data());
      benchmark::ClobberMemory();
    }

    state.SetBytesProcessed(static_cast<tk::i64>(total_bytes));
  }
} // namespace

TK_BENCHMARK("core::utils", BM_FormatToBuffer_StaticString);
TK_BENCHMARK("core::utils", BM_FormatToN_StaticString);
TK_BENCHMARK("core::utils", BM_Snprintf_StaticString);

TK_BENCHMARK("core::utils", BM_FormatToBuffer_ThreeArgs);
TK_BENCHMARK("core::utils", BM_FormatToN_ThreeArgs);
TK_BENCHMARK("core::utils", BM_Snprintf_ThreeArgs);

TK_BENCHMARK("core::utils", BM_FormatToBuffer_Truncated);
TK_BENCHMARK("core::utils", BM_FormatToN_Truncated);
TK_BENCHMARK("core::utils", BM_Snprintf_Truncated);
