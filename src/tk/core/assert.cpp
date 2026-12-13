//
// Created by Dwayne Edwards on 2026-12-13.
//

#include "tk/core/assert.hpp"

namespace tk::internal
{
  [[noreturn]]
  void
  vassert_(std::source_location loc, std::string_view expr, std::string_view fmt_str, std::format_args args) noexcept
  {
    char            raw[::tk::KB(1)];
    std::span<char> buffer{raw};

    std::string_view prefix_msg = format_to_buffer(buffer, "Assertion failed: ({}) -> ", expr);
    std::string_view msg    = vformat_to_buffer(buffer.subspan(prefix_msg.size()), fmt_str, args);
    std::string_view assert_msg{buffer.data(), prefix_msg.size() + msg.size()};
    log_(loc, LogLevel::Fatal, "Assert", "{}", assert_msg);

    if constexpr (::tk::is_debug_build)
    {
      if (::tk::is_debugger_attached())
      {
        TK_DEBUG_BREAK();
      }
    }

    std::abort();
  }
} // namespace tk::internal
