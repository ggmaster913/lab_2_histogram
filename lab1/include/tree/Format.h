#pragma once
#include "Traversal.h"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <limits>

struct TreeFormat {
    std::string order;
    char open[3]{}, close[3]{};
    // Разбирает шаблон для записи и чтения дерева. Для каждой позиции сохраняет букву и её разделители.
    explicit TreeFormat(const std::string &pattern) {
        std::string s = normalize_order(pattern);
        size_t pos = 0;
        for (int i = 0; i < 3; ++i) {
            if (pos >= s.size())
                fail();
            if (bracket(s[pos]))
                open[i] = s[pos++];
            if (pos >= s.size())
                fail();
            char c = s[pos++];
            order += c;
            if (open[i]) {
                if (pos >= s.size() || !bracket(s[pos]))
                    fail();
                close[i] = s[pos++];
            } else if (c != 'K')
                fail();
        }
        if (pos != s.size())
            fail();
        order_of(order);
    }
    // Определяет, можно ли использовать символ как разделитель в шаблоне.
    static bool bracket(char c) {
        return c && std::string("()[]{}<>").find(c) != std::string::npos;
    }
    // Прерывает разбор неверного шаблона и передаёт пример формата в меню.
    [[noreturn]] static void fail() {
        throw std::invalid_argument("Формат должен содержать К, Л и П. Пример {К}(Л)[П]");
    }
};

template <typename T> struct Codec {
    // Записывает одно значение в поток. Кавычки отделяют содержимое строки от разметки дерева.
    static void write(std::ostream &out, const T &value) {
        out << std::setprecision(std::numeric_limits<double>::max_digits10);
        if constexpr (std::is_same_v<T, std::string>)
            out << std::quoted(value);
        else
            out << value;
    }
    // Читает одно значение при вводе из меню или восстановлении узла из строки.
    static T read(std::istream &in) {
        T x{};
        if constexpr (std::is_same_v<T, std::string>) {
            in >> std::ws;
            if (in.peek() != '"')
                throw std::invalid_argument("Строка должна быть в кавычках");
            in >> std::quoted(x);
        } else
            in >> x;
        if (!in)
            throw std::invalid_argument("Некорректное значение");
        return x;
    }
};
