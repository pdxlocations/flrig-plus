// SWR calibration data from Hamlib, pinned to an upstream source revision.
// Data only: no Hamlib runtime dependency. See doxygen/user_src_doc/swr_calibration.txt.
#ifndef FLRIG_SWR_CALIBRATION_H
#define FLRIG_SWR_CALIBRATION_H
#include <cstddef>
#include <cstring>
#include <cmath>

namespace swr_calibration {
static const char revision[] = "16566907d2cee837d3be85edc7895676e53a2b09";
struct Point { double raw, ratio; };
enum Kind { CURVE, NATIVE, TS850, UNAVAILABLE };
struct Profile {
    const char *name;
    Kind kind;
    const Point *points;
    std::size_t size;
    double raw_max;
    const char *source;
};

// rigs/yaesu/newcat.c : yaesu_default_swr_cal
static const Point yaesu[] = {
    {12, 1.0},
    {39, 1.35},
    {65, 1.5},
    {89, 2.0},
    {242, 5.0},
};

// rigs/yaesu/ftdx10.h : FTDX10_SWR_CAL
static const Point yaesu_modern[] = {
    {0, 1.0},
    {26, 1.2},
    {52, 1.5},
    {89, 2.0},
    {126, 3.0},
    {173, 4.0},
    {236, 5.0},
    {255, 25.0},
};

// rigs/yaesu/ft817.c : FT817_SWR_CAL
static const Point ft817[] = {
    {0, 1.0},
    {1, 1.4},
    {2, 1.8},
    {3, 2.13},
    {4, 2.25},
    {5, 3.7},
    {6, 6.0},
    {7, 7.0},
    {8, 8.0},
    {9, 9.0},
    {10, 10.0},
    {11, 10.0},
    {12, 10.0},
    {13, 10.0},
    {14, 10.0},
    {15, 10.0},
};

// rigs/icom/icom.c : icom_default_swr_cal
static const Point icom[] = {
    {0, 1.0},
    {48, 1.5},
    {80, 2.0},
    {120, 3.0},
    {240, 6.0},
};

// rigs/kenwood/ts480.c : TS480_SWR_CAL
static const Point ts480[] = {
    {0, 1.0},
    {4, 1.5},
    {8, 2.0},
    {12, 3.0},
    {20, 10.0},
};

// rigs/kenwood/ts590.c : TS590_SWR_CAL
static const Point ts590[] = {
    {0, 1.0},
    {6, 1.5},
    {12, 2.0},
    {18, 3.0},
    {30, 10.0},
};

// rigs/kenwood/ts890s.c : TS890_SWR_CAL
static const Point ts890[] = {
    {0, 1.0},
    {11, 1.5},
    {23, 2.0},
    {35, 3.0},
    {70, 15.0},
};

// rigs/kenwood/ts990s.c : TS990S_SWR_CAL
static const Point ts990[] = {
    {0, 1.0},
    {7, 1.5},
    {36, 3.0},
    {43, 6.0},
    {70, 10.0},
};

// rigs/kenwood/ts2000.c : TS2000_SWR_CAL
static const Point ts2000[] = {
    {0, 1.0},
    {4, 1.5},
    {8, 2.0},
    {12, 3.0},
    {20, 10.0},
};

static const Profile profiles[] = {
    {"Eagle", NATIVE, NULL, 0, 0, "Existing forward/reflected measurement ratio; no matching Hamlib calibration table"},
    {"FDM DUO", NATIVE, NULL, 0, 0, "Existing protocol SWR ratio; no Hamlib calibration table"},
    {"FLEX1500", NATIVE, NULL, 0, 0, "Existing protocol SWR ratio; no Hamlib calibration table"},
    {"FT-1000MP", UNAVAILABLE, NULL, 0, 0, "Hamlib returns a normalized fraction, not a usable SWR ratio curve"},
    {"FT-1000MP-A", UNAVAILABLE, NULL, 0, 0, "Hamlib returns a normalized fraction, not a usable SWR ratio curve"},
    {"FT-100D", NATIVE, NULL, 0, 0, "Existing forward/reflected measurement ratio; no matching Hamlib calibration table"},
    {"FT-2000", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FT-450", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FT-450D", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FT-710", CURVE, yaesu_modern, sizeof(yaesu_modern) / sizeof(Point), 255, "rigs/yaesu/ftdx10.h#FTDX10_SWR_CAL"},
    {"FT-817", CURVE, ft817, sizeof(ft817) / sizeof(Point), 15, "rigs/yaesu/ft817.c#FT817_SWR_CAL"},
    {"FT-817BB", CURVE, ft817, sizeof(ft817) / sizeof(Point), 15, "rigs/yaesu/ft817.c#FT817_SWR_CAL"},
    {"FT-818ND", CURVE, ft817, sizeof(ft817) / sizeof(Point), 15, "rigs/yaesu/ft817.c#FT817_SWR_CAL"},
    {"FT-891", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FT-950", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FT-990", UNAVAILABLE, NULL, 0, 0, "Existing flrig SWR getter is a stub or inherited unavailable getter"},
    {"FT-990A", UNAVAILABLE, NULL, 0, 0, "Existing flrig SWR getter is a stub or inherited unavailable getter"},
    {"FT-991", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FT-991A", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FTdx10", CURVE, yaesu_modern, sizeof(yaesu_modern) / sizeof(Point), 255, "rigs/yaesu/ftdx10.h#FTDX10_SWR_CAL"},
    {"FTdx101D", CURVE, yaesu_modern, sizeof(yaesu_modern) / sizeof(Point), 255, "rigs/yaesu/ftdx10.h#FTDX10_SWR_CAL"},
    {"FTdx101MP", CURVE, yaesu_modern, sizeof(yaesu_modern) / sizeof(Point), 255, "rigs/yaesu/ftdx10.h#FTDX10_SWR_CAL"},
    {"FTdx1200", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FTdx3000", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FTdx5000", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"FTdx9000", CURVE, yaesu, sizeof(yaesu) / sizeof(Point), 255, "rigs/yaesu/newcat.c#yaesu_default_swr_cal"},
    {"IC-7000", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-703", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-705", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7100", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7200", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7300", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7410", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-746PRO", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-756PRO", UNAVAILABLE, NULL, 0, 0, "Existing flrig SWR getter is a stub or inherited unavailable getter"},
    {"IC-756PRO-II", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-756PRO-III", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7600", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7610", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7700", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7800", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-7851", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-9100", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"IC-910H", UNAVAILABLE, NULL, 0, 0, "Existing flrig SWR getter is a stub or inherited unavailable getter"},
    {"IC-9700", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"KX3", NATIVE, NULL, 0, 0, "rigs/kenwood/k3.c#k3_get_level: SW is already ratio x10"},
    {"Omni-VII", NATIVE, NULL, 0, 0, "Existing forward/reflected measurement ratio; no matching Hamlib calibration table"},
    {"Orion-II", NATIVE, NULL, 0, 0, "Existing forward/reflected measurement ratio; no matching Hamlib calibration table"},
    {"PowerSDR", NATIVE, NULL, 0, 0, "Existing protocol SWR ratio; no Hamlib calibration table"},
    {"SunSDR2-DX/TCI", NATIVE, NULL, 0, 0, "rigs/tci/tci2.c: TX_SENSORS supplies a ratio"},
    {"SunSDR2-Pro/TCI", NATIVE, NULL, 0, 0, "rigs/tci/tci2.c: TX_SENSORS supplies a ratio"},
    {"TS-2000", CURVE, ts2000, sizeof(ts2000) / sizeof(Point), 20, "rigs/kenwood/ts2000.c#TS2000_SWR_CAL"},
    {"TS-450S", UNAVAILABLE, NULL, 0, 0, "No SWR conversion in matching Hamlib get_level backend"},
    {"TS-480HX", CURVE, ts480, sizeof(ts480) / sizeof(Point), 20, "rigs/kenwood/ts480.c#TS480_SWR_CAL"},
    {"TS-480SAT", CURVE, ts480, sizeof(ts480) / sizeof(Point), 20, "rigs/kenwood/ts480.c#TS480_SWR_CAL"},
    {"TS-570", UNAVAILABLE, NULL, 0, 0, "No SWR conversion in matching Hamlib get_level backend"},
    {"TS-590S", CURVE, ts590, sizeof(ts590) / sizeof(Point), 30, "rigs/kenwood/ts590.c#TS590_SWR_CAL"},
    {"TS-590SG", CURVE, ts590, sizeof(ts590) / sizeof(Point), 30, "rigs/kenwood/ts590.c#TS590_SWR_CAL"},
    {"TS-850", TS850, NULL, 0, 30, "rigs/kenwood/ts850.c#ts850_get_level"},
    {"TS-890S", CURVE, ts890, sizeof(ts890) / sizeof(Point), 70, "rigs/kenwood/ts890s.c#TS890_SWR_CAL"},
    {"TS-950", UNAVAILABLE, NULL, 0, 0, "No SWR conversion in matching Hamlib get_level backend"},
    {"TS-990", CURVE, ts990, sizeof(ts990) / sizeof(Point), 70, "rigs/kenwood/ts990s.c#TS990S_SWR_CAL"},
    {"TT-516", NATIVE, NULL, 0, 0, "Existing forward/reflected measurement ratio; no matching Hamlib calibration table"},
    {"TT-538", NATIVE, NULL, 0, 0, "rigs/tentec/jupiter.c#tt538_get_level: forward/reflected formula"},
    {"TT-550", NATIVE, NULL, 0, 0, "Existing forward/reflected measurement ratio; no matching Hamlib calibration table"},
    {"X6100", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
    {"Xiegu-G90", CURVE, icom, sizeof(icom) / sizeof(Point), 255, "rigs/icom/icom.c#icom_default_swr_cal"},
};

inline const Profile *profile(const char *name) {
    if (!name) return NULL;
    for (std::size_t i = 0; i < sizeof(profiles) / sizeof(Profile); ++i)
        if (std::strcmp(name, profiles[i].name) == 0) return &profiles[i];
    return NULL;
}

// Same endpoint clamping and piecewise linear interpolation as Hamlib's
// rig_raw2val_float(). Invalid input stays unavailable instead of becoming 1:1.
inline double ratio(const Profile *p, double raw) {
    if (!p || !std::isfinite(raw) || raw < 0 || raw > p->raw_max) return -1;
    if (p->kind == TS850) return raw >= 30 ? 150.0 : 60.0 / (30.0 - raw) - 1.0;
    if (p->kind != CURVE || !p->size) return -1;
    if (raw <= p->points[0].raw) return p->points[0].ratio;
    for (std::size_t i = 1; i < p->size; ++i) {
        if (raw <= p->points[i].raw) {
            const Point &a = p->points[i - 1], &b = p->points[i];
            return a.ratio + (raw - a.raw) * (b.ratio - a.ratio) / (b.raw - a.raw);
        }
    }
    return p->points[p->size - 1].ratio;
}
inline double ratio(const char *name, double raw) { return ratio(profile(name), raw); }
inline bool overrange(const Profile *p, double raw) {
    return p && ((p->kind == CURVE && p->size && raw >= p->points[p->size - 1].raw)
        || (p->kind == TS850 && raw >= 30));
}
}
#endif
