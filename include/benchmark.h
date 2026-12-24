#pragma once

#include "histogram.h"
#include "chart.h"

#include <string>

// Сравниваем оба словаря на списке и интервалах, выбранных в меню.
Sample CompareCurrent(const People& people, const Settings& settings, const std::string& csvPath);
// Меняем число участников, сохраняем замеры в CSV и строим график в SVG.
void RunSeries(const std::string& csvPath, const std::string& svgPath);
// Сравниваем дерево, хеш-таблицу и перебор при трёх порядках входных данных.
void RunBenchmark(const std::string& csvPath);
