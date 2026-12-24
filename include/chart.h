#pragma once

#include "LR2/dynamicArray.h"

#include <string>

struct Timing {
    double buildUs;
    double lookupUs;
};

struct Sample {
    int size;
    Timing avl;
    Timing hash;
};

// Записываем в один SVG две диаграммы времени построения и поиска.
void SaveChart(const std::string& path, const DynamicArray<Sample>& medians);
