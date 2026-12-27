//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/memory/vmem.hpp"

#include "tk/core/defines.hpp"

#include <sys/mman.h>
#include <unistd.h>

namespace tk::internal
{
  usize
  vmem_pagesize_() noexcept
  {
    TK_LOCAL_PERSIST auto pagesize = static_cast<usize>(sysconf(_SC_PAGESIZE));
    return pagesize;
  }

  bool
  vmem_commit_(void* addr, usize bytes) noexcept
  {
    vmem_alignment_check_(addr, bytes);
    return mprotect(addr, bytes, PROT_READ | PROT_WRITE) == 0;
  }

  void
  vmem_release_(void* base, usize bytes) noexcept
  {
    if (base == nullptr)
    {
      return;
    }
    const usize total_bytes = vmem_total_bytes_(bytes);
    munmap(base, total_bytes);
  }
} // namespace tk::internal
