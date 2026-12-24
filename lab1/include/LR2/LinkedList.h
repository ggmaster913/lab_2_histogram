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
    LinkedList(const T* items, int count);
    LinkedList();
    LinkedList(const LinkedList<T>& list);
    ~LinkedList();

    LinkedList<T>& operator=(const LinkedList<T>& other);

    int GetLength() const;
    const T& GetFirst() const;
    const T& GetLast() const;
    void Append(const T& item);

    template<class Predicate>
    bool RemoveFirst(Predicate matches);

    // Для range-for нужен только переход к следующему узлу.
    template<class Item>
    class Iterator {
        Node* current;
    public:
        explicit Iterator(Node* node) : current(node) {}
        Item& operator*() const { return current->data; }
        Iterator& operator++() {
            current = current->next;
            return *this;
        }
        bool operator!=(const Iterator& other) const { return current != other.current; }
    };

    Iterator<T> begin() { return Iterator<T>(head); }
    Iterator<T> end() { return Iterator<T>(nullptr); }
    Iterator<const T> begin() const { return Iterator<const T>(head); }
    Iterator<const T> end() const { return Iterator<const T>(nullptr); }
};

#include "LinkedList.tpp"
