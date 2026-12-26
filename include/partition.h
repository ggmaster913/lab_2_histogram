#pragma once

#include "LR2/dynamicArray.h"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <functional>
#include <limits>
#include <stdexcept>
#include <type_traits>

// FIXED Полный интервал создаём для вывода и проверки по запросу.
template<class K>
struct KeyInterval {
    K first;
    K last;
    bool closed = true;

    bool operator==(const KeyInterval&) const = default;
};

// FIXED Одна схема хранения для любых упорядоченных ключей.
template<class K, class Compare = std::less<K>>
class Partition {
    Compare less;
    DynamicArray<K> bounds;
    bool includeLast;
    bool uniform = false;

    static bool Finite(const K& value) {
        if constexpr (std::floating_point<K>) return std::isfinite(value);
        return true;
    }
public:
    Partition(const DynamicArray<K>& edges, bool closed, Compare order = {})
        : less(order), bounds(edges), includeLast(closed) {
        if (Size() < 1) throw std::invalid_argument("Нужны минимум две границы");
        if (!Finite(bounds[0])) throw std::invalid_argument("Граница должна быть конечной");
        for (int i = 1; i <= Size(); ++i)
            if (!Finite(bounds[i]) || !less(bounds[i-1], bounds[i]))
                throw std::invalid_argument("Границы должны строго возрастать");
    }

    // FIXED Для целых сохраняем последнюю одноточечную группу. На непрерывной
    // шкале точный конец закрывает последний интервал без лишней группы.
    Partition(K first, K last, K step, bool closed = true, Compare order = {})
        requires (!std::same_as<K, bool> && requires(K a) { K{}; a + a; a - a; })
        : less(order), includeLast(closed), uniform(true) {
        if (!Finite(first) || !Finite(last) || !Finite(step) || !less(K{}, step) ||
            less(last, first) || (!closed && !less(first, last)))
            throw std::invalid_argument("Некорректный диапазон или шаг");
        bounds.append(first);
        K current = first;
        while (less(current, last)) {
            if constexpr (std::integral<K>) {
                if (step > 0 && current > std::numeric_limits<K>::max() - step) break;
                if (step < 0 && current < std::numeric_limits<K>::lowest() - step) break;
            }
            K next = current + step;
            if constexpr (std::floating_point<K>)
                next = std::fma(static_cast<K>(bounds.get_size()), step, first);
            if (!less(current, next)) throw std::invalid_argument("Шаг не меняет границу");
            if (!less(next, last)) {
                if constexpr (std::integral<K>)
                    if (closed && !less(last, next)) bounds.append(last);
                break;
            }
            bounds.append(next);
            current = next;
        }
        bounds.append(last);
    }

    bool IsUniform() const { return uniform; }
    // Для единственной группы возвращаем фактическую ширину.
    K Step() const requires requires(K a) { a - a; } {
        if (!uniform) throw std::logic_error("У ручного разбиения нет заданного шага");
        if (Size() > 1) return bounds[1] - bounds[0];
        if constexpr (std::integral<K>)
            return Last() - bounds[0] + (includeLast ? (Last() < bounds[0] ? -1 : 1) : 0);
        return Last() - bounds[0];
    }

    const Compare& Comparator() const { return less; }
    int Size() const { return bounds.get_size() - 1; }
    const K& First(int i) const {
        if (i < 0 || i >= Size()) throw std::out_of_range("Нет такой группы");
        return bounds[i];
    }
    const K& Last() const { return bounds[Size()]; }
    bool IncludesLast() const { return includeLast; }
    KeyInterval<K> Group(int i) const {
        return {First(i), bounds[i + 1], includeLast && i + 1 == Size()};
    }
    int IndexOf(const K& value) const {
        if (!Finite(value) || less(value, First(0)) || less(Last(), value)) return -1;
        if (!includeLast && !less(value, Last())) return -1;
        // FIXED Деление даёт индекс без поиска. Проверка соседней границы
        // учитывает округление дробного шага и укороченный последний интервал.
        if (Size() == 1) return 0;
        if constexpr (std::integral<K> && !std::same_as<K, bool>) {
            if (uniform) {
                using U = std::make_unsigned_t<K>;
                const K step = Step();
                const bool reverse = step < 0;
                const U distance = reverse ? U(bounds[0]) - U(value) : U(value) - U(bounds[0]);
                const U stride = reverse ? U(0) - U(step) : U(step);
                return std::min(static_cast<int>(distance / stride), Size() - 1);
            }
        }
        if constexpr (std::floating_point<K>) {
            if (uniform) {
                const long double offset = static_cast<long double>(value) - bounds[0];
                // Восстанавливаем шаг по крайним началам, чтобы не умножать
                // погрешность первой разности на число интервалов.
                const long double span = static_cast<long double>(bounds[Size()-1]) - bounds[0];
                const long double ratio = (offset / span) * (Size()-1);
                int i = static_cast<int>(std::clamp(ratio, 0.L, static_cast<long double>(Size()-1)));
                if (i > 0 && less(value, bounds[i])) --i;
                if (i+1 < Size() && !less(value, bounds[i+1])) ++i;
                return i;
            }
        }
        const K* begin = bounds.begin();
        return static_cast<int>(std::upper_bound(begin, begin + Size(), value, less) - begin) - 1;
    }
};
