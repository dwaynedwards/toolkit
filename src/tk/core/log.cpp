//
// Created by Dwayne Edwards on 2026-12-13.
//

#include "tk/core/log.hpp"

#include "tk/core/defines.hpp"
#include "tk/core/utils.hpp"

#include <atomic>
#include <mutex>
#include <span>

#include <unistd.h>

namespace tk
{
  TK_GLOBAL std::atomic<LogLevel> g_min_level{LogLevel::Trace};
  TK_GLOBAL std::mutex g_log_mutex;
  TK_GLOBAL LogConfig  g_log_config;

  static_assert(std::atomic<LogLevel>::is_always_lock_free);

  void
  set_log_config(const LogConfig& config) noexcept
  {
    std::scoped_lock lock(g_log_mutex);
    g_log_config = config;
    g_min_level.store(config.min_level, std::memory_order_relaxed);
  }

  LogConfig
  get_log_config() noexcept
  {
    std::scoped_lock lock(g_log_mutex);
    return g_log_config;
  }

  void
  set_log_level(LogLevel level) noexcept
  {
    std::scoped_lock lock(g_log_mutex);
    g_log_config.min_level = level;
    g_min_level.store(level, std::memory_order_relaxed);
  }

  [[nodiscard]]
  bool
  should_log(LogLevel level) noexcept
  {
    return level != LogLevel::Off && level >= g_min_level.load(std::memory_order_relaxed);
  }

  namespace internal
  {
    void
    vlog_(std::source_location loc, LogLevel level, std::string_view category, std::string_view fmt_str,
          std::format_args args) noexcept
    {
      char            raw[KB(1)];
      std::span<char> buffer{raw};

      std::string_view prefix_msg =
          category.empty()
              ? format_to_buffer_(buffer, "[{}] ({}, {}): ", to_str_(level), to_filename_(loc), loc.line())
              : format_to_buffer_(buffer, "[{}] [{}] ({}, {}): ", to_str_(level), category, to_filename_(loc), loc.line());
      std::string_view log_msg = vformat_to_buffer_(buffer.subspan(prefix_msg.size()), fmt_str, args);
      usize            total   = prefix_msg.size() + log_msg.size();
      if (total < buffer.size())
      {
        buffer[total++] = '\n';
      }
      else
      {
        buffer.back() = '\n';
      }

      static_cast<void>(::write(STDERR_FILENO, buffer.data(), total));
    }
  } // namespace internal
} // namespace tk
