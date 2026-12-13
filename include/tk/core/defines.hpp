//
// Created by Dwayne Edwards on 2026-12-12.
//

#pragma once

#include "tk/core/types.hpp"

#if defined(__APPLE__) && defined(__MACH__)
  #include <TargetConditionals.h>
  #include <sys/sysctl.h>
  #include <unistd.h>
#endif

#define TK_GLOBAL        static
#define TK_INTERNAL      static
#define TK_LOCAL_PERSIST static

//
// Compiler Attributes & Intrinsics
//
#if defined(__clang__) || defined(__GNUC__)
  #define TK_FORCE_INLINE inline __attribute__((always_inline))
  #define TK_NO_INLINE    __attribute__((noinline))

  #if defined(__has_builtin)
    #if __has_builtin(__builtin_debugtrap)
      #define TK_DEBUG_BREAK() __builtin_debugtrap()
    #endif
  #endif
  #if !defined(TK_DEBUG_BREAK)
    #include <csignal>
    #define TK_DEBUG_BREAK() (void)std::raise(SIGTRAP)
  #endif
#else
  #define TK_FORCE_INLINE inline
  #define TK_NO_INLINE
  #define TK_DEBUG_BREAK() static_cast<void>(0)
#endif

namespace tk
{
//
// Build Mode
//
#if defined(NDEBUG)
  inline constexpr bool is_debug_build = false;
#else
  inline constexpr bool is_debug_build = true;
#endif

#if !defined(TK_ASSERTS_ENABLED)
  #define TK_ASSERTS_ENABLED 0
#endif

  inline constexpr bool is_asserts_enabled = is_debug_build || (TK_ASSERTS_ENABLED != 0);

#if !defined(TK_STATS_ENABLED)
  #define TK_STATS_ENABLED 0
#endif

  inline constexpr bool is_stats_enabled = is_debug_build || (TK_STATS_ENABLED != 0);

//
// Compiler Detection
//
#if defined(__clang__)
  inline constexpr bool compiler_clang = true;
#else
  inline constexpr bool compiler_clang = false;
#endif

#if defined(__GNUC__) && !defined(__clang__)
  inline constexpr bool compiler_gcc = true;
#else
  inline constexpr bool compiler_gcc = false;
#endif

  static_assert(compiler_clang || compiler_gcc, "Unsupported compiler. Only Clang and GCC are supported.");

//
// OS Detection
//
#if defined(__APPLE__) && defined(__MACH__) && defined(TARGET_OS_OSX) && TARGET_OS_OSX
  inline constexpr bool platform_macos = true;
#else
  inline constexpr bool platform_macos = false;
#endif

  static_assert(platform_macos, "Unsupported OS. Only macOS is supported.");

  inline constexpr bool platform_posix = platform_macos;

//
// Architecture Detection
//
#if defined(__aarch64__) || defined(__arm64__)
  inline constexpr bool arch_arm64 = true;
#else
  inline constexpr bool arch_arm64 = false;
#endif

#if defined(__x86_64__)
  inline constexpr bool arch_x64 = true;
#else
  inline constexpr bool arch_x64 = false;
#endif

  static_assert(arch_arm64 || arch_x64, "Unsupported architecture. Only ARM64 and x64 are supported.");

  // Apple Silicon uses 128-byte L2 coherence lines. x64 and standard ARM64 use 64 bytes.
  inline constexpr usize cache_line_bytes = (platform_macos && arch_arm64) ? 128 : 64;

//
// Sanitizers (ASan & UBSan)
//
#if (defined(__has_feature) && __has_feature(address_sanitizer)) || defined(__SANITIZE_ADDRESS__)
  #define TK_HAS_ASAN 1
  #include <sanitizer/asan_interface.h>
#else
  #define TK_HAS_ASAN 0
#endif

#if (defined(__has_feature) && __has_feature(undefined_behavior_sanitizer)) || defined(__SANITIZE_UNDEFINED__)
  #define TK_HAS_UBSAN 1
#else
  #define TK_HAS_UBSAN 0
#endif

  inline constexpr bool has_asan  = (TK_HAS_ASAN != 0);
  inline constexpr bool has_ubsan = (TK_HAS_UBSAN != 0);

  TK_FORCE_INLINE void
  asan_poison_memory_region([[maybe_unused]] const volatile void* addr, [[maybe_unused]] usize bytes) noexcept
  {
#if TK_HAS_ASAN
    __asan_poison_memory_region(addr, bytes);
#endif
  }

  TK_FORCE_INLINE void
  asan_unpoison_memory_region([[maybe_unused]] const volatile void* addr, [[maybe_unused]] usize bytes) noexcept
  {
#if TK_HAS_ASAN
    __asan_unpoison_memory_region(addr, bytes);
#endif
  }

  [[nodiscard]]
  TK_FORCE_INLINE bool
  asan_is_poisoned([[maybe_unused]] const volatile void* addr, [[maybe_unused]] usize bytes) noexcept
  {
#if TK_HAS_ASAN
    return __asan_region_is_poisoned(const_cast<void*>(addr), bytes) != nullptr;
#else
    return false;
#endif
  }

  // Inside namespace tk (e.g., right after the ASan helpers):
  [[nodiscard]]
  inline bool
  is_debugger_attached() noexcept
  {
    int        mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, ::getpid()};
    kinfo_proc info{};
    usize      size = sizeof(info);

    if (::sysctl(mib, 4, &info, &size, nullptr, 0) != 0)
    {
      return false;
    }

    return (info.kp_proc.p_flag & P_TRACED) != 0;
  }

} // namespace tk
