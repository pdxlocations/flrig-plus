// Shared CW and FSK log sorting. GPL-3.0-or-later.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace log_sort {
struct Row {
	std::string text;
	size_t key;
	double frequency;
};

template<class Browser>
void sort(Browser &browser, int column, bool &ascending)
{
	const int count = browser.size();
	if (!count) return;
	std::vector<Row> rows;
	rows.reserve(count);
	for (int i = 1; i <= count; ++i) {
		Row row{browser.text(i), 0, 0};
		for (int field = 0; field < column; ++field) {
			size_t tab = row.text.find('\t', row.key);
			if (tab == std::string::npos) {
				row.key = row.text.size();
				break;
			}
			row.key = tab + 1;
		}
		if (column == 2) {
			row.frequency = std::strtod(row.text.c_str() + row.key, nullptr);
			if (!std::isfinite(row.frequency)) row.frequency = 0;
		}
		rows.push_back(std::move(row));
	}
	std::stable_sort(rows.begin(), rows.end(), [=](const Row &a, const Row &b) {
		if (column == 2)
			return ascending ? a.frequency < b.frequency : a.frequency > b.frequency;
		const int order = a.text.compare(a.key, std::string::npos, b.text, b.key, std::string::npos);
		return ascending ? order < 0 : order > 0;
	});
	browser.clear();
	for (const auto &row : rows) browser.add(row.text.c_str());
	browser.redraw();
	ascending = !ascending;
}
}
