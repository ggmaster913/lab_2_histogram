#pragma once

#include "histogram.h"

// Перебором вычисляем статистику одного интервала для проверки словаря.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, const Settings& settings);
// Получаем контрольные результаты в порядке следования интервалов.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings);
// Сверяем частоты и пропуски с независимым подсчётом.
void Verify(const NumericHistogram& histogram, const DynamicArray<Stats>& expected, int total);

// FIXED Проверяем интервалы прямым сравнением, без двоичного поиска и Map.
template<class T, class K, class Compare>
void VerifyRanges(const Histogram<T, K, Frequency>& h, const Sequence<T>& data,
                  const RangeRule<T, K, Compare>& rule) {
    const auto less = rule.Comparator();
    if (h.GetCount() != rule.InitialCount()) throw std::logic_error("Число групп не совпало");
    int total = 0;
    for (int i = 0; i < h.GetCount(); ++i) {
        const auto group = rule.Group(i);
        int count = 0;
        for (int j = 0; j < data.get_length(); ++j) {
            const K value = rule.ValueOf(data.get(j));
            if (!less(value, group.first) &&
                (group.closed ? !less(group.last, value) : less(value, group.last))) ++count;
        }
        if (h.GetStats(group).count != count)
            throw std::logic_error("Частоты по интервалам не совпали");
        total += count;
    }
    if (total != h.Included() || h.Total() != data.get_length()) throw std::logic_error("Ошибка пропусков");
}

// FIXED Контроль точных категорий через сортировку копии ключей и подсчёт повторов.
template<class T, class K>
void VerifyCategories(const Histogram<T, K, Frequency>& h, const Sequence<T>& data,
                      K (*select)(const T&)) {
    const auto less = h.Grouping().Comparator();
    DynamicArray<K> keys;
    keys.reserve(data.get_length());
    for (int i = 0; i < data.get_length(); ++i) keys.append(select(data.get(i)));
    if (keys.get_size() > 1) std::sort(keys.begin(), keys.end(), less);
    int groups = 0;
    for (int i = 0; i < keys.get_size();) {
        int end = i + 1;
        while (end < keys.get_size() && Equivalent(less, keys[end], keys[i])) ++end;
        if (h.GetStats(keys[i]).count != end - i)
            throw std::logic_error("Частота категории не совпала");
        ++groups;
        i = end;
    }
    if (groups != h.GetCount() || h.Skipped() || h.Total() != data.get_length()) throw std::logic_error("Ошибка числа категорий");
}
