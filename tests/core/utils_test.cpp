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
  STATIC_REQUIRE(tk::TB(1) == 1024ULL * 1024ULL * 1024ULL * 1024ULL);
}

TK_TEST_CASE("core::utils", "array_count returns static array element count", "[core][utils]")
{
  constexpr int        ints[5]{};
  constexpr const char str[] = "hello";
  constexpr tk::u64    single[1]{};

  STATIC_REQUIRE(tk::array_count(ints) == 5);
  STATIC_REQUIRE(tk::array_count(str) == 6);
  STATIC_REQUIRE(tk::array_count(single) == 1);
}

TK_TEST_CASE("core::utils", "is_power_of_two validates power-of-two values", "[core][utils]")
{
  STATIC_REQUIRE_FALSE(tk::is_power_of_two(0));
  STATIC_REQUIRE(tk::is_power_of_two(1));
  STATIC_REQUIRE(tk::is_power_of_two(2));
  STATIC_REQUIRE_FALSE(tk::is_power_of_two(3));
  STATIC_REQUIRE(tk::is_power_of_two(4));
  STATIC_REQUIRE_FALSE(tk::is_power_of_two(6));
  STATIC_REQUIRE(tk::is_power_of_two(16));
  STATIC_REQUIRE(tk::is_power_of_two(1024));
  STATIC_REQUIRE_FALSE(tk::is_power_of_two(1023));
  STATIC_REQUIRE_FALSE(tk::is_power_of_two(1025));
  STATIC_REQUIRE(tk::is_power_of_two(tk::usize{1} << 63));
}

TK_TEST_CASE("core::utils", "is_aligned, align_up, and align_down compute alignment boundaries", "[core][utils]")
{
  SECTION("is_aligned checks offset alignment")
  {
    STATIC_REQUIRE(tk::is_aligned(0, 1));
    STATIC_REQUIRE(tk::is_aligned(0, 16));
    STATIC_REQUIRE(tk::is_aligned(7, 1));
    STATIC_REQUIRE(tk::is_aligned(16, 16));
    STATIC_REQUIRE(tk::is_aligned(64, 16));
    STATIC_REQUIRE_FALSE(tk::is_aligned(1, 16));
    STATIC_REQUIRE_FALSE(tk::is_aligned(15, 16));
    STATIC_REQUIRE_FALSE(tk::is_aligned(17, 16));
  }

  SECTION("align_up rounds up to next alignment multiple")
  {
    STATIC_REQUIRE(tk::align_up(0, 16) == 0);
    STATIC_REQUIRE(tk::align_up(1, 16) == 16);
    STATIC_REQUIRE(tk::align_up(15, 16) == 16);
    STATIC_REQUIRE(tk::align_up(16, 16) == 16);
    STATIC_REQUIRE(tk::align_up(17, 16) == 32);
    STATIC_REQUIRE(tk::align_up(33, 16) == 48);
    STATIC_REQUIRE(tk::align_up(7, 1) == 7);
  }

  SECTION("align_down rounds down to previous alignment multiple")
  {
    STATIC_REQUIRE(tk::align_down(0, 16) == 0);
    STATIC_REQUIRE(tk::align_down(1, 16) == 0);
    STATIC_REQUIRE(tk::align_down(15, 16) == 0);
    STATIC_REQUIRE(tk::align_down(16, 16) == 16);
    STATIC_REQUIRE(tk::align_down(17, 16) == 16);
    STATIC_REQUIRE(tk::align_down(33, 16) == 32);
    STATIC_REQUIRE(tk::align_down(7, 1) == 7);
  }

  SECTION("pointer alignment helpers match integer counterparts")
  {
    alignas(64) std::array<tk::u8, 128> storage{};
    void*                               base      = storage.data();
    void*                               unaligned = storage.data() + 5;

    REQUIRE(tk::is_ptr_aligned(base, 64));
    REQUIRE_FALSE(tk::is_ptr_aligned(unaligned, 16));
    REQUIRE(tk::align_ptr_up(unaligned, 16) == storage.data() + 16);
    REQUIRE(tk::align_ptr_down(unaligned, 16) == storage.data());
  }
}

TK_TEST_CASE("core::utils", "to_filename_ extracts basename from source_location", "[core][utils]")
{
  const auto loc      = std::source_location::current();
  const auto filename = tk::internal::to_filename_(loc);

  REQUIRE(filename == "utils_test.cpp");
}

TK_TEST_CASE("core::utils", "format_to_buffer_ formats and truncates safely", "[core][utils]")
{
  SECTION("formats arguments into buffer")
  {
    std::array<char, 64> buf{};
    const auto           sv = tk::internal::format_to_buffer_(buf, "x={}, y={}", 10, 20);

    REQUIRE(sv == "x=10, y=20");
    REQUIRE(sv.size() == 10);
  }

  SECTION("handles empty buffer without writing")
  {
    std::span<char> empty{};
    const auto      sv = tk::internal::format_to_buffer_(empty, "hello {}", 123);

    REQUIRE(sv.empty());
  }

  SECTION("truncates cleanly at buffer capacity")
  {
    std::array<char, 5> buf{};
    const auto          sv = tk::internal::format_to_buffer_(buf, "1234567890");

    REQUIRE(sv == "12345");
    REQUIRE(sv.size() == 5);
  }

  SECTION("copies static string via fast path")
  {
    std::array<char, 64> buf{};
    const auto           sv = tk::internal::format_to_buffer_(buf, "Static diagnostic message");

    REQUIRE(sv == "Static diagnostic message");
    REQUIRE(sv.size() == 25);
  }

  SECTION("handles empty format string without writing")
  {
    std::array<char, 16> buf{};
    const auto           sv = tk::internal::format_to_buffer_(buf, "");

    REQUIRE(sv.empty());
  }

  SECTION("unescapes braces when zero arguments are passed")
  {
    std::array<char, 64> buf{};
    const auto           sv = tk::internal::format_to_buffer_(buf, "{{escaped}}");

    REQUIRE(sv == "{escaped}");
    REQUIRE(sv.size() == 9);
  }
}
