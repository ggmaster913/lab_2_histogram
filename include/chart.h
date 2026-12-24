#pragma once

#include <string>
#include <vector>

struct Timing {
    double buildUs;
    double lookupUs;
};

struct Sample {
    int size;
    Timing avl;
    Timing hash;
};

void SaveChart(const std::string& path, const std::vector<Sample>& medians);
