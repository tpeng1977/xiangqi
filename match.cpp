// 自对弈标定/回归工具: 用两档引擎互下 N 盘, 统计胜率, 校验"绝不会出现非法着法/吃将"。
// 用法: match.exe lvA lvB games [maxPly]
#include "xiangqi.hpp"
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace Xq;

// 返回: 1=红胜(甲乙中的红方), -1=黑胜, 2=和
// realtime=false: timeScale=1e6, 纯深度标定(排除时限干扰)
// realtime=true : timeScale=1,   按 GUI 的默认真实时限对局(玩家实际感受到的强度)
static int playGame(int lvRed,int lvBlack,uint64_t seed,int maxPly,bool realtime){
    Board b; b.reset();
    Engine er(seed), eb(seed?~seed:0x9E3779B97F4A7C15ULL);
    er.level=lvRed; eb.level=lvBlack;
    er.timeScale = realtime?1.0:1e6; eb.timeScale = realtime?1.0:1e6;
    int side=1;
    std::vector<uint64_t> hist; hist.push_back(b.computeHash());
    for(int ply=0;ply<maxPly;ply++){
        Move mv[256]; int nm=b.genLegal(side,mv,256);
        if(nm==0) return (side==1)?-1:1;        // 该方无合法着法 → 对方胜(含将死)
        Engine& e=(side==1)?er:eb;
        e.think(b,side);
        Move m=e.best;
        if(m.fr<0) return (side==1)?-1:1;
        bool ok=false;
        for(int i=0;i<nm;i++)
            if(mv[i].fr==m.fr&&mv[i].fc==m.fc&&mv[i].tr==m.tr&&mv[i].tc==m.tc){ ok=true; break; }
        if(!ok){ printf("  [非法着法] side=%d (%d,%d)->(%d,%d)\n",side,m.fr,m.fc,m.tr,m.tc); return (side==1)?-1:1; }
        if(absv(b.b[m.tr][m.tc])==KING){ printf("  [吃将!] side=%d\n",side); return (side==1)?1:-1; }
        b.makeMove(m);
        hist.push_back(b.computeHash());
        int cnt=0; for(auto h:hist) if(h==hist.back()) cnt++;
        if(cnt>=3) return 2;
        // 无吃子 60 回合和棋
        side=-side;
    }
    return 2;
}

int main(int argc,char** argv){
    int a=argc>1?atoi(argv[1]):2;
    int b=argc>2?atoi(argv[2]):3;
    int g=argc>3?atoi(argv[3]):8;
    int maxPly=argc>4?atoi(argv[4]):120;
    bool realtime = argc>5 && atoi(argv[5])!=0;
    int aWin=0,bWin=0,draw=0;
    for(int i=0;i<g;i++){
        int r=(i%2==0)? playGame(a,b,1000+i*7919,maxPly,realtime) : -playGame(b,a,1000+i*7919,maxPly,realtime);
        if(r==1) aWin++; else if(r==-1) bWin++; else draw++;
        printf("  game %d: %s\n",i+1, r==1?"A胜":r==-1?"B胜":"和");
    }
    printf("lv%d vs lv%d [%s]: A胜=%d B胜=%d 和=%d (A胜率 %.1f%%)\n",a,b,realtime?"实时":"纯深度",aWin,bWin,draw,
           100.0*(aWin+0.5*draw)/g);
    return 0;
}
