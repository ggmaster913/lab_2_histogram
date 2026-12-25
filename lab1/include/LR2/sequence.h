#ifndef LABA2_SEQUENCE_H
#define LABA2_SEQUENCE_H

#include "i_enumerable.h"
#include <stdexcept>
#include "option.h"

template <class T>
class Sequence : public IEnumerable<T> {

public:

    // При удалении через базовый указатель освобождаем данные наследника.
    virtual ~Sequence() = default;

    // Получаем перечислитель для последовательного чтения.
    virtual IEnumerator<T>* get_enumerator() const override = 0;

    // Выбираем объект, к которому будут применены изменения.
    virtual Sequence<T>* instance() = 0;
    // Создаём пустой контейнер того же типа для нового результата.
    virtual Sequence<T>* create_empty_sequence() const = 0;

    // Читаем первый элемент непустой последовательности.
    virtual const T& get_first() const = 0;
    // Читаем последний элемент непустой последовательности.
    virtual const T& get_last() const = 0;
    // Читаем элемент по индексу, начиная с нуля.
    virtual const T& get(int index) const = 0;

    // Узнаём число элементов.
    virtual int get_length() const = 0;
    // Проверяем, равна ли длина нулю.
    bool is_empty() const { return get_length() == 0; }

    // Возвращаем первый элемент или пустой Option.
    Option<T> try_get_first() const;
    // Возвращаем последний элемент или пустой Option.
    Option<T> try_get_last() const;
    // При недопустимом индексе возвращаем пустой Option.
    Option<T> try_get(int index) const;

    // Добавляем значение в конец последовательности.
    Sequence<T>* append(const T& item);
    // Добавляем значение в начало последовательности.
    Sequence<T>* prepend(const T& item);
    // Вставляем значение в выбранную позицию.
    Sequence<T>* insert_at(const T& item, int index);
    // Удаляем элемент с заданным индексом.
    Sequence<T>* remove_at(int index);
    // Заменяем элемент, сохраняя длину.
    Sequence<T>* set(const T& item, int index);

    // Копируем часть последовательности, включая оба крайних индекса.
    Sequence<T>* get_sub_sequence(int startIndex, int endIndex) const;
    // Собираем новую последовательность из двух исходных.
    Sequence<T>* concat(const Sequence<T> &list) const;

    // Применяем функцию ко всем элементам и собираем результаты.
    Sequence<T>* map(T(*func)(const T&)) const;
    // Отбираем значения, удовлетворяющие условию.
    Sequence<T>* where(bool(*pred)(const T&)) const;
    // Получаем один итог, начиная с init_value.
    T reduce(T(*func)(const T&, const T&), const T& init_value) const;

    // Даём доступ к элементу через квадратные скобки.
    const T& operator[](int index) const;
    // Сравниваем содержимое с учётом порядка элементов.
    bool operator==(const Sequence<T> &other) const;
    // Соединяем последовательности оператором сложения.
    Sequence<T>* operator+(const Sequence<T> &other) const;

protected:

    // Реализация добавления в конец зависит от хранилища.
    virtual void append_internal(const T& item) = 0;
    // Вставляем в начало выбранного контейнера.
    virtual void prepend_internal(const T& item) = 0;
    // Вставляем в уже проверенную позицию.
    virtual void insert_at_internal(const T& item, int index) = 0;
    // Удаляем по уже проверенному индексу.
    virtual void remove_at_internal(int index) = 0;
    // Записываем новое значение в существующую позицию.
    virtual void set_internal(const T& item, int index) = 0;

};

// Выбираем объект через instance и добавляем элемент в его конец.
template<class T>
Sequence<T>* Sequence<T>::append(const T &item) {
    Sequence<T> *inst = instance();
    inst->append_internal(item);
    return inst;
}

// Поручаем конкретному контейнеру вставку перед первым элементом.
template<class T>
Sequence<T>* Sequence<T>::prepend(const T& item) {
    Sequence<T> *inst = instance();
    inst->prepend_internal(item);
    return inst;
}

// Разрешаем индекс, равный длине, для вставки в конец.
template<class T>
Sequence<T>* Sequence<T>::insert_at(const T& item, int index) {
    if (index < 0 || index > get_length())
        throw std::out_of_range("Index out of range");

    Sequence<T> *inst = instance();
    inst->insert_at_internal(item, index);
    return inst;
}

// Проверяем существование элемента перед удалением.
template<class T>
Sequence<T>* Sequence<T>::remove_at(int index) {
    if (index < 0 || index >= get_length())
        throw std::out_of_range("Index out of range");

    Sequence<T>* inst = instance();
    inst->remove_at_internal(index);
    return inst;
}

// Проверяем индекс перед заменой значения.
template<class T>
Sequence<T>* Sequence<T>::set(const T& item, int index) {
    if (index < 0 || index >= get_length())
        throw std::out_of_range("Index out of range");

    Sequence<T>* inst = instance();
    inst->set_internal(item, index);
    return inst;
}

// По очереди обходим оба источника и копируем элементы в новый контейнер.
template<class T>
Sequence<T>* Sequence<T>::concat(const Sequence<T> &list) const {
    Sequence<T> *result = this->create_empty_sequence();

    IEnumerator<T>* it1 = this->get_enumerator();
    while (it1->has_more_elements())
        result->append_internal(it1->next());
    delete it1;

    IEnumerator<T>* it2 = list.get_enumerator();
    while (it2->has_more_elements())
        result->append_internal(it2->next());
    delete it2;

    return result;
}

// Пропускаем начало до startIndex и копируем элементы по endIndex включительно.
template<class T>
Sequence<T>* Sequence<T>::get_sub_sequence(int startIndex, int endIndex) const {
    int length = this->get_length();

    if (startIndex < 0 || startIndex >= length || endIndex < 0 || endIndex >= length || startIndex > endIndex)
        throw std::out_of_range("Index out of range");

    Sequence<T> *subSequence = this->create_empty_sequence();

    IEnumerator<T>* it = this->get_enumerator();
    int index = 0;

    while (it->has_more_elements() && index <= endIndex) {
        const T& value = it->next();

        if (index >= startIndex)
            subSequence->append_internal(value);

        index++;
    }

    delete it;
    return subSequence;
}

// Сохраняем результат вызова функции для каждого элемента в исходном порядке.
template<class T>
Sequence<T>* Sequence<T>::map(T (*func)(const T&)) const {
    Sequence<T> *result = this->create_empty_sequence();

    IEnumerator<T>* it = this->get_enumerator();
    while (it->has_more_elements())
        result->append_internal(func(it->next()));

    delete it;
    return result;
}

// Добавляем в результат только те значения, для которых условие истинно.
template<class T>
Sequence<T>* Sequence<T>::where(bool (*pred)(const T&)) const {
    Sequence<T> *result = this->create_empty_sequence();

    IEnumerator<T>* it = this->get_enumerator();
    while (it->has_more_elements()) {
        const T& value = it->next();
        if (pred(value))
            result->append_internal(value);
    }

    delete it;
    return result;
}

// На каждом шаге объединяем накопленный итог со следующим элементом.
template<class T>
T Sequence<T>::reduce(T (*func)(const T&, const T&), const T& init_value) const {
    T value = init_value;

    IEnumerator<T>* it = this->get_enumerator();
    while (it->has_more_elements())
        value = func(value, it->next());

    delete it;
    return value;
}

// Повторно используем проверку индекса из get.
template<class T>
const T& Sequence<T>::operator[](int index) const {
    return this->get(index);
}

// Сначала сверяем длины, затем попарно сравниваем элементы до первого различия.
template<class T>
bool Sequence<T>::operator==(const Sequence<T> &other) const {
    if (this == &other)
        return true;

    if (this->get_length() != other.get_length())
        return false;

    IEnumerator<T>* it1 = this->get_enumerator();
    IEnumerator<T>* it2 = other.get_enumerator();

    bool equal = true;
    while (it1->has_more_elements() && it2->has_more_elements()) {
        if (!(it1->next() == it2->next())) {   // требуем от T только operator==
            equal = false;
            break;
        }
    }

    delete it1;
    delete it2;
    return equal;
}

// Возвращаем результат concat, сохраняя обе исходные последовательности.
template<class T>
Sequence<T> *Sequence<T>::operator+(const Sequence<T> &other) const {
    return this->concat(other);
}

// Пустая последовательность даёт пустой Option.
template<class T>
Option<T> Sequence<T>::try_get_first() const {
    if (this->get_length() == 0)
        return Option<T>();

    return Option<T>(this->get_first());
}

// Проверяем длину до обращения к последнему элементу.
template<class T>
Option<T> Sequence<T>::try_get_last() const {
    if (this->get_length() == 0)
        return Option<T>();

    return Option<T>(this->get_last());
}

// Проверяем обе границы индекса, чтобы отсутствие элемента можно было обработать без исключения.
template<class T>
Option<T> Sequence<T>::try_get(int index) const {
    if (index < 0 || index >= this->get_length())
        return Option<T>();

    return Option<T>(this->get(index));
}

#endif //LABA2_SEQUENCE_H
