// xiangqi.hpp - 中国象棋核心：规则、走法生成、将军/胜负/和棋判定、AI引擎
// 红方为正(+, 帅=1 仕=2 相=3 马=4 车=5 炮=6 兵=7)，黑方为负
#pragma once
#include <vector>
#include <cstring>
#include <cstdint>
#include <atomic>
#include <chrono>
#include <algorithm>
#include <random>
#include <string>

namespace Xq {

enum : int { EMPTY=0, KING=1, ADVISOR=2, ELEPHANT=3, HORSE=4, ROOK=5, CANNON=6, PAWN=7 };

inline int absv(int p){ return p<0?-p:p; }
inline int sideOf(int p){ return p>0?1:(p<0?-1:0); }

struct Move {
    int fr, fc, tr, tc;   // from/to (row,col)
    int captured;         // piece at target before move (0 if none)
};

inline constexpr int INPALACE_TOP[2] = {0,7};   // black top row=0, red top row=7

class Board {
public:
    int b[10][9];
    // 将帅位置缓存: 下标 side+1 (1=红, 2=黑)。仅 makeMove/unmakeMove 维护,
    // 任何"直接改写 b[][]"的载入路径都必须调用 syncKings() 重建缓存。
    int kr[3]={0,9,0}, kc[3]={0,4,4};
    uint64_t zob;                      // 局面哈希(用于和棋/重复检测)

    // Zobrist 随机表: [piece(1..13, 正负映射)][square]
    inline static uint64_t zt[15][90] = {};
    inline static std::mt19937_64 zrng{1234567890123456789ULL};
    inline static bool zinit=false;

    static void initZob(){
        if(zinit) return;
        zrng.seed(1234567890123456789ULL);
        for(int p=1;p<15;p++)for(int s=0;s<90;s++) zt[p][s]=zrng();
        zinit=true;
    }
    uint64_t computeHash()const{
        uint64_t h=0;
        for(int r=0;r<10;r++)for(int c=0;c<9;c++){
            int p=b[r][c]; if(!p) continue;
            int idx = p>0 ? p : (7-p); // 红1..7, 黑8..14
            int sq=r*9+c;
            h ^= zt[idx][sq];
        }
        return h;
    }
    Board(){ initZob(); reset(); }

    void reset(){
        const int back[9] = {ROOK,HORSE,ELEPHANT,ADVISOR,KING,ADVISOR,ELEPHANT,HORSE,ROOK};
        std::memset(b,0,sizeof b);
        for(int c=0;c<9;c++){ b[0][c]=-back[c]; b[9][c]=back[c]; }
        b[2][1]=-CANNON; b[2][7]=-CANNON;
        b[7][1]=CANNON;  b[7][7]=CANNON;
        b[3][0]=b[3][2]=b[3][4]=b[3][6]=b[3][8]=-PAWN;
        b[6][0]=b[6][2]=b[6][4]=b[6][6]=b[6][8]= PAWN;
        kr[1]=9;kc[1]=4; kr[2]=0;kc[2]=4;
        zob=0;
    }

    bool inBounds(int r,int c)const{ return r>=0&&r<10&&c>=0&&c<9; }

    // 重建将帅位置缓存(扫描全盘)。用于自定义局面载入后同步。
    void syncKings(){
        for(int i=1;i<=2;i++){ kr[i]=-1; kc[i]=-1; }
        for(int r=0;r<10;r++)for(int c=0;c<9;c++){
            int p=b[r][c];
            if(absv(p)!=KING) continue;
            int idx=(sideOf(p)==1)?1:2;
            kr[idx]=r; kc[idx]=c;
        }
    }

    // 取将/帅位置。缓存位于"该格确实是该方将帅"时才可信, 否则回退扫描全盘,
    // 避免任何缓存不同步导致"将帅被吃还不判负"。
    void findKing(int side,int& r,int& c)const{
        int idx=(side==1)?1:2;
        int rr=kr[idx], cc=kc[idx];
        if(rr>=0&&rr<10&&cc>=0&&cc<9&&b[rr][cc]!=0&&absv(b[rr][cc])==KING&&sideOf(b[rr][cc])==side){
            r=rr; c=cc; return;
        }
        for(int i=0;i<10;i++)for(int j=0;j<9;j++){
            int p=b[i][j];
            if(p!=0&&absv(p)==KING&&sideOf(p)==side){ r=i; c=j; return; }
        }
        r=-1; c=-1;
    }

    // 判断 (r,c) 是否被 att(1红/-1黑) 攻击
    bool attacked(int r,int c,int att)const{
        if(!inBounds(r,c)) return true;
        // 兵/卒: 正前方 + 过河后的左右(横向控制同排相邻格)
        // 旧版只算"正前方", 漏了过河兵卒的横向攻击 —— 帅/将可以走进"贴脸的卒"旁边,
        // 界面上表现为提示给出非法着法, 且被卒横吃也不判将军。
        if(att==1){
            if(r+1<=9 && b[r+1][c]==PAWN) return true;          // 红兵向上吃
            if(r<=4){                                           // 红兵已过河: 左右控制
                if(c>=1 && b[r][c-1]==PAWN) return true;
                if(c+1<9 && b[r][c+1]==PAWN) return true;
            }
        } else {
            if(r-1>=0 && b[r-1][c]==-PAWN) return true;         // 黑卒向下吃
            if(r>=5){                                           // 黑卒已过河: 左右控制
                if(c>=1 && b[r][c-1]==-PAWN) return true;
                if(c+1<9 && b[r][c+1]==-PAWN) return true;
            }
        }
        // 马
        static const int mdr[8]={-1,-1,1,1,-2,-2,2,2};
        static const int mdc[8]={-2,2,-2,2,-1,1,-1,1};
        for(int i=0;i<8;i++){
            int mr=r-mdr[i], mc=c-mdc[i];
            if(!inBounds(mr,mc)||b[mr][mc]!=att*HORSE) continue;
            int lr,mc2;
            if(absv(mdr[i])==1){ lr=mr; mc2=mc+(mdc[i]>0?1:-1); }
            else               { lr=mr+(mdr[i]>0?1:-1); mc2=mc; }
            if(b[lr][mc2]==0) return true;
        }
        // 车 / 将帅照面 / 炮
        static const int dr[4]={-1,1,0,0}, dc[4]={0,0,-1,1};
        for(int d=0;d<4;d++){
            int cr=r+dr[d], cc=c+dc[d];
            while(inBounds(cr,cc)){
                int p=b[cr][cc];
                if(p!=0){
                    if(sideOf(p)==att){
                        if(absv(p)==ROOK) return true;
                        if(absv(p)==KING && dc[d]==0) return true; // 该方向第一子为帅 → 纵向照面
                    }
                    // 第一个子(任意方)作炮架，找第二个子是否为炮(炮攻击)
                    int c2=cr+dr[d], c3=cc+dc[d];
                    while(inBounds(c2,c3)){
                        int p2=b[c2][c3];
                        if(p2!=0){ if(absv(p2)==CANNON && sideOf(p2)==att) return true; break; }
                        c2+=dr[d]; c3+=dc[d];
                    }
                    break; // 该方向已被第一子挡住，检查其余方向
                }
                cr+=dr[d]; cc+=dc[d];
            }
        }
        return false;
    }

    bool inCheck(int side)const{
        int kr,kc; findKing(side,kr,kc);
        if(kr<0) return true;
        return attacked(kr,kc,-side);
    }

    void makeMove(const Move& m){
        int p=b[m.fr][m.fc];
        b[m.tr][m.tc]=p; b[m.fr][m.fc]=0;
        if(absv(p)==KING){ int idx=(sideOf(p)==1)?1:2; kr[idx]=m.tr; kc[idx]=m.tc; }
    }
    void unmakeMove(const Move& m){
        int p=b[m.tr][m.tc];
        b[m.fr][m.fc]=p; b[m.tr][m.tc]=m.captured;
        if(absv(p)==KING){ int idx=(sideOf(p)==1)?1:2; kr[idx]=m.fr; kc[idx]=m.fc; }
    }

    // 生成伪走法(未校验将帅安全)
    int genPseudo(int side, Move* out, int cap)const{
        int n=0;
        int rlo=(side==1)?7:0; // 九宫行范围: 红7..9, 黑0..2 (帅/仕用 rlo..rlo+2)
        for(int r=0;r<10 && n<cap;r++)for(int c=0;c<9 && n<cap;c++){
            int p=b[r][c];
            if(sideOf(p)!=side) continue;
            int t=absv(p);
            auto tryMove=[&](int tr,int tc){
                if(!inBounds(tr,tc)) return;
                int q=b[tr][tc];
                if(sideOf(q)==side) return; // 不能吃己方
                // 象棋中不存在"吃将"着法: 对方将帅可被攻击即为将军/将死, 不能真的提子。
                // 排除后, 任何"吃掉对方将帅"的荒谬着法都不会出现在走法表里。
                if(q!=0 && absv(q)==KING) return;
                Move m; m.fr=r;m.fc=c;m.tr=tr;m.tc=tc;m.captured=q;
                out[n++]=m;
            };
            if(t==KING){
                for(int k=0;k<4;k++){
                    static const int kdr[4]={-1,1,0,0},kdc[4]={0,0,-1,1};
                    int tr=r+kdr[k], tc=c+kdc[k];
                    if(tr>=rlo&&tr<=rlo+2&&tc>=3&&tc<=5) tryMove(tr,tc);
                }
            } else if(t==ADVISOR){
                for(int k=0;k<4;k++){
                    static const int adr[4]={-1,-1,1,1},adc[4]={-1,1,-1,1};
                    int tr=r+adr[k], tc=c+adc[k];
                    if(tr>=rlo&&tr<=rlo+2&&tc>=3&&tc<=5) tryMove(tr,tc);
                }
            } else if(t==ELEPHANT){
                for(int k=0;k<4;k++){
                    static const int edr[4]={-2,-2,2,2},edc[4]={-2,2,-2,2};
                    int tr=r+edr[k], tc=c+edc[k];
                    if(!inBounds(tr,tc)) continue;
                    // 不能过河
                    if(side==1 && (tr<5)) continue;
                    if(side==-1&&(tr>4)) continue;
                    if(b[r+edr[k]/2][c+edc[k]/2]!=0) continue; // 塞象眼
                    tryMove(tr,tc);
                }
            } else if(t==HORSE){
                for(int k=0;k<8;k++){
                    static const int hdr[8]={-2,-2,-1,-1,1,1,2,2};
                    static const int hdc[8]={-1,1,-2,2,-2,2,-1,1};
                    int tr=r+hdr[k], tc=c+hdc[k];
                    if(!inBounds(tr,tc)) continue;
                    int lr,lc;
                    if(absv(hdr[k])==2){ lr=r+hdr[k]/2; lc=c; }
                    else               { lr=r;           lc=c+hdc[k]/2; }
                    if(b[lr][lc]!=0) continue; // 蹩马腿
                    tryMove(tr,tc);
                }
            } else if(t==ROOK){
                for(int k=0;k<4;k++){
                    static const int rdr[4]={-1,1,0,0},rdc[4]={0,0,-1,1};
                    int tr=r+rdr[k], tc=c+rdc[k];
                    while(inBounds(tr,tc)){
                        int q=b[tr][tc];
                        if(q==0){ Move m;m.fr=r;m.fc=c;m.tr=tr;m.tc=tc;m.captured=0; out[n++]=m; if(n>=cap)return n; }
                        else { if(sideOf(q)!=side&&absv(q)!=KING){ Move m;m.fr=r;m.fc=c;m.tr=tr;m.tc=tc;m.captured=q; out[n++]=m; if(n>=cap)return n; } break; }
                        tr+=rdr[k]; tc+=rdc[k];
                    }
                }
            } else if(t==CANNON){
                for(int k=0;k<4;k++){
                    static const int cdr[4]={-1,1,0,0},cdc[4]={0,0,-1,1};
                    // 不吃子：平移
                    int tr=r+cdr[k], tc=c+cdc[k];
                    while(inBounds(tr,tc)&&b[tr][tc]==0){
                        Move m;m.fr=r;m.fc=c;m.tr=tr;m.tc=tc;m.captured=0; out[n++]=m; if(n>=cap)return n;
                        tr+=cdr[k]; tc+=cdc[k];
                    }
                    // 吃子：隔一个炮架
                    tr+=cdr[k]; tc+=cdc[k];
                    while(inBounds(tr,tc)&&b[tr][tc]==0){ tr+=cdr[k]; tc+=cdc[k]; }
                    if(inBounds(tr,tc)){
                        int q=b[tr][tc];
                        if(sideOf(q)!=side&&absv(q)!=KING){ Move m;m.fr=r;m.fc=c;m.tr=tr;m.tc=tc;m.captured=q; out[n++]=m; if(n>=cap)return n; }
                    }
                }
            } else if(t==PAWN){
                int fw=(side==1)?-1:1;   // 红向前=row-1
                int tr=r+fw, tc=c;
                if(inBounds(tr,tc)){
                    int q=b[tr][tc];
                    if(sideOf(q)!=side&&absv(q)!=KING){ Move m;m.fr=r;m.fc=c;m.tr=tr;m.tc=tc;m.captured=q; out[n++]=m; if(n>=cap)return n; }
                }
                // 过河后可横走
                bool crossed = (side==1)?(r<=4):(r>=5);
                if(crossed){
                    for(int dc2:{-1,1}){
                        int tc2=c+dc2;
                        if(!inBounds(r,tc2)) continue;
                        int q=b[r][tc2];
                        if(sideOf(q)!=side&&absv(q)!=KING){ Move m;m.fr=r;m.fc=c;m.tr=r;m.tc=tc2;m.captured=q; out[n++]=m; if(n>=cap)return n; }
                    }
                }
            }
        }
        return n;
    }

    // 生成合法走法(确保走完后己方将/帅安全)。就地make/unmake，避免整盘拷贝
    int genLegal(int side, Move* out, int cap){
        Move ps[256];
        int np=genPseudo(side,ps,256);
        int n=0;
        for(int i=0;i<np && n<cap;i++){
            const Move& m=ps[i];
            makeMove(m);
            bool ok=!inCheck(side);
            unmakeMove(m);
            if(ok) out[n++]=m;
        }
        return n;
    }

    bool hasLegal(int side){
        Move mv[256];
        return genLegal(side,mv,256)>0;
    }
};

// ============ 评估 ============
// 棋子基础价值(单位:厘分，车约900)
inline int pieceValue(int t,int crossed){ // crossed: 兵过河
    switch(t){
        case PAWN:   return crossed?200:100;
        case CANNON: return 450;
        case ROOK:   return 900;
        case HORSE:  return 400;
        case ELEPHANT:return 200;
        case ADVISOR:return 200;
        case KING:   return 100000;
    }
    return 0;
}

// 位置加成表(红方视角，红在下方行7-9)。黑方用 (9-r, c)
static const int PST_ROOK[10][9]={
    {-6,0,0,2,4,2,0,0,-6},{-8,2,4,8,10,8,4,2,-8},{-2,4,8,10,12,10,8,4,-2},
    {-2,8,10,14,16,14,10,8,-2},{0,8,10,14,16,14,10,8,0},{0,6,8,12,14,12,8,6,0},
    {0,6,8,10,12,10,8,6,0},{-2,4,6,8,10,8,6,4,-2},{-4,4,4,6,8,6,4,4,-4},
    {-6,0,2,4,6,4,2,0,-6}};
static const int PST_HORSE[10][9]={
    {-8,-4,-2,-2,-2,-2,-2,-4,-8},{-4,0,4,2,2,2,4,0,-4},{-4,0,4,6,6,6,4,0,-4},
    {-2,2,6,8,10,8,6,2,-2},{-2,4,8,10,12,10,8,4,-2},{-2,4,8,10,12,10,8,4,-2},
    {-2,2,6,8,10,8,6,2,-2},{-2,0,4,6,8,6,4,0,-2},{-4,0,2,4,6,4,2,0,-4},
    {-8,-4,-2,-4,-4,-4,-2,-4,-8}};
static const int PST_CANNON[10][9]={
    {0,0,4,0,0,0,4,0,0},{0,4,6,8,6,8,6,4,0},{0,4,8,10,8,10,8,4,0},
    {0,4,8,8,8,8,8,4,0},{0,4,8,8,8,8,8,4,0},{0,2,6,8,8,8,6,2,0},
    {0,2,4,6,6,6,4,2,0},{0,2,4,6,6,6,4,2,0},{0,0,2,4,4,4,2,0,0},
    {0,0,2,0,0,0,2,0,0}};
static const int PST_PAWN[10][9]={
    {0,0,0,60,90,60,0,0,0},{0,0,0,60,80,60,0,0,0},{0,0,20,40,70,40,20,0,0},
    {0,10,20,40,60,40,20,10,0},{10,10,20,50,60,50,20,10,10},{10,20,30,50,60,50,30,20,10},
    {20,30,40,50,60,50,40,30,20},{30,40,50,60,70,60,50,40,30},{0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0}};
static const int PST_ADVISOR[10][9]={
    {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,20,0,0,0,0},
    {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0},{0,0,0,30,0,30,0,0,0},{0,0,0,0,30,0,0,0,0},
    {0,0,0,0,30,0,0,0,0}};
static const int PST_ELEPHANT[10][9]={
    {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0},{0,0,20,0,0,0,20,0,0},{0,0,0,0,0,0,0,0,0},
    {0,20,0,0,0,0,0,20,0}};
static const int PST_KING[10][9]={
    {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,10,0,0,0,0},
    {0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},{0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0},{0,0,0,10,10,10,0,0,0},{0,0,0,20,20,20,0,0,0},
    {0,0,0,10,20,10,0,0,0}};

inline int pstVal(int t,int r,int c,int side){
    int rr = (side==1)? r : (9-r);
    switch(t){
        case ROOK:   return PST_ROOK[rr][c];
        case HORSE:  return PST_HORSE[rr][c];
        case CANNON: return PST_CANNON[rr][c];
        case PAWN:   return PST_PAWN[rr][c];
        case ADVISOR:return PST_ADVISOR[rr][c];
        case ELEPHANT:return PST_ELEPHANT[rr][c];
        case KING:   return PST_KING[rr][c];
    }
    return 0;
}

// 从 side 视角的静态评估(正值对 side 有利)
inline int evaluate(const Board& b, int side){
    int red=0, blk=0;
    for(int r=0;r<10;r++)for(int c=0;c<9;c++){
        int p=b.b[r][c];
        if(p==0) continue;
        int t=absv(p), s=sideOf(p);
        int v=pieceValue(t, t==PAWN && ((s==1&&r<=4)||(s==-1&&r>=5))) + pstVal(t,r,c,s);
        if(s==1) red+=v; else blk+=v;
    }
    // 略加行棋方节奏
    return (side==1)? (red-blk) : (blk-red);
}

// ============ AI引擎 ============
class Engine {
public:
    std::atomic<bool> stop{false};
    std::atomic<int> nodes{0};
    Move best{0,0,0,0,0};
    int searchedDepth=0;
    int level=4;                 // 1..6
    std::mt19937 rng{std::random_device{}()};
    Engine(){}                                  // 默认: 随机种子(对局多样性)
    explicit Engine(uint64_t seed){ rng.seed(seed); }   // 注入种子: 自检/测试确定性

    int maxDepth(int lv)const{ static const int d[6]={2,3,4,4,5,6}; return d[lv-1]; }
    // 难度梯度: 入门/初级靠"接近最佳的随机"制造失误率, 进阶起为确定性搜索。
    // 进阶时限取 1.2s(原先 1.8s): 复杂中局常只能完成 3 层, 与初级(3 层)差距收窄,
    // 但仍因无随机失误而稳定占优。
    double timeLimit(int lv)const{ static const double t[6]={0.6,1.0,1.2,2.6,5.0,8.0}; return t[lv-1]*timeScale; }
    double timeScale=1.0;        // 仅测试(自对弈标定/快速回归)使用; 默认 1.0

private:
    std::chrono::steady_clock::time_point deadline;
    int tcNode=0;
    bool checkStop(){                      // 时限+外部停止，按节点节流
        if(stop) return true;
        if(++tcNode>=1024){ tcNode=0; if(std::chrono::steady_clock::now()>deadline){ stop=true; return true; } }
        return false;
    }
    void setDeadline(double sec){
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds((long long)(sec*1000));
    }

private:
    std::vector<Move> ps;        // scratch
    // 走法排序：按吃子价值(MVV-LVA)
    void order(Board& b, std::vector<Move>& mv){
        // insertion sort by captured value desc, mover value asc
        std::stable_sort(mv.begin(), mv.end(), [&](const Move&a,const Move&x){
            int va = (a.captured?pieceValue(absv(a.captured),false):0) - (a.captured?pieceValue(absv(b.b[a.fr][a.fc]),false):0);
            int vx = (x.captured?pieceValue(absv(x.captured),false):0) - (x.captured?pieceValue(absv(b.b[x.fr][x.fc]),false):0);
            return va>vx;
        });
    }

    // 静态搜索(只吃子)
    int quiesce(Board& b, int side, int alpha, int beta){
        if(checkStop()) return 0;
        nodes.fetch_add(1);
        int stand=evaluate(b,side);
        if(stand>=beta) return beta;
        if(stand>alpha) alpha=stand;
        Move mv[256];
        int nm=b.genLegal(side,mv,256);
        std::vector<Move> caps;
        for(int i=0;i<nm;i++) if(mv[i].captured!=0) caps.push_back(mv[i]);
        if(caps.empty()) return alpha;
        order(b,caps);
        for(auto&m: caps){
            b.makeMove(m);
            int v=-quiesce(b,-side,-beta,-alpha);
            b.unmakeMove(m);
            if(stop) return 0;
            if(v>=beta) return beta;
            if(v>alpha) alpha=v;
        }
        return alpha;
    }

    int search(Board& b, int side, int depth, int alpha, int beta){
        if(checkStop()) return 0;
        nodes.fetch_add(1);
        if(depth==0) return quiesce(b,side,alpha,beta);
        Move mv[256];
        int nm=b.genLegal(side,mv,256);
        if(nm==0){
            // 无子可动：被将死或被困毙 → 输
            return -1000000 + (nodes.load() & 1023);
        }
        std::vector<Move> moves(mv,mv+nm);
        order(b,moves);
        int best=-1000000000;
        for(auto&m: moves){
            b.makeMove(m);
            int v=-search(b,-side,depth-1,-beta,-alpha);
            b.unmakeMove(m);
            if(stop) return 0;
            if(v>best){ best=v; }
            if(best>alpha) alpha=best;
            if(alpha>=beta) break;
        }
        return best;
    }

public:
    // 迭代加深，返回最佳走法(已选)
    void think(const Board& start, int side){
        stop=false; nodes=0; searchedDepth=0;
        Board b=start;
        Move mv[256];
        int nm=b.genLegal(side,mv,256);
        if(nm==0){ best=Move{-1,-1,-1,-1,0}; return; }   // 无合法走法: 明确无效标记(fr<0)
        std::vector<Move> root(mv,mv+nm);
        order(b,root);
        int maxd=maxDepth(level);
        double tlim=timeLimit(level);
        setDeadline(tlim);
        auto t0=std::chrono::steady_clock::now();
        Move bestMove=root[0];
        int lastBestScore=-1000000000;                 // 最后一层完成时的最佳分(用于判断是否已找到必杀)
        for(int d=1; d<=maxd && !stop; d++){
            int alpha=-1000000000;
            Move cur=root[0];
            bool completed=true;
            for(auto&m: root){
                b.makeMove(m);
                int v=-search(b,-side,d-1,-1000000000,-alpha);
                b.unmakeMove(m);
                if(stop){ completed=false; break; }
                if(v>alpha){ alpha=v; cur=m; }
                if(alpha>900000) break; // 必杀
            }
            if(!completed) break;        // 本层未完成，保留已完成深度的 best
            bestMove=cur;
            best=bestMove;               // 每完成一层立即持久化
            lastBestScore=alpha;
            searchedDepth=d;
            auto now=std::chrono::steady_clock::now();
            double el=std::chrono::duration<double>(now-t0).count();
            if(el>tlim) break;
        }
        best=bestMove;
        // 低难度"接近最佳"随机: 根着法在主搜索里走窄窗口(alpha-beta), 非最佳着法返回的是
        // 界限值而非真实分, 直接比较会把大量着法误判为并列 → 随机后反而更弱。
        // 这里用静态搜索给每个根着法重打一次可靠分, 再在"与最佳差距 ≤ margin"的着法里随机。
        // 档位越高 margin / 概率越小, 形成平滑的难度梯度; 大师、国手无随机。
        if(level<6 && root.size()>1 && !stop && lastBestScore<=900000){
            int margin = (level==1)?220 : (level==2)?60 : (level==3)?70 : (level==4)?30 : 12;
            int permille= (level==1)?820 : (level==2)?300 : (level==3)?300 : (level==4)?110 : 40;
            if((int)(rng()%1000) < permille){
                std::vector<std::pair<int,Move>> sh; sh.reserve(root.size());
                for(auto&m: root){
                    b.makeMove(m);
                    int s=-quiesce(b,-side,-1000000000,1000000000);
                    b.unmakeMove(m);
                    if(stop) break;
                    sh.emplace_back(s,m);
                }
                if(!sh.empty() && !stop){
                    int bs=-1000000000;
                    for(auto&e: sh) bs=std::max(bs,e.first);
                    std::vector<Move> cand;
                    for(auto&e: sh) if(e.first>=bs-margin) cand.push_back(e.second);
                    cand.push_back(bestMove);      // 深度搜索的最佳着法始终保留, 不被浅层低估淘汰
                    best=cand[(size_t)(rng()%cand.size())];
                }
            }
        }
    }
};

} // namespace Xq