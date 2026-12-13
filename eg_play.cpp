// 残局实战校验: 逐局连走若干回合, 每步之后检查每枚棋子是否仍在规则允许的点上;
// 同时枚举该方的所有合法走法, 检查落点是否也在允许点位(例如象只能落田字点且不过河)。
// 用法: eg_play.exe [每局回合=60] [红档=3] [黑档=3]
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "xiangqi.hpp"
#include "endgames.hpp"
#include <windows.h>
#include <string>

using namespace Xq;

static std::string u8(const wchar_t* w){
    char buf[128];
    int n=WideCharToMultiByte(CP_UTF8,0,w,-1,buf,127,nullptr,nullptr);
    if(n<=0) return std::string();
    buf[n-1]=0;
    return std::string(buf);
}

static const char* PN[8]={"","将帅","士","象","马","车","炮","兵"};
static int gBad=0;

static bool allowed(int p,int r,int c,const char** why){
    int ap=absv(p), side=sideOf(p);
    if(r<0||r>9||c<0||c>8){ *why="棋子出界"; return false; }
    if(ap==KING){
        int lo=(side==1)?7:0, hi=(side==1)?9:2;
        if(r<lo||r>hi||c<3||c>5){ *why="将帅出九宫"; return false; }
    }
    if(ap==ADVISOR){
        int rr=r-((side==1)?7:0);
        bool ok = (rr>=0 && rr<=2) && ( (rr==1&&c==4) || ((rr==0||rr==2)&&(c==3||c==5)) );
        if(!ok){ *why="士不在九宫斜线点"; return false; }
    }
    if(ap==ELEPHANT){
        if((r&1)||(c&1)){ *why="象在奇行/奇列(非田字点)"; return false; }
        if(side==1 ? (r<5) : (r>4)){ *why="象过河"; return false; }
    }
    if(ap==PAWN){
        if(side==1 ? (r>6) : (r<3)){ *why="兵卒行界不符"; return false; }
    }
    return true;
}

static bool scanBoard(const Board& b,int ply,const wchar_t* tag){
    int rk=0,bk=0;
    for(int r=0;r<10;r++)for(int c=0;c<9;c++){
        int p=b.b[r][c]; if(!p) continue;
        if(p==KING) rk++;
        if(p==-KING) bk++;
        const char* why="";
        if(!allowed(p,r,c,&why)){
            printf("  [违规] %s 第 %d 半回合: %s%s(%d,%d) —— %s\n",
                   u8(tag).c_str(), ply, (p<0?"黑":"红"), PN[absv(p)], r, c, why);
            gBad++; return false;
        }
    }
    if(rk!=1||bk!=1){ printf("  [违规] %s 第 %d 半回合: 将帅数量 红=%d 黑=%d\n",u8(tag).c_str(),ply,rk,bk); gBad++; return false; }
    return true;
}

static bool scanMoves(Board& b,int side,int ply,const wchar_t* tag){
    Move mv[256];
    int n=b.genLegal(side,mv,256);
    for(int i=0;i<n;i++){
        int p=b.b[mv[i].fr][mv[i].fc];
        const char* why="";
        if(!allowed(p,mv[i].tr,mv[i].tc,&why)){
            printf("  [违规走法] %s 第 %d 半回合: %s%s(%d,%d)->(%d,%d) —— %s\n",
                   u8(tag).c_str(), ply, (p<0?"黑":"红"), PN[absv(p)], mv[i].fr,mv[i].fc,mv[i].tr,mv[i].tc, why);
            gBad++; return false;
        }
        if(absv(p)==ELEPHANT){
            int dr=mv[i].tr-mv[i].fr, dc=mv[i].tc-mv[i].fc;
            if((dr<0?-dr:dr)!=2||(dc<0?-dc:dc)!=2){
                printf("  [违规走法] %s 第 %d 半回合: 象走了非田字 (dr=%d,dc=%d)\n",u8(tag).c_str(),ply,dr,dc);
                gBad++; return false;
            }
        }
    }
    return true;
}

int main(int argc,char**argv){
    int rounds = (argc>1)?atoi(argv[1]):60;
    int lr = (argc>2)?atoi(argv[2]):3;
    int lb = (argc>3)?atoi(argv[3]):3;
    for(int g=0; g<NUM_ENDGAMES; g++){
        Board b;
        for(int r=0;r<10;r++) for(int c=0;c<9;c++) b.b[r][c]=ENDGAMES[g].bd[r*9+c];
        b.syncKings();
        printf("[%2d] %-8s 摆盘检查: ", g+1, u8(ENDGAMES[g].name).c_str());
        int before=gBad;
        if(scanBoard(b,0,ENDGAMES[g].name) && scanMoves(b,1,0,ENDGAMES[g].name)) printf("合法\n");
        Engine er(1000u+g*31), eb(2000u+g*37);
        er.level=lr; eb.level=lb;
        int side=1, ply=0;
        while(ply<rounds*2){
            if(!scanMoves(b,side,ply,ENDGAMES[g].name)) break;
            Engine& e = (side==1)?er:eb;
            e.think(b,side);
            Move m=e.best;
            if(m.fr<0||m.tr<0) break;
            b.makeMove(m);
            ply++;
            if(!scanBoard(b,ply,ENDGAMES[g].name)) break;
            if(b.inCheck(-side)){ /* 对方必须应着, genLegal 已保证 */ }
            side=-side;
            // 将帅被吃即终局, 不应继续
            if(b.b[m.tr][m.tc]==0 && absv(m.captured)==KING){
                printf("  [注意] %s 第 %d 半回合发生吃将, 应立即终局\n",u8(ENDGAMES[g].name).c_str(),ply);
                gBad++;
            }
        }
        printf("      → 走了 %d 半回合%s\n", ply, gBad==before?"，无违规":"，见上");
    }
    printf("== 结论: %s (违规 %d 处) ==\n", gBad?"存在违规":"全部通过", gBad);
    return gBad?1:0;
}
