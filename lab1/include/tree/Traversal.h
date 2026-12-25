#pragma once
#include <stdexcept>
#include <string>
#include <utility>
#include "LR2/mutableArraySequence.h"

// Переводит буквы обхода в K, L, R. Скобки сохраняются для разбора формата дерева.
inline std::string normalize_order(std::string s) {
    struct Replacement {
        const char *letter;
        char code;
    };
    const Replacement replacements[] = {{"К", 'K'}, {"Л", 'L'}, {"П", 'R'}};
    for (const Replacement &item : replacements) {
        size_t pos = 0;
        while ((pos = s.find(item.letter, pos)) != std::string::npos)
            s.replace(pos, 2, 1, item.code);
    }
    for (char &c : s) {
        if (c == 'P')
            c = 'R';
        if (c == 'N')
            c = 'K';
    }
    return s;
}

// Проверяет, что курсор получит ровно по одной команде для корня и каждой ветви.
inline std::string order_of(const std::string &input) {
    std::string s = normalize_order(input);
    if (s.size() != 3 || s.find('K') == s.npos || s.find('L') == s.npos || s.find('R') == s.npos)
        throw std::invalid_argument("Нужны К, Л и П по одному разу");
    return s;
}

// Хранит отложенную работу в порядке LIFO. Содержимое кадра выбирает сам алгоритм.
template <typename T> class Stack {
    MutableArraySequence<T> items;

public:
    // По пустоте стека обход определяет, остались ли необработанные кадры.
    bool empty() const { return items.is_empty(); }
    // Добавляет задание в конец последовательности, откуда оно будет извлечено первым.
    void push(const T &x) { items.append(x); }
    // Возвращает копию последнего задания и убирает его из стека. Узлы дерева остаются на месте.
    T pop() {
        T x = items.get_last();
        items.remove_at(items.get_length() - 1);
        return x;
    }
};

namespace traversal {
// Кадр хранит узел и номер следующего действия. Набор действий задаёт алгоритм.
template <typename Node> struct Frame {
    Node *node = nullptr;
    int step = 0;
};
// После возврата из поддерева продолжаем со следующей буквы порядка.
template <typename Node> struct Cursor {
    Stack<Frame<Node>> stack;
    std::string order;
    // Проверяет порядок обхода и сохраняет стартовый узел, если дерево непустое.
    Cursor(Node *n, const std::string &s) : order(order_of(s)) {
        if (n)
            stack.push({n, 0});
    }
    // Продолжает обход до следующего узла. Возвращает nullptr, когда все задания выполнены.
    Node *advance() {
        while (!stack.empty()) {
            Frame<Node> f = stack.pop();
            Node *n = f.node;
            char action = order[f.step++];
            if (f.step < 3)
                stack.push(f);
            if (action == 'K')
                return n;
            Node *child = action == 'L' ? n->left_child() : n->right_child();
            if (child)
                stack.push({child, 0});
        }
        return nullptr;
    }
};
} // namespace traversal
