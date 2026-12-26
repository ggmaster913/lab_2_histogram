#include "histogram_rules.h"

#include <algorithm>
#include <string_view>
#include <stdexcept>

// У числовой группы ключом служит её начало. Код положителен даже для нуля.
std::size_t IntervalHash(const int& first) {
    return static_cast<std::size_t>(first) + 1;
}

// Складываем количества и суммы, выбираем меньший минимум и больший максимум.
void Stats::Merge(const Stats& other) {
    if (other.count == 0) return;
    // Первое значение задаёт оба края, иначе ноль пустой группы исказил бы минимум.
    if (count == 0) {
        *this = other;
        return;
    }
    count += other.count;
    sum += other.sum;
    minimum = std::min(minimum, other.minimum);
    maximum = std::max(maximum, other.maximum);
}

// Делим сумму на число участников с дробной частью. У пустой группы среднего нет.
double Stats::Average() const {
    if (count == 0) throw std::domain_error("У пустой группы нет среднего");
    return static_cast<double>(sum) / count;
}

// Одно наблюдение даёт частоту 1, сумму, минимум и максимум.
bool NumericRule::Map(const Participant& person, Observation<int, Stats>& pair) const {
    int value = settings.ValueOf(person);
    int number = settings.GroupNumber(value);
    if (number < 0) return false;
    pair = {settings.First(number), {1, value, value, value}};
    return true;
}

// В отдельном списке фамилий ключ совпадает со строкой.
std::string BySurname(const std::string& name) {
    return name;
}

// FIXED Русские буквы в UTF-8 занимают два байта. Сравниваем по алфавиту без системной локали.
static constexpr std::string_view upper = "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ";
static constexpr std::string_view lower = "абвгдеёжзийклмнопрстуфхцчшщъыьэюя";

static std::size_t LetterPosition(std::string_view text) {
    if (text.size() < 2) return std::string_view::npos;
    const auto first = text.substr(0, 2);
    auto pos = upper.find(first);
    if (pos == std::string_view::npos) pos = lower.find(first);
    return pos % 2 == 0 ? pos : std::string_view::npos;
}

static int NextWeight(std::string_view& text) {
    auto pos = LetterPosition(text);
    if (pos != std::string_view::npos) {
        text.remove_prefix(2);
        return 256 + static_cast<int>(pos / 2);
    }
    const auto byte = static_cast<unsigned char>(text.front());
    text.remove_prefix(1);
    return byte;
}

bool SurnameLess::operator()(const std::string& a, const std::string& b) const {
    std::string_view left(a), right(b);
    while (!left.empty() && !right.empty()) {
        const int x = NextWeight(left), y = NextWeight(right);
        if (x != y) return x < y;
    }
    if (left.empty() != right.empty()) return left.empty();
    // Разные регистры остаются разными точными ключами, как и для std::hash.
    return a < b;
}

std::string FirstLetter(const std::string& name) {
    const auto pos = LetterPosition(name);
    if (pos == std::string_view::npos) return {};
    return std::string(upper.substr(pos, 2));
}

SurnameRangeRule AlphabetRanges() {
    return SurnameRangeRule({"А", "Д", "К", "Я"}, FirstLetter);
}

std::string RangeLabel(const KeyInterval<std::string>& group) {
    return "[" + group.first + ", " + group.last + (group.closed ? "]" : ")");
}
