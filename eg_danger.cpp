// "惊险残局"分析/生成工具: 红方既要连照必胜, 又"错一步就败"。
//
// 判定口径(与 eg_core 的连照杀同源, 但支持任意一方进攻):
//   moverMate(b, side, rem)   side 走棋, 每步都必须将军, 对方任何应着都被杀;
//   defLost(b, side, rem)     被将一方走棋, 所有应着都难逃被杀(无着可走也算被杀)。
//   胜着数 W   红方第一着里, 在"宽松层数"(最短杀+2)内仍能连照杀成的着法个数。
//   错着即败   红方某个第一着走完, 黑方 K 层内连照反杀红方(黑方每步将军)。
//   起始威胁   假设此刻轮到黑方, 黑方 K 层内能否杀红 —— 说明红方本就站在悬崖边。
//
// 惊险局的做法: 在红方九宫旁固定摆"黑车(7,4) + 黑卒(8,4)"(或 (7,3) 变体),
// 黑方随时可进车到底线将死红帅; 红方一旦不将军(或将军但杀不死), 立刻被反杀。
// 红方进攻子力则从现有残局出发做小扰动, 保证仍是"连照杀"且杀法不同。
//
// 构建: g++ -std=c++17 -O2 -static -static-libgcc -static-libstdc++ -Wall -Wextra eg_danger.cpp -o eg_danger.exe -I.
// 运行:
//   eg_danger.exe scan 局面.txt [层数] [K]   分析文件里的局面
//   eg_danger.exe gend 数量 [层数] [种子] [K]  从现有 10 局扰动生成惊险局, 追加写入 eg_danger_out.txt
#include "eg_core.hpp"
#include "endgames.hpp"
#include <cmath>
#include <cstring>
#include <random>
#include <string>
#include <vector>

using namespace Xq;
using namespace EgCore;

namespace Dng {

struct Ctx {
    std::unordered_map<uint64_t,int> tt;
    long long nodes = 0;
    long long budget = 0;
};

int moverMate(Board& b, int side, int rem, Ctx& cx, bool checkOnly=true);
int defLost(Board& b, int side, int rem, Ctx& cx, bool checkOnly=true);

inline int defLost(Board& b, int side, int rem, Ctx& cx, bool checkOnly){
    if(rem<=0) return 0;
    if(++cx.nodes > cx.budget) return -1;
    Move mv[256];
    int n=b.genLegal(side,mv,256);
    if(n==0) return 1;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        int r=moverMate(b,-side,rem-1,cx,checkOnly);
        b.unmakeMove(mv[i]);
        if(r!=1) return r;
    }
    return 1;
}

inline int moverMate(Board& b, int side, int rem, Ctx& cx, bool checkOnly){
    if(rem<=0) return 0;
    if(++cx.nodes > cx.budget) return -1;
    uint64_t key=b.computeHash() ^ (side==1 ? 0ull : 0x9E3779B97F4A7C15ull);
    auto it=cx.tt.find(key);
    if(it!=cx.tt.end() && it->second>=rem) return 1;

    Move mv[256];
    int n=b.genLegal(side,mv,256);
    if(n==0) return 0;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool okMove = !checkOnly || b.inCheck(-side);
        int res=0;
        if(okMove){
            Move dm[256]; int dn=b.genLegal(-side,dm,256);
            res = (dn==0) ? 1 : defLost(b,-side,rem-1,cx,checkOnly);
        }
        b.unmakeMove(mv[i]);
        if(res!=0){ if(res==1) cx.tt[key]=rem; return res; }
    }
    return 0;
}

inline int mateIn(Board& b, int side, int maxPlies, long long budget=6000000, bool checkOnly=true){
    for(int plies=1; plies<=maxPlies; plies++){
        Ctx cx; cx.budget=budget;
        if(moverMate(b,side,plies,cx,checkOnly)>0) return plies;
    }
    return 0;
}

struct Info {
    int plies=0;          // 红方最短"连照杀"层数
    int winBound=0;       // 判"胜着"的宽松上限(最短杀+2)
    int totalMoves=0;     // 红方第一着总数
    int wins=0;           // 成杀的胜着数
    int nonChecks=0;      // 不将军的第一着数
    int nonCheckLose=0;   // 其中"当步就招来黑方杀棋"的个数
    int blunders=0;       // 所有非胜着里被黑方反杀的个数
    int threat=0;         // 若此刻黑方先走, 黑方最短杀红层数(0=无威胁)
    std::string winList, blunderList;
};

inline std::string mvText(const Move& m){
    char buf[32];
    snprintf(buf,sizeof(buf),"(%d,%d)->(%d,%d)",m.fr,m.fc,m.tr,m.tc);
    return std::string(buf);
}

inline Info analyze(const int* bd, int maxPlies, int K, int winBoundArg=0, long long budget=6000000){
    Info inf;
    Board b=makeBoard(bd);
    inf.plies = mateIn(b,1,maxPlies,budget);
    if(!inf.plies) return inf;
    inf.winBound = winBoundArg>0? winBoundArg : inf.plies+2;
    inf.threat = mateIn(b,-1,K,3000000,false);   // 黑方自由杀(不必每步将军), 与实战一致

    Move mv[256];
    int n=b.genLegal(1,mv,256);
    inf.totalMoves=n;
    for(int i=0;i<n;i++){
        b.makeMove(mv[i]);
        bool chk=b.inCheck(-1);
        bool win=false;
        if(chk){
            Move dm[256]; int dn=b.genLegal(-1,dm,256);
            if(dn==0) win=true;
            else { Ctx c; c.budget=budget; win = (defLost(b,-1,inf.winBound-1,c,true)==1); }
        }
        if(!chk) inf.nonChecks++;
        bool lose=false;
        if(!win){
            Ctx c; c.budget=2000000;
            lose = (moverMate(b,-1,K,c,false)==1);
            if(lose && !chk) inf.nonCheckLose++;
        }
        b.unmakeMove(mv[i]);
        if(win){
            inf.wins++;
            if(inf.wins<=4) inf.winList += (inf.winList.empty()?"":" ") + mvText(mv[i]);
        } else if(lose){
            inf.blunders++;
            if(inf.blunders<=3) inf.blunderList += (inf.blunderList.empty()?"":" ") + mvText(mv[i]);
        }
    }
    return inf;
}

} // namespace Dng

static int parseBoardFile(const char* path, std::vector<std::pair<std::string,std::vector<int>>>& out){
    FILE* f=fopen(path,"rb");
    if(!f){ printf("打不开文件 %s\n",path); return 0; }
    std::string text; char ch;
    while(fread(&ch,1,1,f)==1) text.push_back(ch);
    fclose(f);
    std::vector<std::string> lines; std::string cur;
    for(size_t i=0;i<text.size();i++){
        if(text[i]=='\n'){ lines.push_back(cur); cur.clear(); }
        else if(text[i]!='\r') cur.push_back(text[i]);
    }
    if(!cur.empty()) lines.push_back(cur);
    std::string name; std::vector<int> bd;
    for(auto& ln: lines){
        if(bd.size()==90){ out.push_back({name,bd}); name.clear(); bd.clear(); if(ln.empty()) continue; }
        if(ln.empty()) continue;
        if(name.empty()){ name=ln; continue; }
        if((int)ln.size()!=9){ printf("行长度不等于 9: [%s]\n",ln.c_str()); continue; }
        for(int c=0;c<9;c++){
            int p=0;
            switch(ln[c]){
                case 'K': p=KING; break;      case 'k': p=-KING; break;
                case 'A': p=ADVISOR; break;   case 'a': p=-ADVISOR; break;
                case 'E': p=ELEPHANT; break;  case 'e': p=-ELEPHANT; break;
                case 'H': p=HORSE; break;     case 'h': p=-HORSE; break;
                case 'R': p=ROOK; break;      case 'r': p=-ROOK; break;
                case 'C': p=CANNON; break;    case 'c': p=-CANNON; break;
                case 'P': p=PAWN; break;      case 'p': p=-PAWN; break;
                default: p=0;
            }
            bd.push_back(p);
        }
    }
    if(!name.empty() && bd.size()==90) out.push_back({name,bd});
    return (int)out.size();
}

static int cmdDbg(const char* file, int plies){
    std::vector<std::pair<std::string,std::vector<int>>> list;
    int n=parseBoardFile(file,list);
    if(!n) return 2;
    Board b=makeBoard(list[0].second.data());
    int d=Dng::mateIn(b,1,plies);
    printf("最短杀=%d\n", d);
    Move mv[256]; int nm=b.genLegal(1,mv,256);
    for(int i=0;i<nm;i++){
        b.makeMove(mv[i]);
        bool chk=b.inCheck(-1);
        Move dm[256]; int dn=b.genLegal(-1,dm,256);
        int ok=0;
        if(chk){
            if(dn==0) ok=1;
            else { Dng::Ctx c; c.budget=8000000; ok=(Dng::defLost(b,-1,d-1,c,true)==1); }
        }
        b.unmakeMove(mv[i]);
        if(ok){
            printf("胜着: (%d,%d)->(%d,%d) 将军=%d 黑应着=%d\n", mv[i].fr,mv[i].fc,mv[i].tr,mv[i].tc,(int)chk,dn);
            for(int j=0;j<dn;j++){
                b.makeMove(mv[i]); b.makeMove(dm[j]);
                Dng::Ctx c; c.budget=8000000;
                bool still = (Dng::moverMate(b,1,d-2,c,true)==1);
                b.unmakeMove(dm[j]); b.unmakeMove(mv[i]);
                if(!still) printf("    !! 黑方逃着 (%d,%d)->(%d,%d)\n", dm[j].fr,dm[j].fc,dm[j].tr,dm[j].tc);
            }
            break;
        }
    }
    return 0;
}
static int cmdScan(const char* file, int plies, int K){
    std::vector<std::pair<std::string,std::vector<int>>> list;
    int n=parseBoardFile(file,list);
    printf("== 惊险度分析: %d 个局面 (证明 %d 层, 反杀 %d 层) ==\n", n, plies, K);
    for(int i=0;i<n;i++){
        printf("--- %s ---\n", list[i].first.c_str());
        dumpBoard(list[i].second.data());
        Dng::Info inf=Dng::analyze(list[i].second.data(),plies,K);
        printf("    最短连照杀=%d层 宽松上限=%d层 第一着=%d 胜着=%d [%s]\n", inf.plies, inf.winBound, inf.totalMoves, inf.wins, inf.winList.c_str());
        printf("    不将军=%d 其中立即被反杀=%d 全部非胜着被反杀=%d 黑先手=%d层内杀红\n", inf.nonChecks, inf.nonCheckLose, inf.blunders, inf.threat);
    }
    return 0;
}

static void printMove(const Move& m){ printf("(%d,%d)->(%d,%d)", m.fr,m.fc,m.tr,m.tc); }

// 惊险壳: 在红方九宫右侧摆黑车(7,4)+黑卒(8,4)。黑车下一步进到红帅同列即"闷杀"。
static bool addDangerShell(int* bd){
    int rk=-1, rc=-1;
    for(int r=0;r<10;r++)for(int c=0;c<9;c++) if(bd[r*9+c]==KING){ rk=r; rc=c; }
    if(rk!=9 || rc<3 || rc>5) return false;
    int rsq=7*9+4, psq=8*9+4;
    if(bd[rsq] || bd[psq]) return false;
    bd[rsq]=-ROOK; bd[psq]=-PAWN;
    return true;
}

// 惊险壳(红帅在 9,3): 黑车(7,0) + 黑卒(8,4)。黑车一进到 (7,3) 就是闷杀。
static bool dangerShell(int* bd){
    for(int i=0;i<90;i++) bd[i]=0;
    bd[0*9+4]=-KING; bd[0*9+3]=-ADVISOR; bd[0*9+5]=-ADVISOR;
    bd[0*9+2]=-ELEPHANT; bd[4*9+6]=-ELEPHANT;
    bd[7*9+0]=-ROOK; bd[8*9+4]=-PAWN;
    bd[9*9+3]=KING;
    return true;
}

static int cmdGenDanger2(int argc, char** argv){
    // gend2 数量 子力 [层上限] [种子] [K]
    int want = argc>2? atoi(argv[2]) : 4;
    std::string mat = argc>3? argv[3] : "RHC";
    int maxPlies = argc>4? atoi(argv[4]) : 13;
    unsigned seed = argc>5? (unsigned)atoi(argv[5]) : 20261127u;
    int K = argc>6? atoi(argv[6]) : 3;
    std::mt19937 rng(seed);

    std::vector<int> pieces;
    for(char ch: mat){
        switch(ch){
            case 'R': pieces.push_back(ROOK); break;
            case 'H': pieces.push_back(HORSE); break;
            case 'C': pieces.push_back(CANNON); break;
            case 'P': pieces.push_back(PAWN); break;
            default: break;
        }
    }
    if(pieces.empty()){ printf("子力写法不对: 用 RHC P 的组合\n"); return 2; }

    printf("== 惊险生成2: 子力=%s 目标=%d 层上限=%d 反杀=%d层 ==\n", mat.c_str(), want, maxPlies, K);
    FILE* out=fopen("eg_danger_out.txt","wb");
    int found=0, cAudit=0, cMate=0, cDepth=0, cThreat=0, cWins=0, cQuiet=0;
    int maxIter = argc>7? atoi(argv[7]) : 300000;
    for(int iter=0; iter<maxIter && found<want; iter++){
        if(iter && iter%1000==0) printf("  ...%d 次: 审计=%d 无杀=%d 太浅=%d 无威胁=%d 胜着不符=%d 静着不死=%d 命中=%d\n", iter,cAudit,cMate,cDepth,cThreat,cWins,cQuiet,found);
        int bd[90]; dangerShell(bd);
        bool ok=true;
        for(size_t k=0;k<pieces.size() && ok;k++){
            ok=false;
            for(int tries=0;tries<100 && !ok;tries++){
                int r=(int)(rng()%5), c=3+(int)(rng()%6);   // 黑将周围: 行 0..4, 列 3..8
                int sq=r*9+c;
                if(bd[sq]) continue;
                bd[sq]=pieces[k]; ok=true;
            }
        }
        if(!ok) continue;

        Board b=makeBoard(bd);
        if(auditPosition(b,false)!=0){ cAudit++; continue; }
        Move mv[256]; int nm=b.genLegal(1,mv,256);
        if(nm<8) continue;
        int plies=Dng::mateIn(b,1,maxPlies,2000000);
        if(!plies){ cMate++; continue; }
        if(plies<5){ cDepth++; continue; }

        Dng::Info inf=Dng::analyze(bd,maxPlies,K,0,3000000);
        if(!inf.plies){ cMate++; continue; }
        if(inf.threat<=0){ cThreat++; continue; }
        if(inf.wins<1 || inf.wins>2){ cWins++; continue; }
        if(inf.nonChecks<8 || inf.nonCheckLose < inf.nonChecks-1){ cQuiet++; continue; }

        found++;
        printf("--- 惊险2 %s #%d ---\n", mat.c_str(), found);
        dumpBoard(bd);
        printf("    最短连照杀=%d层 第一着=%d 胜着=%d [%s] 不将军=%d 其中必死=%d 黑先手=%d层内杀红\n",
               inf.plies, inf.totalMoves, inf.wins, inf.winList.c_str(), inf.nonChecks, inf.nonCheckLose, inf.threat);
        if(out){
            fprintf(out,"惊险2%s#%d\n", mat.c_str(), found);
            for(int r=0;r<10;r++){
                for(int c=0;c<9;c++){
                    int p=bd[r*9+c], tt=absv(p); char ch='.';
                    switch(tt){
                        case KING: ch='K'; break;     case ADVISOR: ch='A'; break;
                        case ELEPHANT: ch='E'; break; case HORSE: ch='H'; break;
                        case ROOK: ch='R'; break;     case CANNON: ch='C'; break;
                        case PAWN: ch='P'; break;
                    }
                    if(p<0) ch=(char)(ch-'A'+'a');
                    fputc(ch,out);
                }
                fputc('\n',out);
            }
            fputc('\n',out);
        }
    }
    if(out) fclose(out);
    printf("== 命中 %d 个 ==\n", found);
    printf("    筛选: 审计=%d 无杀=%d 太浅=%d 无威胁=%d 胜着不符=%d 静着不死=%d\n",
           cAudit,cMate,cDepth,cThreat,cWins,cQuiet);
    return found?0:1;
}
static int cmdGenDanger(int argc, char** argv){
    // gend 数量 [层数] [种子] [K]
    int want = argc>2? atoi(argv[2]) : 4;
    int maxPlies = argc>3? atoi(argv[3]) : 14;
    unsigned seed = argc>4? (unsigned)atoi(argv[4]) : 20261127u;
    int K = argc>5? atoi(argv[5]) : 5;
    std::mt19937 rng(seed);

    printf("== 生成惊险残局: 从 %d 个现有局面扰动, 目标 %d 个 (层上限 %d, 反杀 %d 层) ==\n",
           (int)NUM_ENDGAMES, want, maxPlies, K);
    FILE* out=fopen("eg_danger_out.txt","wb");
    int found=0;
    int cShell=0, cAudit=0, cMate=0, cDepth=0, cThreat=0, cWins=0, cBlunder=0, cMinBlunder=0;
    for(int iter=0; iter<60000 && found<want; iter++){
        int base=(int)(rng()%NUM_ENDGAMES);
        int bd[90];
        for(int k=0;k<90;k++) bd[k]=ENDGAMES[base].bd[k];

        // 扰动 1~2 个红方进攻子(只在下半盘内小范围挪动), 让杀法与母局不同
        int moves=(int)(rng()%2)+1;
        for(int q=0; q<moves; q++){
            int from=-1;
            for(int t=0;t<40;t++){
                int sq=(int)(rng()%54);              // 行 0..5
                if(bd[sq]>0 && absv(bd[sq])!=KING && absv(bd[sq])!=ADVISOR &&
                   absv(bd[sq])!=ELEPHANT){ from=sq; break; }
            }
            if(from<0) continue;
            int p=bd[from];
            for(int t=0;t<30;t++){
                int r=from/9 + (int)(rng()%5) - 2;
                int c=from%9 + (int)(rng()%5) - 2;
                if(r<0||r>5||c<0||c>8) continue;
                if(bd[r*9+c]) continue;
                bd[from]=0; bd[r*9+c]=p;
                break;
            }
        }

        if(!addDangerShell(bd)){ cShell++; continue; }
        Board b=makeBoard(bd);
        if(auditPosition(b,false)!=0){ cAudit++; continue; }
        Move mv[256]; int nm=b.genLegal(1,mv,256);
        if(nm<8) continue;

        Dng::Info inf=Dng::analyze(bd,maxPlies,K,0,3000000);
        if(!inf.plies){ cMate++; continue; }
        if(inf.plies<5 || inf.plies>13){ cDepth++; continue; }
        if(inf.threat<=0){ cThreat++; continue; }          // 红方必须真的站在悬崖边
        if(inf.wins<1 || inf.wins>2){ cWins++; continue; }               // 只留"唯一胜着"
        if(inf.nonChecks<6 || inf.nonCheckLose<inf.nonChecks){ cBlunder++; continue; } // 不将军必死
        if(inf.threat>3){ cMinBlunder++; continue; }        // 黑方一到两步就能杀红

        found++;
        printf("--- 惊险 #%d (母局 %s, 扰动) ---\n", found, wideToUtf8(ENDGAMES[base].name).c_str());
        dumpBoard(bd);
        printf("    最短连照杀=%d层 宽松上限=%d层 第一着=%d 胜着=%d [%s]\n", inf.plies, inf.winBound, inf.totalMoves, inf.wins, inf.winList.c_str());
        printf("    不将军=%d 立即被反杀=%d 黑先手=%d层内杀红\n", inf.nonChecks, inf.nonCheckLose, inf.threat);
        std::vector<Move> pv; { Board t=makeBoard(bd); mainLine(t,inf.plies,pv); }
        printf("    主变:");
        for(size_t k=0;k<pv.size();k++) printMove(pv[k]);
        printf("\n");

        if(out){
            fprintf(out,"惊险#%d\n", found);
            for(int r=0;r<10;r++){
                for(int c=0;c<9;c++){
                    int p=bd[r*9+c], t=absv(p); char ch='.';
                    switch(t){
                        case KING: ch='K'; break;     case ADVISOR: ch='A'; break;
                        case ELEPHANT: ch='E'; break; case HORSE: ch='H'; break;
                        case ROOK: ch='R'; break;     case CANNON: ch='C'; break;
                        case PAWN: ch='P'; break;
                    }
                    if(p<0) ch=(char)(ch-'A'+'a');
                    fputc(ch,out);
                }
                fputc('\n',out);
            }
            fputc('\n',out);
        }
    }
    if(out) fclose(out);
    printf("== 命中 %d 个 (候选已写入 eg_danger_out.txt) ==\n", found);
    printf("    筛选统计: 壳失败=%d 审计失败=%d 无杀=%d 层数越界=%d 无威胁=%d 胜着数不符=%d 并非全败=%d 败着太少=%d\n",
           cShell,cAudit,cMate,cDepth,cThreat,cWins,cBlunder,cMinBlunder);
    return found?0:1;
}

int main(int argc,char** argv){
    setbuf(stdout,nullptr);
    if(argc>=2 && std::string(argv[1])=="gend2") return cmdGenDanger2(argc,argv);
    if(argc>=2 && std::string(argv[1])=="gend") return cmdGenDanger(argc,argv);
    if(argc>=3 && std::string(argv[1])=="dbg") return cmdDbg(argv[2], argc>3?atoi(argv[3]):14);
    if(argc>=3 && std::string(argv[1])=="scan"){
        int plies = argc>3? atoi(argv[3]) : 16;
        int K = argc>4? atoi(argv[4]) : 5;
        return cmdScan(argv[2],plies,K);
    }
    printf("用法: eg_danger.exe scan 局面.txt [层数] [K]\n      eg_danger.exe gend 数量 [层数] [种子] [K]\n");
    return 2;
}
