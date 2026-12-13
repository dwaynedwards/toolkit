# Benchmarks

if (EXISTS "${PROJECT_SOURCE_DIR}/externals/benchmark/CMakeLists.txt")
  # Prevent Google Benchmark from pulling/requiring GoogleTest or building its own tests
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)

  add_subdirectory(
    "${PROJECT_SOURCE_DIR}/externals/benchmark"
    "${PROJECT_BINARY_DIR}/externals/benchmark"
  )
endif ()

file(GLOB_RECURSE TK_BENCHMARK_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*_bench.cpp"
)

if (TK_BENCHMARK_SOURCES)
  add_executable(toolkit_bench
    ${TK_BENCHMARK_SOURCES}
  )

  target_include_directories(toolkit_bench
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/src
  )

  target_link_libraries(toolkit_bench
    PRIVATE
    tk::tk
    benchmark::benchmark_main
  )

  tk_apply_strict_warnings(toolkit_bench)
endif ()
