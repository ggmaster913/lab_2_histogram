#ifndef LABA2_MUTABLEARRAYSEQUENCE_H
#define LABA2_MUTABLEARRAYSEQUENCE_H

#include "arraySequence.h"

template<class T>
class MutableArraySequence : public ArraySequence<T> {

public:

    // Копируем данные из обычного массива.
    MutableArraySequence(const T *items, int count);
    // Создаём пустую изменяемую последовательность.
    MutableArraySequence();
    // Создаём независимую копию последовательности.
    MutableArraySequence(const MutableArraySequence &other);
    // Присваивание использует копирование массива из базового класса.
    MutableArraySequence& operator=(const MutableArraySequence &other) = default;

    // Выбираем текущий объект для внесения изменений.
    Sequence<T>* instance() override;
    // Выделяем новую последовательность того же типа для отдельного результата.
    Sequence<T>* create_empty_sequence() const override;
};

// Базовый класс создаёт массив нулевой длины.
template<class T>
MutableArraySequence<T>::MutableArraySequence()
    : ArraySequence<T>() {}

// При загрузке примера переносим исходные записи в собственный массив.
template<class T>
MutableArraySequence<T>::MutableArraySequence(const T *items, int count)
    : ArraySequence<T>(items, count) {}

// Поручаем базовому классу скопировать данные.
template<class T>
MutableArraySequence<T>::MutableArraySequence(const MutableArraySequence<T> &other)
    : ArraySequence<T>(other) {}

// Возвращаем this, поэтому append и другие операции изменяют саму последовательность.
template<class T>
Sequence<T>* MutableArraySequence<T>::instance() {
    return this;
}

// Возвращаем пустой контейнер для map, where и других операций с новым результатом.
template<class T>
Sequence<T>* MutableArraySequence<T>::create_empty_sequence() const {
    return new MutableArraySequence<T>();
}
#endif //LABA2_MUTABLEARRAYSEQUENCE_H
