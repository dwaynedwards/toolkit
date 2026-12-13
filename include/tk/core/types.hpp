//
// Created by Dwayne Edwards on 2026-12-12.
//

#pragma once

#include <cstddef>
#include <cstdint>

namespace tk
{
  using byte = std::byte;

  using u8  = std::uint8_t;
  using u16 = std::uint16_t;
  using u32 = std::uint32_t;
  using u64 = std::uint64_t;

  using b32 = u32;

  using i8  = std::int8_t;
  using i16 = std::int16_t;
  using i32 = std::int32_t;
  using i64 = std::int64_t;

  using f32 = float;
  using f64 = double;

  using usize = std::size_t;
  using isize = std::ptrdiff_t;
  using uptr  = std::uintptr_t;
  using iptr  = std::intptr_t;

  static_assert(sizeof(byte) == 1, "Expected 8-bit byte");

  static_assert(sizeof(u8) == 1 && static_cast<u8>(-1) > 0, "Expected unsigned 8-bit u8");
  static_assert(sizeof(u16) == 2 && static_cast<u16>(-1) > 0, "Expected unsigned 16-bit u16");
  static_assert(sizeof(u32) == 4 && static_cast<u32>(-1) > 0, "Expected unsigned 32-bit u32");
  static_assert(sizeof(u64) == 8 && static_cast<u64>(-1) > 0, "Expected unsigned 64-bit u64");

  static_assert(sizeof(b32) == 4 && static_cast<b32>(-1) > 0, "Expected unsigned 32-bit b32");

  static_assert(sizeof(i8) == 1 && static_cast<i8>(-1) < 0, "Expected signed 8-bit i8");
  static_assert(sizeof(i16) == 2 && static_cast<i16>(-1) < 0, "Expected signed 16-bit i16");
  static_assert(sizeof(i32) == 4 && static_cast<i32>(-1) < 0, "Expected signed 32-bit i32");
  static_assert(sizeof(i64) == 8 && static_cast<i64>(-1) < 0, "Expected signed 64-bit i64");

  static_assert(sizeof(f32) == 4, "Expected 32-bit f32");
  static_assert(sizeof(f64) == 8, "Expected 64-bit f64");

  static_assert(sizeof(usize) == 8 && static_cast<usize>(-1) > 0, "Expected unsigned 64-bit usize");
  static_assert(sizeof(isize) == 8 && static_cast<isize>(-1) < 0, "Expected signed 64-bit isize");
  static_assert(sizeof(uptr) == 8 && static_cast<uptr>(-1) > 0, "Expected unsigned 64-bit uptr");
  static_assert(sizeof(iptr) == 8 && static_cast<iptr>(-1) < 0, "Expected signed 64-bit iptr");

  static_assert(sizeof(usize) == sizeof(void*), "Expected size of pointer usize");
  static_assert(sizeof(isize) == sizeof(void*), "Expected size of pointer isize");
  static_assert(sizeof(uptr) == sizeof(void*), "Expected size of pointer uptr");
  static_assert(sizeof(iptr) == sizeof(void*), "Expected size of pointer iptr");
}
