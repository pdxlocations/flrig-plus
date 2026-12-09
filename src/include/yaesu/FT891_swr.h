// Approximate FT-891 SWR readout; no CAT I/O or Hamlib dependency.
#ifndef FLRIG_FT891_SWR_H
#define FLRIG_FT891_SWR_H

#include <cmath>
#include <string>
#include "swr_calibration.h"

// Preserve the legacy meter units, but distinguish an invalid reply from zero.
inline int ft891_swr_raw_reading(const std::string& reply)
{
	const std::string::size_type p = reply.rfind("RM6");
	if (p == std::string::npos || reply.size() - p < 7 || reply[p + 6] != ';') return -1;
	int raw = 0;
	for (std::string::size_type i = p + 3; i < p + 6; ++i) {
		if (reply[i] < '0' || reply[i] > '9') return -1;
		raw = raw * 10 + reply[i] - '0';
	}
	return raw <= 255 ? raw : -1;
}

inline int ft891_swr_reading(const std::string& reply)
{
	const int raw = ft891_swr_raw_reading(reply);
	return raw >= 0 ? static_cast<int>(std::ceil(raw / 2.56)) : -1;
}

// Compatibility conversion from the legacy normalized display units.
inline double ft891_swr_ratio(double meter)
{
	if (!(meter >= 0 && meter <= 100)) return -1;
	const double raw = meter * 2.56;
	return swr_calibration::ratio("FT-891", raw > 255 ? 255 : raw);
}
#endif
