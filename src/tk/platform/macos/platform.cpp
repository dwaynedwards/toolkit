//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/platform.hpp"
#include "tk/core/types.hpp"

#include <sys/sysctl.h>
#include <unistd.h>

namespace tk
{
  bool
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
