#ifndef LABA2_IENUMERABLE_H
#define LABA2_IENUMERABLE_H

#include "i_enumerator.h"

// Общий интерфейс для коллекций с последовательным обходом.
template<class T>
class IEnumerable {

public:
    // При удалении через интерфейс освобождаем ресурсы конкретного контейнера.
    virtual ~IEnumerable() = default;

    // Создаём объект для обхода. Вызывающий код удаляет его после использования.
    virtual IEnumerator<T>* get_enumerator() const = 0;

};

#endif //LABA2_IENUMERABLE_H
