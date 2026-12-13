//
// Created by Dwayne Edwards on 2026-12-12.
//

#pragma once

#include "tk/core/types.hpp"
#include "tk/core/utils.hpp"

#include <format>
#include <source_location>
#include <span>
#include <string_view>

#include <unistd.h>

namespace tk
{
  enum class LogLevel { Trace, Debug, Info, Warning, Error, Fatal, Off };

  struct LogConfig
  {
    LogLevel min_level = LogLevel::Trace;
  };

  void
  set_log_config(const LogConfig& config) noexcept;

  [[nodiscard]]
  LogConfig
  get_log_config() noexcept;

  void
  set_log_level(LogLevel level) noexcept;

  [[nodiscard]]
  bool
  should_log(LogLevel level) noexcept;

  namespace internal
  {
    [[nodiscard]]
    inline constexpr std::string_view
    to_str(LogLevel level) noexcept
    {
      switch (level)
      {
        case LogLevel::Trace: return "Trace";
        case LogLevel::Debug: return "Debug";
        case LogLevel::Info: return "Info";
        case LogLevel::Warning: return "Warning";
        case LogLevel::Error: return "Error";
        case LogLevel::Fatal: return "Fatal";
        default: [[unlikely]] return "Unknown";
      }
    }

    void
    vlog_(std::source_location loc, LogLevel level, std::string_view category, std::string_view fmt_str,
          std::format_args args);

    template <typename... Args>
    inline void
    log_(std::source_location loc, LogLevel level, std::string_view category, std::format_string<Args...> fmt_str,
         Args&&... args)
    {
      vlog_(loc, level, category, fmt_str.get(), std::make_format_args(args...));
    }
  } // namespace internal
} // namespace tk

#define TK_LOG_(level, category, fmt_str, ...)                                                                         \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!::tk::should_log(level))                                                                                      \
    {                                                                                                                  \
      break;                                                                                                           \
    }                                                                                                                  \
                                                                                                                       \
    ::tk::internal::log_(std::source_location::current(), (level), (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__);   \
  } while (false)

#define TK_LOG_TRACE(category, fmt_str, ...)                                                                           \
  TK_LOG_(::tk::LogLevel::Trace, (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__)
#define TK_LOG_DEBUG(category, fmt_str, ...)                                                                           \
  TK_LOG_(::tk::LogLevel::Debug, (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__)
#define TK_LOG_INFO(category, fmt_str, ...)                                                                            \
  TK_LOG_(::tk::LogLevel::Info, (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__)
#define TK_LOG_WARNING(category, fmt_str, ...)                                                                         \
  TK_LOG_(::tk::LogLevel::Warning, (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__)
#define TK_LOG_ERROR(category, fmt_str, ...)                                                                           \
  TK_LOG_(::tk::LogLevel::Error, (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__)
#define TK_LOG_FATAL(category, fmt_str, ...)                                                                           \
  TK_LOG_(::tk::LogLevel::Fatal, (category), (fmt_str)__VA_OPT__(, ) __VA_ARGS__)
