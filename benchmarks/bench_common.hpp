//
// Created by Dwayne Edwards on 2026-12-26.
//

#pragma once

#include <benchmark/benchmark.h>

#define TK_BENCHMARK(module_name, fn) BENCHMARK(fn)->Name("[" module_name "] " #fn)
