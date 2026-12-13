// 残局核心校验: 合法性审计 + "连照杀"(红方每步将军, 黑方任何应着都被杀) 最短层数求解。
// 供 eg_solve.cpp(命令行工具) 与 endgame_check.cpp(自检) 共用, 保证两处判定口径一致。
#ifndef EG_CORE_HPP
#define EG_CORE_HPP

#include "xiangqi.hpp"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <unordered_map>
#include <windows.h>

namespace EgCore {

inline std::string wideToUtf8(const wchar_t* w){
    if(!w) return std::string();
    char buf[256];
    int n=WideCharToMultiByte(CP_UTF8,0,w,-1,buf,255,nullptr,nullptr);
    if(n<=0) return std::string();
    buf[n-1]=0;
    return std::string(buf);
}

struct Ctx {
    std::unordered_map<uint64_t,int> tt;
    long long nodes = 0;
    long long budget = 0;
};

int redMate(Xq::Board& b, int remaining, Ctx& cx);

inline int blackAllLost(Xq::Board& b, int remaining, Ctx& cx){
    if(remaining<=0) return 0;
    if(++cx.nodes > cx.budget) return -1;
    Xq::Move mv[256];
    int n=b.genLegal(-1,mv,256);
    if(n==0) return 1;                       // 黑方无着可走 = 被杀
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        int r=redMate(b,remaining-1,cx);
        b.unmakeMove(mv[i]);
        if(r!=1) return r;                   // -1 超预算 / 0 黑方能逃
    }
    return 1;
}

inline int redMate(Xq::Board& b, int remaining, Ctx& cx){
    if(remaining<=0) return 0;
    if(++cx.nodes > cx.budget) return -1;
    uint64_t key=b.computeHash();
    auto it=cx.tt.find(key);
    if(it!=cx.tt.end() && it->second>=remaining) return 1;

    Xq::Move mv[256];
    int n=b.genLegal(1,mv,256);
    if(n==0) return 0;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool givesCheck = b.inCheck(-1);      // 红方这一着必须将军(连照杀)
        int res=0;
        if(givesCheck){
            Xq::Move bmv[256]; int bn=b.genLegal(-1,bmv,256);
            res = (bn==0) ? 1 : blackAllLost(b,remaining-1,cx);
        }
        b.unmakeMove(mv[i]);
        if(res!=0){ if(res==1) cx.tt[key]=remaining; return res; }
    }
    return 0;
}

// 在 maxPlies 层内找最短杀, 返回层数; 0 = 没找到
inline int mateDepth(Xq::Board& b,int maxPlies,long long budget=8000000){
    for(int plies=1; plies<=maxPlies; plies++){
        Ctx cx; cx.budget=budget;
        if(redMate(b,plies,cx)>0) return plies;
    }
    return 0;
}

inline void mainLine(Xq::Board& b,int remaining,std::vector<Xq::Move>& pv){
    if(remaining<=0) return;
    Xq::Move mv[256]; int n=b.genLegal(1,mv,256);
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool check=b.inCheck(-1);
        Xq::Move bmv[256]; int bn=b.genLegal(-1,bmv,256);
        int ok=0;
        if(check){
            if(bn==0) ok=1;
            else { Ctx c2; c2.budget=20000000; ok = blackAllLost(b,remaining-1,c2)==1; }
        }
        if(ok){
            pv.push_back(mv[i]);
            if(bn>0){
                for(int j=0;j<bn;j++){
                    b.makeMove(bmv[j]);
                    Ctx c3; c3.budget=20000000;
                    bool w = redMate(b,remaining-2,c3)==1;
                    if(w){ pv.push_back(bmv[j]); mainLine(b,remaining-2,pv); b.unmakeMove(bmv[j]); break; }
                    b.unmakeMove(bmv[j]);
                }
            }
            b.unmakeMove(mv[i]);
            return;
        }
        b.unmakeMove(mv[i]);
    }
}

// ---------- 通用杀棋搜索(任意一方; checkOnly=false 时允许非将军着法) ----------
// 用于"惊险残局"校验: 红方要被证明能连照杀, 同时要验证"不将军就招来黑方反杀"。
inline int forceMate(Xq::Board& b,int side,int remaining,Ctx& cx,bool checkOnly);
inline int sideAllLost(Xq::Board& b,int side,int remaining,Ctx& cx,bool checkOnly);

inline int sideAllLost(Xq::Board& b,int side,int remaining,Ctx& cx,bool checkOnly){
    if(remaining<=0) return 0;
    if(++cx.nodes > cx.budget) return -1;
    Xq::Move mv[256];
    int n=b.genLegal(side,mv,256);
    if(n==0) return 1;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        int r=forceMate(b,-side,remaining-1,cx,checkOnly);
        b.unmakeMove(mv[i]);
        if(r!=1) return r;
    }
    return 1;
}

inline int forceMate(Xq::Board& b,int side,int remaining,Ctx& cx,bool checkOnly){
    if(remaining<=0) return 0;
    if(++cx.nodes > cx.budget) return -1;
    uint64_t key=b.computeHash() ^ (side==1 ? 0ull : 0x9E3779B97F4A7C15ull);
    auto it=cx.tt.find(key);
    if(it!=cx.tt.end() && it->second>=remaining) return 1;
    Xq::Move mv[256];
    int n=b.genLegal(side,mv,256);
    if(n==0) return 0;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool ok = !checkOnly || b.inCheck(-side);
        int res=0;
        if(ok){
            Xq::Move dm[256]; int dn=b.genLegal(-side,dm,256);
            res = (dn==0) ? 1 : sideAllLost(b,-side,remaining-1,cx,checkOnly);
        }
        b.unmakeMove(mv[i]);
        if(res!=0){ if(res==1) cx.tt[key]=remaining; return res; }
    }
    return 0;
}

// side 在 maxPlies 层内能否强杀对方(默认要求每步将军)
inline int mateInFor(Xq::Board& b,int side,int maxPlies,bool checkOnly=true,long long budget=6000000){
    for(int plies=1; plies<=maxPlies; plies++){
        Ctx cx; cx.budget=budget;
        if(forceMate(b,side,plies,cx,checkOnly)>0) return plies;
    }
    return 0;
}

// 统计红方"不将军"的静着数, 以及其中走完就招来黑方 K 层内反杀的个数
inline void quietMoveDanger(Xq::Board& b,int K,int& quiet,int& quietLost){
    quiet=0; quietLost=0;
    Xq::Move mv[256]; int n=b.genLegal(1,mv,256);
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        if(!b.inCheck(-1)){
            quiet++;
            Ctx c; c.budget=1500000;
            if(forceMate(b,-1,K,c,false)==1) quietLost++;
        }
        b.unmakeMove(mv[i]);
    }
}
// ---------- 合法性审计 ----------

// 象的合法点位: 象从 (0,2)/(0,6)(红方镜像) 出发走"田"字, 全盘只能停在这 7 个点。
// 单看"偶行偶列"是不够的: (2,2)/(2,6)/(4,0)/(4,4)/(4,8)/(0,4) 同样是偶行偶列,
// 但 (r+c) mod 4 与起点不同, 象永远走不到 —— 曾据此摆出过"象在(2,6)"这种不可能的局面。
inline bool elephantSpot(int side,int r,int c){
    static const int BLK[7][2]={{0,2},{0,6},{2,0},{2,4},{2,8},{4,2},{4,6}};
    static const int RED[7][2]={{9,2},{9,6},{7,0},{7,4},{7,8},{5,2},{5,6}};
    const int (*set)[2] = (side==1)? RED : BLK;
    for(int i=0;i<7;i++) if(set[i][0]==r && set[i][1]==c) return true;
    return false;
}

inline int auditPosition(Xq::Board& d, bool verbose=true){
    using namespace Xq;
    int problems=0;
    int redK=0, blkK=0;
#define REPORT(...) do{ if(verbose) printf(__VA_ARGS__); problems++; }while(0)
    for(int r=0;r<10;r++)for(int c=0;c<9;c++){
        int p=d.b[r][c]; if(!p) continue;
        int side=p>0?1:-1, t=absv(p);
        if(t==KING){
            if(side==1) redK++; else blkK++;
            bool ok = (side==1)? (r>=7&&r<=9&&c>=3&&c<=5) : (r>=0&&r<=2&&c>=3&&c<=5);
            if(!ok) REPORT("    ! 将帅出九宫 side=%d (%d,%d)\n",side,r,c);
        } else if(t==ADVISOR){
            bool ok = (side==-1)? (((r==0||r==2)&&(c==3||c==5)) || (r==1&&c==4))
                                : (((r==7||r==9)&&(c==3||c==5)) || (r==8&&c==4));
            if(!ok) REPORT("    ! 士不在合法斜线点 side=%d (%d,%d)\n",side,r,c);
        } else if(t==ELEPHANT){
            if(!elephantSpot(side,r,c)) REPORT("    ! 象不在合法象位(只能停 7 个田字点) side=%d (%d,%d)\n",side,r,c);
        } else if(t==PAWN){
            if(side==1  && (r<0 || r>6)) REPORT("    ! 红兵位置异常 (%d,%d)\n",r,c);
            if(side==-1 && (r<3 || r>9)) REPORT("    ! 黑卒位置异常 (%d,%d)\n",r,c);
        }
    }
    if(redK!=1) REPORT("    ! 红帅数量=%d\n",redK);
    if(blkK!=1) REPORT("    ! 黑将数量=%d\n",blkK);
    int rr=-1,rc=-1,br=-1,bc=-1;
    for(int r=0;r<10;r++)for(int c=0;c<9;c++){
        if(d.b[r][c]==KING){ rr=r; rc=c; }
        if(d.b[r][c]==-KING){ br=r; bc=c; }
    }
    if(rr>=0 && br>=0 && rc==bc){
        int between=0;
        for(int r=br+1;r<rr;r++) if(d.b[r][rc]) between++;
        if(between==0) REPORT("    ! 将帅照面(列 %d 无遮挡)\n",rc);
    }
    if(d.inCheck(-1)) REPORT("    ! 开局黑方已被将军(起始局面不合法)\n");
    if(d.inCheck(1))  REPORT("    ! 开局红方已被将军(起始局面不合法)\n");
#undef REPORT
    return problems;
}

inline Xq::Board makeBoard(const int* bd){
    Xq::Board b; b.reset();
    for(int r=0;r<10;r++)for(int c=0;c<9;c++) b.b[r][c]=bd[r*9+c];
    b.syncKings();
    return b;
}

inline void dumpBoard(const int* bd){
    for(int r=0;r<10;r++){
        for(int c=0;c<9;c++){
            int p=bd[r*9+c], t=Xq::absv(p);
            char ch='.';
            switch(t){
                case Xq::KING: ch='K'; break;     case Xq::ADVISOR: ch='A'; break;
                case Xq::ELEPHANT: ch='E'; break; case Xq::HORSE: ch='H'; break;
                case Xq::ROOK: ch='R'; break;     case Xq::CANNON: ch='C'; break;
                case Xq::PAWN: ch='P'; break;     default: ch='.';
            }
            if(p<0) ch=(char)(ch-'A'+'a');
            putchar(ch);
        }
        putchar('\n');
    }
}

} // namespace EgCore

#endif
