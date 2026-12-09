// FT-891 forward-power calibration; no CAT I/O or Hamlib dependency.
#ifndef FLRIG_FT891_POWER_H
#define FLRIG_FT891_POWER_H

#include <string>

inline int ft891_power_raw_reading(const std::string& reply)
{
	const std::string::size_type p = reply.rfind("RM5");
	if (p == std::string::npos || reply.size() - p < 7 || reply[p + 6] != ';') return -1;
	int raw = 0;
	for (std::string::size_type i = p + 3; i < p + 6; ++i) {
		if (reply[i] < '0' || reply[i] > '9') return -1;
		raw = raw * 10 + reply[i] - '0';
	}
	return raw <= 255 ? raw : -1;
}

inline double ft891_power_watts(int raw)
{
	// Hamlib FT891_RFPOWER_METER_CAL (itself borrowed from the FT-991),
	// pinned to 16566907d2cee837d3be85edc7895676e53a2b09, rigs/yaesu/ft891.h.
	// RM5 is a nonlinear meter code, not a percentage of 100 watts.
	static const int codes[] = {0, 10, 50, 100, 150, 200, 250};
	static const double watts[] = {0, 0.8, 8, 26, 54, 92, 140};
	if (raw < 0 || raw > 255) return -1;
	for (int i = 1; i < 7; ++i) {
		if (raw <= codes[i])
			return watts[i - 1] + (watts[i] - watts[i - 1]) *
				(raw - codes[i - 1]) / (codes[i] - codes[i - 1]);
	}
	return watts[6]; // Match Hamlib's saturation beyond the calibration table.
}

#endif
