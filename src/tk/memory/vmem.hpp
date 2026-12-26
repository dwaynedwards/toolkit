//
// Created by Dwayne Edwards on 2026-12-26.
//

#pragma once

#include "tk/core/assert.hpp"
#include "tk/core/types.hpp"
#include "tk/core/utils.hpp"

namespace tk
{
  [[nodiscard]]
  usize
  vmem_pagesize() noexcept;

  [[nodiscard]]
  void*
  vmem_reserve(usize bytes) noexcept;

  [[nodiscard]]
  bool
  vmem_commit(void* addr, usize bytes) noexcept;

  [[nodiscard]]
  bool
  vmem_decommit(void* addr, usize bytes) noexcept;

  void
  vmem_release(void* base, usize bytes) noexcept;

  [[nodiscard]]
  inline usize
  vmem_total_bytes_(usize bytes) noexcept
  {
    TK_ASSERT(bytes > 0, "bytes must be greater than 0.");
    const usize page_size    = vmem_pagesize();
    const usize usable_bytes = align_up(bytes, page_size);
    return usable_bytes + page_size;
  }

  inline void
  vmem_alignment_check_([[maybe_unused]] const void* addr, [[maybe_unused]] usize bytes) noexcept
  {
    TK_ASSERT(addr != nullptr, "address cannot be null.");
    TK_ASSERT(bytes > 0, "bytes must be greater than 0.");
    TK_ASSERT(is_ptr_aligned(addr, vmem_pagesize()), "address must be aligned.");
    TK_ASSERT(is_aligned(bytes, vmem_pagesize()), "bytes must be aligned.");
  }
} // namespace tk
