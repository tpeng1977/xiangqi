// 残局自检: 逐局校验"摆法合法" + "红先连照必杀" + 真实对弈到终局判红胜。
// 新增"惊险局"校验(ENDGAMES[i].danger): 不将军的静着会被黑方 3 层内反杀, 且第一着只有一种成杀走法。
//
// 历史教训:
//   旧版只让 红AI(level3) 陪 黑AI(level1) 多组种子对弈, 赢了就算"可胜"——
//   那是弱黑方碰巧输, 既不能证明必胜, 也发现不了非法局面(黑士被摆在 (1,3)(1,5) 这种士永远走不到的点)。
//   现在真实对弈改由"机器必胜着法"驱动红方: 每一步都用连照杀求解器挑一个仍能必胜的着法,
//   黑方仍由 AI(level2) 应着。这样既验证必胜证明可执行, 又不依赖 AI 当天的手感;
//   黑方一旦偏离主变, 求解器会就地重算, 仍然走向红胜。
//
// 构建: g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra endgame_check.cpp -o endgame_check.exe -I. -lwinmm
// 运行: endgame_check.exe            逐局自检
//       endgame_check.exe boards     只打印 ASCII 棋盘(供 verify_endgames.ps1 取期望布局)
#include "eg_core.hpp"
#include "endgames.hpp"
#include <cstdio>
#include <vector>

using namespace Xq;
using namespace EgCore;

// 在当前位置挑一个"仍然连照必胜"的红方着法(证明层数内)。
static bool pickWinning(Board& b, Move& out){
    int plies = mateDepth(b,16,4000000);
    if(!plies) return false;
    Move mv[256]; int n=b.genLegal(1,mv,256);
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool ok=false;
        if(b.inCheck(-1)){
            Move dm[256]; int dn=b.genLegal(-1,dm,256);
            if(dn==0) ok=true;
            else { Ctx c; c.budget=8000000; ok = (sideAllLost(b,-1,plies-1,c,true)==1); }
        }
        b.unmakeMove(mv[i]);
        if(ok){ out=mv[i]; return true; }
    }
    return false;
}

// 统计红方第一着里"在 plies+2 层内仍能连照杀成"的着法个数
static int countWinningFirstMoves(Board& b, int plies, int slack=2){
    Move mv[256]; int n=b.genLegal(1,mv,256);
    int wins=0;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool ok=false;
        if(b.inCheck(-1)){
            Move dm[256]; int dn=b.genLegal(-1,dm,256);
            if(dn==0) ok=true;
            else { Ctx c; c.budget=6000000; ok = (sideAllLost(b,-1,plies-1+slack,c,true)==1); }
        }
        b.unmakeMove(mv[i]);
        if(ok) wins++;
    }
    return wins;
}

int main(int argc,char** argv){
    setbuf(stdout,nullptr);
    if(argc>=2 && std::string(argv[1])=="boards"){
        for(int i=0;i<NUM_ENDGAMES;i++){
            printf("[%d] %s\n", i, wideToUtf8(ENDGAMES[i].name).c_str());
            dumpBoard(ENDGAMES[i].bd);
        }
        return 0;
    }
    int nd=0; for(int i=0;i<NUM_ENDGAMES;i++) if(ENDGAMES[i].danger) nd++;
    printf("== 残局自检: 合法性 + 红先必杀 + 惊险度 + 终局判定 (%d 局, 其中惊险局 %d 局) ==\n", (int)NUM_ENDGAMES, nd);
    int pass=0, fail=0;
    for(int i=0;i<NUM_ENDGAMES;i++){
        std::string name = wideToUtf8(ENDGAMES[i].name);
        Board d = makeBoard(ENDGAMES[i].bd);
        int prob = auditPosition(d, true);
        Move mv[256]; int nm=d.genLegal(1,mv,256);

        int plies = (prob==0)? mateDepth(d,16) : 0;
        int wins = (plies>0)? countWinningFirstMoves(d,plies,2) : 0;

        // 惊险局附加校验: 黑方先手就能杀红; 红方静着基本全被反杀
        int threat=0, quiet=0, quietLost=0, quietOk=-1;
        if(ENDGAMES[i].danger && plies>0){
            Board t=makeBoard(ENDGAMES[i].bd);
            threat = mateInFor(t,-1,3,false,3000000);
            quietMoveDanger(t,3,quiet,quietLost);
            quietOk = (threat>0 && quiet>0 && quietLost>=quiet-1) ? 1 : 0;
        }

        // 真实对弈: 红方走"必胜着法", 黑方 AI(level2); 必须走到红胜(黑方无着可走)
        bool won=false; int lastHalf=0;
        if(plies>0){
            for(int trial=0; trial<3 && !won; trial++){
                Board b=d;
                Engine blk(2000u+i*10+trial);
                blk.level=2;
                int side=1, half=0, result=0;
                while(half<200){
                    int n=b.genLegal(side,mv,256);
                    if(n==0){ result=(b.inCheck(side))?-side:2; break; }
                    Move pick;
                    if(side==1){
                        if(!pickWinning(b,pick)){
                            Engine red(1000u+i*10+trial); red.level=5;
                            red.think(b,side);
                            pick=red.best;
                            if(pick.fr<0){ result=2; break; }
                        }
                    } else {
                        blk.stop=false; blk.think(b,side);
                        pick=blk.best;
                        if(pick.fr<0){ result=2; break; }
                    }
                    b.makeMove(pick);
                    side=-side; half++;
                }
                lastHalf=half;
                if(result==1) won=true;
            }
        }

        bool ok = (prob==0) && plies>0 && won;
        if(ENDGAMES[i].danger) ok = ok && (quietOk==1) && (wins==1);

        printf("  [%2d] %-8s 合法性=%s 着法=%2d 最短杀=%2d层(%d回合) 胜着=%d",
            i+1, name.c_str(), prob==0?"通过":"失败", nm, plies,
            plies>0?(plies+1)/2:0, wins);
        if(ENDGAMES[i].danger)
            printf(" 险:黑先手%d层 静着%d/死%d", threat, quiet, quietLost);
        printf(" 对弈=%d半回合%s -> %s\n", lastHalf, won?"(红胜)":"", ok?"OK":"不达标");
        if(ok) pass++; else fail++;
    }
    printf("== 结果: %d 局通过, %d 局不达标 (共 %d 局, 其中惊险局 %d 局) ==\n",
           pass, fail, (int)NUM_ENDGAMES, nd);
    return fail?1:0;
}
