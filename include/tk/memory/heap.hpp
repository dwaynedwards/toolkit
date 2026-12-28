//
// Created by Dwayne Edwards on 2026-12-27.
//

#pragma once

#include "tk/core/defines.hpp"
#include "tk/core/types.hpp"
#include "tk/memory/allocator.hpp"

#include <string_view>

namespace tk
{
  struct Heap
  {
#if TK_STATS_ENABLED
    AllocatorStats stats = {};
#endif
  };

  [[nodiscard]]
  Allocator
  heap_as_allocator(Heap& heap) noexcept;

  [[nodiscard]]
  Heap
  heap_create([[maybe_unused]] std::string_view name = "Heap") noexcept;

  void
  heap_destroy(Heap& heap) noexcept;

  [[nodiscard]]
  void*
  heap_alloc([[maybe_unused]] Heap& heap, usize bytes, usize alignment = internal::DefaultAlignment) noexcept;

  [[nodiscard]]
  bool
  heap_realloc([[maybe_unused]] Heap& heap, void*& ptr, usize old_bytes, usize new_bytes,
               usize alignment = internal::DefaultAlignment) noexcept;

  void
  heap_dealloc([[maybe_unused]] Heap& heap, void* ptr, usize bytes,
               usize alignment = internal::DefaultAlignment) noexcept;
} // namespace tk
