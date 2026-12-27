cmake_minimum_required(VERSION 3.25...4.4)

project(toolkit
  VERSION 0.1.0
  LANGUAGES C CXX
  DESCRIPTION "A C-Style C++ Framework"
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  enable_language(OBJCXX)
  set(CMAKE_OBJCXX_STANDARD 20)
  set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
  set(CMAKE_OBJCXX_EXTENSIONS OFF)
endif ()

# Check if this is the top-level project or included as a subproject
if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(TK_IS_TOP_LEVEL ON)
else ()
  set(TK_IS_TOP_LEVEL OFF)
endif ()

option(TK_BUILD_EXAMPLES "Build toolkit examples" ${TK_IS_TOP_LEVEL})
option(TK_BUILD_TESTS "Build toolkit unit tests" ${TK_IS_TOP_LEVEL})
option(TK_BUILD_BENCHMARKS "Build toolkit Google Benchmarks" ${TK_IS_TOP_LEVEL})
option(TK_STATS_ENABLED "Force-enable allocator telemetry statistics even in Release builds" OFF)
option(TK_ASSERTS_ENABLED "Force-enable TK_ASSERT even in Release builds" OFF)

if (NOT CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  message(SEND_ERROR "Current OS [${CMAKE_SYSTEM_NAME}] not supported.")
endif ()

function(tk_apply_strict_warnings target_name)
  if (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_compile_options(${target_name} PRIVATE
      -Wall
      -Wextra
      -Wpedantic
      -Wshadow
      -Wconversion
      -Wsign-conversion
      -Wundef
      -Wnon-virtual-dtor
      -Wnull-dereference
      -Wno-empty-translation-unit
      -Werror
    )
  endif ()
endfunction()

file(GLOB_RECURSE TK_COMMON_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/tk/container/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/tk/core/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/tk/memory/*.cpp"
)

if (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  file(GLOB_RECURSE TK_PLATFORM_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/tk/platform/macos/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/tk/platform/macos/*.mm"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/tk/platform/posix/*.cpp"
  )
endif ()

add_library(toolkit STATIC
  ${TK_COMMON_SOURCES}
  ${TK_PLATFORM_SOURCES}
)
add_library(tk::tk ALIAS toolkit)

target_include_directories(toolkit
  PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
  PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(toolkit PUBLIC
  TK_ASSERTS_ENABLED=$<OR:$<CONFIG:Debug>,$<BOOL:${TK_ASSERTS_ENABLED}>>
  TK_STATS_ENABLED=$<OR:$<CONFIG:Debug>,$<BOOL:${TK_STATS_ENABLED}>>
)

tk_apply_strict_warnings(toolkit)

if (CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  target_compile_options(toolkit PRIVATE
    $<$<COMPILE_LANGUAGE:OBJC,OBJCXX>:-fobjc-arc>
  )
  target_link_libraries(toolkit PUBLIC
    "-framework Cocoa"
    "-framework QuartzCore"
  )
endif ()

if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/externals/CMakeLists.txt")
  add_subdirectory(externals)
endif ()

if (TK_BUILD_TESTS)
  enable_testing()
  if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
  endif ()
endif ()

if (TK_BUILD_BENCHMARKS
  AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug"
  AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/CMakeLists.txt")
  add_subdirectory(benchmarks)
endif ()

if (TK_BUILD_EXAMPLES AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/CMakeLists.txt")
  add_subdirectory(examples)
endif ()
