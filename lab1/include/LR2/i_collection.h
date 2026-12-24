#pragma once

#include "i_enumerable.h"

// Базовый интерфейс коллекции (контейнера элементов)
template<class T>
class ICollection : public IEnumerable<T> {
public:
    // Разрешаем корректно удалять коллекцию через указатель на базовый класс.
    virtual ~ICollection() = default;

    // Возвращаем количество элементов коллекции.
    virtual int get_count() const = 0;
    // Возвращаем true, если в коллекции нет элементов.
    virtual bool is_empty() const = 0;
    // Ищем элемент по значению.
    virtual bool contains(const T& item) const = 0;
    // Удаляем все элементы, оставляя коллекцию пригодной для повторного заполнения.
    virtual void clear() = 0;
};
