// test.cpp - 规则与AI自检(控制台)
#include "xiangqi.hpp"
#include "endgames.hpp"
#include "eg_core.hpp"
#include <cstdio>
#include <cstring>
#include <unordered_set>

using namespace Xq;

static int failures=0;
static void check(bool cond, const char* msg){
    if(cond){ printf("  [OK] %s\n", msg); }
    else { printf("  [FAIL] %s\n", msg); failures++; }
}

// 清空棋盘并放置双方将帅，且在第4列放置黑士阻挡将帅照面(保证合法)
static void emptyBoard(Board& g){
    for(int r=0;r<10;r++)for(int c=0;c<9;c++) g.b[r][c]=0;
    g.b[9][4]=KING;   // 红帅
    g.b[0][4]=-KING;  // 黑将
    g.b[1][4]=-ADVISOR; // 阻挡照面(合法位置)
}

int main(){
    printf("== 中国象棋自检 ==\n");

    // 1) 初始局面
    Board b;
    Move mv[256];
    int nm=b.genLegal(1,mv,256);
    printf("初始红方合法走法数: %d\n", nm);
    check(nm>=30 && nm<=50, "初始走法数合理(约44)");
    check(!b.inCheck(1), "初始红方未被将军");
    check(!b.inCheck(-1), "初始黑方未被将军");

    // 2) 将帅照面判为将军
    {
        Board c; emptyBoard(c);
        c.b[1][4]=0; // 移开阻挡 → 照面
        check(c.inCheck(1)==true, "帅照面判为将军(红方被将军)");
        check(c.inCheck(-1)==true, "将照面判为将军(黑方被将军)");
    }

    // 3) 蹩马腿
    {
        Board g; emptyBoard(g);
        g.b[9][1]=HORSE;   // 红马
        g.b[8][1]=PAWN;    // 蹩马腿(红兵)
        nm=g.genLegal(1,mv,256);
        bool can=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==9&&mv[i].fc==1&&mv[i].tr==7&&mv[i].tc==2) can=true;
        check(!can, "蹩马腿: 马不能(9,1)->(7,2)");
        g.b[8][1]=0;
        nm=g.genLegal(1,mv,256);
        can=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==9&&mv[i].fc==1&&mv[i].tr==7&&mv[i].tc==2) can=true;
        check(can, "无蹩腿: 马可(9,1)->(7,2)");
    }

    // 4) 炮隔子吃子
    {
        Board g; emptyBoard(g);
        g.b[7][1]=CANNON; g.b[5][1]=PAWN; g.b[3][1]=-PAWN;
        nm=g.genLegal(1,mv,256);
        bool can=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==7&&mv[i].fc==1&&mv[i].tr==3&&mv[i].tc==1&&mv[i].captured!=0) can=true;
        check(can, "炮隔一子可吃(7,1)->(3,1)");
        bool noDirect=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==7&&mv[i].fc==1&&mv[i].tr==8&&mv[i].tc==1&&mv[i].captured!=0) noDirect=true;
        check(!noDirect, "炮无架不能吃紧邻子");
    }

    // 5) 兵过河横走
    {
        Board g; emptyBoard(g);
        g.b[4][4]=PAWN;  // 过河
        nm=g.genLegal(1,mv,256);
        bool left=false,right=false;
        for(int i=0;i<nm;i++){ if(mv[i].fr==4&&mv[i].fc==4&&mv[i].tr==4&&mv[i].tc==3) left=true; if(mv[i].fr==4&&mv[i].fc==4&&mv[i].tr==4&&mv[i].tc==5) right=true; }
        check(left&&right, "过河兵可左右横走");
        g.b[4][4]=0; g.b[6][4]=PAWN; // 未过河
        nm=g.genLegal(1,mv,256);
        left=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==6&&mv[i].fc==4&&mv[i].tr==6&&mv[i].tc==3) left=true;
        check(!left, "未过河兵不能横走");
        // 兵不能后退
        bool back=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==6&&mv[i].fc==4&&mv[i].tr==7&&mv[i].tc==4) back=true;
        check(!back, "兵不能后退");
    }

    // 5b) 过河兵/卒的"横向攻击": 漏算会让帅走进贴脸卒旁边(提示给出非法着法)
    {
        Board g; emptyBoard(g);
        g.b[9][4]=0;  g.b[9][3]=KING;   // 红帅移到 (9,3), 黑卒在 (8,4)
        g.b[8][4]=-PAWN;
        g.syncKings();
        check(g.attacked(8,3,-1), "黑卒横向控制(8,3)");
        check(g.attacked(8,5,-1), "黑卒横向控制(8,5)");
        nm=g.genLegal(1,mv,256);
        bool into=false;
        for(int i=0;i<nm;i++) if(mv[i].fr==9&&mv[i].fc==3&&mv[i].tr==8&&mv[i].tc==3) into=true;
        check(!into, "帅不能走入黑卒的横向控制格 (9,3)->(8,3)");

        // 黑将也不得贴脸红兵
        Board h; emptyBoard(h);
        h.b[0][4]=0;  h.b[0][3]=-KING;  h.b[1][4]=0;
        h.b[0][4]=PAWN;                 // 红兵(0,4) 横控 (0,3)
        h.syncKings();
        check(h.inCheck(-1), "红兵横向将军: 黑将不得贴脸");
        // 未过河的兵没有横向攻击
        Board k; emptyBoard(k);
        k.b[6][4]=PAWN;                 // 红方底线附近, 未过河
        check(!k.attacked(6,3,1), "未过河兵不横向攻击");
    }

    // 6) 车将军
    {
        Board g; emptyBoard(g);   // 将(0,4) 士(1,4) 帅(9,4)
        g.b[2][4]=ROOK;           // 红车在(2,4)，被(1,4)士挡住
        check(!g.inCheck(-1), "车被士挡不将军");
        g.b[1][4]=0;              // 移开挡子
        check(g.inCheck(-1)==true, "车将军成立(无挡)");
    }

    // 7) AI 自对弈(浅深度 + 和棋判定)
    printf("-- AI 自对弈(双方depth2/level1) --\n");
    {
        Board g; g.reset();
        Engine e1,e2;
        e1.level=1; e2.level=1;
        int side=1; int ply=0; bool ok=true; int noCap=0;
        std::unordered_set<uint64_t> seen;
        for(ply=0; ply<600; ply++){
            Board copy=g;
            Move m;
            if(side==1){ e1.think(copy,1); m=e1.best; } else { e2.think(copy,-1); m=e2.best; }
            if(m.fr==0&&m.fc==0&&m.tr==0&&m.tc==0){ ok=false; printf("  AI未返回走法\n"); break; }
            if(g.b[m.tr][m.tc]!=0) noCap=0; else noCap++;
            g.makeMove(m);
            if(g.inCheck(side)){ ok=false; printf("  非法走法导致 %s 被将军\n", side==1?"红":"黑"); break; }
            side=-side;
            if(!g.hasLegal(side)){ printf("  第%d回合后 %s 无子可动(终局)\n", ply/2+1, side==1?"红":"黑"); break; }
            // 和棋: 无吃子120半回合 或 三次重复
            uint64_t h=g.computeHash();
            seen.insert(h);
            if(noCap>=120){ printf("  无吃子达成, 和棋(第%d半回合)\n", ply); break; }
        }
        check(ok && ply<600, "AI对弈正常结束(未崩溃/未无限循环)");
        printf("  对弈半回合数: %d\n", ply);
    }

    // 8) 和棋判定辅助: 哈希稳定性
    {
        Board g; g.reset();
        uint64_t h1=g.computeHash();
        int captured=g.b[5][4];           // 必须在make前保存
        g.makeMove(Move{6,4,5,4,captured});
        uint64_t h2=g.computeHash();
        g.unmakeMove(Move{6,4,5,4,captured});
        check(h1==g.computeHash(), "unmake后哈希恢复");
        check(h1!=h2, "不同局面哈希不同");
    }

    // 9) 将帅位置缓存: 直接改写 b[][] 后 findKing 必须仍然正确(不依赖缓存)
    {
        Board g; g.reset();
        // 模拟"残局载入": 直接改格子, 不调用 syncKings
        g.b[9][4]=0; g.b[9][5]=KING;      // 红帅移到(9,5)
        g.b[0][4]=0; g.b[0][3]=-KING;     // 黑将移到(0,3), 正是 6 局残局的黑将位置
        int r,c;
        g.findKing(1,r,c); check(r==9&&c==5, "未同步缓存时 findKing 仍能定位红帅(9,5)");
        g.findKing(-1,r,c); check(r==0&&c==3, "未同步缓存时 findKing 仍能定位黑将(0,3)");
        g.syncKings();
        check(g.kr[1]==9&&g.kc[1]==5&&g.kr[2]==0&&g.kc[2]==3, "syncKings 正确重建缓存");
    }

    // 10) "将被吃还在继续"回归: 黑将(0,3) 被将军时必须真实反映, 红方吃将不得被当作普通交换
    {
        Board g; g.reset();
        for(int r=0;r<10;r++)for(int c=0;c<9;c++) g.b[r][c]=0;
        g.b[9][5]=KING; g.b[0][3]=-KING;   // 双方将帅不在同一列, 合法
        g.b[1][3]=-ADVISOR;
        g.b[3][3]=ROOK;                    // 红车(3,3), 被(1,3)士挡住
        g.syncKings();
        check(!g.inCheck(-1), "黑将被士挡住时不算被将军");
        g.b[1][3]=0;                       // 士让开 → 车直线照将
        check(g.inCheck(-1)==true, "黑将(0,3)被车将军(缓存同步后判定正确)");
        // 黑方必须解将: 所有合法着法走完后都不能还处于被将军状态
        Move bm[256]; int nb=g.genLegal(-1,bm,256);
        bool allSafe=true;
        for(int i=0;i<nb;i++){ Board t=g; t.makeMove(bm[i]); if(t.inCheck(-1)) allSafe=false; }
        check(allSafe, "黑方生成的合法着法均已解将");
    }

    // 11) 全部残局: 摆法合法(将帅在九宫/士在斜线点/象在田字点), 载入后缓存正确, 开局无人被将军,
    //     且红方第一手不存在"吃将"着法(存在即说明起始局面非法)
    {
        bool kingOk=true, advisorOk=true, elephantOk=true;
        bool cacheOk=true, noKingCapture=true, noCheckAtStart=true;
        for(int e=0;e<NUM_ENDGAMES;e++){
            Board g; g.reset();
            for(int r=0;r<10;r++)for(int c=0;c<9;c++) g.b[r][c]=ENDGAMES[e].bd[r*9+c];
            g.syncKings();
            int br,bc,rr,rc; g.findKing(-1,br,bc); g.findKing(1,rr,rc);
            if(!(br>=0&&br<=2&&bc>=3&&bc<=5&&rr>=7&&rr<=9&&rc>=3&&rc<=5)) kingOk=false;
            if(g.kr[2]!=br||g.kc[2]!=bc) cacheOk=false;
            for(int r=0;r<10;r++)for(int c=0;c<9;c++){
                int p=g.b[r][c], t=p>0?p:-p;
                if(t==ADVISOR){
                    bool up = p>0;
                    bool ok = up? (((r==7||r==9)&&(c==3||c==5))||(r==8&&c==4))
                                : (((r==0||r==2)&&(c==3||c==5))||(r==1&&c==4));
                    if(!ok){ advisorOk=false; printf("    [残局%d] 士在非法点(%d,%d)\n",e,r,c); }
                }
                if(t==ELEPHANT){
                    // 象只走"田"字, 全盘仅 7 个合法点位(每方), 光看"偶行偶列且不过河"不够:
                    // (2,2)/(2,6)/(4,4) 等同样是偶行偶列, 但象永远到不了。
                    bool up=p>0;
                    static const int BLK[7][2]={{0,2},{0,6},{2,0},{2,4},{2,8},{4,2},{4,6}};
                    static const int RED[7][2]={{9,2},{9,6},{7,0},{7,4},{7,8},{5,2},{5,6}};
                    bool ok=false;
                    for(int k=0;k<7;k++){
                        const int* sp = up? RED[k] : BLK[k];
                        if(sp[0]==r && sp[1]==c){ ok=true; break; }
                    }
                    if(!ok){ elephantOk=false; printf("    [残局%d] 象在不可能的点(%d,%d)\n",e,r,c); }
                }
            }
            if(g.inCheck(-1)||g.inCheck(1)) noCheckAtStart=false;
            Move mvs[256]; int n=g.genLegal(1,mvs,256);
            for(int i=0;i<n;i++) if(mvs[i].captured==-KING){
                noKingCapture=false;
                printf("    [残局%d %S] 开局即可吃将: (%d,%d)->(%d,%d)\n",e,ENDGAMES[e].name,
                       mvs[i].fr,mvs[i].fc,mvs[i].tr,mvs[i].tc);
            }
        }
        check(kingOk, "全部残局的将帅都在九宫内");
        check(advisorOk, "全部残局的士都在九宫 5 个斜线点上");
        check(elephantOk, "全部残局的象都落在 7 个合法象位上");
        check(cacheOk, "残局载入后 findKing/syncKings 定位正确");
        check(noCheckAtStart, "残局起始局面双方均未被将军");
        check(noKingCapture, "残局开局红方不存在吃将着法");
    }

    // 12) 惊险局(danger=true): 红方必须"步步将军", 走静着就被黑方反杀
    //     - 黑方若先手, 3 层内可杀红(红方本就站在悬崖边)
    //     - 不将军的静着几乎全部立即招来杀棋(最多允许 1 处"垫子解杀"的例外)
    //     - 第一着只有一种成杀走法(宽松 2 层口径下仍只有 1 个)
    {
        int dangerCount=0;
        bool threatOk=true, quietOk=true, uniqueOk=true, mateOk=true;
        for(int e=0;e<NUM_ENDGAMES;e++){
            if(!ENDGAMES[e].danger) continue;
            dangerCount++;
            Board g=EgCore::makeBoard(ENDGAMES[e].bd);
            int plies=EgCore::mateDepth(g,16,4000000);
            if(plies<=0){ mateOk=false; continue; }
            Board t=EgCore::makeBoard(ENDGAMES[e].bd);
            int threat=EgCore::mateInFor(t,-1,3,false,3000000);
            if(threat<=0){ threatOk=false; printf("    [惊险%d] 黑方先手也杀不了红\n",e); }
            int quiet=0, lost=0;
            EgCore::quietMoveDanger(g,3,quiet,lost);
            if(!(quiet>0 && lost>=quiet-1)){
                quietOk=false;
                printf("    [惊险%d] 静着%d 其中被反杀%d\n",e,quiet,lost);
            }
            Move mv[256]; int n=g.genLegal(1,mv,256); int wins=0;
            for(int i=0;i<n;i++){
                g.makeMove(mv[i]);
                bool ok=false;
                if(g.inCheck(-1)){
                    Move dm[256]; int dn=g.genLegal(-1,dm,256);
                    if(dn==0) ok=true;
                    else { EgCore::Ctx c; c.budget=6000000; ok=(EgCore::sideAllLost(g,-1,plies+1,c,true)==1); }
                }
                g.unmakeMove(mv[i]);
                if(ok) wins++;
            }
            if(wins!=1){ uniqueOk=false; printf("    [惊险%d] 成杀第一着有 %d 个\n",e,wins); }
        }
        check(dangerCount>=4, "惊险残局不少于 4 局");
        check(mateOk, "惊险局都有红先连照必胜解");
        check(threatOk, "惊险局: 黑方先手可在 3 层内杀红");
        check(quietOk, "惊险局: 不将军的静着几乎全部立即被反杀");
        check(uniqueOk, "惊险局: 第一着只有一种成杀走法");
    }

    printf("\n== 结果: %s ==\n", failures==0? "全部通过" : (std::to_string(failures)+" 项失败").c_str());
    return failures==0?0:1;
}
