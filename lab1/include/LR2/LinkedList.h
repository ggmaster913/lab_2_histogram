#pragma once

#include <utility>

template <typename T>
class LinkedList {
    struct Node {
        T data;
        Node* next;
    };
    Node* head;
    Node* tail;
    int length;
public:
    // Копируем первые count элементов массива в цепочку.
    LinkedList(const T* items, int count);
    // Начинаем с пустого списка без узлов.
    LinkedList();
    // Создаём отдельные узлы, чтобы изменения копии не затронули исходный список.
    LinkedList(const LinkedList<T>& list);
    // Удаляем все узлы, в том числе при уничтожении бакета.
    ~LinkedList();

    // Заменяем список независимой копией другого списка.
    LinkedList<T>& operator=(const LinkedList<T>& other);

    // Узнаём длину цепочки за O(1) по счётчику.
    int GetLength() const;
    // Читаем значение в начале непустой цепочки.
    const T& GetFirst() const;
    // Читаем значение в конце непустой цепочки.
    const T& GetLast() const;
    // Добавляем узел в хвост за O(1).
    void Append(const T& item);

    // Удаляем первый узел, удовлетворяющий условию, и сообщаем, нашёлся ли он.
    template<class Predicate>
    bool RemoveFirst(Predicate matches);

    // Для range-for нужен только переход к следующему узлу.
    template<class Item>
    class Iterator {
        Node* current;
    public:
        // Начинаем обход с переданного узла.
        explicit Iterator(Node* node) : current(node) {}
        // Получаем ссылку на данные текущего узла.
        Item& operator*() const { return current->data; }
        // Переходим по next к следующему узлу за один шаг.
        Iterator& operator++() {
            current = current->next;
            return *this;
        }
        // Сравниваем позиции в цепочке по адресам узлов.
        bool operator!=(const Iterator& other) const { return current != other.current; }
    };

    // Начинаем обход с головы списка.
    Iterator<T> begin() { return Iterator<T>(head); }
    // За последним элементом ссылка равна nullptr.
    Iterator<T> end() { return Iterator<T>(nullptr); }
    // Начинаем обход с доступом только для чтения.
    Iterator<const T> begin() const { return Iterator<const T>(head); }
    // Обозначаем конец обхода константного списка.
    Iterator<const T> end() const { return Iterator<const T>(nullptr); }
};

#include "LinkedList.tpp"
