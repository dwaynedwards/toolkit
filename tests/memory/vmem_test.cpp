//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/memory/vmem.hpp"

#include "tk/core/defines.hpp"
#include "tk/core/utils.hpp"

#include <csignal>
#include <cstring>

#include <sys/wait.h>
#include <unistd.h>

#include "test_common.hpp"

namespace
{
  struct ScopedVmReservation
  {
    void*     base          = nullptr;
    tk::usize reserve_bytes = 0;

    ~ScopedVmReservation() noexcept
    {
      if (base != nullptr)
      {
        tk::vmem_release(base, reserve_bytes);
      }
    }
  };

  template <typename Fn>
  void
  expect_page_fault(Fn&& fn)
  {
    const pid_t pid = ::fork();
    REQUIRE(pid != -1);

    if (pid == 0)
    {
      // Close stdio so ASan/runtime doesn't pollute test output on expected fault
      ::close(STDOUT_FILENO);
      ::close(STDERR_FILENO);

      auto exit_on_fault = [](int sig)
      {
        ::_exit(128 + sig);
      };
      std::signal(SIGSEGV, exit_on_fault);
      std::signal(SIGBUS, exit_on_fault);

      fn();
      ::_exit(0);
    }

    int status = 0;
    REQUIRE(::waitpid(pid, &status, 0) == pid);
    REQUIRE(WIFEXITED(status));

    const int code = WEXITSTATUS(status);
    REQUIRE((code == (128 + SIGSEGV) || code == (128 + SIGBUS)));
  }
} // namespace

TK_TEST_CASE("memory::vmem", "vmem_pagesize returns valid power-of-two OS page size", "[memory][vmem]")
{
  const tk::usize page_size = tk::vmem_pagesize();

  REQUIRE(page_size >= tk::KB(4));
  REQUIRE(tk::is_power_of_two(page_size));

  if constexpr (tk::platform_macos && tk::arch_arm64)
  {
    REQUIRE(page_size == tk::KB(16));
  }
}

TK_TEST_CASE("memory::vmem", "vmem_total_bytes_ rounds up to page boundary plus guard page", "[memory][vmem]")
{
  const tk::usize page_size = tk::vmem_pagesize();

  REQUIRE(tk::vmem_total_bytes_(1) == page_size * 2);
  REQUIRE(tk::vmem_total_bytes_(page_size - 1) == page_size * 2);
  REQUIRE(tk::vmem_total_bytes_(page_size) == page_size * 2);
  REQUIRE(tk::vmem_total_bytes_(page_size + 1) == page_size * 3);
}

TK_TEST_CASE("memory::vmem", "reserve, commit, write, decommit, and release lifecycle", "[memory][vmem]")
{
  const tk::usize     page_size     = tk::vmem_pagesize();
  const tk::usize     reserve_bytes = page_size * 4;
  ScopedVmReservation vm{tk::vmem_reserve(reserve_bytes), reserve_bytes};

  REQUIRE(vm.base != nullptr);
  REQUIRE(tk::is_ptr_aligned(vm.base, page_size));

  auto* bytes = static_cast<tk::byte*>(vm.base);

  SECTION("committed pages are zero-initialized and writable")
  {
    REQUIRE(tk::vmem_commit(bytes, page_size * 2));

    REQUIRE(bytes[0] == tk::byte{0x00});
    REQUIRE(bytes[page_size] == tk::byte{0x00});
    REQUIRE(bytes[(page_size * 2) - 1] == tk::byte{0x00});

    std::memset(bytes, 0xAB, page_size * 2);
    REQUIRE(bytes[0] == tk::byte{0xAB});
    REQUIRE(bytes[page_size] == tk::byte{0xAB});
    REQUIRE(bytes[(page_size * 2) - 1] == tk::byte{0xAB});
  }

  SECTION("partial commit leaves remaining pages inaccessible")
  {
    REQUIRE(tk::vmem_commit(bytes, page_size));
    bytes[0] = tk::byte{0x42};
    REQUIRE(bytes[0] == tk::byte{0x42});

    // Second reserved page is still PROT_NONE
    expect_page_fault(
        [bytes, page_size]
        {
          volatile tk::byte* uncommitted = bytes + page_size;
          *uncommitted                   = tk::byte{0xFF};
        });
  }

  SECTION("decommitted pages revoke read/write access and can be recommitted")
  {
    REQUIRE(tk::vmem_commit(bytes, page_size));
    bytes[0] = tk::byte{0x7F};
    REQUIRE(bytes[0] == tk::byte{0x7F});

    REQUIRE(tk::vmem_decommit(bytes, page_size));

    expect_page_fault(
        [bytes]
        {
          volatile tk::byte* decommitted = bytes;
          [[maybe_unused]]
          tk::byte val = *decommitted;
        });

    // Re-committing restores access cleanly
    REQUIRE(tk::vmem_commit(bytes, page_size));
    bytes[0] = tk::byte{0x55};
    REQUIRE(bytes[0] == tk::byte{0x55});
  }

  SECTION("trailing guard page triggers hardware page fault on overrun")
  {
    REQUIRE(tk::vmem_commit(bytes, reserve_bytes));
    bytes[reserve_bytes - 1] = tk::byte{0xEE};
    REQUIRE(bytes[reserve_bytes - 1] == tk::byte{0xEE});

    // Writing 1 byte past usable reservation hits the trailing PROT_NONE guard page
    expect_page_fault(
        [bytes, reserve_bytes]
        {
          volatile tk::byte* guard_byte = bytes + reserve_bytes;
          *guard_byte                   = tk::byte{0xFF};
        });
  }
}

TK_TEST_CASE("memory::vmem", "vmem_release handles nullptr safely", "[memory][vmem]")
{
  tk::vmem_release(nullptr, tk::KB(64));
  SUCCEED();
}
