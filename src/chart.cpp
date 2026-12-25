#include "chart.h"

#include <algorithm>
#include <fstream>
#include <iomanip>

// Выбираем время для текущей диаграммы в микросекундах.
static double ChartTime(bool build, Timing t) {
    return build ? t.buildUs : t.lookupUs;
}

// Переводим время в высоту столбца и сохраняем точное значение во всплывающей подсказке.
static void DrawBar(std::ostream& svg, double peak, int start, double us, const char* color) {
    double height = us * 240 / peak;
    svg << std::fixed << std::setprecision(3)
        << "<rect x=\"" << start << "\" y=\"" << 402 - height << "\" width=\"23\" height=\""
        << height << "\" fill=\"" << color << "\"><title>" << us << " мкс</title></rect>\n";
}

// Строим по медианам две диаграммы с отдельными шкалами для построения и поиска.
void SaveChart(const std::string& path, const DynamicArray<Sample>& medians) {
    std::ofstream svg;
    svg.exceptions(std::ios::badbit | std::ios::failbit);
    svg.open(path);
    svg << R"(<svg xmlns="http://www.w3.org/2000/svg" width="1060" height="490" viewBox="0 0 1060 490">
<title>Гистограмма по возрасту. Медианы пяти повторов</title>
<rect width="1060" height="490" fill="white"/>
<g font-family="Arial, sans-serif" fill="#1b293b" font-size="15">
<text x="38" y="44" font-size="25" font-weight="bold">Сравнение словарей</text>
<text x="38" y="74">101 группа по одному году  ·  Медиана пяти запусков  ·  Время в микросекундах</text>
<rect x="755" y="40" width="16" height="16" fill="#2463a1"/><text x="779" y="54">АВЛ-дерево</text>
<rect x="890" y="40" width="16" height="16" fill="#bf502c"/><text x="914" y="54">Хеш-таблица</text>
)";
    // По одной паре столбцов на каждый размер выборки, шкала начинается с нуля.
    for (bool build : {true, false}) {
        int left = build ? 38 : 551;
        double peak = 1;
        for (const Sample& row : medians) {
            peak = std::max({peak, ChartTime(build, row.avl), ChartTime(build, row.hash)});
        }
        svg << "<text x=\"" << left << "\" y=\"128\" font-size=\"19\" font-weight=\"bold\">"
            << (build ? "Построение гистограммы" : "100 000 запросов к словарю") << "</text>\n";
        for (int step = 0; step <= 4; ++step) {
            int y = 402 - 60 * step;
            svg << "<path d=\"M " << left + 65 << ' ' << y << " h 410\" stroke=\"#ccd4dd\"/>"
                << "<text x=\"" << left + 58 << "\" y=\"" << y + 5 << "\" text-anchor=\"end\">"
                << std::fixed << std::setprecision(peak < 10 ? 2 : 0) << peak * step / 4 << "</text>\n";
        }
        int x = left + 106;
        for (const Sample& row : medians) {
            DrawBar(svg, peak, x - 25, ChartTime(build, row.avl), "#2463a1");
            DrawBar(svg, peak, x + 2, ChartTime(build, row.hash), "#bf502c");
            svg << "<text x=\"" << x << "\" y=\"426\" text-anchor=\"middle\">" << row.size << "</text>\n";
            x += 82;
        }
        svg << "<text x=\"" << left + 270 << "\" y=\"463\" text-anchor=\"middle\">Число участников</text>\n";
    }
    svg << "</g></svg>\n";
    svg.close();
}
