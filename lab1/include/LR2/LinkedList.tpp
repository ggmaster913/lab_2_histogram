#pragma once

#include <stdexcept>

template <typename T>
LinkedList<T>::LinkedList(const T* items, int count) : LinkedList() {
    if ((items == nullptr && count > 0) || count < 0) throw std::invalid_argument("неправильные данные");
    for (int i = 0; i < count; ++i) Append(items[i]);
}

template <typename T>
LinkedList<T>::LinkedList() : head(nullptr), tail(nullptr), length(0) {}

template <typename T>
LinkedList<T>::LinkedList(const LinkedList<T>& list) : LinkedList() {
    for (const T& item : list) Append(item);
}

template <typename T>
LinkedList<T>::~LinkedList() {
    while (head != nullptr) {
        Node* next = head->next;
        delete head;
        head = next;
    }
}

template <typename T>
LinkedList<T>& LinkedList<T>::operator=(const LinkedList<T>& other) {
    if (this == &other) return *this;
    LinkedList copy(other);
    std::swap(head, copy.head);
    std::swap(tail, copy.tail);
    std::swap(length, copy.length);
    return *this;
}

template <typename T>
const T& LinkedList<T>::GetFirst() const {
    if (head == nullptr) throw std::out_of_range("список пуст");
    return head->data;
}

template <typename T>
const T& LinkedList<T>::GetLast() const {
    if (tail == nullptr) throw std::out_of_range("список пуст");
    return tail->data;
}

template <typename T>
int LinkedList<T>::GetLength() const {
    return length;
}

template <typename T>
void LinkedList<T>::Append(const T& item) {
    Node* newNode = new Node{item, nullptr};
    if (head == nullptr) {
        head = tail = newNode;
    } else {
        tail->next = newNode;
        tail = tail->next;
    }
    length++;
}

template <typename T>
template <class Predicate>
bool LinkedList<T>::RemoveFirst(Predicate matches) {
    Node* previous = nullptr;
    Node* current = head;
    while (current != nullptr) {
        if (matches(current->data)) {
            if (previous) previous->next = current->next;
            else head = current->next;
            if (current == tail) tail = previous;
            delete current;
            --length;
            return true;
        }
        previous = current;
        current = current->next;
    }
    return false;
}
