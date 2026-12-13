//
// Created by Dwayne Edwards on 2026-12-13.
//

#pragma once

#include <catch2/benchmark/catch_benchmark.hpp>
#include <catch2/catch_test_macros.hpp>

#define TK_TEST_CASE(module_name, description, tags) TEST_CASE("[" module_name "] " description, tags)
