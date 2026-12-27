//
// Created by Dwayne Edwards on 2026-12-26.
//

#pragma once

#include "tk/core/assert.hpp"
#include "tk/core/defines.hpp"
#include "tk/core/types.hpp"
#include "tk/core/utils.hpp"

namespace tk::internal
{
  [[nodiscard]]
  usize
  vmem_pagesize_() noexcept;

  [[nodiscard]]
  void*
  vmem_reserve_(usize bytes) noexcept;

  [[nodiscard]]
  bool
  vmem_commit_(void* addr, usize bytes) noexcept;

  [[nodiscard]]
  bool
  vmem_decommit_(void* addr, usize bytes) noexcept;

  void
  vmem_release_(void* base, usize bytes) noexcept;

  [[nodiscard]]
  inline usize
  vmem_total_bytes_(usize bytes) noexcept
  {
    TK_ASSERT(bytes > 0, "bytes must be greater than 0.");
    const usize page_size    = vmem_pagesize_();
    const usize usable_bytes = align_up(bytes, page_size);
    return usable_bytes + page_size;
  }

  inline void
  vmem_alignment_check_([[maybe_unused]] const void* addr, [[maybe_unused]] usize bytes) noexcept
  {
    TK_ASSERT(addr != nullptr, "address cannot be null.");
    TK_ASSERT(bytes > 0, "bytes must be greater than 0.");
    TK_ASSERT(is_ptr_aligned(addr, vmem_pagesize_()), "address must be aligned.");
    TK_ASSERT(is_aligned(bytes, vmem_pagesize_()), "bytes must be aligned.");
  }

  //
  // Sanitizers (ASan & UBSan)
  //
  TK_FORCE_INLINE void
  poison_memory_region_([[maybe_unused]] const volatile void* addr, [[maybe_unused]] usize bytes) noexcept
  {
#if TK_HAS_ASAN
    __asan_poison_memory_region(addr, bytes);
#endif
  }

  TK_FORCE_INLINE void
  unpoison_memory_region_([[maybe_unused]] const volatile void* addr, [[maybe_unused]] usize bytes) noexcept
  {
#if TK_HAS_ASAN
    __asan_unpoison_memory_region(addr, bytes);
#endif
  }

  [[nodiscard]]
  TK_FORCE_INLINE bool
  is_poisoned_([[maybe_unused]] const volatile void* addr, [[maybe_unused]] usize bytes) noexcept
  {
#if TK_HAS_ASAN
    return __asan_region_is_poisoned(const_cast<void*>(addr), bytes) != nullptr;
#else
    return false;
#endif
  }
} // namespace tk::internal
