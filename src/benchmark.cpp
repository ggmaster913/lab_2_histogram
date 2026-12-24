#include "benchmark.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "histogram.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::duration<double, std::milli>;
using Microseconds = std::chrono::duration<double, std::micro>;

constexpr Settings settings{0, 119, 5};
constexpr int seed = 42;
constexpr int repeats = 5;
constexpr int queryRounds = 10;

struct Result {
    std::string method;
    double buildMs = 0;
    double queryUs = 0;
};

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

void MeasureDictionary(const Sequence<int>& ages, IDictionary<Interval, int>& counts, const std::vector<int>& expected,
                       Result& result) {
    auto start = Clock::now();
    int skipped = BuildHistogram(ages, settings, counts);
    result.buildMs += Milliseconds(Clock::now() - start).count();

    const auto groups = MakeGroups(settings);
    if (skipped != 0 || counts.GetCount() != static_cast<int>(groups.size())) {
        throw std::logic_error("Ошибка в количестве групп или участников");
    }
    result.queryUs += TimeQueries(groups, expected, [&](Interval group) {
        return counts.Get(group);
    });
}

void CompareOrder(const Sequence<int>& ages, const std::string& order, std::ostream& csv) {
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
        linear.buildMs += Milliseconds(Clock::now() - start).count();
        linear.queryUs += TimeQueries(groups, expected, [&](Interval group) {
            return CountInGroup(ages, group);
        });

        AvlDictionary<Interval, int> tree;
        HashDictionary<Interval, int, IntervalHash> table;
        MeasureDictionary(ages, tree, expected, avl);
        MeasureDictionary(ages, table, expected, hash);
    }

    for (Result result : {avl, hash, linear}) {
        double buildMs = result.buildMs / repeats;
        double queryUs = result.queryUs / repeats;
        csv << ages.get_length() << ',' << order << ',' << result.method << ',' << seed << ','
            << repeats << ',' << settings.minAge << ',' << settings.maxAge << ',' << settings.width
            << ',' << groups.size() * queryRounds << ',' << buildMs << ',' << queryUs << '\n';
        std::cout << std::setw(8) << ages.get_length() << std::setw(12) << order
                  << std::setw(9) << result.method << std::setw(12) << buildMs
                  << std::setw(14) << queryUs << '\n';
    }
}

} // namespace

void RunBenchmark(const std::string& csvPath) {
    std::ofstream csv(csvPath);
    if (!csv) {
        throw std::runtime_error("Не удалось открыть файл " + csvPath);
    }
    csv.exceptions(std::ios::badbit | std::ios::failbit);
    csv << "n,order,algorithm,seed,repeats,min_age,max_age,width,queries,build_ms,query_us\n";
    csv << std::fixed << std::setprecision(6);
    std::cout << "Возраст 0–119, шаг 5, seed 42, 5 повторов. Время в мс и мкс.\n"
                 "       N     Порядок    Метод   Все, мс    Группа, мкс\n"
              << std::fixed << std::setprecision(4);

    for (int size : {1000, 10000, 100000}) {
        const auto ages = GenerateAges(size, settings.minAge, settings.maxAge, seed);
        std::vector<int> data;
        for (int i = 0; i < size; ++i) {
            data.push_back(ages.get(i));
        }

        std::sort(data.begin(), data.end());
        CompareOrder(MutableArraySequence<int>(data.data(), size), "sorted", csv);

        std::reverse(data.begin(), data.end());
        CompareOrder(MutableArraySequence<int>(data.data(), size), "reversed", csv);

        std::mt19937 random(seed);
        std::shuffle(data.begin(), data.end(), random);
        CompareOrder(MutableArraySequence<int>(data.data(), size), "shuffled", csv);
    }
    csv.close();
    std::cout << "Все ответы совпали с перебором. Результаты в " << csvPath << '\n';
}
