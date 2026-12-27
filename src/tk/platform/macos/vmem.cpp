//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/memory/vmem.hpp"

#include "tk/core/defines.hpp"
#include "tk/core/log.hpp"

#include <mach/vm_statistics.h>
#include <sys/mman.h>

namespace tk::internal
{
  void*
  vmem_reserve_(usize bytes) noexcept
  {
    const usize total_bytes = vmem_total_bytes_(bytes);
    // VM_MAKE_TAG(240) tags allocations in macOS `vmmap` / Instruments
    void* ptr = mmap(nullptr, total_bytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, VM_MAKE_TAG(240), 0);
    if (ptr == MAP_FAILED)
    {
      TK_LOG_ERROR("Memory", "Failed to reserve [{}] bytes.", total_bytes);
      return nullptr;
    }
    return ptr;
  }

  bool
  vmem_decommit_(void* addr, usize bytes) noexcept
  {
    vmem_alignment_check_(addr, bytes);
    return madvise(addr, bytes, MADV_FREE) == 0 && mprotect(addr, bytes, PROT_NONE) == 0;
  }
} // namespace tk
