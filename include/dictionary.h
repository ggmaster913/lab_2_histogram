#pragma once

#include <stdexcept>

template<class Key, class Value>
class IDictionary {
public:
    virtual ~IDictionary() = default;

    virtual int GetCount() const = 0;
    virtual int GetCapacity() const = 0;
    virtual void Add(const Key& key, const Value& value) = 0;
    virtual void Remove(const Key& key) = 0;
    virtual void Clear() = 0;

    // Нет ключа — nullptr. Указатель используем только до изменения структуры.
    virtual Value* TryGet(const Key& key) = 0;
    virtual const Value* TryGet(const Key& key) const = 0;

    bool ContainsKey(const Key& key) const {
        return TryGet(key) != nullptr;
    }

    const Value& Get(const Key& key) const {
        const Value* value = TryGet(key);
        if (!value) {
            throw std::out_of_range("Ключ не найден");
        }
        return *value;
    }

    Value& At(const Key& key) {
        Value* value = TryGet(key);
        if (!value) {
            throw std::out_of_range("Ключ не найден");
        }
        return *value;
    }
};
