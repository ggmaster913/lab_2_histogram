#pragma once
#include "BinarySearchTree.h"
#include "Format.h"

// Каждый кадр выполняет шесть шагов: действие и закрывающий символ для каждой буквы.
// Пустая ветвь обозначается #, поэтому даже обход ЛКП сохраняет точную форму.
// Записывает форму дерева и значения в строку по выбранному шаблону.
template <typename T, typename Compare, typename Balance>
std::string BinarySearchTreeBase<T, Compare, Balance>::to_string(const std::string &pattern) const {
    TreeFormat fmt(pattern);
    std::ostringstream out;
    Stack<Frame> stack;
    stack.push({root, 0});
    while (!stack.empty()) {
        auto [n, step] = stack.pop();
        if (!n) {
            out << '#';
            continue;
        }
        int i = step / 2;
        if (step < 5)
            stack.push({n, step + 1});
        if (step % 2) {
            if (fmt.close[i])
                out << fmt.close[i];
        } else {
            if (fmt.open[i])
                out << fmt.open[i];
            char action = fmt.order[i];
            if (action == 'K')
                Codec<T>::write(out, n->value);
            else
                stack.push({action == 'L' ? n->left_child() : n->right_child(), 0});
        }
    }
    return out.str();
}

// Восстанавливает связи без повторной вставки и проверяет готовое дерево перед возвратом.
template <typename T, typename Compare, typename Balance>
BinarySearchTreeBase<T, Compare, Balance>
BinarySearchTreeBase<T, Compare, Balance>::from_string(const std::string &text,
                                                       const std::string &pattern, Compare cmp) {
    TreeFormat fmt(pattern);
    std::istringstream in(text);
    BinarySearchTreeBase result(cmp);
    Stack<Frame> stack;
    // Сверяет очередной разделитель с шаблоном, если для этой позиции задан символ.
    auto expect = [&](char ch) {
        if (ch && in.get() != ch)
            throw std::invalid_argument("Нарушена структура строки");
    };
    // Узлы сразу принадлежат временному дереву. При ошибке его деструктор всё освободит.
    // Читает начало ветви. Для непустой ветви создаёт узел и откладывает его разбор в стеке.
    auto read_branch = [&](Node *&dest, Node *parent) {
        if (in.peek() == '#') {
            in.get();
            return;
        }
        if (in.peek() == EOF)
            throw std::invalid_argument("Неожиданный конец строки");
        dest = new Node(T{}, parent);
        ++result.count;
        stack.push({dest, 0});
    };
    read_branch(result.root, nullptr);
    while (!stack.empty()) {
        auto [n, step] = stack.pop();
        int i = step / 2;
        if (step < 5)
            stack.push({n, step + 1});
        if (step % 2) {
            expect(fmt.close[i]);
            if (step == 5)
                update(n);
        } else {
            expect(fmt.open[i]);
            char action = fmt.order[i];
            if (action == 'K') {
                n->value = Codec<T>::read(in);
                validate(n->value);
            } else
                read_branch(action == 'L' ? n->left : n->right, n);
        }
    }
    in >> std::ws;
    if (!in.eof() || !result.check_invariants())
        throw std::invalid_argument("Лишние данные или нарушение порядка ключей / баланса");
    return result;
}

// Показывает дерево в консоли с отступами, высотами и балансами. limit ограничивает число строк с узлами.
template <typename T, typename Compare, typename Balance>
void BinarySearchTreeBase<T, Compare, Balance>::print(std::ostream &out, int limit) const {
    if (limit < 1)
        throw std::invalid_argument("Неверный предел");
    if (!root) {
        out << "(пусто)\n";
        return;
    }
    struct Row {
        Node *node;
        int depth;
        char side;
    };
    Stack<Row> stack;
    stack.push({root, 0, '*'});
    while (!stack.empty() && limit-- > 0) {
        auto [n, depth, side] = stack.pop();
        out << std::string(depth * 3, ' ') << side << " ";
        Codec<T>::write(out, n->value);
        out << "  h=" << height(n) << "  b=" << factor(n) << '\n';
        if (Node *right = n->right_child())
            stack.push({right, depth + 1, 'R'});
        if (Node *left = n->left_child())
            stack.push({left, depth + 1, 'L'});
    }
    if (!stack.empty())
        out << "...\n";
}
