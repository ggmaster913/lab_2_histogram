#pragma once

#include "histogram.h"

#include <string>

void RunBenchmark(const std::string& csvPath);
void RunBenchmark(const Sequence<int>& ages, const Settings& settings, const std::string& csvPath);
