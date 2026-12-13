//
// Created by Dwayne Edwards on 2026-12-26.
//

#include "tk/core/platform.hpp"

#include "test_common.hpp"

TK_TEST_CASE("core::platform", "is_debugger_attached executes safely without error", "[core][platform]")
{
  const bool attached = tk::is_debugger_attached();

  // Succeeds whether run headless via CTest (false) or stepped through in LLDB (true)
  REQUIRE((attached == true || attached == false));
}
