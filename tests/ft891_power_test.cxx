// c++ -std=c++11 -Isrc/include tests/ft891_power_test.cxx -o /tmp/ft891_power_test && /tmp/ft891_power_test
#include "yaesu/FT891_power.h"
#include <cassert>
#include <cmath>

int main()
{
	const int raw[] = {0, 10, 50, 100, 150, 200, 250};
	const double watts[] = {0, 0.8, 8, 26, 54, 92, 140};
	for (int i = 0; i < 7; ++i)
		assert(std::fabs(ft891_power_watts(raw[i]) - watts[i]) < 1e-9);
	// The old conversion reported 82 for this approximately 100-watt sample.
	assert(ft891_power_raw_reading("RM5208;") == 208);
	assert(std::fabs(ft891_power_watts(208) - 99.68) < 1e-9);
	assert(std::lround(ft891_power_watts(208)) == 100);
	assert(std::fabs(ft891_power_watts(175) - 73) < 1e-9);
	assert(ft891_power_watts(255) == 140);
	assert(ft891_power_watts(-1) == -1);
	assert(ft891_power_watts(256) == -1);
	assert(ft891_power_raw_reading("RM5;RM5208;") == 208);
	assert(ft891_power_raw_reading("RM5255;") == 255);
	const char *bad[] = {"", "?;", "RM5;", "RM5208", "RM52088;", "RM5abc;", "RM5-01;", "RM5256;", "RM6208;"};
	for (const char *reply : bad) assert(ft891_power_raw_reading(reply) == -1);
	for (int i = 1; i <= 255; ++i)
		assert(ft891_power_watts(i) >= ft891_power_watts(i - 1));
}
