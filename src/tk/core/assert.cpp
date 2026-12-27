//
// Created by Dwayne Edwards on 2026-12-13.
//

#include "tk/core/assert.hpp"

#include "tk/core/log.hpp"
#include "tk/core/platform.hpp"
#include "tk/core/utils.hpp"

#include <cstdlib>
#include <span>

namespace tk::internal
{
  [[noreturn]]
  void
  vassert_(std::source_location loc, std::string_view expr, std::string_view fmt_str, std::format_args args) noexcept
  {
    char            raw[KB(1)];
    std::span<char> buffer{raw};

    std::string_view prefix_msg = format_to_buffer_(buffer, "Assertion failed: ({}) -> ", expr);
    std::string_view msg        = vformat_to_buffer_(buffer.subspan(prefix_msg.size()), fmt_str, args);
    std::string_view assert_msg{buffer.data(), prefix_msg.size() + msg.size()};
    log_(loc, LogLevel::Fatal, "Assert", "{}", assert_msg);

    if constexpr (is_debug_build)
    {
      if (is_debugger_attached())
      {
        TK_DEBUG_BREAK();
      }
    }

    std::abort();
  }
} // namespace tk::internal
