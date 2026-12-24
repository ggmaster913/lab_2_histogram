#include "benchmark.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;
using Microseconds = std::chrono::duration<double, std::micro>;

constexpr int seed = 42;
constexpr int repeats = 7;
constexpr int queryRounds = 10;

struct Result {
    std::string method;
    std::array<double, repeats> buildMs{};
    std::array<double, repeats> queryUs{};
};

// Сортируем копию семи измерений и берём четвёртое.
double Median(std::array<double, repeats> times) {
    std::sort(times.begin(), times.end());
    return times[repeats / 2];
}

// Запросы и массив ответов готовы до старта таймера, сверка идёт после него.
template<class Search>
double TimeQueries(const std::vector<Interval>& groups, const std::vector<int>& expected, Search search) {
    std::vector<int> answers(groups.size() * queryRounds);
    auto start = Clock::now();
    for (std::size_t i = 0; i < answers.size(); ++i) {
        answers[i] = search(groups[i % groups.size()]);
    }
    double elapsed = Microseconds(Clock::now() - start).count();
    for (std::size_t i = 0; i < answers.size(); ++i) {
        if (answers[i] != expected[i % groups.size()]) {
            throw std::logic_error("Ошибка в ответе на запрос");
        }
    }
    return elapsed / answers.size();
}

void MeasureDictionary(const Sequence<int>& ages, const Settings& settings,
                       const std::vector<Interval>& groups, const std::vector<int>& expected,
                       IDictionary<Interval, int>& counts, Result& result, int run) {
    auto start = Clock::now();
    int skipped = BuildHistogram(ages, settings, counts);
    result.buildMs[run] = Milliseconds(Clock::now() - start).count();

    int included = std::accumulate(expected.begin(), expected.end(), 0);
    if (skipped != ages.get_length() - included || counts.GetCount() != static_cast<int>(groups.size())) {
        throw std::logic_error("Ошибка в количестве групп или участников");
    }
    result.queryUs[run] = TimeQueries(groups, expected, [&](Interval group) {
        return counts.Get(group);
    });
}

void CompareOrder(const Sequence<int>& ages, const Settings& settings,
                  const std::string& order, std::ostream& csv) {
    const auto groups = MakeGroups(settings);
    std::vector<int> expected(groups.size());
    Result avl{"AVL"};
    Result hash{"Hash"};
    Result linear{"Linear"};

    for (int run = 0; run < repeats; ++run) {
        auto start = Clock::now();
        for (std::size_t i = 0; i < groups.size(); ++i) {
            expected[i] = CountInGroup(ages, groups[i]);
        }
        linear.buildMs[run] = Milliseconds(Clock::now() - start).count();
        linear.queryUs[run] = TimeQueries(groups, expected, [&](Interval group) {
            return CountInGroup(ages, group);
        });

        // Меняем очерёдность, чтобы один словарь не был всегда первым.
        AvlDictionary<Interval, int> tree;
        HashDictionary<Interval, int, IntervalHash> table;
        if (run % 2 == 0) {
            MeasureDictionary(ages, settings, groups, expected, tree, avl, run);
            MeasureDictionary(ages, settings, groups, expected, table, hash, run);
        } else {
            MeasureDictionary(ages, settings, groups, expected, table, hash, run);
            MeasureDictionary(ages, settings, groups, expected, tree, avl, run);
        }
    }

    for (const Result& result : {avl, hash, linear}) {
        double buildMs = Median(result.buildMs);
        double queryUs = Median(result.queryUs);
        csv << ages.get_length() << ',' << order << ',' << result.method << ',' << seed << ','
            << repeats << ',' << settings.minAge << ',' << settings.maxAge << ',';
        if (settings.boundaries.empty()) csv << settings.width;
        csv << ',' << groups.size() * queryRounds << ',' << buildMs << ',' << queryUs;
        if (!settings.boundaries.empty()) {
            csv << ',' << settings.boundaries.front();
            for (std::size_t i = 1; i < settings.boundaries.size(); ++i) {
                csv << ' ' << settings.boundaries[i];
            }
        }
        csv << '\n';
        std::cout << std::setw(8) << ages.get_length() << std::setw(12) << order
                  << std::setw(9) << result.method << std::setw(12) << buildMs
                  << std::setw(14) << queryUs << '\n';
    }
}

void CompareOrders(const Sequence<int>& ages, const Settings& settings, std::ostream& csv) {
    std::vector<int> data;
    for (int i = 0; i < ages.get_length(); ++i) {
        data.push_back(ages.get(i));
    }
    auto compare = [&](const std::string& order) {
        MutableArraySequence<int> copy(data.data(), static_cast<int>(data.size()));
        CompareOrder(copy, settings, order, csv);
    };

    std::sort(data.begin(), data.end());
    compare("sorted");
    std::reverse(data.begin(), data.end());
    compare("reversed");
    std::mt19937 random(seed);
    std::shuffle(data.begin(), data.end(), random);
    compare("shuffled");
}

std::ofstream OpenReport(const std::string& csvPath, const Settings& settings) {
    MakeGroups(settings); // Проверяем настройки до открытия файла на запись.
    std::ofstream csv(csvPath);
    if (!csv) {
        throw std::runtime_error("Не удалось открыть файл " + csvPath);
    }
    csv.exceptions(std::ios::badbit | std::ios::failbit);
    csv << "n,order,algorithm,seed,repeats,min_age,max_age,width,queries,build_ms,query_us";
    if (!settings.boundaries.empty()) csv << ",bounds_end_exclusive";
    csv << '\n' << std::fixed << std::setprecision(6);
    std::cout << std::right << "Медиана " << repeats << " повторов. Возраст " << settings.minAge << "–"
              << settings.maxAge << ".\n       N     Порядок    Метод   Все, мс    Группа, мкс\n"
              << std::fixed << std::setprecision(4);
    return csv;
}

void FinishReport(std::ofstream& csv, const std::string& csvPath) {
    csv.close();
    std::cout << "Все ответы совпали с перебором. Результаты в " << csvPath << '\n';
}

} // namespace

void RunBenchmark(const std::string& csvPath) {
    const Settings settings{0, 119, 5};
    auto csv = OpenReport(csvPath, settings);
    for (int size : {1000, 10000, 100000}) {
        auto ages = GenerateAges(size, settings.minAge, settings.maxAge, seed);
        CompareOrders(ages, settings, csv);
    }
    FinishReport(csv, csvPath);
}

void RunBenchmark(const Sequence<int>& ages, const Settings& settings, const std::string& csvPath) {
    auto csv = OpenReport(csvPath, settings);
    CompareOrders(ages, settings, csv);
    FinishReport(csv, csvPath);
}
