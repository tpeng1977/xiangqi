// bench.cpp - AI 深度与耗时基准
#include "xiangqi.hpp"
#include <cstdio>
#include <chrono>
using namespace Xq;
int main(){
    Board b; b.reset();
    for(int lv=1; lv<=6; lv++){
        Engine e; e.level=lv;
        auto t0=std::chrono::steady_clock::now();
        e.think(b,1);
        auto t1=std::chrono::steady_clock::now();
        double ms=std::chrono::duration<double,std::milli>(t1-t0).count();
        printf("level %d: depth=%d 节点=%d  耗时=%.0f ms  首着=(%d,%d)->(%d,%d)\n",
            lv, e.searchedDepth, (int)e.nodes, ms, e.best.fr,e.best.fc,e.best.tr,e.best.tc);
    }
    return 0;
}
