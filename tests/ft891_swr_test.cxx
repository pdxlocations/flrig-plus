// Run: c++ -std=c++11 -Isrc/include tests/ft891_swr_test.cxx -o /tmp/ft891_swr_test && /tmp/ft891_swr_test
#include "yaesu/FT891_swr.h"
#include <cassert>
#include <cmath>
#include <limits>

int main()
{
	assert(ft891_swr_reading("RM6000;") == 0);
	assert(ft891_swr_reading("RM6065;") == 26);
	assert(ft891_swr_reading("RM6255;") == 100);
	assert(ft891_swr_reading("RM6;RM6065;") == 26);
	assert(ft891_swr_reading("") == -1);
	assert(ft891_swr_reading("?;") == -1);
	assert(ft891_swr_reading("RM6;") == -1);
	assert(ft891_swr_reading("RM6065") == -1);
	assert(ft891_swr_reading("RM60655;") == -1);
	assert(ft891_swr_reading("RM6abc;") == -1);
	assert(ft891_swr_reading("RM6-01;") == -1);
	assert(ft891_swr_reading("RM6256;") == -1);
	assert(ft891_swr_reading("RM4065;") == -1);
	const double raw[] = {12, 39, 65, 89, 242};
	const double ratio[] = {1, 1.35, 1.5, 2, 5};
	for (int i = 0; i < 5; ++i)
		assert(std::fabs(ft891_swr_ratio(raw[i] / 2.56) - ratio[i]) < 1e-9);
	assert(std::fabs(ft891_swr_ratio(77 / 2.56) - 1.75) < 1e-9);
	assert(std::fabs(ft891_swr_ratio(26) - 1.5325) < 1e-9);
	assert(ft891_swr_ratio(0) == 1);
	assert(ft891_swr_ratio(100) == 5);
	assert(ft891_swr_ratio(-1) == -1);
	assert(ft891_swr_ratio(101) == -1);
	assert(ft891_swr_ratio(std::numeric_limits<double>::quiet_NaN()) == -1);
	assert(ft891_swr_ratio(std::numeric_limits<double>::infinity()) == -1);
	for (int reading = 1; reading <= 100; ++reading)
		assert(ft891_swr_ratio(reading) >= ft891_swr_ratio(reading - 1));
}
