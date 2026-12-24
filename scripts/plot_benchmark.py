"""Построить два графика по CSV программы lab2."""
import argparse
import csv
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt


orders = {"sorted": "По возрастанию", "reversed": "По убыванию", "shuffled": "Вперемешку"}
methods = {
    "AVL": ("AVL-дерево", "#1168ad", "o"),
    "Hash": ("Хеш-таблица", "#c4491c", "s"),
    "Linear": ("Перебор", "#198357", "^"),
}


# Сравниваем три метода на одной шкале для трёх порядков входных данных.
def plot(rows, column, title, unit, folder):
    fig, axes = plt.subplots(1, 3, figsize=(12, 4.6), sharey=True)
    fig.subplots_adjust(left=0.09, right=0.98, bottom=0.26, top=0.78, wspace=0.12)
    fig.suptitle(title, y=0.97, fontsize=17, fontweight="bold")
    log_scale = all(float(row[column]) > 0 for row in rows)
    axes[0].set_ylabel(f"Время, {unit}" + (" (лог. шкала)" if log_scale else ""))
    for axis, (order, caption) in zip(axes, orders.items()):
        axis.set_title(caption, pad=9)
        if log_scale:
            axis.set_yscale("log")
        for method, (label, color, marker) in methods.items():
            values = sorted(
                (int(row["n"]), float(row[column]))
                for row in rows
                if row["order"] == order and row["algorithm"] == method
            )
            labels = [f"{size:,}".replace(",", " ") for size, _ in values]
            times = [time for _, time in values]
            axis.plot(labels, times, label=label, color=color, marker=marker, linewidth=2)
        axis.grid(axis="y", alpha=0.27)
        axis.margins(x=0.14, y=0.10)
    fig.supxlabel("Число участников", y=0.12, fontsize=11)
    fig.legend(*axes[0].get_legend_handles_labels(), loc="lower center", ncol=3, frameon=False)
    fig.savefig(folder / (column + ".png"), dpi=155)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_file", type=Path)
    parser.add_argument("output_directory", type=Path)
    args = parser.parse_args()
    with args.csv_file.open(encoding="utf-8", newline="") as file:
        rows = list(csv.DictReader(file))
    args.output_directory.mkdir(parents=True, exist_ok=True)
    plot(rows, "build_ms", "Построение гистограммы", "мс", args.output_directory)
    plot(rows, "query_us", "Получение количества для одной группы", "мкс", args.output_directory)
