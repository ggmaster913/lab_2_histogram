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

    void ensure_capacity(int required);

public:
    // constructors - способы создания массива
    DynamicArray(const T *items, int count);
    DynamicArray() : DynamicArray(0) {}
    explicit DynamicArray(int size);
    DynamicArray(std::initializer_list<T> items)
        : DynamicArray(items.begin(), static_cast<int>(items.size())) {}
    DynamicArray(const DynamicArray<T>& dynamicArray);

    // оператор присваивания (правило трёх: без него копирование = двойное delete[])
    DynamicArray<T>& operator=(const DynamicArray<T>& other);

    // destructor
    ~DynamicArray();

    // Decomposition
    const T& get(int index) const;
    int get_size() const;
    int get_capacity() const;

    // operations
    void set(const T& value, int index);
    void resize(int newSize);
    void reserve(int newCapacity);
    void append(T value);
    void swap(DynamicArray& other) noexcept;

    // Как в DynamicArray из второго семестра, доступ по индексу проверяет границы.
    T& operator[](int index) {
        if (index < 0 || index >= size) throw std::out_of_range("Index out of range");
        return data[index];
    }
    const T& operator[](int index) const { return get(index); }

    T* begin() { return data; }
    T* end() { return data + size; }
    const T* begin() const { return data; }
    const T* end() const { return data + size; }

    bool operator==(const DynamicArray& other) const {
        return size == other.size && std::equal(begin(), end(), other.begin());
    }

    // итератор
    // ВНИМАНИЕ: становится недействительным после resize (массив переезжает)
    class ArrayEnumerator : public IEnumerator<T> {

    public:
        ArrayEnumerator(const DynamicArray<T> *arr)
            : current(arr->data), // указатель на первый элемент
              end(arr->data + arr->get_size()) {} // указатель на конец

        bool has_more_elements() override {
            return current != end;
        }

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

template<class T>
DynamicArray<T>::DynamicArray(const T *items, int count) : DynamicArray(count) {
    if (count > 0 && !items) throw std::invalid_argument("Null source array");
    for (int i = 0; i < count; i++) data[i] = items[i];
}

template<class T>
DynamicArray<T>::DynamicArray(int size) {
    if (size < 0)
        throw std::invalid_argument("Size cannot be negative");

    this->size = size;
    capacity = (size > 0) ? size : 1;
    data = new T[capacity]();
}

template<class T>
DynamicArray<T>::DynamicArray(const DynamicArray<T>& other) : DynamicArray(other.capacity) {
    size = other.size;
    for (int i = 0; i < size; ++i) data[i] = other.data[i];
}

template<class T>
void DynamicArray<T>::swap(DynamicArray& other) noexcept {
    std::swap(data, other.data);
    std::swap(size, other.size);
    std::swap(capacity, other.capacity);
}

template<class T>
DynamicArray<T>& DynamicArray<T>::operator=(const DynamicArray<T>& other) {
    if (this != &other) {
        DynamicArray copy(other);
        swap(copy);
    }
    return *this;
}

template<class T>
DynamicArray<T>::~DynamicArray() {
    delete[] data;
}

template<class T>
const T& DynamicArray<T>::get(int index) const {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    return data[index];
}

template<class T>
int DynamicArray<T>::get_size() const {
    return size;
}

template<class T>
int DynamicArray<T>::get_capacity() const {
    return capacity;
}

template<class T>
void DynamicArray<T>::set(const T& value, int index) {
    if (index < 0 || index >= size)
        throw std::out_of_range("Index out of range");
    data[index] = value;
}

template<class T>
void DynamicArray<T>::reserve(int newCapacity) {
    if (newCapacity < 0) throw std::invalid_argument("Negative capacity");
    if (newCapacity <= capacity) return;

    DynamicArray larger(newCapacity);
    for (int i = 0; i < size; ++i) larger.data[i] = data[i];
    larger.size = size;
    swap(larger);
}

template<class T>
void DynamicArray<T>::ensure_capacity(int required) {
    if (required <= capacity) return;
    int limit = std::numeric_limits<int>::max();
    int doubled = capacity <= limit / 2 ? capacity * 2 : limit;
    reserve(std::max(doubled, required));
}

template<class T>
void DynamicArray<T>::resize(int newSize) {
    if (newSize < 0) throw std::invalid_argument("Size cannot be negative");
    ensure_capacity(newSize);
    // Освобождаем содержимое убранных элементов, сохраняя место в массиве.
    for (int i = newSize; i < size; ++i) data[i] = T{};
    size = newSize;
}

template<class T>
void DynamicArray<T>::append(T value) {
    // Копия value остаётся действительной даже при append(arr[0]) с расширением.
    if (size == std::numeric_limits<int>::max()) throw std::length_error("Array is full");
    ensure_capacity(size + 1);
    data[size] = value;
    ++size;
}

#endif //LABA2_DYNAMICARRAY_H
