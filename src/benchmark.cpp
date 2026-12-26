#include "histogram_factory.h"
#include "verification.h"
#include "benchmark.h"
#include "chart.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <stdexcept>

namespace {

// Для опыта с упорядоченным вводом сравниваем только возраст.
bool YoungerFirst(const Participant& a, const Participant& b) {
    return a.age < b.age;
}

using Clock = std::chrono::steady_clock;
constexpr int seed = 42;
constexpr int queryCount = 100000;

// Возвращаем прошедшее время в микросекундах по монотонным часам.
double Elapsed(Clock::time_point start) {
    return std::chrono::duration<double, std::micro>(Clock::now() - start).count();
}

// Сортируем копию замеров и берём середину, чтобы снизить влияние случайных задержек.
double Median(DynamicArray<double> times) {
    std::sort(times.begin(), times.end());
    return times[times.get_size() / 2];  // Все три эксперимента используют нечётное число повторов.
}

struct Measurements {
    DynamicArray<double> build;
    DynamicArray<double> lookup;

    // Запоминаем время построения и суммарное время запросов одного запуска.
    void Add(Timing t) {
        build.append(t.buildUs);
        lookup.append(t.lookupUs);
    }

    // Для каждого из двух этапов находим свою медиану.
    Timing Summary() const {
        return {Median(build), Median(lookup)};
    }
};

// Храним номера групп вместо пар границ.
struct Experiment {
    const People& people;
    const NumericRule& rule;
    DynamicArray<Stats> expected;
    DynamicArray<int> queries; // номера групп
    DynamicArray<int> answers;

    // Выбираем номера из диапазона NumericRule::InitialCount().
    Experiment(const People& input, const NumericRule& config, int count)
        : people(input), rule(config), expected(ScanAll(input, config)),
          queries(count), answers(count) {
        std::mt19937 random(seed);
        std::uniform_int_distribution<int> choose(0, rule.InitialCount() - 1);
        for (int i = 0; i < count; ++i) {
            int index = choose(random);
            queries[i] = index;
            answers[i] = expected[index].count;
        }
    }

    // Для словаря берём начало, для перебора восстанавливаем отрезок.
    double TimeQueries(const NumericHistogram* histogram) const {
        DynamicArray<int> actual(queries.get_size());
        Clock::time_point start = Clock::now();
        if (histogram) {
            for (int i = 0; i < queries.get_size(); ++i)
                actual[i] = histogram->GetStats(histogram->GetGroup(queries[i])).count;
        } else {
            for (int i = 0; i < queries.get_size(); ++i)
                actual[i] = CountInGroup(people, rule.Group(queries[i]), rule).count;
        }
        double us = Elapsed(start);
        if (actual != answers) throw std::logic_error("Ошибка при поиске группы");
        return us;
    }

    // Измеряем построение объекта, проверяем статистику вне таймера.
    Timing Measure(DictionaryType storage) const {
        Clock::time_point start = Clock::now();
        auto histogram = HistogramFactory::Create(storage, rule);
        histogram.BuildHistogram(people);
        double build = Elapsed(start);
        Verify(histogram, expected, people.get_length());
        // Каждый запрос читает количество людей в одной группе.
        double lookup = TimeQueries(&histogram);
        return {build, lookup};
    }

    // Измеряем прямой перебор. Каждый запрос заново просматривает весь список участников.
    Timing Linear() const {
        Clock::time_point start = Clock::now();
        DynamicArray<Stats> result = ScanAll(people, rule);
        double build = Elapsed(start);
        if (result != expected) throw std::logic_error("Ошибка контрольного подсчёта");
        double lookup = TimeQueries(nullptr);
        return {build, lookup};
    }
};

// Открываем отчёт для записи и включаем исключения, чтобы заметить ошибку сохранения.
std::ofstream Report(const std::string& path) {
    std::ofstream file;
    file.exceptions(std::ios::badbit | std::ios::failbit);
    file.open(path);
    file << std::fixed << std::setprecision(6);
    return file;
}

// Задаём порядок столбцов CSV для отдельных запусков словарей.
void WriteHeader(std::ostream& csv) {
    csv << "n,groups,metric,min,max,width,bounds_end_exclusive,order,query_seed,run,first,algorithm,"
           "queries,build_us,lookup_us\n";
}

// Восстанавливаем шаг и исключённый конец для прежнего формата CSV.
void WriteRun(std::ostream& csv, const Experiment& exp, int run, const std::string& algorithm, Timing t) {
    const auto& bounds = exp.rule.Bounds();
    const int last = exp.rule.Group(bounds.Size() - 1).last;
    csv << exp.people.get_length() << ',' << bounds.Size() << ','
        << (ByAge(exp.rule) ? "age" : "height") << ',' << bounds.First(0) << ',' << last << ',';
    if (bounds.IsUniform()) csv << bounds.Step();
    csv << ',';
    if (!bounds.IsUniform()) {
        for (int i = 0; i < bounds.Size(); ++i) csv << bounds.First(i) << ' ';
        csv << last + 1;
    }
    csv << ",input," << seed << ',' << run << ',' << (run % 2 ? "AVL" : "Hash") << ',' << algorithm
        << ',' << exp.queries.get_size() << ',' << t.buildUs << ',' << t.lookupUs << '\n';
}

// FIXED Подпись в CSV определяется тем же типом словаря, что и замер.
void MeasureRun(const Experiment& exp, int run, std::ostream* rawCsv,
                DictionaryType storage, Measurements& result) {
    Timing t = exp.Measure(storage);
    result.Add(t);
    if (rawCsv) WriteRun(*rawCsv, exp, run, storage == DictionaryType::Avl ? "AVL" : "Hash", t);
}

// Число групп для отчёта берём из настроек.
Sample Compare(const Experiment& exp, int repeats, std::ostream* rawCsv) {
    Measurements avl, hash;
    for (int run = 1; run <= repeats; ++run) {
        if (run % 2 == 1) {
            MeasureRun(exp, run, rawCsv, DictionaryType::Avl, avl);
            MeasureRun(exp, run, rawCsv, DictionaryType::Hash, hash);
        } else {
            MeasureRun(exp, run, rawCsv, DictionaryType::Hash, hash);
            MeasureRun(exp, run, rawCsv, DictionaryType::Avl, avl);
        }
    }
    Sample result{exp.people.get_length(), avl.Summary(), hash.Summary()};
    std::cout << std::fixed << std::setprecision(3) << "N = " << result.size << ", групп " << exp.rule.InitialCount()
              << ", медианы " << repeats << " повторов (мкс). Построение / " << exp.queries.get_size()
              << " запросов\n  AVL  " << result.avl.buildUs << " / " << result.avl.lookupUs
              << "\n  Hash " << result.hash.buildUs << " / " << result.hash.lookupUs << '\n';
    return result;
}

constexpr int benchmarkRepeats = 7;
constexpr int benchmarkQueries = 240;

// В этом отчёте построение указано в миллисекундах, один запрос — в микросекундах.
void WriteBenchmarkRow(std::ostream& csv, int n, const std::string& order,
                       const std::string& name, Timing time) {
    csv << n << ',' << order << ',' << name << ',' << seed << ',' << benchmarkRepeats
        << ",0,119,5," << benchmarkQueries << ',' << time.buildUs / 1000 << ','
        << time.lookupUs / benchmarkQueries << '\n';
}

// Для одного порядка данных запускаем оба словаря и перебор с общими запросами.
void MeasureOrder(std::ostream& csv, const DynamicArray<Participant>& data, const std::string& order) {
    const auto rule = UniformRule(0, 119, 5);
    int n = data.get_size();
    std::cout << order << '\n';
    People copy(data.begin(), n);
    Experiment experiment(copy, rule, benchmarkQueries);
    Sample pair = Compare(experiment, benchmarkRepeats, nullptr);
    Measurements linear;
    for (int i = 0; i < benchmarkRepeats; ++i) linear.Add(experiment.Linear());
    Timing scan = linear.Summary();
    WriteBenchmarkRow(csv, n, order, "AVL", pair.avl);
    WriteBenchmarkRow(csv, n, order, "Hash", pair.hash);
    WriteBenchmarkRow(csv, n, order, "Linear", scan);
    std::cout << "  Перебор " << scan.buildUs << " / " << scan.lookupUs << '\n';
}

} // namespace

// На текущих данных трижды измеряем каждый словарь и сохраняем все шесть результатов.
Sample CompareCurrent(const People& people, const NumericRule& rule, const std::string& csvPath) {
    Experiment experiment(people, rule, queryCount);
    std::ofstream csv = Report(csvPath);
    WriteHeader(csv);
    Sample result = Compare(experiment, 3, &csv);
    csv.close();
    std::cout << "Результаты сверены с перебором. Файл " << csvPath << '\n';
    return result;
}

// Сравниваем пять размеров списка при постоянном числе групп — 101.
// В таблицу идут все замеры, на график — медианы пяти повторов.
void RunSeries(const std::string& csvPath, const std::string& svgPath) {
    namespace fs = std::filesystem;
    if (fs::weakly_canonical(csvPath) == fs::weakly_canonical(svgPath) ||
        (fs::exists(csvPath) && fs::exists(svgPath) && fs::equivalent(csvPath, svgPath))) {
        throw std::invalid_argument("Укажите разные файлы для CSV и SVG");
    }
    std::ofstream csv = Report(csvPath);
    WriteHeader(csv);
    DynamicArray<Sample> medians;
    auto rule = UniformRule(0, 100, 1);
    for (int n : {1000, 10000, 25000, 50000, 100000}) {
        People people = Generate(n, 0, 100, seed);
        Experiment experiment(people, rule, queryCount);
        medians.append(Compare(experiment, 5, &csv));
    }
    csv.close();
    SaveChart(svgPath, medians);
    std::cout << "Результаты сверены с перебором. Файлы " << csvPath << " и " << svgPath << '\n';
}

// Сравниваем три способа подсчёта на тех же людях в разном порядке.
// Для прямого перебора ограничиваем серию 240 запросами у каждого метода.
void RunBenchmark(const std::string& csvPath) {
    std::ofstream csv = Report(csvPath);
    csv << "n,order,algorithm,seed,repeats,min_age,max_age,width,queries,build_ms,query_us\n";
    for (int n : {1000, 10000, 100000}) {
        People people = Generate(n, 0, 119, seed);
        DynamicArray<Participant> data(n);
        for (int i = 0; i < n; ++i) data[i] = people.get(i);
        // Сортируем по возрасту. Затем тот же список разворачиваем и перемешиваем.
        std::sort(data.begin(), data.end(), YoungerFirst);
        MeasureOrder(csv, data, "sorted");
        std::reverse(data.begin(), data.end());
        MeasureOrder(csv, data, "reversed");
        std::mt19937 random(seed);
        std::shuffle(data.begin(), data.end(), random);
        MeasureOrder(csv, data, "shuffled");
    }
    csv.close();
    std::cout << "Результаты сверены с перебором. Файл " << csvPath << '\n';
}
