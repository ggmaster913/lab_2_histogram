#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <iosfwd>
#include <type_traits>
#include "LR2/i_collection.h"
#include "Traversal.h"

// Эти два типа позволяют выбрать балансировку при создании шаблонного класса дерева.
struct AVLBalance {
    static constexpr bool enabled = true;
};
struct NoBalance {
    static constexpr bool enabled = false;
};

// Общая реализация. Псевдонимы в конце файла задают политику балансировки. (Compare - как сравнивать эл, Balance - с балансировкой/без)
template <typename T, typename Compare, typename Balance>
class BinarySearchTreeBase : public ICollection<T> {
public:
    using value_type = T;
    using key_compare = Compare;
    static constexpr bool avl_enabled = Balance::enabled;

private:
    struct Node {
        T value;
        int height = 1;
        bool leftThread = false, rightThread = false;
        Node *left = nullptr, *right = nullptr, *parent = nullptr;
        // При обходе влево пропускаем нить к соседу, чтобы не попасть в цикл.
        Node *left_child() const { return leftThread ? nullptr : left; }
        // Справа также возвращаем только настоящего ребёнка.
        Node *right_child() const { return rightThread ? nullptr : right; }
        // Создаёт лист с заданным родителем для вставки, копирования или чтения дерева.
        explicit Node(const T &v, Node *p = nullptr) : value(v), parent(p) {}
    };
    Compare less;
    Node *root = nullptr;
    int count = 0;
    Node *head = nullptr;
    std::string threaded;
    size_t version = 0;

    // Возвращает сохранённую высоту. У пустой ветви она равна нулю.
    static int height(Node *n) { return n ? n->height : 0; }
    // Пересчитывает высоту по детям после изменения связей или чтения ветви из строки.
    static void update(Node *n) { n->height = 1 + std::max(height(n->left_child()), height(n->right_child())); }
    // По знаку разности высот repair определяет, в какую сторону наклонено поддерево.
    static int factor(Node *n) { return height(n->left_child()) - height(n->right_child()); }

    // Перенаправляем входящую связь, включая особый случай корня.
    void replace(Node *old, Node *child) {
        Node *p = old->parent;
        if (!p)
            root = child;
        else if (p->left == old)
            p->left = child;
        else
            p->right = child;
        if (child)
            child->parent = p;
    }

    // Выполняет один левый (left == true) или правый поворот и возвращает новый корень участка.
    Node *rotate(Node *a, bool left) {
        Node *b = left ? a->right : a->left;
        Node *&middle = left ? b->left : b->right;
        // Среднее поддерево лежит между ключами a и b и меняет родителя.
        replace(a, b);
        (left ? a->right : a->left) = middle;
        if (middle)
            middle->parent = a;
        middle = a;
        a->parent = b;
        update(a);
        update(b);
        return b;
    }

    // После вставки или удаления обновляет высоты до корня. В режиме AVL исправляет перевесы.
    void repair(Node *n) {
        while (n) {
            update(n);
            if constexpr (Balance::enabled) {
                if (factor(n) > 1) {
                    // При LR сначала поворачиваем левого ребёнка влево. Для LL достаточно правого поворота.
                    if (factor(n->left) < 0)
                        rotate(n->left, true); // LR
                    n = rotate(n, false);
                } else if (factor(n) < -1) {
                    // При RL сначала поворачиваем правого ребёнка вправо. Для RR достаточно левого поворота.
                    if (factor(n->right) > 0)
                        rotate(n->right, false); // RL
                    n = rotate(n, true);
                }
            }
            n = n->parent;
        }
    }

    // Перед поиском, вставкой и чтением проверяет допустимость ключа с учётом его типа.
    static void validate(const T &x) {
        if constexpr (std::is_floating_point_v<T>)
            if (!std::isfinite(x))
                throw std::invalid_argument("Требуется конечное число");
        if constexpr (std::is_pointer_v<T>)
            if (!x)
                throw std::invalid_argument("Пустой указатель");
        if constexpr (requires { x.validate(); })
            x.validate();
    }
    // Ищет ключ по компаратору. Возвращает узел для find, remove и работы с поддеревьями.
    Node *lookup(const T &x) const {
        validate(x);
        Node *n = root;
        while (n) {
            if (less(x, n->value))
                n = n->left_child();
            else if (less(n->value, x))
                n = n->right_child();
            else
                return n;
        }
        return nullptr;
    }
    // Находит крайний узел ветви. При удалении минимум правой ветви служит преемником.
    static Node *find_border_node(Node *n, bool goLeft) {
        if (!n)
            throw std::out_of_range("Пустое дерево");
        while (Node *next = goLeft ? n->left_child() : n->right_child())
            n = next;
        return n;
    }

    using Frame = traversal::Frame<Node>;
    using Cursor = traversal::Cursor<Node>;

    // Читает начало ветви при восстановлении дерева из строки.
    void read_branch(std::istream &in, Stack<Frame> &stack, Node *&dest, Node *parent);

    // Копируем связи напрямую. Повторная вставка могла бы изменить форму.
    void clone(Node *source) {
        if (!source)
            return;
        struct Pair {
            Node *src, *dst;
        };
        Stack<Pair> pending;
        root = new Node(source->value);
        pending.push({source, root});
        while (!pending.empty()) {
            Pair pair = pending.pop();
            Node *s = pair.src;
            Node *d = pair.dst;
            ++count;
            d->height = s->height;
            if (Node *left = s->left_child()) {
                d->left = new Node(left->value, d);
                pending.push({left, d->left});
            }
            if (Node *right = s->right_child()) {
                d->right = new Node(right->value, d);
                pending.push({right, d->right});
            }
        }
    }
    // Для равенства и поиска поддерева сопоставляет ключи и наличие детей двумя курсорами КЛП.
    bool same(Node *a, Node *b) const {
        Cursor x(a, "KLR"), y(b, "KLR");
        while (Node *p = x.advance()) {
            Node *q = y.advance();
            if (!q || less(p->value, q->value) || less(q->value, p->value) ||
                bool(p->left_child()) != bool(q->left_child()) ||
                bool(p->right_child()) != bool(q->right_child()))
                return false;
        }
        return !y.advance();
    }
    // Обменивает содержимое деревьев при присваивании и делает старые перечислители недействительными.
    void swap_with(BinarySearchTreeBase &other) {
        using std::swap;
        swap(less, other.less);
        swap(root, other.root);
        swap(count, other.count);
        swap(head, other.head);
        swap(threaded, other.threaded);
        ++version;
        ++other.version;
    }

public:
    // Создаёт пустое дерево с заданным правилом сравнения ключей.
    explicit BinarySearchTreeBase(Compare cmp = {}) : less(std::move(cmp)) {}
    // Создаёт независимую копию и при необходимости строит прошивку между новыми узлами.
    BinarySearchTreeBase(const BinarySearchTreeBase &other) : BinarySearchTreeBase(other.less) {
        clone(other.root);
        if (other.is_threaded())
            thread(other.threaded);
    }
    // Передаёт новому дереву владение узлами без их копирования. Исходное дерево остаётся пустым.
    BinarySearchTreeBase(BinarySearchTreeBase &&other) noexcept(std::is_nothrow_move_constructible_v<Compare>)
        : less(std::move(other.less)), root(std::exchange(other.root, nullptr)),
          count(std::exchange(other.count, 0)), head(std::exchange(other.head, nullptr)),
          threaded(std::move(other.threaded)) {
        other.threaded.clear();
        ++other.version;
    }
    // Заменяет содержимое копией. Старые узлы освободит деструктор временного дерева.
    BinarySearchTreeBase &operator=(const BinarySearchTreeBase &other) {
        if (this != &other) {
            BinarySearchTreeBase copy(other);
            swap_with(copy);
        }
        return *this;
    }
    // Забирает узлы источника и через него освобождает прежние узлы получателя.
    BinarySearchTreeBase &operator=(BinarySearchTreeBase &&other) noexcept(std::is_nothrow_swappable_v<Compare>) {
        if (this != &other) {
            swap_with(other);
            other.clear();
        }
        return *this;
    }
    // При уничтожении дерева освобождает все оставшиеся узлы.
    ~BinarySearchTreeBase() override { clear(); }

    // Возвращает число узлов для меню и проверок без повторного обхода.
    int get_count() const override { return count; }
    // Возвращает высоту всего дерева для вывода и сравнения BST с AVL.
    int get_height() const { return height(root); }
    // Проверяет наличие корня, например перед запросом минимума и максимума в меню.
    bool is_empty() const override { return !root; }
    // Словарь может проверить наличие ключа и получить запись за один спуск.
    const T *try_find(const T &x) const {
        Node *n = lookup(x);
        return n ? &n->value : nullptr;
    }
    // Проверяем наличие ключа по результату поиска узла.
    bool contains(const T &x) const override { return try_find(x) != nullptr; }
    // Возвращаем ссылку на найденное значение или выбрасываем исключение.
    const T &find(const T &x) const {
        const T *value = try_find(x);
        if (!value)
            throw std::out_of_range("Ключ не найден");
        return *value;
    }

    // Вставляет новый ключ, сбрасывает прошивку и обновляет дерево. Для дубликата возвращает false.
    bool insert(const T &x) {
        validate(x);
        // link указывает на то поле (root, left или right), куда можно записать адрес нового узла.
        Node **link = &root;
        Node *p = nullptr;
        while (*link) {
            p = *link;
            if (less(x, p->value)) {
                link = &p->left;
                if (p->leftThread)
                    break;
            } else if (less(p->value, x)) {
                link = &p->right;
                if (p->rightThread)
                    break;
            } else
                return false;
        }
        // При дубликате или ошибке создания узла действующая прошивка сохраняется.
        Node *leaf = new Node(x, p);
        unthread();
        *link = leaf;
        ++count;
        repair(p);
        return true;
    }

    // Удаляет узел по ключу, сохраняет остальные ветви и запускает восстановление высот.
    void remove(const T &x) {
        Node *n = lookup(x);
        if (!n)
            throw std::out_of_range("Ключ не найден");
        unthread();
        Node *start = n->parent;
        if (!n->left || !n->right)
            replace(n, n->left ? n->left : n->right);
        else {
            // Переносим сам узел-преемник. Его правый ребёнок занимает старое место.
            Node *s = find_border_node(n->right, true);
            if (s->parent != n) {
                start = s->parent;
                replace(s, s->right);
                s->right = n->right;
                s->right->parent = s;
            } else
                start = s;
            replace(n, s);
            s->left = n->left;
            s->left->parent = s;
        }
        delete n;
        --count;
        repair(start);
    }

    // Очищает дерево для повторного использования или уничтожения объекта.
    void clear() noexcept override {
        // Удаляем листья снизу вверх без рекурсии и без выделения памяти в деструкторе.
        unthread();
        Node *n = root;
        while (n) {
            if (n->left)
                n = n->left;
            else if (n->right)
                n = n->right;
            else {
                Node *parent = n->parent;
                replace(n, nullptr);
                delete n;
                n = parent;
            }
        }
        count = 0;
    }

    // Возвращает пустые ссылки на место. Подъём по parent не требует памяти в деструкторе.
    void unthread() noexcept {
        ++version;
        if (!is_threaded())
            return;
        Node *n = root;
        while (n) {
            if (n->leftThread) {
                n->left = nullptr;
                n->leftThread = false;
            }
            if (n->rightThread) {
                n->right = nullptr;
                n->rightThread = false;
            }
            if (n->left)
                n = n->left;
            else if (n->right)
                n = n->right;
            else {
                // У всех предков флаги уже сняты. Ищем ещё не посещённую правую ветвь.
                while (n->parent && (n == n->parent->right || !n->parent->right))
                    n = n->parent;
                n = n->parent ? n->parent->right : nullptr;
            }
        }
        head = nullptr;
        threaded.clear();
    }
    // Сообщает меню и конструктору копирования, задан ли порядок прошивки.
    bool is_threaded() const noexcept { return !threaded.empty(); }
    // При ЛКП свободная левая ссылка ведёт назад, правая вперёд.
    // Если правая ветвь обходится раньше левой, роли ссылок зеркально меняются.
    void thread(const std::string &order = "ЛКП") {
        Cursor c(root, order);
        unthread();
        threaded = c.order;
        const bool leftFirst = threaded.find('L') < threaded.find('R');
        Node *prev = nullptr;
        try {
            while (Node *n = c.advance()) {
                if (!prev)
                    head = n;
                if (!n->left) {
                    n->leftThread = true;
                    if (leftFirst)
                        n->left = prev;
                }
                if (!n->right) {
                    n->rightThread = true;
                    if (!leftFirst)
                        n->right = prev;
                }
                if (prev) {
                    if (leftFirst && prev->rightThread)
                        prev->right = n;
                    if (!leftFirst && prev->leftThread)
                        prev->left = n;
                }
                prev = n;
            }
        } catch (...) {
            unthread();
            throw;
        }
    }

private:
    // Проверяет обе нити по независимому обходу, который учитывает только настоящих детей.
    bool check_threads() const {
        Cursor c(root, threaded);
        const bool leftFirst = threaded.find('L') < threaded.find('R');
        Node *prev = nullptr;
        Node *n = c.advance();
        if (head != n)
            return false;
        while (n) {
            Node *next = c.advance();
            if ((!n->left && !n->leftThread) || (!n->right && !n->rightThread) ||
                (n->leftThread && n->left != (leftFirst ? prev : next)) ||
                (n->rightThread && n->right != (leftFirst ? next : prev)) ||
                successor(n) != next)
                return false;
            prev = n;
            n = next;
        }
        return true;
    }

    // Выбирает следующую вершину без стека. Свободная ссылка второй ветви хранит преемника.
    Node *successor(Node *n) const {
        const bool leftFirst = threaded.find('L') < threaded.find('R');
        if (leftFirst ? n->rightThread : n->leftThread)
            return leftFirst ? n->right : n->left;

        Node *first = leftFirst ? n->left_child() : n->right_child();
        Node *second = leftFirst ? n->right : n->left;
        if (threaded[0] == 'K') // КЛП или КПЛ
            return first ? first : second;
        if (threaded[1] == 'K') // ЛКП или ПКЛ
            return find_border_node(second, leftFirst);

        // ЛПК или ПЛК. После первой ветви спускаемся к первому листу второй.
        Node *p = n->parent;
        if (!p)
            return nullptr;
        Node *sibling = leftFirst ? p->right_child() : p->left_child();
        if (!sibling || sibling == n)
            return p;
        n = sibling;
        while (n->left_child() || n->right_child()) {
            Node *preferred = leftFirst ? n->left_child() : n->right_child();
            n = preferred ? preferred : (leftFirst ? n->right_child() : n->left_child());
        }
        return n;
    }

public:
    class TreeEnumerator : public IEnumerator<T> {
        const BinarySearchTreeBase &owner;
        size_t revision;
        bool linked;
        Cursor cursor;
        Node *current;

    public:
        // Запоминает версию и выбирает первый узел по прошивке нужного порядка или через курсор.
        TreeEnumerator(const BinarySearchTreeBase &t, const std::string &s)
            : owner(t), revision(t.version), linked(t.threaded == order_of(s)),
              cursor(linked ? nullptr : t.root, s), current(linked ? t.head : cursor.advance()) {}
        // Проверяет версию перед доступом к узлу и сообщает, осталось ли значение для выдачи.
        bool has_more_elements() override {
            if (revision != owner.version)
                throw std::logic_error("Дерево изменилось");
            return current != nullptr;
        }
        // Возвращает ссылку на текущее значение, заранее сдвигая перечислитель к следующему узлу.
        const T &next() override {
            if (!has_more_elements())
                throw std::out_of_range("Обход завершён");
            Node *result = current;
            current = linked ? owner.successor(current) : cursor.advance();
            return result->value;
        }
    };
    // Создаёт перечислитель ЛКП для интерфейса коллекции. Вызывающий освобождает его через delete.
    IEnumerator<T> *get_enumerator() const override { return new TreeEnumerator(*this, "ЛКП"); }
    // Создаёт перечислитель с выбранным порядком. Его также освобождает вызывающий код.
    IEnumerator<T> *get_enumerator(const std::string &s) const { return new TreeEnumerator(*this, s); }

    // Применяет действие к каждому значению. Порядок обхода задаёт вызывающий код.
    template <typename F> void traverse(const std::string &s, F action) const {
        TreeEnumerator it(*this, s);
        while (it.has_more_elements())
            action(it.next());
    }
    // Создаёт дерево из результатов функции f. Совпадающие ключи попадут в него один раз.
    template <typename F> BinarySearchTreeBase map(F f) const {
        BinarySearchTreeBase result(less);
        // Преобразование может поменять порядок ключей или создать дубликаты.
        TreeEnumerator it(*this, "КЛП");
        while (it.has_more_elements())
            result.insert(f(it.next()));
        return result;
    }
    // Копирует в новое дерево только значения, для которых предикат вернул true.
    template <typename F> BinarySearchTreeBase where(F pred) const {
        BinarySearchTreeBase result(less);
        TreeEnumerator it(*this, "КЛП");
        while (it.has_more_elements()) {
            const T &x = it.next();
            if (pred(x))
                result.insert(x);
        }
        return result;
    }
    // Накапливает результат в выбранном порядке. Для пустого дерева возвращает начальное значение.
    template <typename F, typename R> R reduce(F f, R init, const std::string &order = "ЛКП") const {
        TreeEnumerator it(*this, order);
        while (it.has_more_elements())
            init = f(it.next(), init);
        return init;
    }
    // Создаёт независимую копию ветви с указанным ключом в корне.
    BinarySearchTreeBase get_subtree(const T &x) const {
        Node *n = lookup(x);
        if (!n)
            throw std::out_of_range("Ключ не найден");
        BinarySearchTreeBase result(less);
        result.clone(n);
        return result;
    }
    // Проверяет совпадение целой ветви с другим деревом. Пустое дерево входит в любое.
    bool contains_subtree(const BinarySearchTreeBase &other) const {
        return !other.root || same(lookup(other.root->value), other.root);
    }
    // Проверяет совпадение количества узлов, ключей и формы двух деревьев.
    bool operator==(const BinarySearchTreeBase &other) const {
        return count == other.count && same(root, other.root);
    }
    // Использует ту же проверку равенства для ответа на вопрос, различаются ли деревья.
    bool operator!=(const BinarySearchTreeBase &other) const { return !(*this == other); }
    // Позволяет добавить один ключ через += и продолжить работу с тем же деревом.
    BinarySearchTreeBase &operator+=(const T &x) {
        insert(x);
        return *this;
    }
    // Добавляет ключи второго дерева в текущее. При совпадении ключей сохраняет исходное значение.
    BinarySearchTreeBase &operator+=(const BinarySearchTreeBase &b) {
        if (this == &b)
            return *this;
        TreeEnumerator it(b, "КЛП");
        while (it.has_more_elements())
            insert(it.next());
        return *this;
    }
    // Создаёт объединение в копии левого дерева, сохраняя оба исходных дерева.
    BinarySearchTreeBase operator+(const BinarySearchTreeBase &b) const {
        BinarySearchTreeBase result(*this);
        result += b;
        return result;
    }

    // Проверяет порядок ключей, связи с родителями, высоты, размер и баланс AVL после чтения и в тестах.
    bool check_invariants() const {
        Cursor c(root, "LKR");
        Node *prev = nullptr;
        int size = 0;
        while (Node *n = c.advance()) {
            Node *left = n->left_child(), *right = n->right_child();
            if ((!is_threaded() && (n->leftThread || n->rightThread)) ||
                (prev && !less(prev->value, n->value)) || (left && left->parent != n) ||
                (right && right->parent != n) ||
                n->height != 1 + std::max(height(left), height(right)) ||
                (Balance::enabled && std::abs(factor(n)) > 1))
                return false;
            prev = n;
            ++size;
        }
        return size == count && (!root || !root->parent) && (!is_threaded() || check_threads());
    }

    // Сохраняем значения и форму дерева в строку по шаблону.
    std::string to_string(const std::string &pattern = "{К}(Л)[П]") const;
    // Восстанавливаем дерево из строки с заданным правилом сравнения.
    static BinarySearchTreeBase from_string(const std::string &text,
                                            const std::string &pattern = "{К}(Л)[П]", Compare cmp = {});
    // Выводим структуру дерева с ограничением на количество узлов.
    void print(std::ostream &out, int limit = 60) const;
};

// Определения шаблонных методов должны быть видны в месте использования дерева.
#include "Serialization.tpp" // IWYU pragma: export

// Обычное дерево поиска обновляет высоты без поворотов.
template <typename T, typename Compare = std::less<T>>
using BSTree = BinarySearchTreeBase<T, Compare, NoBalance>;

// AVL автоматически восстанавливает баланс после вставки и удаления.
template <typename T, typename Compare = std::less<T>>
using AVLTree = BinarySearchTreeBase<T, Compare, AVLBalance>;
