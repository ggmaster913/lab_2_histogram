#pragma once

#include "LR2/dynamicArray.h"
#include "avl_dictionary.h"
#include "hash_dictionary.h"
#include "LR2/mutableArraySequence.h"

#include <cstddef>

struct Participant {
    int age;      // полные годы
    int height;   // сантиметры
    // Сравниваем и возраст, и рост участника.
    bool operator==(const Participant&) const = default;
};

// FIXED Оставили обе границы для вывода и проверки.
struct Interval {
    int first;
    int last;

    bool operator==(const Interval&) const = default;
};

// FIXED Хешируем только левую границу.
struct IntervalHash {
    std::size_t operator()(int first) const {
        return static_cast<std::size_t>(first) + 1;
    }
};

// FIXED Храним начала групп и один конец вместо отдельных полей диапазона и шага.
class Settings {
    // Начала групп и один включённый конец всего диапазона.
    DynamicArray<int> bounds;
    bool uniform;
public:
    bool byAge;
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
// FIXED Ключом обоих словарей стало начало группы.
using Groups = IDictionary<int, Stats>;
using AvlGroups = AvlDictionary<int, Stats>;
using HashGroups = HashDictionary<int, Stats, IntervalHash>;

// Выбираем возраст или рост из одной записи.
int ValueOf(const Participant& person, bool byAge);
// Возвращаем допустимые границы выбранного показателя.
Interval Limits(bool byAge);
// Создаём список участников. Зерно позволяет повторить опыт на тех же данных.
People Generate(int count, int minAge, int maxAge, unsigned seed);
// FIXED Передаём границы по константной ссылке.
Settings CustomSettings(const DynamicArray<int>& boundaries, bool includeLast, bool byAge = true);
// FIXED Полный список отрезков создаётся по запросу.
DynamicArray<Interval> MakeGroups(const Settings& settings);
// FIXED Ищем номер по началам групп, исключая конечную точку из поиска.
int GroupNumber(int value, const Settings& settings);
// Заполняем выбранный словарь и возвращаем число пропущенных участников.
int BuildHistogram(const Sequence<Participant>& people, const Settings& settings, Groups& groups);
// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, bool byAge);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
// FIXED Получаем ключи из настроек.
void Verify(const Groups& groups, const Settings& settings, const DynamicArray<Stats>& expected,
            int total, int skipped);
