//
// Created by Dwayne Edwards on 2026-12-12.
//

#pragma once

#include "tk/core/defines.hpp"
#include "tk/core/log.hpp"
#include "tk/core/types.hpp"
#include "tk/core/utils.hpp"

#include <cstdlib>
#include <format>
#include <source_location>
#include <string_view>
#include <utility>

namespace tk::internal
{
  [[noreturn]]
  void
  vassert_(std::source_location loc, std::string_view expr, std::string_view fmt_str, std::format_args args) noexcept;

  template <typename... Args>
  [[noreturn]]
  inline void
  assert_(std::source_location loc, std::string_view expr, std::format_string<Args...> fmt_str, Args&&... args) noexcept
  {
    vassert_(loc, expr, fmt_str.get(), std::make_format_args(args...));
  }
} // namespace tk::internal

#define TK_ASSERT(expr, fmt_str, ...)                                                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    if constexpr (::tk::is_asserts_enabled)                                                                            \
    {                                                                                                                  \
      if ((expr)) [[likely]]                                                                                           \
      {                                                                                                                \
        break;                                                                                                         \
      }                                                                                                                \
                                                                                                                       \
      ::tk::internal::assert_(std::source_location::current(), #expr, (fmt_str)__VA_OPT__(, ) __VA_ARGS__);            \
    }                                                                                                                  \
  } while (false)
