#ifndef FLRIG_SLIDER_SNAP_H
#define FLRIG_SLIDER_SNAP_H
#include <algorithm>
#include <cmath>

namespace slider_snap {
inline int valid_step(int value) { return value==5 || value==10 ? value : 1; }
inline long long gcd(long long a,long long b) {
    while(b){long long next=a%b;a=b;b=next;}return a;
}
// Use a grid compatible with both the selected units and the rig's native
// increment. Never change the native step stored on the widget permanently.
inline double effective_step(double native,int selected) {
    selected=valid_step(selected);native=std::fabs(native);
    if(!std::isfinite(native) || native==0)return selected;
    for(long long denominator=1;denominator<=1000;++denominator){
        double scaled=native*denominator;
        if(scaled>1e12)return native;
        long long numerator=static_cast<long long>(std::llround(scaled));
        if(numerator>0 && std::fabs(scaled-numerator)<1e-9){
            long long requested=selected*denominator;
            return (double(numerator)/gcd(numerator,requested))*requested/denominator;
        }
    }
    return native;
}
// Move to the next grid point in the requested direction, including when the
// radio's current value is between grid points. Range endpoints stay reachable.
inline double advance(double value,double step,int ticks,double minimum,double maximum) {
    if(minimum>maximum)ticks=-ticks;
    if(!ticks || !std::isfinite(value) || !(step>0))return value;
    double units=value/step,nearest=std::round(units);
    if(std::fabs(units-nearest)<1e-9)units=nearest;
    double target=((ticks>0?std::floor(units):std::ceil(units))+ticks)*step;
    return std::max(std::min(minimum,maximum),std::min(std::max(minimum,maximum),target));
}
}
#endif
