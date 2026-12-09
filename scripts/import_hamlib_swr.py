#!/usr/bin/env python3
"""Regenerate the pinned SWR tables and radio coverage audit from Hamlib sources."""
from pathlib import Path
import re,argparse,hashlib
parser=argparse.ArgumentParser(description='Import SWR data from the pinned Hamlib source tree; run from the flrig repository root.')
parser.add_argument('hamlib_source',type=Path)
base=parser.parse_args().hamlib_source

expected_hashes = {'rigs/yaesu/newcat.c': 'ef32b876827dc9d6c3c9bb9f93990d365af9e9c569e7a37d02db1e57db80da8e', 'rigs/yaesu/ftdx10.h': '588ab53cd7328ea39f6fbc024dd877470d57be4646b69d5b16261c2d18ee71db', 'rigs/yaesu/ft817.c': 'e376c2725b0392c73ed9fd33d611cbd1b04be5f0c4129ff663488755bbb29e5f', 'rigs/icom/icom.c': '9dc4de983d6892e9ef45b19b43880e8413c7f3e7ceaf6403e15c5702b7853a89', 'rigs/kenwood/ts480.c': '556d865884083f8a64eabb3a937135fb24823ed665444ea1e212c558ce6639d8', 'rigs/kenwood/ts590.c': 'c36ee683dc335c130f14feb4ccb6d5171d86643c96f4ecea3319be4da1d4fb5c', 'rigs/kenwood/ts890s.c': '08cc2b7b4e79eaeb2968a981f5af485d8bff55e4800af8a2acc8d99f10e6dd87', 'rigs/kenwood/ts990s.c': '21fe4a81a3d70b727168e44afde5656d442c21c1a7ce25152ed8f129d96d2778', 'rigs/kenwood/ts2000.c': '56b6e75b2248a5bd79d2871be0012de0681a0db6b4b6e74ea967fc0b1e9f6a09'}
for file, expected in expected_hashes.items():
 if hashlib.sha256((base/file).read_bytes()).hexdigest() != expected:
  raise SystemExit("Source does not match pinned Hamlib revision: "+file)

# Only import data, never upstream code or build dependencies.
curves={
 'yaesu':('rigs/yaesu/newcat.c','yaesu_default_swr_cal'),
 'yaesu_modern':('rigs/yaesu/ftdx10.h','FTDX10_SWR_CAL'),
 'ft817':('rigs/yaesu/ft817.c','FT817_SWR_CAL'),
 'icom':('rigs/icom/icom.c','icom_default_swr_cal'),
 'ts480':('rigs/kenwood/ts480.c','TS480_SWR_CAL'),
 'ts590':('rigs/kenwood/ts590.c','TS590_SWR_CAL'),
 'ts890':('rigs/kenwood/ts890s.c','TS890_SWR_CAL'),
 'ts990':('rigs/kenwood/ts990s.c','TS990S_SWR_CAL'),
 'ts2000':('rigs/kenwood/ts2000.c','TS2000_SWR_CAL'),
}
arrays={}
for key,(file,symbol) in curves.items():
 s=(base/file).read_text(); start=s.index('{',s.index(symbol));depth=1;i=start+1
 while depth:
  if s[i]=='{':depth+=1
  if s[i]=='}':depth-=1
  i+=1
 pairs=re.findall(r'\{\s*([0-9.]+)\s*,\s*([0-9.]+)f?\s*\}',s[start:i])
 assert pairs,(key,s[start:i]);arrays[key]=pairs

matching_model_tables = {'yaesu_modern': [('rigs/yaesu/ftdx101.h', 'FTDX101D_SWR_CAL'), ('rigs/yaesu/ft710.h', 'FT710_SWR_CAL')], 'icom': [('rigs/icom/ic705.c', 'IC705_SWR_CAL'), ('rigs/icom/ic7000.c', 'IC7000_SWR_CAL'), ('rigs/icom/ic7100.c', 'IC7100_SWR_CAL'), ('rigs/icom/ic7200.c', 'IC7200_SWR_CAL'), ('rigs/icom/ic7300.c', 'IC7300_SWR_CAL'), ('rigs/icom/ic7410.c', 'IC7410_SWR_CAL'), ('rigs/icom/ic756.c', 'IC756PROIII_SWR_CAL'), ('rigs/icom/ic7600.c', 'IC7600_SWR_CAL'), ('rigs/icom/ic7610.c', 'IC7610_SWR_CAL'), ('rigs/icom/ic7700.c', 'IC7700_SWR_CAL'), ('rigs/icom/ic7800.c', 'IC7800_SWR_CAL'), ('rigs/icom/ic785x.c', 'IC785x_SWR_CAL'), ('rigs/icom/ic9700.c', 'IC9700_SWR_CAL')]}
for key, models in matching_model_tables.items():
 for file, symbol in models:
  text=(base/file).read_text()
  start=text.index('{',text.index(symbol)); depth=1; i=start+1
  while depth:
   if text[i]=='{': depth+=1
   if text[i]=='}': depth-=1
   i+=1
  pairs=re.findall(r'\{\s*([0-9.]+)\s*,\s*([0-9.]+)f?\s*\}',text[start:i])
  assert pairs==arrays[key], "Model curve differs and needs its own profile: "+symbol

profiles=[]
def curve(names,key):
 for name in names.split('|'):profiles.append((name,key,curves[key][0]+'#'+curves[key][1]))
def native(names,source):
 for name in names.split('|'):profiles.append((name,'native',source))
def unavailable(names,reason):
 for name in names.split('|'):profiles.append((name,'unavailable',reason))
curve('FT-450|FT-450D|FT-891|FT-950|FT-991|FT-991A|FT-2000|FTdx1200|FTdx3000|FTdx5000|FTdx9000','yaesu')
curve('FTdx10|FTdx101D|FTdx101MP|FT-710','yaesu_modern')
curve('FT-817|FT-817BB|FT-818ND','ft817')
curve('IC-703|IC-705|IC-746PRO|IC-756PRO-II|IC-756PRO-III|IC-7000|IC-7100|IC-7200|IC-7300|IC-7410|IC-7600|IC-7610|IC-7700|IC-7800|IC-7851|IC-9100|IC-9700|Xiegu-G90|X6100','icom')
curve('TS-480HX|TS-480SAT','ts480');curve('TS-590S|TS-590SG','ts590');curve('TS-2000','ts2000');curve('TS-890S','ts890');curve('TS-990','ts990')
# Hamlib TS850 uses a formula instead of a table.
profiles.append(('TS-850','ts850','rigs/kenwood/ts850.c#ts850_get_level'))
native('KX3','rigs/kenwood/k3.c#k3_get_level: SW is already ratio x10')
native('SunSDR2-DX/TCI|SunSDR2-Pro/TCI','rigs/tci/tci2.c: TX_SENSORS supplies a ratio')
native('FDM DUO|PowerSDR|FLEX1500','Existing protocol SWR ratio; no Hamlib calibration table')
native('FT-100D|TT-516|TT-550|Orion-II|Omni-VII|Eagle','Existing forward/reflected measurement ratio; no matching Hamlib calibration table')
native('TT-538','rigs/tentec/jupiter.c#tt538_get_level: forward/reflected formula')
unavailable('FT-990|FT-990A|IC-756PRO|IC-910H','Existing flrig SWR getter is a stub or inherited unavailable getter')
unavailable('FT-1000MP|FT-1000MP-A','Hamlib returns a normalized fraction, not a usable SWR ratio curve')
unavailable('TS-450S|TS-570|TS-950','No SWR conversion in matching Hamlib get_level backend')
# A source-level profile is retained for IC-7851 although it is not enabled in rigs[].
assert len(set(x[0] for x in profiles))==len(profiles)
header='''// SWR calibration data from Hamlib, pinned to an upstream source revision.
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
'''
for key,pairs in arrays.items():
 header+='\n// '+curves[key][0]+' : '+curves[key][1]+'\n'
 header+='static const Point '+key+'[] = {\n'
 header+=''.join('    {'+a+', '+b+'},\n' for a,b in pairs)+'};\n'
header+='\nstatic const Profile profiles[] = {\n'
for name,key,source in sorted(profiles):
 kind='CURVE' if key in arrays else {'native':'NATIVE','ts850':'TS850','unavailable':'UNAVAILABLE'}[key]
 raw_max={'yaesu':255,'yaesu_modern':255,'ft817':15,'icom':255,'ts480':20,'ts590':30,'ts890':70,'ts990':70,'ts2000':20,'ts850':30}.get(key,0)
 header+='    {"'+name+'", '+kind+', '+(key+', sizeof('+key+') / sizeof(Point)' if key in arrays else 'NULL, 0')+', '+str(raw_max)+', "'+source+'"},\n'
header+='''};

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
'''
Path('src/include/swr_calibration.h').write_text(header)
# Machine-readable audit, covering every rig that advertises SWR in this checkout.
Path('doxygen/user_src_doc/swr_calibration.txt').write_text('''SWR conversion coverage
=======================
Hamlib revision: 16566907d2cee837d3be85edc7895676e53a2b09 (2026-12-07)
https://github.com/Hamlib/Hamlib/tree/16566907d2cee837d3be85edc7895676e53a2b09

Curves use the original raw readings before flrig's legacy scaling, rounding or
nonlinear display mapping. Tables with identical data are shared. Modern Yaesu
FTdx10/FTdx101/FT-710 use their model-specific eight-point curve; other new-CAT
Yaesu rigs use the default curve selected by Hamlib. Icom model tables in this
revision equal its default Icom curve. No extra CAT queries are issued.

Native means the protocol already supplies a ratio or flrig computes it from
forward/reflected measurements. Applying a meter calibration again would distort
that ratio. TT-538 uses Hamlib's forward/reflected formula. Unavailable means
Hamlib has no usable conversion or the existing driver supplies no SWR data;
relative readings remain available. No calibration is guessed for these models. TS-590SG and TS-2000 have upstream
curves included, but their existing flrig getter is unavailable; a ratio will
remain unavailable until those drivers supply a reading.

Readouts are approximate (~). Values at a curve's upper endpoint use + to
indicate saturation (e.g. ~6+:1). Meter bars and XML-RPC values keep their legacy
units. Read failures clear the ratio instead of retaining the last good match.

Radio\tConversion\tSource or reason\n'''+''.join('\t'.join(x)+'\n' for x in sorted(profiles)))
print(len(profiles),'profiles generated')
