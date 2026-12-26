#include "histogram_factory.h"
#include "verification.h"
#include <QtCore/QSaveFile>
#include <QtCore/QSignalBlocker>
#include <QtWidgets/QStyle>
#include <QtWidgets/QScrollBar>
#include "benchmark.h"
#include <QtWidgets/QApplication>
#include <QtWidgets/QWidget>
#include <QtWidgets/QLabel>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPlainTextEdit>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QScrollArea>
#include <QtGui/QPainter>
#include <QtCore/QTemporaryDir>
#include <algorithm>
#include <sstream>

namespace {

// В таблице и под столбцами показываем обе включённые границы.
QString label(Interval group) {
    return QString("%1–%2").arg(group.first).arg(group.last);
}

// Поле целого числа сразу ограничивает допустимый диапазон ввода.
QSpinBox* number(int low, int high, int value) {
    QSpinBox* box = new QSpinBox;
    box->setRange(low, high);
    box->setValue(value);
    box->setKeyboardTracking(false);
    return box;
}

// График читает готовые частоты из строк таблицы. Второго алгоритма подсчёта здесь нет.
class HistogramPlot : public QWidget {
    QTableWidget* table;
public:
    // Ширина растёт вместе с числом групп, чтобы подписи не накладывались.
    explicit HistogramPlot(QTableWidget* rows) : table(rows) {
        setMinimumHeight(164);
    }

    // Переводим частоту в высоту столбца и выделяем выбранную в таблице группу.
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const int n = table->rowCount();
        if (!n) return;
        int peak = 1;
        for (int i = 0; i < n; ++i)
            peak = std::max(peak, table->item(i, 1)->text().toInt());
        int ticks = std::min(4, peak);
        int step = (peak + ticks - 1) / ticks;
        const double bottom = height() - 32;
        const double scale = (bottom - 26) / (ticks * step);
        const double span = (width() - 68.0) / n;
        for (int i = 0; i <= ticks; ++i) {
            double y = bottom - step * i * scale;
            p.setPen(QColor("#637783"));
            p.drawText(QRectF(0, y - 10, 44, 20), Qt::AlignRight | Qt::AlignVCenter, QString::number(step * i));
            p.setPen(QColor("#dee7ec"));
            p.drawLine(QPointF(52, y), QPointF(width()-8, y));
        }
        for (int i = 0; i < n; ++i) {
            int count = table->item(i, 1)->text().toInt();
            double x = 54 + i * span, h = count * scale;
            bool selected = table->currentRow() == i;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(selected ? "#155d58" : "#1a9e91"));
            if (count) p.drawRoundedRect(QRectF(x + 2, bottom - h, span - 4, h), 3, 3);
            p.setPen(QColor("#19384b"));
            p.drawText(QRectF(x, bottom - h - 23, span, 22), Qt::AlignCenter, QString::number(count));
            p.drawText(QRectF(x, bottom + 5, span, 22), Qt::AlignCenter,
                       p.fontMetrics().elidedText(table->item(i, 0)->text(), Qt::ElideRight, int(span) - 4));
        }
    }
};

// Меняем исходный список только после проверки всех строк и подтверждения ввода.
class PeopleDialog : public QDialog {
    People& people;
    QPlainTextEdit* editor = new QPlainTextEdit;
    QLabel* error = new QLabel;
    QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);

    // После очистки разрешаем ручной ввод даже для большого исходного списка.
    void clearEditor() {
        editor->setReadOnly(false);
        editor->clear();
        error->clear();
        buttons->button(QDialogButtonBox::Ok)->setEnabled(true);
    }

    // Каждая непустая строка задаёт возраст и рост одного человека.
    void applyChanges() {
        People changed;
        int line = 0;
        for (const QString& row : editor->toPlainText().split('\n')) {
            ++line;
            if (row.trimmed().isEmpty()) continue;
            std::istringstream stream(row.toStdString());
            Participant p;
            char extra;
            if (!(stream >> p.age >> p.height) || stream >> extra ||
                p.age < 0 || p.age > 120 || p.height < 1 || p.height > 300) {
                error->setText(QString("Строка %1. Нужны возраст 0–120 и рост 1–300.").arg(line));
                return;
            }
            if (changed.get_length() >= 10000) {
                error->setText("Вручную можно ввести до 10 000 человек.");
                return;
            }
            changed.append(p);
        }
        people = changed;
        accept();
    }

public:
    // Заполняем редактор и связываем кнопки с методами диалога.
    PeopleDialog(People& data, QWidget* parent) : QDialog(parent), people(data) {
        setWindowTitle("Участники");
        resize(440, 440);
        QVBoxLayout* layout = new QVBoxLayout(this);
        layout->addWidget(new QLabel("Возраст и рост в см через пробел, по человеку в строке."));
        QString input;
        for (int i = 0; i < people.get_length(); ++i) {
            const Participant& p = people.get(i);
            input += QString("%1 %2\n").arg(p.age).arg(p.height);
        }
        editor->setPlainText(input);
        editor->setPlaceholderText("18 165\n20 172");
        layout->addWidget(editor);
        if (people.get_length() > 10000) {
            editor->setReadOnly(true);
            editor->setToolTip("Для ручного ввода нового списка нажмите «Очистить»");
        }
        error->setStyleSheet("color:#b44720");
        layout->addWidget(error);
        buttons->button(QDialogButtonBox::Ok)->setText("Применить");
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        QPushButton* clear = buttons->addButton("Очистить", QDialogButtonBox::ResetRole);
        if (editor->isReadOnly()) {
            error->setText("Большой список доступен для просмотра. Для ввода нажмите «Очистить».");
            buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
        }
        connect(clear, &QPushButton::clicked, this, &PeopleDialog::clearEditor);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, this, &PeopleDialog::applyChanges);
        layout->addWidget(buttons);
    }
};

class Window : public QWidget {
    People people;
    // Окно сохраняет рассчитанную гистограмму между событиями.
    NumericHistogram current = HistogramFactory::Create(DictionaryType::Hash, UniformRule(18, 28, 3));
    QComboBox *metric = new QComboBox, *method = new QComboBox, *mode = new QComboBox;
    QSpinBox *low = number(0,120,18), *high = number(0,120,28), *widthBox = number(1,121,3);
    QLineEdit* bounds = new QLineEdit("18 21 27 28");
    QCheckBox* includeLast = new QCheckBox("Включить последнюю границу");
    QWidget *regular = new QWidget, *custom = new QWidget;
    QLabel *caption = new QLabel, *summary = new QLabel, *status = new QLabel;
    QTableWidget* rows = new QTableWidget;
    HistogramPlot* plot = new HistogramPlot(rows);
    QScrollArea* scroll = new QScrollArea;

    // В выпадающем списке возраст стоит первым, рост — вторым.
    bool ageSelected() const {
        return metric->currentIndex() == 0;
    }

    // Создаём разбиение из значений полей формы.
    NumericRule ReadNumericRule() const {
        const bool byAge = ageSelected();
        if (mode->currentIndex() == 0)
            return UniformRule(low->value(), high->value(), widthBox->value(), byAge);
        DynamicArray<int> values;
        for (const QString& token : bounds->text().simplified().split(' ', Qt::SkipEmptyParts)) {
            bool ok;
            int value = token.toInt(&ok);
            if (!ok) throw std::invalid_argument("Введите целые границы через пробел");
            values.append(value);
        }
        return CustomRule(values, includeLast->isChecked(), byAge);
    }

    // FIXED Оба режима окна одинаково трактуют выбор словаря.
    DictionaryType SelectedStorage() const {
        return method->currentIndex() == 0 ? DictionaryType::Hash : DictionaryType::Avl;
    }

    // Окно получает статистику и пропуски от объекта гистограммы.
    bool refresh() {
        try {
            const auto cfg = ReadNumericRule();
            const auto storage = SelectedStorage();
            current.Configure(HistogramFactory::Create(storage, cfg));
            current.BuildHistogram(people);
            Verify(current, ScanAll(people, cfg), people.get_length());
            int skipped = current.Skipped();
            rows->setRowCount(0);
            rows->setRowCount(current.GetCount());
            for (int i = 0; i < current.GetCount(); ++i) {
                const Stats& s = current.GetStats(current.GetGroup(i));
                QStringList cells{label(current.GetInterval(i)), QString::number(s.count), QString::number(s.sum),
                    s.count ? QString::number(s.minimum) : "—", s.count ? QString::number(s.maximum) : "—",
                    s.count ? QString::number(s.Average(), 'f', 2).replace('.', ',') : "—"};
                for (int j = 0; j < cells.size(); ++j) {
                    QTableWidgetItem* item = new QTableWidgetItem(cells[j]);
                    item->setTextAlignment(Qt::AlignCenter);
                    rows->setItem(i, j, item);
                }
            }
            caption->setText(QString::fromStdString(current.MeasureName()));
            summary->setText(QString("Участников  %1      Учтено  %2      Вне диапазона  %3      Групп  %4")
                .arg(current.Total()).arg(current.Included()).arg(skipped).arg(current.GetCount()));
            status->setText(storage == DictionaryType::Hash ? "Проверено перебором   ·   Хеш-таблица"
                                 : "Проверено перебором   ·   АВЛ-дерево");
            plot->setMinimumWidth(70 + current.GetCount() * 78);
            scroll->horizontalScrollBar()->setValue(0);
            plot->update();
            return true;
        } catch (const std::exception& error) {
            current.Clear();
            rows->setRowCount(0);
            plot->update();
            caption->setText("Проверьте параметры");
            summary->setText(QString::fromUtf8(error.what()));
            status->clear();
            return false;
        }
    }

    // При смене показателя сохраняем людей и предлагаем подходящие единицы и шаг.
    void resetRange() {
        // Перестраиваем один раз, когда все параметры уже согласованы.
        QSignalBlocker a(low), b(high), c(widthBox), d(includeLast);
        const bool byAge = ageSelected();
        const Interval limits = Limits(byAge);
        for (QSpinBox* box : {low, high}) box->setRange(limits.first, limits.last);
        widthBox->setMaximum(limits.last-limits.first+1);
        low->setValue(byAge ? 18 : 140);
        high->setValue(byAge ? 28 : 210);
        widthBox->setValue(byAge ? 3 : 10);
        bounds->setText(byAge ? "18 21 27 28" : "140 160 185 210");
        includeLast->setChecked(true);
    }

    // При смене показателя обновляем диапазон и пересчитываем частоты.
    void changeMetric() {
        resetRange();
        refresh();
    }

    // Показываем поля для выбранного способа разбиения.
    void changeMode(int index) {
        regular->setVisible(index == 0);
        custom->setVisible(index == 1);
        refresh();
    }

    // Прокручиваем график до столбца выбранной строки.
    void showSelectedBar(int row) {
        if (row < 0 || !rows->rowCount()) return;
        int x = 54 + (row + 0.5) * (plot->width()-68) / rows->rowCount();
        scroll->ensureVisible(x, 60);
        plot->update();
    }

    // Семь участников, один возраст вне диапазона.
    void demo() {
        const Participant data[] = {{18,165},{20,172},{20,180},{21,170},{26,190},{27,177},{31,182}};
        people = People(data, 7);
        metric->setCurrentIndex(0);
        method->setCurrentIndex(0);
        mode->setCurrentIndex(0);
        resetRange();
        refresh();
    }

    // Пересчитываем гистограмму только после подтверждения списка.
    void editPeople() {
        PeopleDialog dialog(people, this);
        if (dialog.exec() == QDialog::Accepted) refresh();
    }

    // Запрашиваем параметры и передаём их генератору из histogram.cpp.
    void generate() {
        QDialog dialog(this);
        dialog.setWindowTitle("Генерация участников");
        QFormLayout* form = new QFormLayout(&dialog);
        QSpinBox* count = number(0, 200000, 1000);
        QSpinBox* first = number(0, 120, 0);
        QSpinBox* last = number(0, 120, 100);
        QSpinBox* seed = number(0, 1000000000, 42);
        form->addRow("Число участников", count);
        form->addRow("Возраст от", first);
        form->addRow("Возраст до", last);
        form->addRow("Зерно генератора", seed);
        form->addRow(new QLabel("Рост от 140 до 210 см"));
        connect(first, qOverload<int>(&QSpinBox::valueChanged), last, &QSpinBox::setMinimum);
        QDialogButtonBox* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        buttons->button(QDialogButtonBox::Ok)->setText("Создать");
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        form->addRow(buttons);
        if (!dialog.exec()) return;
        people = Generate(count->value(), first->value(), last->value(), seed->value());
        mode->setCurrentIndex(0);
        resetRange();
        if (ageSelected()) {
            QSignalBlocker a(low), b(high), c(widthBox);
            low->setValue(first->value());
            high->setValue(last->value());
            widthBox->setValue(std::max(1,(last->value()-first->value()+10)/10));
        }
        refresh();
    }

    // Отдельный пример строковых групп использует тот же выбор словаря.
    void surnames() try {
        bool ok = false;
        // FIXED Сохраняем точные частоты и даём выбрать интервалы по первой букве.
        const QStringList modes{"Точные фамилии", "Диапазоны А–Г, Д–Й, К–Я", "Свои интервалы полных фамилий"};
        const auto mode = QInputDialog::getItem(this, "Фамилии", "Группировка", modes, 0, false, &ok);
        if (!ok) return;
        const bool ranges = mode != modes[0];
        const bool custom = mode == modes[2];
        DynamicArray<std::string> edges;
        bool closed = true;
        if (custom) {
            const QString text = QInputDialog::getMultiLineText(this, mode,
                "По одной границе в строке, по возрастанию. Регистр важен.",
                "Алексеев\nИванов\nПетров\nЯшин", &ok);
            if (!ok) return;
            for (const auto& line : text.split('\n'))
                if (!line.trimmed().isEmpty()) edges.append(line.trimmed().toStdString());
            closed = QMessageBox::question(this, mode, "Включать последнюю границу?") == QMessageBox::Yes;
        }
        const auto rule = custom ? SurnameRangeRule(edges, BySurname, closed) : AlphabetRanges();
        QString input = QInputDialog::getMultiLineText(this, "Группировка по фамилии",
            "По одной фамилии на строку", "Петров\nИванов\nИванов", &ok);
        if (!ok) return;
        Surnames names;
        for (const QString& line : input.split('\n')) {
            QString name = line.trimmed();
            if (!name.isEmpty()) names.append(name.toStdString());
        }
        const auto storage = SelectedStorage();
        auto histogram = ranges ? HistogramFactory::Create(storage, rule) : HistogramFactory::Surnames(storage);
        histogram.BuildHistogram(names);
        if (ranges) VerifyRanges(histogram, names, rule);
        else VerifyCategories(histogram, names, BySurname);
        QDialog dialog(this);
        dialog.setWindowTitle(mode);
        QVBoxLayout* layout = new QVBoxLayout(&dialog);
        // FIXED Таблица и тот же график, что у числовых групп, читают готовые частоты.
        auto* table = new QTableWidget(histogram.GetCount(), 2);
        QStringList headers{histogram.HasIntervals() ? "Интервал" : "Фамилия", "Количество"};
        table->setHorizontalHeaderLabels(headers);
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        int span = 80;
        for (int i = 0; i < histogram.GetCount(); ++i) {
            const auto key = histogram.GetGroup(i);
            const auto title = QString::fromStdString(histogram.HasIntervals() ? RangeLabel(histogram.GetInterval(i)) : key);
            span = std::max(span, table->fontMetrics().horizontalAdvance(title) + 22);
            table->setItem(i, 0, new QTableWidgetItem(title));
            table->setItem(i, 1, new QTableWidgetItem(QString::number(histogram.GetStats(key).count)));
        }
        auto* chart = new HistogramPlot(table);
        span = std::min(span, 320);
        chart->setMinimumWidth(68 + span * histogram.GetCount());
        auto* area = new QScrollArea;
        area->setWidgetResizable(true);
        area->setWidget(chart);
        area->setMinimumHeight(200);
        connect(table, &QTableWidget::currentCellChanged, chart, [chart, area, span](int row) {
            chart->update();
            if (row >= 0) area->ensureVisible(54 + row * span + span / 2, 0, span / 2, 0);
        });
        layout->addWidget(area);
        layout->addWidget(table);
        layout->addWidget(new QLabel(histogram.HasIntervals()
            ? QString("Проверено перебором. Пропущено: %1").arg(histogram.Skipped())
            : QString("Проверено сортировкой. Разных фамилий: %1").arg(histogram.GetCount())));
        dialog.resize(720, 510);
        dialog.exec();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Группировка фамилий", QString::fromUtf8(e.what()));
    }

    // Сравниваем словари на текущих данных и предлагаем сохранить исходные замеры.
    void compare() {
        if (!refresh()) return;
        try {
            QTemporaryDir temp;
            if (!temp.isValid()) throw std::runtime_error("Не удалось создать временную папку");
            QString path = temp.filePath("results.csv");
            Sample sample = CompareCurrent(people, ReadNumericRule(), path.toStdString());
            QMessageBox box(this);
            box.setWindowTitle("Сравнение словарей");
            box.setText("Медианы трёх запусков, мкс");
            box.setInformativeText(QString("<table cellpadding='6'><tr><th>Метод</th><th>Построение</th>"
                "<th>100 000 запросов</th></tr><tr><td>АВЛ-дерево</td><td>%1</td><td>%2</td></tr>"
                "<tr><td>Хеш-таблица</td><td>%3</td><td>%4</td></tr></table>")
                .arg(sample.avl.buildUs,0,'f',2).arg(sample.avl.lookupUs,0,'f',2)
                .arg(sample.hash.buildUs,0,'f',2).arg(sample.hash.lookupUs,0,'f',2));
            QPushButton* save = box.addButton("Сохранить CSV", QMessageBox::ActionRole);
            box.addButton("Закрыть", QMessageBox::RejectRole);
            box.exec();
            if (box.clickedButton() != save) return;
            QString dest = QFileDialog::getSaveFileName(this, "Сохранить замеры", "results.csv", "CSV (*.csv)");
            if (dest.isEmpty()) return;
            QFile src(path);
            QSaveFile out(dest);
            if (!src.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly) ||
                out.write(src.readAll()) != src.size() || !out.commit())
                throw std::runtime_error("Не удалось записать CSV");
        } catch (const std::exception& e) {
            QMessageBox::warning(this, "Ошибка замера", QString::fromUtf8(e.what()));
        }
    }

public:
    // Собираем окно и связываем кнопки с обработчиками. Сразу показываем контрольный пример.
    Window() {
        setWindowTitle("ЛР 2  ·  Гистограмма");
        resize(1060, 700);
        setStyleSheet(R"(
            QWidget { color:#1c3445; font-size:14px; }
            QWidget#panel { background:white; border:1px solid #dce5ea; border-radius:12px; }
            QLabel#heading { font-size:25px; font-weight:700; }
            QLabel#title { font-size:18px; font-weight:600; }
            QLabel#muted { color:#536c7b; font-size:13px; }
            QLabel#ok { color:#087668; font-size:13px; font-weight:600; }
            QComboBox, QSpinBox, QLineEdit, QPlainTextEdit { background:white; border:1px solid #c9d6de;
                padding:6px; min-height:21px; border-radius:6px; }
            QComboBox:focus, QSpinBox:focus, QLineEdit:focus { border-color:#0b8279; }
            QPushButton { border:1px solid #ccd9df; background:white; border-radius:7px;
                padding:9px 14px; font-weight:500; }
            QPushButton:hover { background:#eef7f5; border-color:#569b91; }
            QPushButton#primary { color:white; background:#087a70; border-color:#087a70; font-weight:600; }
            QPushButton#primary:hover { background:#09635c; }
            QPushButton:pressed { background:#c8e8e3; }
            QTableWidget { border:none; selection-background-color:#d5efea; selection-color:#164944;
                background:white; alternate-background-color:#f5f8fa; }
            QHeaderView::section { background:#eaf1f4; padding:7px 2px; border:0; font-weight:600; font-size:13px; }
            QScrollArea, QScrollArea > QWidget > QWidget { background:white; border:none; }
        )");
        QVBoxLayout* root = new QVBoxLayout(this);
        root->setContentsMargins(22,18,22,20);
        root->setSpacing(16);
        QHBoxLayout* top = new QHBoxLayout;
        QLabel* heading = new QLabel("Гистограмма участников");
        heading->setObjectName("heading");
        top->addWidget(heading);
        top->addStretch();
        QPushButton* example = new QPushButton("Пример");
        QPushButton* edit = new QPushButton("Список и ввод");
        QPushButton* random = new QPushButton("Сгенерировать");
        for (QPushButton* b : {example,edit,random}) top->addWidget(b);
        root->addLayout(top);

        QHBoxLayout* body = new QHBoxLayout;
        root->addLayout(body,1);
        body->setSpacing(16);
        QWidget* left = new QWidget;
        left->setObjectName("panel");
        left->setFixedWidth(262);
        body->addWidget(left);
        QVBoxLayout* form = new QVBoxLayout(left);
        form->setContentsMargins(18,18,18,18);
        form->setSpacing(10);
        QLabel* title = new QLabel("Параметры");
        title->setObjectName("title");
        form->addWidget(title);
        metric->addItems({"Возраст, лет", "Рост, см"});
        method->addItems({"Хеш-таблица", "АВЛ-дерево"});
        mode->addItems({"Равный шаг", "Свои границы"});
        form->addWidget(new QLabel("Показатель"));
        form->addWidget(metric);
        form->addWidget(new QLabel("Словарь"));
        form->addWidget(method);
        form->addWidget(new QLabel("Интервалы"));
        form->addWidget(mode);
        QGridLayout* grid = new QGridLayout(regular);
        grid->setContentsMargins(0,0,0,0);
        grid->addWidget(new QLabel("От"),0,0);
        grid->addWidget(new QLabel("До"),0,1);
        grid->addWidget(new QLabel("Шаг"),0,2);
        grid->addWidget(low,1,0);
        grid->addWidget(high,1,1);
        grid->addWidget(widthBox,1,2);
        QVBoxLayout* fields = new QVBoxLayout(custom);
        fields->setContentsMargins(0,0,0,0);
        fields->addWidget(new QLabel("Границы через пробел"));
        fields->addWidget(bounds);
        fields->addWidget(includeLast);
        form->addWidget(regular);
        form->addWidget(custom);
        custom->hide();
        form->addStretch();
        QPushButton* apply = new QPushButton("Построить");
        apply->setObjectName("primary");
        apply->setDefault(true);
        QPushButton* compareButton = new QPushButton("Сравнить словари");
        form->addWidget(apply);
        form->addWidget(compareButton);
        QPushButton* names = new QPushButton("Частоты фамилий");
        form->addWidget(names);
        connect(names, &QPushButton::clicked, this, &Window::surnames);
        QWidget* right = new QWidget;
        right->setObjectName("panel");
        body->addWidget(right,1);
        QVBoxLayout* result = new QVBoxLayout(right);
        result->setContentsMargins(20,18,20,16);
        result->setSpacing(10);
        caption->setObjectName("title");
        summary->setObjectName("muted");
        status->setObjectName("ok");
        result->addWidget(caption);
        result->addWidget(summary);
        scroll->setWidgetResizable(true);
        scroll->setWidget(plot);
        scroll->setMinimumHeight(190);
        result->addWidget(scroll,3);
        rows->setColumnCount(6);
        rows->setHorizontalHeaderLabels({"Группа", "Человек", "Сумма", "Мин.", "Макс.", "Среднее"});
        rows->verticalHeader()->hide();
        rows->verticalHeader()->setDefaultSectionSize(33);
        rows->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        rows->setMinimumSize(586,160);
        rows->setEditTriggers(QAbstractItemView::NoEditTriggers);
        rows->setSelectionBehavior(QAbstractItemView::SelectRows);
        rows->setSelectionMode(QAbstractItemView::SingleSelection);
        rows->setShowGrid(false);
        rows->setAlternatingRowColors(true);
        result->addWidget(rows,2);
        result->addWidget(status);
        connect(example,&QPushButton::clicked,this,&Window::demo);
        connect(edit,&QPushButton::clicked,this,&Window::editPeople);
        connect(random,&QPushButton::clicked,this,&Window::generate);
        connect(apply,&QPushButton::clicked,this,&Window::refresh);
        connect(compareButton,&QPushButton::clicked,this,&Window::compare);
        connect(method,qOverload<int>(&QComboBox::currentIndexChanged),this,&Window::refresh);
        connect(metric,qOverload<int>(&QComboBox::currentIndexChanged),this,&Window::changeMetric);
        connect(mode,qOverload<int>(&QComboBox::currentIndexChanged),this,&Window::changeMode);
        for (QSpinBox* box : {low,high,widthBox})
            connect(box,qOverload<int>(&QSpinBox::valueChanged),this,&Window::refresh);
        connect(bounds,&QLineEdit::editingFinished,this,&Window::refresh);
        connect(includeLast,&QCheckBox::toggled,this,&Window::refresh);
        connect(rows,&QTableWidget::currentCellChanged,this,&Window::showSelectedBar);
        demo();
    }
};

} // namespace

// Запускаем цикл обработки событий Qt.
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    QPalette colors = app.style()->standardPalette();
    colors.setColor(QPalette::Window, QColor("#f1f5f7"));
    app.setPalette(colors);
    Window window;
    window.show();
    return app.exec();
}
