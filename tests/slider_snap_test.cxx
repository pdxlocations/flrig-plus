// c++ -std=c++11 -Isrc/include tests/slider_snap_test.cxx -o /tmp/slider_snap_test && /tmp/slider_snap_test
#include "slider_snap.h"
#include <cassert>
#include <limits>
int main(){
    using namespace slider_snap;
    assert(effective_step(1,1)==1);
    assert(effective_step(1,5)==5);
    assert(effective_step(1,10)==10);
    assert(effective_step(10,5)==10);
    assert(effective_step(50,10)==50);
    assert(effective_step(2,5)==10);
    assert(effective_step(2.5,1)==5);
    assert(effective_step(.1,5)==5);
    assert(effective_step(0,10)==10);
    assert(effective_step(1,7)==1);
    assert(advance(37,5,1,0,100)==40);
    assert(advance(37,5,-1,0,100)==35);
    assert(advance(37,5,2,0,100)==45);
    assert(advance(-7,5,1,-100,100)==-5);
    assert(advance(-7,5,-1,-100,100)==-10);
    assert(advance(95,10,1,3,97)==97);
    assert(advance(3,10,-1,3,97)==3);
    assert(advance(50,5,1,100,0)==45);
    assert(advance(50,5,-1,100,0)==55);
    assert(advance(50,5,0,0,100)==50);
}
