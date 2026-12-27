//
// Created by Dwayne Edwards on 2026-12-12.
//

#pragma once

#include "tk/core/types.hpp"

#include <format>
#include <source_location>
#include <span>
#include <string_view>

namespace tk
{
  [[nodiscard]]
  constexpr u64
  KB(u64 n) noexcept
  {
    return n << 10;
  }

  [[nodiscard]]
  constexpr u64
  MB(u64 n) noexcept
  {
    return n << 20;
  }

  [[nodiscard]]
  constexpr u64
  GB(u64 n) noexcept
  {
    return n << 30;
  }

  [[nodiscard]]
  constexpr u64
  TB(u64 n) noexcept
  {
    return n << 40;
  }

  template <typename T, usize N>
  [[nodiscard]]
  constexpr usize
  array_count(const T (&)[N]) noexcept
  {
    return N;
  }

  [[nodiscard]]
  constexpr bool
  is_power_of_two(usize value) noexcept
  {
    return value != 0 && (value & (value - 1)) == 0;
  }

  [[nodiscard]]
  constexpr bool
  is_aligned(uptr addr, usize alignment) noexcept
  {
    return (addr & (alignment - 1)) == 0;
  }

  [[nodiscard]]
  inline bool
  is_ptr_aligned(const void* ptr, usize alignment) noexcept
  {
    return is_aligned(reinterpret_cast<uptr>(ptr), alignment);
  }

  [[nodiscard]]
  constexpr usize
  align_up(usize offset, usize alignment) noexcept
  {
    return (offset + alignment - 1) & ~(alignment - 1);
  }

  [[nodiscard]]
  inline void*
  align_ptr_up(void* ptr, usize alignment) noexcept
  {
    return reinterpret_cast<void*>(align_up(reinterpret_cast<uptr>(ptr), alignment));
  }

  [[nodiscard]]
  constexpr usize
  align_down(usize offset, usize alignment) noexcept
  {
    return offset & ~(alignment - 1);
  }

  [[nodiscard]]
  inline void*
  align_ptr_down(void* ptr, usize alignment) noexcept
  {
    return reinterpret_cast<void*>(align_down(reinterpret_cast<uptr>(ptr), alignment));
  }

  namespace internal
  {
    inline std::string_view
    vformat_to_buffer_(std::span<char> buffer, std::string_view fmt_str, std::format_args args) noexcept
    {
      if (buffer.empty() || fmt_str.empty())
      {
        return {};
      }

      struct BoundedIterator
      {
        using difference_type = isize;

        char* cur;
        char* end;

        constexpr BoundedIterator&
        operator=(char c) noexcept
        {
          if (cur < end)
          {
            *cur++ = c;
          }
          return *this;
        }

        constexpr BoundedIterator&
        operator*() noexcept
        {
          return *this;
        }

        constexpr BoundedIterator&
        operator++() noexcept
        {
          return *this;
        }

        constexpr BoundedIterator
        operator++(int) noexcept
        {
          return *this;
        }
      };

      const auto out = std::vformat_to(BoundedIterator{buffer.data(), buffer.data() + buffer.size()}, fmt_str, args);
      return {buffer.data(), static_cast<usize>(out.cur - buffer.data())};
    }

    template <typename... Args>
    [[nodiscard]]
    inline std::string_view
    format_to_buffer_(std::span<char> buffer, std::format_string<Args...> fmt_str, Args&&... args) noexcept
    {
      const std::string_view sv = fmt_str.get();
      if (buffer.empty() || sv.empty())
      {
        return {};
      }

      if constexpr (sizeof...(Args) == 0)
      {
        if (sv.find_first_of("{}") == std::string_view::npos)
        {
          const usize len = std::min(sv.size(), buffer.size());
          std::memcpy(buffer.data(), sv.data(), len);
          return {buffer.data(), len};
        }
      }

      return vformat_to_buffer_(buffer, sv, std::make_format_args(args...));
    }

    [[nodiscard]]
    inline constexpr std::string_view
    to_filename_(std::source_location loc) noexcept
    {
      const std::string_view sv  = {loc.file_name()};
      const usize            pos = sv.find_last_of("/\\");
      return pos == std::string_view::npos ? std::string_view{sv.data(), sv.size()}
                                           : std::string_view{sv.substr(pos + 1).data(), sv.size() - (pos + 1)};
    }
  } // namespace internal
} // namespace tk
