//
// Created by Dwayne Edwards on 2026-12-13.
//

#include "tk/core/utils.hpp"

#include <array>
#include <source_location>
#include <span>

#include "test_common.hpp"

TK_TEST_CASE("core::utils", "byte size helpers", "[core][utils]")
{
  STATIC_REQUIRE(tk::KB(1) == 1024);
  STATIC_REQUIRE(tk::KB(4) == 4096);
  STATIC_REQUIRE(tk::MB(1) == 1024 * 1024);
  STATIC_REQUIRE(tk::GB(1) == 1024ULL * 1024ULL * 1024ULL);
}

TK_TEST_CASE("core::utils", "to_filename extracts basename from source_location", "[core][utils]")
{
  const auto loc      = std::source_location::current();
  const auto filename = tk::internal::to_filename(loc);

  REQUIRE(filename == "utils_test.cpp");
}

TK_TEST_CASE("core::utils", "format_to_buffer formats and truncates safely", "[core][utils]")
{
  SECTION("formats arguments into buffer")
  {
    std::array<char, 64> buf{};
    const auto           sv = tk::internal::format_to_buffer(buf, "x={}, y={}", 10, 20);

    REQUIRE(sv == "x=10, y=20");
    REQUIRE(sv.size() == 10);
  }

  SECTION("handles empty buffer without writing")
  {
    std::span<char> empty{};
    const auto      sv = tk::internal::format_to_buffer(empty, "hello {}", 123);

    REQUIRE(sv.empty());
  }

  SECTION("truncates cleanly at buffer capacity")
  {
    std::array<char, 5> buf{};
    const auto          sv = tk::internal::format_to_buffer(buf, "1234567890");

    REQUIRE(sv == "12345");
    REQUIRE(sv.size() == 5);
  }
}

TK_TEST_CASE("core::utils", "format_to_buffer benchmarks", "[core][utils][!benchmark]")
{
  std::array<char, tk::KB(1)> buf{};

  BENCHMARK("format_to_buffer static string")
  {
    return tk::internal::format_to_buffer(buf, "Static diagnostic message");
  };

  BENCHMARK("format_to_buffer with 3 arguments")
  {
    return tk::internal::format_to_buffer(buf, "frame={} dt={:.4f} ptr={:#x}", 1024, 0.0166, 0xdeadbeefULL);
  };
}
