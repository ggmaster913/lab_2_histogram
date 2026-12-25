#pragma once

#include <stdexcept>
#include <optional>

// Общие операции словаря. Гистограмма работает с ними одинаково для дерева и таблицы.
template<class Key, class Value>
class IDictionary {
public:
    // При удалении через указатель на словарь вызывается и деструктор наследника.
    virtual ~IDictionary() = default;

    // Число разных ключей. В гистограмме учитываются и группы с нулевой частотой.
    virtual int GetCount() const = 0;
    // Для таблицы возвращаем число бакетов, для дерева — предел счётчика узлов.
    virtual int GetCapacity() const = 0;
    // FIXED Необязательная диагностика для показа бакета в учебном интерфейсе.
    virtual std::optional<int> GetBucket(const Key&) const { return std::nullopt; }
    // Создаём запись. Повторно добавить тот же ключ нельзя.
    virtual void Add(const Key& key, const Value& value) = 0;
    // Удаляем пару по ключу. Если ключа нет, сообщаем об ошибке.
    virtual void Remove(const Key& key) = 0;
    // Удаляем все записи перед новым подсчётом.
    virtual void Clear() = 0;

    // Возвращаем адрес значения или nullptr. После изменения структуры ищем ключ заново.
    virtual Value* TryGet(const Key& key) = 0;
    // Вариант для константного словаря даёт доступ только для чтения.
    virtual const Value* TryGet(const Key& key) const = 0;

    // Проверяем наличие ключа без копирования значения.
    bool ContainsKey(const Key& key) const {
        return TryGet(key) != nullptr;
    }

    // Читаем значение по ссылке. При отсутствии ключа выбрасываем исключение.
    const Value& Get(const Key& key) const {
        const Value* value = TryGet(key);
        if (!value) {
            throw std::out_of_range("Ключ не найден");
        }
        return *value;
    }

    // Получаем изменяемую ссылку, чтобы обновить статистику прямо в словаре.
    Value& At(const Key& key) {
        Value* value = TryGet(key);
        if (!value) {
            throw std::out_of_range("Ключ не найден");
        }
        return *value;
    }
};
