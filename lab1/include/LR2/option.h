#ifndef LABA2_OPTION_H
#define LABA2_OPTION_H

#include <stdexcept>

template <class T>
class Option {

public:
    // Обозначаем отсутствие результата, например при выходе за границы.
    Option() : has_value_(false), value_() {}
    // Храним копию найденного значения.
    Option(const T& val) : has_value_(true), value_(val) {}

    // Проверяем наличие значения перед вызовом get_value.
    bool has_value() const { return has_value_; }

    // Возвращаем сохранённое значение. Для пустого результата выбрасываем исключение.
    const T& get_value() const {
        if (!has_value_)
            throw std::runtime_error("Option value is required");

        return value_;
    }

private:
    bool has_value_;
    T value_; // не const, так как это хранилище
};

#endif //LABA2_OPTION_H
