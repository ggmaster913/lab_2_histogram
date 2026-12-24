#pragma once

#include "histogram.h"

#include <string>

void CompareCurrent(const People& people, const Settings& settings, const std::string& csvPath);
void RunSeries(const std::string& csvPath, const std::string& svgPath);
void RunBenchmark(const std::string& csvPath);
