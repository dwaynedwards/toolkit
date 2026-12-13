//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/log.hpp"

#include <cstdio>

#include <fcntl.h>
#include <unistd.h>

#include "bench_common.hpp"

namespace
{
  struct ScopedLogConfig
  {
    tk::LogConfig previous = tk::get_log_config();

    ~ScopedLogConfig() noexcept
    {
      tk::set_log_config(previous);
    }
  };

  struct ScopedNullStderr
  {
    int saved_stderr = -1;

    ScopedNullStderr() noexcept
    {
      std::fflush(stderr);
      const int dev_null = ::open("/dev/null", O_WRONLY);
      if (dev_null != -1)
      {
        saved_stderr = ::dup(STDERR_FILENO);
        if (saved_stderr != -1)
        {
          ::dup2(dev_null, STDERR_FILENO);
        }
        ::close(dev_null);
      }
    }

    ~ScopedNullStderr() noexcept
    {
      if (saved_stderr != -1)
      {
        std::fflush(stderr);
        ::dup2(saved_stderr, STDERR_FILENO);
        ::close(saved_stderr);
      }
    }
  };

  void
  BM_Log_FilteredOut(benchmark::State& state)
  {
    ScopedLogConfig config_guard;
    tk::set_log_level(tk::LogLevel::Info);

    tk::u32 entity = 42;
    tk::f32 x      = 12.5f;
    tk::f32 y      = -3.25f;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(entity);
      benchmark::DoNotOptimize(x);
      benchmark::DoNotOptimize(y);

      TK_LOG_TRACE("Bench", "filtered entity={} pos=({:.2f}, {:.2f})", entity, x, y);
      benchmark::ClobberMemory();
    }
  }

  void
  BM_Log_UnformattedMessage(benchmark::State& state)
  {
    ScopedLogConfig  config_guard;
    ScopedNullStderr stderr_guard;
    tk::set_log_level(tk::LogLevel::Info);

    for (auto _: state)
    {
      TK_LOG_INFO("Bench", "heartbeat");
      benchmark::ClobberMemory();
    }
  }

  void
  BM_Log_FormattedTwoArgs(benchmark::State& state)
  {
    ScopedLogConfig  config_guard;
    ScopedNullStderr stderr_guard;
    tk::set_log_level(tk::LogLevel::Info);

    tk::u32 entity = 42;
    tk::f32 x      = 12.5f;
    tk::f32 y      = -3.25f;

    for (auto _: state)
    {
      benchmark::DoNotOptimize(entity);
      benchmark::DoNotOptimize(x);
      benchmark::DoNotOptimize(y);

      TK_LOG_INFO("Bench", "entity={} pos=({:.2f}, {:.2f})", entity, x, y);
      benchmark::ClobberMemory();
    }
  }
} // namespace

TK_BENCHMARK("core::log", BM_Log_FilteredOut);
TK_BENCHMARK("core::log", BM_Log_UnformattedMessage);
TK_BENCHMARK("core::log", BM_Log_FormattedTwoArgs);
