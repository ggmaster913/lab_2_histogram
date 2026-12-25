#pragma once

#include "LR2/dynamicArray.h"
#include "dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <cstddef>
#include <string>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

// Оставили обе границы для вывода и проверки.
struct Interval {
    int first;
    int last;

    bool operator==(const Interval&) const = default;
};

// Хешируем только левую границу.
std::size_t IntervalHash(const int& first);

// Храним начала групп и один конец вместо отдельных полей диапазона и шага.
class Settings {
    // Начала групп и один включённый конец всего диапазона.
    DynamicArray<int> bounds;
    bool uniform;
    // Функцию выбираем один раз при настройке разбиения.
    int (*measure)(const Participant&);
public:
    int ValueOf(const Participant& person) const { return measure(person); }
    bool ByAge() const;
    Settings(int first, int last, int step, bool byAge = true);
    Settings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge);

    int Size() const { return bounds.get_size() - 1; }
    int First(int i) const { return bounds.get(i); }
    int Last() const { return bounds[Size()]; }
    bool IsUniform() const { return uniform; }
    int Step() const { return Size() == 1 ? Last() - First(0) + 1 : First(1) - First(0); }
    Interval Group(int i) const;
    friend int GroupNumber(int value, const Settings& settings);
};

struct Stats {
    int count = 0;
    long long sum = 0;
    int minimum = 0;
    int maximum = 0;

    // При проверке результата сравниваем все четыре поля статистики.
    bool operator==(const Stats&) const = default;
    // Объединяем статистику наблюдений, попавших в один интервал.
    void Merge(const Stats& other);
    // Вычисляем среднее только для непустой группы.
    double Average() const;
};

using People = MutableArraySequence<Participant>;
using Groups = IDictionary<int, Stats>;

// Возвращаем допустимые границы выбранного показателя.
Interval Limits(bool byAge);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// Передаём границы по константной ссылке.
Settings CustomSettings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge = true);
// Полный список отрезков создаётся по запросу.
DynamicArray<Interval> MakeGroups(const Settings& settings);
// Ищем номер по началам групп, исключая конечную точку из поиска.
int GroupNumber(int value, const Settings& settings);

// Гистограмма владеет посчитанными данными. Для любого ключа алгоритм один.
template<class Key, class Value>
class Histogram {
    IDictionary<Key, Value>* groups;

protected:
    // Передаём словарь в собственность гистограммы.
    explicit Histogram(IDictionary<Key, Value>* dictionary)
        : groups(dictionary) {
        if (!groups) throw std::invalid_argument("Словарь не задан");
    }

    // Сначала создаётся новый словарь, затем освобождаем старый.
    void ReplaceDictionary(IDictionary<Key, Value>* next) {
        delete groups;
        groups = next;
    }

    // Возвращаем true, если группа появилась впервые.
    bool Add(const Key& key, const Value& data) {
        Value* current = groups->TryGet(key);
        if (current) {
            current->Merge(data);
            return false;
        }
        groups->Add(key, data);
        return true;
    }

public:
    // Один словарь принадлежит одной гистограмме.
    Histogram(const Histogram&) = delete;
    Histogram& operator=(const Histogram&) = delete;

    // Виртуальный деструктор IDictionary вызовет деструктор выбранного словаря.
    virtual ~Histogram() { delete groups; }

    // Все запросы проходят через общий интерфейс словаря.
    const Value& GetStats(const Key& key) const { return groups->Get(key); }
    int GetCount() const { return groups->GetCount(); }
    int GetCapacity() const { return groups->GetCapacity(); }
    int GetBucket(const Key& key) const { return groups->GetBucket(key); }
    virtual void Clear() { groups->Clear(); }
};

struct Observation;

// Возраст и рост. Храним разбиение, результат и число пропусков.
class NumericHistogram : public Histogram<int, Stats> {
    Settings settings;
    int skipped = 0;
    void ReduceGroups(const DynamicArray<Observation>& pairs);
public:
    NumericHistogram(bool useHash, const Settings& config);
    // Получаем в собственность словарь, созданный через new.
    NumericHistogram(Groups* dictionary, const Settings& config);
    void Configure(bool useHash, const Settings& config);
    void BuildHistogram(const Sequence<Participant>& people);
    void Clear() override;
    int Skipped() const { return skipped; }
    const Settings& GetSettings() const { return settings; }
    int GetGroup(int i) const;
};

// У фамилии есть только частота, поэтому среднее и границы не нужны.
struct Frequency {
    int count = 0;
    void Merge(const Frequency& other) { count += other.count; }
};

using Surnames = MutableArraySequence<std::string>;

class SurnameHistogram : public Histogram<std::string, Frequency> {
    DynamicArray<std::string> names;
public:
    explicit SurnameHistogram(bool useHash);
    void BuildHistogram(const Sequence<std::string>& people);
    void Clear() override;
    const std::string& GetGroup(int i) const { return names.get(i); }
};

// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, const Settings& settings);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
// Сверяем частоты и пропуски с независимым подсчётом.
void Verify(const NumericHistogram& histogram, const DynamicArray<Stats>& expected, int total);
