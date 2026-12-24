#pragma once

#include <stdexcept>

// Проверяем исходные данные и добавляем элементы по порядку.
template <typename T>
LinkedList<T>::LinkedList(const T* items, int count) : LinkedList() {
    if ((items == nullptr && count > 0) || count < 0) throw std::invalid_argument("неправильные данные");
    for (int i = 0; i < count; ++i) Append(items[i]);
}

// У пустой цепочки нет ни первого, ни последнего узла.
template <typename T>
LinkedList<T>::LinkedList() : head(nullptr), tail(nullptr), length(0) {}

// Копируем значения по одному, чтобы у каждого списка были свои узлы.
template <typename T>
LinkedList<T>::LinkedList(const LinkedList<T>& list) : LinkedList() {
    for (const T& item : list) Append(item);
}

// Перед удалением узла запоминаем адрес следующего, чтобы не потерять остаток списка.
template <typename T>
LinkedList<T>::~LinkedList() {
    while (head != nullptr) {
        Node* next = head->next;
        delete head;
        head = next;
    }
}

// Меняемся узлами с временной копией. При выходе она освободит старые узлы.
template <typename T>
LinkedList<T>& LinkedList<T>::operator=(const LinkedList<T>& other) {
    if (this == &other) return *this;
    LinkedList copy(other);
    std::swap(head, copy.head);
    std::swap(tail, copy.tail);
    std::swap(length, copy.length);
    return *this;
}

// Возвращаем данные головы. Для пустого списка сообщаем об ошибке.
template <typename T>
const T& LinkedList<T>::GetFirst() const {
    if (head == nullptr) throw std::out_of_range("список пуст");
    return head->data;
}

// Указатель tail позволяет читать последний элемент без обхода цепочки.
template <typename T>
const T& LinkedList<T>::GetLast() const {
    if (tail == nullptr) throw std::out_of_range("список пуст");
    return tail->data;
}

// Используем длину, которую обновляют Append и RemoveFirst.
template <typename T>
int LinkedList<T>::GetLength() const {
    return length;
}

// Первый узел становится сразу головой и хвостом. Остальные присоединяем через tail.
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

// Ищем до первого совпадения. Связываем соседей и при необходимости обновляем head или tail.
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
