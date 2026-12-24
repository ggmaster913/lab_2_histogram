#ifndef LABA2_ARRAYSEQUENCE_H
#define LABA2_ARRAYSEQUENCE_H

#include "dynamicArray.h"
#include "sequence.h"

template <class T>
class ArraySequence : public Sequence<T> {

public:

    // Заполняем последовательность копиями элементов массива.
    ArraySequence(const T *items, int count);
    // Начинаем с последовательности нулевой длины.
    ArraySequence();
    // Копируем содержимое в отдельный динамический массив.
    ArraySequence(const ArraySequence<T> &arraySequence);

    // При присваивании заменяем прежние данные копией.
    ArraySequence<T>& operator=(const ArraySequence<T> &other);

    // Освобождаем внутренний массив при удалении последовательности.
    ~ArraySequence() override;

    // Создаём перечислитель для чтения элементов по порядку.
    IEnumerator<T> *get_enumerator() const override;

    // Получаем первый элемент непустой последовательности.
    const T& get_first() const override;
    // Получаем последний элемент непустой последовательности.
    const T& get_last() const override;
    // Читаем элемент по индексу с проверкой границ.
    const T& get(int index) const override;

    // Возвращаем число доступных элементов.
    int get_length() const override;
    // Узнаём, сколько мест выделено во внутреннем массиве.
    int get_capacity() const;

protected:
    // Добавляем значение в конец массива.
    void append_internal(const T& item) override;
    // Освобождаем место в начале и вставляем значение.
    void prepend_internal(const T& item) override;
    // Сдвигаем элементы для вставки в указанную позицию.
    void insert_at_internal(const T& item, int index) override;
    // Закрываем промежуток после удаления сдвигом элементов.
    void remove_at_internal(int index) override;
    // Заменяем значение без изменения длины.
    void set_internal(const T& item, int index) override;

private:
    DynamicArray<T> *items;

};


/*============ КОНСТРУКТОРЫ ============*/
// Передаём исходные данные конструктору динамического массива.
template<class T>
ArraySequence<T>::ArraySequence(const T *items, int count) {
    this->items = new DynamicArray<T>(items, count);
}

// Даже у пустой последовательности есть свой объект массива.
template<class T>
ArraySequence<T>::ArraySequence() {
    items = new DynamicArray<T>(0);
}

// Копируем сами элементы, чтобы две последовательности владели разной памятью.
template<class T>
ArraySequence<T>::ArraySequence(const ArraySequence& arraySequence)
    : Sequence<T>() {
    items = new DynamicArray<T>(*arraySequence.items);
}

// Сначала выделяем память для копии. Если это не удалось, исходные данные целы.
template<class T>
ArraySequence<T>& ArraySequence<T>::operator=(const ArraySequence<T> &other) {
    if (this != &other) {
        DynamicArray<T> *copy = new DynamicArray<T>(*other.items);
        delete items;
        items = copy;
    }
    return *this;
}

/*============ ДЕСТРУКТОР ============ */
// Деструктор DynamicArray сам освободит память элементов.
template<class T>
ArraySequence<T>::~ArraySequence() {
    delete items;
}

/*============ Итератор ============ */
// Используем перечислитель внутреннего массива. После обхода его нужно удалить.
template<class T>
IEnumerator<T>* ArraySequence<T>::get_enumerator() const {
    return new typename DynamicArray<T>::ArrayEnumerator(this->items);
}

/*============ ГЕТТЕРЫ ============ */

// Проверяем, что позиция 0 существует.
template<class T>
const T& ArraySequence<T>::get_first() const {
    if (items->get_size() == 0)
        throw std::out_of_range("Sequence is empty");
    return items->get(0);
}

// Последний допустимый индекс на единицу меньше длины.
template<class T>
const T& ArraySequence<T>::get_last() const {
    if (items->get_size() == 0)
        throw std::out_of_range("Sequence is empty");
    return items->get(items->get_size() - 1);
}

// Отклоняем индексы за границами, затем возвращаем ссылку для чтения.
template<class T>
const T& ArraySequence<T>::get(int index) const {
    if (index < 0 || index >= items->get_size())
        throw std::out_of_range("Index out of range");
    return items->get(index);
}

// Длина последовательности совпадает с текущим размером массива.
template<class T>
int ArraySequence<T>::get_length() const {
    return items->get_size();
}

// В ёмкость входит и свободное место для будущих вставок.
template<class T>
int ArraySequence<T>::get_capacity() const {
    return items->get_capacity();
}

/*============ ОПЕРАЦИИ ============ */

// Запоминаем прежнюю длину как индекс для нового элемента.
template<class T>
void ArraySequence<T>::append_internal(const T& item) {
    int index_free = this->items->get_size();
    T value = item;   // item может ссылаться внутрь этого же массива

    this->items->resize(index_free + 1);
    this->items->set(value, index_free);
}

// Вставка в начало соответствует индексу 0.
template<class T>
void ArraySequence<T>::prepend_internal(const T& item) {
    insert_at_internal(item, 0);
}

// Сдвигаем элементы с конца, чтобы не затереть ещё не перенесённые значения.
template<class T>
void ArraySequence<T>::insert_at_internal(const T& item, int index) {
    int size = this->items->get_size();

    if (index < 0 || index > size)
        throw std::out_of_range("Index out of range");

    // копия на случай, если item ссылается на элемент этого же массива
    // (после resize ссылка станет висячей)
    T value = item;

    this->items->resize(size + 1);

    for (int i = size; i > index; i--)
        this->items->set(this->items->get(i - 1), i);

    this->items->set(value, index);
}

// Переносим следующие элементы на одну позицию влево и уменьшаем длину.
template<class T>
void ArraySequence<T>::remove_at_internal(int index) {
    int size = this->items->get_size();

    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");

    for (int i = index; i < size - 1; i++)
        this->items->set(this->items->get(i + 1), i);

    this->items->resize(size - 1);
}

// Передаём замену внутреннему массиву, который проверит индекс.
template<class T>
void ArraySequence<T>::set_internal(const T& item, int index) {
    this->items->set(item, index);   // DynamicArray сам проверяет границы
}

#endif //LABA2_ARRAYSEQUENCE_H
