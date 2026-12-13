//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/defines.hpp"

#include <array>

#include "test_common.hpp"

namespace
{
  struct ScopedUnpoison
  {
    void*     ptr;
    tk::usize bytes;

    ~ScopedUnpoison() noexcept
    {
      tk::asan_unpoison_memory_region(ptr, bytes);
    }
  };
} // namespace

TK_TEST_CASE("core::defines", "platform, compiler, and architecture flags are consistent", "[core][defines]")
{
  STATIC_REQUIRE(tk::platform_macos);
  STATIC_REQUIRE(tk::platform_posix);
  STATIC_REQUIRE(tk::compiler_clang || tk::compiler_gcc);
  STATIC_REQUIRE(tk::arch_arm64 != tk::arch_x64);

  constexpr tk::usize expected_cache_line = (tk::platform_macos && tk::arch_arm64) ? 128 : 64;
  STATIC_REQUIRE(tk::cache_line_bytes == expected_cache_line);
}

TK_TEST_CASE("core::defines", "build mode and sanitizer flags match configuration", "[core][defines]")
{
  STATIC_REQUIRE(!tk::is_debug_build || tk::is_asserts_enabled);
  STATIC_REQUIRE(!tk::is_debug_build || tk::is_stats_enabled);
  STATIC_REQUIRE(!tk::is_debug_build || tk::has_asan);
  STATIC_REQUIRE(!tk::is_debug_build || tk::has_ubsan);
}

TK_TEST_CASE("core::defines", "ASan poisoning helpers toggle shadow state safely", "[core][defines]")
{
  alignas(16) std::array<tk::u8, 64> buffer{};
  ScopedUnpoison                     cleanup{buffer.data(), buffer.size()};

  REQUIRE_FALSE(tk::asan_is_poisoned(buffer.data(), buffer.size()));

  // Poison the middle 32 bytes
  tk::u8*   mid_ptr   = buffer.data() + 16;
  tk::usize mid_bytes = 32;

  tk::asan_poison_memory_region(mid_ptr, mid_bytes);

  if constexpr (tk::has_asan)
  {
    REQUIRE(tk::asan_is_poisoned(mid_ptr, mid_bytes));
    REQUIRE_FALSE(tk::asan_is_poisoned(buffer.data(), 16));
    REQUIRE_FALSE(tk::asan_is_poisoned(buffer.data() + 48, 16));
  }
  else
  {
    REQUIRE_FALSE(tk::asan_is_poisoned(mid_ptr, mid_bytes));
  }

  tk::asan_unpoison_memory_region(mid_ptr, mid_bytes);
  REQUIRE_FALSE(tk::asan_is_poisoned(buffer.data(), buffer.size()));
}
