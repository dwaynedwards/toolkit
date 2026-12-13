# Tests

if (EXISTS "${PROJECT_SOURCE_DIR}/externals/catch2/CMakeLists.txt")
  add_subdirectory("${PROJECT_SOURCE_DIR}/externals/catch2" "${PROJECT_BINARY_DIR}/externals/catch2")
  list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/externals/catch2/extras")
  include(Catch)
endif ()

file(GLOB_RECURSE TK_TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*_test.cpp"
)

if (TK_TEST_SOURCES)
  add_executable(toolkit_test
    ${TK_TEST_SOURCES}
  )

  target_include_directories(toolkit_test
    PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/src
  )

  target_link_libraries(toolkit_test
    PRIVATE
    tk::tk
    Catch2::Catch2WithMain
  )

  tk_apply_strict_warnings(toolkit_test)

  if (COMMAND catch_discover_tests)
    catch_discover_tests(toolkit_test)
  endif ()
endif ()
