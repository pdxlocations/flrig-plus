// c++ -std=c++11 -Isrc/include tests/swr_calibration_test.cxx -o /tmp/swr_calibration_test && /tmp/swr_calibration_test
#include "swr_calibration.h"
#include <cassert>
#include <limits>

static void near(double actual, double expected) {
    assert(std::fabs(actual - expected) < 1e-9);
}
int main() {
    using namespace swr_calibration;
    // Distinct model curves must not collapse into a generic 0-100 mapping.
    near(ratio("FT-891", 65), 1.5);
    near(ratio("FT-891", 77), 1.75);
    near(ratio("FTdx10", 52), 1.5);
    near(ratio("FTdx101D", 255), 25);
    near(ratio("FT-710", 173), 4);
    near(ratio("FT-817", 4), 2.25);
    near(ratio("FT-817BB", 5), 3.7);
    near(ratio("FT-818ND", 6), 6);
    near(ratio("IC-7300", 48), 1.5);
    near(ratio("IC-705", 80), 2);
    near(ratio("IC-9700", 120), 3);
    near(ratio("Xiegu-G90", 240), 6);
    near(ratio("TS-480HX", 4), 1.5);
    near(ratio("TS-480SAT", 8), 2);
    near(ratio("TS-2000", 8), 2);
    near(ratio("TS-590SG", 6), 1.5);
    near(ratio("TS-590S", 6), 1.5);
    near(ratio("TS-890S", 11), 1.5);
    near(ratio("TS-890S", 70), 15);
    near(ratio("TS-990", 36), 3);
    near(ratio("TS-850", 15), 3);
    near(ratio("TS-850", 30), 150);
    assert(!overrange(profile("FT-891"), 241));
    assert(overrange(profile("FT-891"), 242));
    assert(!overrange(profile("FTdx10"), 242));
    assert(overrange(profile("FTdx10"), 255));
    assert(ratio("not a radio", 48) < 0);
    assert(ratio("FT-990", 48) < 0);
    assert(ratio("KX3", 15) < 0); // already a ratio: do not calibrate twice
    assert(ratio(static_cast<const char *>(NULL), 0) < 0);
    assert(ratio("IC-7300", -1) < 0);
    assert(ratio("IC-7300", std::numeric_limits<double>::infinity()) < 0);
    assert(ratio("IC-7300", std::numeric_limits<double>::quiet_NaN()) < 0);
    for (std::size_t n = 0; n < sizeof(profiles) / sizeof(Profile); ++n) {
        const Profile &p = profiles[n];
        for (std::size_t other = n + 1; other < sizeof(profiles) / sizeof(Profile); ++other)
            assert(std::strcmp(p.name, profiles[other].name) != 0);
        if (p.kind != CURVE) continue;
        for (std::size_t i = 0; i < p.size; ++i) {
            near(ratio(&p, p.points[i].raw), p.points[i].ratio);
            if (i) {
                assert(p.points[i].raw > p.points[i-1].raw);
                near(ratio(&p, (p.points[i].raw + p.points[i-1].raw) / 2),
                    (p.points[i].ratio + p.points[i-1].ratio) / 2);
            }
        }
        near(ratio(&p, 0), p.points[0].ratio);
        near(ratio(&p, p.raw_max), p.points[p.size-1].ratio);
        assert(ratio(&p, p.raw_max + 1) < 0);
    }
}
