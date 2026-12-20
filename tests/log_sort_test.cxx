#include "log_sort.h"
#include <cassert>

struct Browser {
	std::vector<std::string> rows;
	int size() const { return rows.size(); }
	const char *text(int i) const { return rows.at(i - 1).c_str(); }
	void clear() { rows.clear(); }
	void add(const char *s) { rows.emplace_back(s); }
	void redraw() {}
};

int main()
{
	Browser b;
	bool ascending = true;
	log_sort::sort(b, 2, ascending);
	assert(ascending);
	b.add("A\t\t14.1\tK2\t\t\t\t002");
	b.add("B\t\t7.1\tK3\t\t\t\t003");
	b.add("C\t\t7.1\tK1\t\t\t\t001");
	log_sort::sort(b, 2, ascending);
	assert(b.rows[0][0] == 'B' && b.rows[1][0] == 'C');
	log_sort::sort(b, 2, ascending);
	assert(b.rows[0][0] == 'A');
	log_sort::sort(b, 7, ascending);
	assert(b.rows[0][0] == 'C' && b.rows[2][0] == 'B');
	b.add("incomplete");
	ascending = true;
	log_sort::sort(b, 3, ascending);
	assert(b.rows[0] == "incomplete" && b.rows[1][0] == 'C');
}
