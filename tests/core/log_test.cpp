//
// Created by Dwayne Edwards on 2026-12-13.
//

#include "tk/core/log.hpp"

#include <array>
#include <cstdio>
#include <source_location>
#include <string>

#include <fcntl.h>
#include <unistd.h>

#include "test_common.hpp"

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

  template <typename Fn>
  [[nodiscard]]
  std::string
  capture_stderr(Fn&& fn)
  {
    int pipe_fds[2];
    REQUIRE(::pipe(pipe_fds) == 0);

    const int saved_stderr = ::dup(STDERR_FILENO);
    REQUIRE(saved_stderr != -1);

    std::fflush(stderr);
    REQUIRE(::dup2(pipe_fds[1], STDERR_FILENO) != -1);
    ::close(pipe_fds[1]);

    fn();

    std::fflush(stderr);
    REQUIRE(::dup2(saved_stderr, STDERR_FILENO) != -1);
    ::close(saved_stderr);

    std::string           output;
    std::array<char, 256> chunk{};
    for (;;)
    {
      const tk::isize n = ::read(pipe_fds[0], chunk.data(), chunk.size());
      if (n <= 0)
      {
        break;
      }
      output.append(chunk.data(), static_cast<tk::usize>(n));
    }
    ::close(pipe_fds[0]);
    return output;
  }
} // namespace

TK_TEST_CASE("core::log", "LogLevel to_str mapping", "[core][log]")
{
  using tk::LogLevel;
  using tk::internal::to_str;

  STATIC_REQUIRE(to_str(LogLevel::Trace) == "Trace");
  STATIC_REQUIRE(to_str(LogLevel::Debug) == "Debug");
  STATIC_REQUIRE(to_str(LogLevel::Info) == "Info");
  STATIC_REQUIRE(to_str(LogLevel::Warning) == "Warning");
  STATIC_REQUIRE(to_str(LogLevel::Error) == "Error");
  STATIC_REQUIRE(to_str(LogLevel::Fatal) == "Fatal");
}

TK_TEST_CASE("core::log", "log level configuration and filtering", "[core][log]")
{
  ScopedLogConfig guard;
  using tk::LogLevel;

  SECTION("set_log_level filters lower severity messages")
  {
    tk::set_log_level(LogLevel::Warning);

    REQUIRE_FALSE(tk::should_log(LogLevel::Trace));
    REQUIRE_FALSE(tk::should_log(LogLevel::Debug));
    REQUIRE_FALSE(tk::should_log(LogLevel::Info));
    REQUIRE(tk::should_log(LogLevel::Warning));
    REQUIRE(tk::should_log(LogLevel::Error));
    REQUIRE(tk::should_log(LogLevel::Fatal));
    REQUIRE(tk::get_log_config().min_level == LogLevel::Warning);
  }

  SECTION("set_log_config updates active level")
  {
    tk::set_log_config({.min_level = LogLevel::Error});

    REQUIRE_FALSE(tk::should_log(LogLevel::Warning));
    REQUIRE(tk::should_log(LogLevel::Error));
    REQUIRE(tk::get_log_config().min_level == LogLevel::Error);
  }

  SECTION("TK_LOG_* macros skip disabled levels and skip argument evaluation")
  {
    tk::set_log_level(LogLevel::Error);

    int        evaluated = 0;
    const auto out       = capture_stderr(
        [&]
        {
          TK_LOG_TRACE("Test", "trace {}", ++evaluated);
          TK_LOG_DEBUG("Test", "debug {}", ++evaluated);
          TK_LOG_INFO("Test", "info {}", ++evaluated);
          TK_LOG_WARNING("Test", "warn {}", ++evaluated);
          TK_LOG_ERROR("Test", "error {}", ++evaluated);
        });

    REQUIRE(evaluated == 1);
    REQUIRE(out.find("[Error] [Test] (log_test.cpp, ") == 0);
    REQUIRE(out.ends_with("): error 1\n"));
  }
}

TK_TEST_CASE("core::log", "TK_LOG_* formats all levels with and without category", "[core][log]")
{
  ScopedLogConfig guard;
  tk::set_log_level(tk::LogLevel::Trace);

  SECTION("with category and arguments")
  {
    const auto out = capture_stderr(
        []
        {
          TK_LOG_INFO("Memory", "allocated {} bytes", 256);
        });

    REQUIRE(out.find("[Info] [Memory] (log_test.cpp, ") == 0);
    REQUIRE(out.ends_with("): allocated 256 bytes\n"));
  }

  SECTION("without category")
  {
    const auto out = capture_stderr(
        []
        {
          TK_LOG_WARNING("", "plain warning");
        });

    REQUIRE(out.find("[Warning] (log_test.cpp, ") == 0);
    REQUIRE(out.ends_with("): plain warning\n"));
  }

  SECTION("all severity macros emit expected prefixes")
  {
    const auto out = capture_stderr(
        []
        {
          TK_LOG_TRACE("Sys", "t");
          TK_LOG_DEBUG("Sys", "d");
          TK_LOG_INFO("Sys", "i");
          TK_LOG_WARNING("Sys", "w");
          TK_LOG_ERROR("Sys", "e");
          TK_LOG_FATAL("Sys", "f");
        });

    REQUIRE(out.find("[Trace] [Sys]") != std::string::npos);
    REQUIRE(out.find("[Debug] [Sys]") != std::string::npos);
    REQUIRE(out.find("[Info] [Sys]") != std::string::npos);
    REQUIRE(out.find("[Warning] [Sys]") != std::string::npos);
    REQUIRE(out.find("[Error] [Sys]") != std::string::npos);
    REQUIRE(out.find("[Fatal] [Sys]") != std::string::npos);
  }

  SECTION("truncates oversized message at 1KB with trailing newline")
  {
    const std::string huge(2048, 'A');
    const auto        out = capture_stderr(
        [&]
        {
          TK_LOG_ERROR("Test", "{}", huge);
        });

    REQUIRE(out.size() == tk::KB(1));
    REQUIRE(out.back() == '\n');
  }
}

TK_TEST_CASE("core::log", "log benchmarks", "[core][log][!benchmark]")
{
  ScopedLogConfig guard;

  const int dev_null     = ::open("/dev/null", O_WRONLY);
  const int saved_stderr = ::dup(STDERR_FILENO);
  REQUIRE(dev_null != -1);
  REQUIRE(saved_stderr != -1);
  ::dup2(dev_null, STDERR_FILENO);
  ::close(dev_null);

  tk::set_log_level(tk::LogLevel::Info);

  BENCHMARK("TK_LOG_TRACE filtered out (disabled level)")
  {
    TK_LOG_TRACE("Bench", "filtered entity={} pos=({:.2f}, {:.2f})", 42, 12.5f, -3.25f);
  };

  BENCHMARK("TK_LOG_INFO unformatted message")
  {
    TK_LOG_INFO("Bench", "heartbeat");
  };

  BENCHMARK("TK_LOG_INFO formatted message with 2 args")
  {
    TK_LOG_INFO("Bench", "entity={} pos=({:.2f}, {:.2f})", 42, 12.5f, -3.25f);
  };

  ::dup2(saved_stderr, STDERR_FILENO);
  ::close(saved_stderr);
}
