//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/defines.hpp"

#include "test_common.hpp"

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
