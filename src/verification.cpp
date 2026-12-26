#include "verification.h"

// Проверка независима от GroupNumber и Merge. Для каждого интервала читаем весь список.
Stats CountInGroup(const Sequence<Participant>& people, Interval group, const Settings& settings) {
    Stats result;
    for (int i = 0; i < people.get_length(); ++i) {
        int value = settings.ValueOf(people.get(i));
        if (value < group.first || value > group.last || (!group.closed && value == group.last)) continue;
        if (result.count == 0 || value < result.minimum) result.minimum = value;
        if (result.count == 0 || value > result.maximum) result.maximum = value;
        ++result.count;
        result.sum += value;
    }
    return result;
}

// Восстанавливаем один отрезок для каждого прохода по списку.
DynamicArray<Stats> ScanAll(const Sequence<Participant>& people, const Settings& settings) {
    DynamicArray<Stats> result;
    for (int i = 0; i < settings.Size(); ++i) {
        result.append(CountInGroup(people, settings.Group(i), settings));
    }
    return result;
}

// Контрольный подсчёт остаётся независимым от способа хранения.
void Verify(const NumericHistogram& histogram, const DynamicArray<Stats>& expected, int total) {
    if (histogram.GetCount() != expected.get_size() || histogram.GetCount() != histogram.Grouping().InitialCount())
        throw std::logic_error("Число групп не совпало");
    int included = 0;
    for (int i = 0; i < histogram.GetCount(); ++i) {
        if (histogram.GetStats(histogram.GetGroup(i)) != expected[i])
            throw std::logic_error("Статистика не совпала с перебором");
        included += expected[i].count;
    }
    if (included != histogram.Included() || histogram.Total() != total)
        throw std::logic_error("Число пропусков не совпало");
}
