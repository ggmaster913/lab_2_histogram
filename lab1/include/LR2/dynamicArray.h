#ifndef LABA2_DYNAMICARRAY_H
#define LABA2_DYNAMICARRAY_H

#include <algorithm>
#include <initializer_list>
#include <limits>
#include <stdexcept>
#include <utility>
#include "i_enumerator.h"

template <class T>
class DynamicArray {
private:
    T *data;
    int size;
    int capacity;

    // При нехватке места увеличиваем запас памяти под элементы.
    void ensure_capacity(int required);

public:
    // Копируем count элементов из переданного массива.
    DynamicArray(const T *items, int count);
    // Создаём массив с нулевой длиной.
    DynamicArray() : DynamicArray(0) {}
    // Создаём size элементов со значениями по умолчанию.
    explicit DynamicArray(int size);
    // Разрешаем задавать элементы в фигурных скобках.
    DynamicArray(std::initializer_list<T> items)
        : DynamicArray(items.begin(), static_cast<int>(items.size())) {}
    // Копируем содержимое в отдельную область памяти.
    DynamicArray(const DynamicArray<T>& dynamicArray);

    // При присваивании каждый массив сохраняет собственную память.
    DynamicArray<T>& operator=(const DynamicArray<T>& other);

    // Освобождаем массив вместе с его элементами.
    ~DynamicArray();

    // Возвращаем ссылку для чтения с проверкой индекса.
    const T& get(int index) const;
    // Число элементов, к которым можно обратиться по индексу.
    int get_size() const;
    // Число выделенных мест, включая запас для роста.
    int get_capacity() const;

    // Заменяем значение в существующей позиции.
    void set(const T& value, int index);
    // Меняем количество доступных элементов.
    void resize(int newSize);
    // Заранее выделяем место, сохраняя текущую длину.
    void reserve(int newCapacity);
    // Добавляем элемент после последнего занятого места.
    void append(T value);
    // Обмениваемся данными за O(1) без копирования элементов.
    void swap(DynamicArray& other) noexcept;

    // Как в DynamicArray из второго семестра, доступ по индексу проверяет границы.
    T& operator[](int index) {
        if (index < 0 || index >= size) throw std::out_of_range("Index out of range");
        return data[index];
    }
    // Константная версия разрешает только чтение по индексу.
    const T& operator[](int index) const { return get(index); }

    // Возвращаем адрес начала для обхода массива.
    T* begin() { return data; }
    // Обозначаем конец обхода сразу за последним элементом.
    T* end() { return data + size; }
    // Начинаем обход без права менять элементы.
    const T* begin() const { return data; }
    // Ограничиваем чтение текущей длиной массива.
    const T* end() const { return data + size; }

    // Сравниваем длины, затем элементы в порядке их следования.
    bool operator==(const DynamicArray& other) const {
        return size == other.size && std::equal(begin(), end(), other.begin());
    }

    // Перечислитель хранит адреса внутри массива.
    // После изменения длины или переноса данных нужно начать обход заново.
    class ArrayEnumerator : public IEnumerator<T> {

    public:
        // Запоминаем начало и границу обхода на момент создания.
        ArrayEnumerator(const DynamicArray<T> *arr)
            : current(arr->data), // указатель на первый элемент
              end(arr->data + arr->get_size()) {} // указатель на конец

        // Проверяем, остались ли непрочитанные элементы.
        bool has_more_elements() override {
            return current != end;
        }

        // Возвращаем текущее значение и передвигаем указатель на одну позицию.
        const T& next() override {
            if (!has_more_elements())
                throw std::out_of_range("ArrayEnumerator::next");

            return *current++; // разыменовали и сдвинулись
        }

    private:
        const T* current;
        const T* end;
    };

};

// Выделяем память под копию и проверяем, что у непустого источника есть данные.
template<class T>
DynamicArray<T>::DynamicArray(const T *items, int count) : DynamicArray(count) {
    if (count > 0 && !items) throw std::invalid_argument("Null source array");
    for (int i = 0; i < count; i++) data[i] = items[i];
}

// Даже пустому массиву выделяем одно место для первой вставки.
template<class T>
DynamicArray<T>::DynamicArray(int size) {
    if (size < 0)
        throw std::invalid_argument("Size cannot be negative");

    this->size = size;
    capacity = (size > 0) ? size : 1;
    data = new T[capacity]();
}

// Сохраняем запас места исходного массива, копируя только используемые элементы.
template<class T>
DynamicArray<T>::DynamicArray(const DynamicArray<T>& other) : DynamicArray(other.capacity) {
    size = other.size;
    for (int i = 0; i < size; ++i) data[i] = other.data[i];
}

// Меняем указатели и размеры. Так при рехешировании заменяется весь массив бакетов.
template<class T>
void DynamicArray<T>::swap(DynamicArray& other) noexcept {
    std::swap(data, other.data);
    std::swap(size, other.size);
    std::swap(capacity, other.capacity);
}

// Сначала создаём копию, затем передаём ей прежнюю память для освобождения.
template<class T>
DynamicArray<T>& DynamicArray<T>::operator=(const DynamicArray<T>& other) {
    if (this != &other) {
        DynamicArray copy(other);
        swap(copy);
    }
    return *this;
}

// Удаляем выделенный блок. Для массива бакетов это также освобождает списки.
template<class T>
DynamicArray<T>::~DynamicArray() {
    delete[] data;
}

// Перед чтением проверяем, что индекс лежит в пределах текущей длины.
template<class T>
const T& DynamicArray<T>::get(int index) const {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    return data[index];
}

// Длина хранится отдельно и доступна за O(1).
template<class T>
int DynamicArray<T>::get_size() const {
    return size;
}

// Возвращаем ёмкость, до которой массив может расти без нового выделения памяти.
template<class T>
int DynamicArray<T>::get_capacity() const {
    return capacity;
}

// Проверяем индекс и записываем значение в уже существующую ячейку.
template<class T>
void DynamicArray<T>::set(const T& value, int index) {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    data[index] = value;
}

// Если запрошено больше места, переносим элементы в новый блок, сохраняя длину.
template<class T>
void DynamicArray<T>::reserve(int newCapacity) {
    if (newCapacity < 0) throw std::invalid_argument("Negative capacity");
    if (newCapacity <= capacity) return;

    DynamicArray larger(newCapacity);
    for (int i = 0; i < size; ++i) larger.data[i] = data[i];
    larger.size = size;
    swap(larger);
}

// Обычно удваиваем ёмкость, чтобы не копировать массив при каждом добавлении.
template<class T>
void DynamicArray<T>::ensure_capacity(int required) {
    if (required <= capacity) return;
    int limit = std::numeric_limits<int>::max();
    int doubled = capacity <= limit / 2 ? capacity * 2 : limit;
    reserve(std::max(doubled, required));
}

// При росте обеспечиваем место, при уменьшении очищаем лишние элементы.
template<class T>
void DynamicArray<T>::resize(int newSize) {
    if (newSize < 0) throw std::invalid_argument("Size cannot be negative");
    ensure_capacity(newSize);
    // Освобождаем содержимое убранных элементов, сохраняя место в массиве.
    for (int i = newSize; i < size; ++i) data[i] = T{};
    size = newSize;
}

// Проверяем, можно ли увеличить длину, затем записываем элемент в конец.
template<class T>
void DynamicArray<T>::append(T value) {
    // Копия value остаётся действительной даже при append(arr[0]) с расширением.
    if (size == std::numeric_limits<int>::max()) throw std::length_error("Array is full");
    ensure_capacity(size + 1);
    data[size] = value;
    ++size;
}

#endif //LABA2_DYNAMICARRAY_H
