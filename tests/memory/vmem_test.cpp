//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/memory/vmem.hpp"

#include "tk/core/defines.hpp"
#include "tk/core/utils.hpp"

#include <array>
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
        tk::internal::vmem_release_(base, reserve_bytes);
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

  struct ScopedUnpoison
  {
    void*     ptr;
    tk::usize bytes;

    ~ScopedUnpoison() noexcept
    {
      tk::internal::unpoison_memory_region_(ptr, bytes);
    }
  };
} // namespace

TK_TEST_CASE("memory::vmem", "vmem_pagesize_ returns valid power-of-two OS page size", "[memory][vmem]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();

  REQUIRE(page_size >= tk::KB(4));
  REQUIRE(tk::is_power_of_two(page_size));

  if constexpr (tk::platform_macos && tk::arch_arm64)
  {
    REQUIRE(page_size == tk::KB(16));
  }
}

TK_TEST_CASE("memory::vmem", "vmem_total_bytes_ rounds up to page boundary plus guard page", "[memory][vmem]")
{
  const tk::usize page_size = tk::internal::vmem_pagesize_();

  REQUIRE(tk::internal::vmem_total_bytes_(1) == page_size * 2);
  REQUIRE(tk::internal::vmem_total_bytes_(page_size - 1) == page_size * 2);
  REQUIRE(tk::internal::vmem_total_bytes_(page_size) == page_size * 2);
  REQUIRE(tk::internal::vmem_total_bytes_(page_size + 1) == page_size * 3);
}

TK_TEST_CASE("memory::vmem", "reserve, commit_size, write, decommit, and release lifecycle", "[memory][vmem]")
{
  const tk::usize     page_size     = tk::internal::vmem_pagesize_();
  const tk::usize     reserve_bytes = page_size * 4;
  ScopedVmReservation vm{tk::internal::vmem_reserve_(reserve_bytes), reserve_bytes};

  REQUIRE(vm.base != nullptr);
  REQUIRE(tk::is_ptr_aligned(vm.base, page_size));

  auto* bytes = static_cast<tk::byte*>(vm.base);

  SECTION("committed pages are zero-initialized and writable")
  {
    REQUIRE(tk::internal::vmem_commit_(bytes, page_size * 2));

    REQUIRE(bytes[0] == tk::byte{0x00});
    REQUIRE(bytes[page_size] == tk::byte{0x00});
    REQUIRE(bytes[(page_size * 2) - 1] == tk::byte{0x00});

    std::memset(bytes, 0xAB, page_size * 2);
    REQUIRE(bytes[0] == tk::byte{0xAB});
    REQUIRE(bytes[page_size] == tk::byte{0xAB});
    REQUIRE(bytes[(page_size * 2) - 1] == tk::byte{0xAB});
  }

  SECTION("partial commit_size leaves remaining pages inaccessible")
  {
    REQUIRE(tk::internal::vmem_commit_(bytes, page_size));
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
    REQUIRE(tk::internal::vmem_commit_(bytes, page_size));
    bytes[0] = tk::byte{0x7F};
    REQUIRE(bytes[0] == tk::byte{0x7F});

    REQUIRE(tk::internal::vmem_decommit_(bytes, page_size));

    expect_page_fault(
        [bytes]
        {
          volatile tk::byte* decommitted = bytes;
          [[maybe_unused]]
          tk::byte val = *decommitted;
        });

    // Re-committing restores access cleanly
    REQUIRE(tk::internal::vmem_commit_(bytes, page_size));
    bytes[0] = tk::byte{0x55};
    REQUIRE(bytes[0] == tk::byte{0x55});
  }

  SECTION("trailing guard page triggers hardware page fault on overrun")
  {
    REQUIRE(tk::internal::vmem_commit_(bytes, reserve_bytes));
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

TK_TEST_CASE("memory::vmem", "vmem_release_ handles nullptr safely", "[memory][vmem]")
{
  tk::internal::vmem_release_(nullptr, tk::KB(64));
  SUCCEED();
}

TK_TEST_CASE("memory::vmem", "ASan poisoning helpers toggle shadow state safely", "[memory][vmem]")
{
  alignas(16) std::array<tk::u8, 64> buffer{};
  ScopedUnpoison                     cleanup{buffer.data(), buffer.size()};

  REQUIRE_FALSE(tk::internal::is_poisoned_(buffer.data(), buffer.size()));

  // Poison the middle 32 bytes
  tk::u8*   mid_ptr   = buffer.data() + 16;
  tk::usize mid_bytes = 32;

  tk::internal::poison_memory_region_(mid_ptr, mid_bytes);

  if constexpr (tk::has_asan)
  {
    REQUIRE(tk::internal::is_poisoned_(mid_ptr, mid_bytes));
    REQUIRE_FALSE(tk::internal::is_poisoned_(buffer.data(), 16));
    REQUIRE_FALSE(tk::internal::is_poisoned_(buffer.data() + 48, 16));
  }
  else
  {
    REQUIRE_FALSE(tk::internal::is_poisoned_(mid_ptr, mid_bytes));
  }

  tk::internal::unpoison_memory_region_(mid_ptr, mid_bytes);
  REQUIRE_FALSE(tk::internal::is_poisoned_(buffer.data(), buffer.size()));
}
