#pragma once

// Общий договор для двух словарей. Методы с = 0 реализуют наследники.
template<class Key, class Value>
class IDictionary {
public:
    virtual ~IDictionary() = default;

    virtual int GetCount() const = 0;
    virtual int GetCapacity() const = 0;
    virtual bool ContainsKey(const Key& key) const = 0;
    virtual void Add(const Key& key, const Value& value) = 0;
    virtual void Remove(const Key& key) = 0;
    virtual void Clear() = 0;

    // At даёт ссылку на счётчик для изменения. Get возвращает копию.
    virtual Value& At(const Key& key) = 0;

    Value Get(const Key& key) {
        return At(key);
    }
};
