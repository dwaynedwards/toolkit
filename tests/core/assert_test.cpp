//
// Created by Dwayne Edwards on 2026-12-13.
//

#include "tk/core/assert.hpp"

#include <array>
#include <csignal>
#include <memory>
#include <string>

#include <sys/wait.h>
#include <unistd.h>

#include "test_common.hpp"

namespace
{
  template <typename Fn>
  [[nodiscard]]
  std::string
  capture_abort_stderr(Fn&& fn)
  {
    int pipe_fds[2];
    REQUIRE(::pipe(pipe_fds) == 0);

    const pid_t pid = ::fork();
    REQUIRE(pid != -1);

    if (pid == 0)
    {
      ::close(pipe_fds[0]);
      ::dup2(pipe_fds[1], STDERR_FILENO);
      ::close(pipe_fds[1]);

      // Bypass ASan's slow abort symbolizer in child process so death tests finish in <1ms
      std::signal(SIGABRT,
                  [](int)
                  {
                    ::_exit(128 + SIGABRT);
                  });

      fn();
      ::_exit(0);
    }

    ::close(pipe_fds[1]);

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

    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    REQUIRE(WIFEXITED(status));
    REQUIRE(WEXITSTATUS(status) == (128 + SIGABRT));

    return output;
  }
} // namespace

TK_TEST_CASE("core::assert", "passing assertions do not abort", "[core][assert]")
{
  int  value = 10;
  auto ptr   = std::make_unique<int>(42);

  TK_ASSERT(value == 10, "value must be 10");
  TK_ASSERT(value > 0 && value < 100, "value={} out of range", value);
  TK_ASSERT(ptr, "explicit bool conversion must succeed");
  REQUIRE(*ptr == 42);
}

TK_TEST_CASE("core::assert", "disabled assertions do not evaluate expression or args", "[core][assert]")
{
  if constexpr (!tk::is_asserts_enabled)
  {
    int expr_evals = 0;
    int arg_evals  = 0;

    TK_ASSERT((++expr_evals, false), "arg={}", ++arg_evals);

    REQUIRE(expr_evals == 0);
    REQUIRE(arg_evals == 0);
  }
}

TK_TEST_CASE("core::assert", "failing assertions log and abort when enabled", "[core][assert]")
{
  if constexpr (tk::is_asserts_enabled)
  {
    SECTION("static message without args")
    {
      const auto out = capture_abort_stderr(
          []
          {
            TK_ASSERT(1 == 2, "math is broken");
          });

      REQUIRE(out.find("[Fatal] [Assert] (assert_test.cpp, ") == 0);
      REQUIRE(out.ends_with("): Assertion failed: (1 == 2) -> math is broken\n"));
    }

    SECTION("formatted message with args")
    {
      const auto out = capture_abort_stderr(
          []
          {
            const int idx  = 5;
            const int size = 3;
            TK_ASSERT(idx < size, "index {} out of bounds for size {}", idx, size);
          });

      REQUIRE(out.find("[Fatal] [Assert] (assert_test.cpp, ") == 0);
      REQUIRE(out.ends_with("): Assertion failed: (idx < size) -> index 5 out of bounds for size 3\n"));
    }

    SECTION("compound expression stringification")
    {
      const auto out = capture_abort_stderr(
          []
          {
            const int a = 1;
            const int b = 2;
            TK_ASSERT(a == 1 && b == 3, "compound condition failed");
          });

      REQUIRE(out.find("[Fatal] [Assert] (assert_test.cpp, ") == 0);
      REQUIRE(out.ends_with("): Assertion failed: (a == 1 && b == 3) -> compound condition failed\n"));
    }

    SECTION("still logs even when runtime log level is raised")
    {
      const auto out = capture_abort_stderr(
          []
          {
            tk::set_log_level(tk::LogLevel::Fatal);
            TK_ASSERT(false, "unfiltered fatal assert");
          });

      REQUIRE(out.find("[Fatal] [Assert] (assert_test.cpp, ") == 0);
      REQUIRE(out.ends_with("): Assertion failed: (false) -> unfiltered fatal assert\n"));
    }

    SECTION("truncates oversized assertion message at 1KB with trailing newline")
    {
      const auto out = capture_abort_stderr(
          []
          {
            const std::string huge(2048, 'X');
            TK_ASSERT(false, "{}", huge);
          });

      REQUIRE(out.size() == tk::KB(1));
      REQUIRE(out.back() == '\n');
    }
  }
}

TK_TEST_CASE("core::assert", "TK_ASSERT passing hot-path benchmark", "[core][assert][!benchmark]")
{
  int x = 42;

  BENCHMARK("TK_ASSERT passing check")
  {
    TK_ASSERT(x == 42, "x={} must equal 42", x);
    return x;
  };
}
