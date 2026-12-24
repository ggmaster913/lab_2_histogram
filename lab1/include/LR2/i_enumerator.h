#ifndef LABA2_IENUMERATE_H
#define LABA2_IENUMERATE_H

// обходить элементы последовательности, не зная как она устроена внутри
template<class T>
class IEnumerator {

public:
    // Позволяем завершить обход и удалить перечислитель через базовый указатель.
    virtual ~IEnumerator() = default;

    // Проверяем, можно ли ещё раз вызвать next.
    virtual bool has_more_elements() = 0;

    // Возвращаем текущий элемент и переходим к следующему.
    virtual const T& next() = 0;

};

#endif //LABA2_IENUMERATE_H
