// 残局质量审计 / 连照杀求解 / 候选局面生成。
//
// 构建: g++ -std=c++17 -O2 eg_solve.cpp -o eg_solve.exe -I. -lwinmm
// 运行:
//   eg_solve.exe                    审计并求解 endgames.hpp 中所有残局
//   eg_solve.exe 局面.txt [回合]     审计并求解文本文件中的候选局面
//   eg_solve.exe gen 车马 16 [回合]  按子力随机生成"红先连照必胜"的候选局面
//
// 局面文件格式(可放多个, 空行分隔): 名称一行 + 10 行 × 9 字符
//   '.' 空; 大写=红 小写=黑; K/k 帅将 A/a 仕士 E/e 相象 H/h 马 R/r 车 C/c 炮 P/p 兵卒
#include "eg_core.hpp"
#include "endgames.hpp"
#include <cmath>
#include <cstring>
#include <random>

using namespace Xq;
using namespace EgCore;

static void solve(const char* label, const int* bd, int maxRounds, bool showBoard=false){
    printf("[%s]\n", label);
    Board b = makeBoard(bd);
    if(showBoard) dumpBoard(bd);
    int prob=auditPosition(b);
    if(prob) printf("    合法性问题: %d\n", prob);

    int plies=mateDepth(b,maxRounds*2);
    if(plies>0){
        std::vector<Move> pv; mainLine(b,plies,pv);
        printf("    红先必杀: %d 层 (%d 回合)  主变:", plies, (plies+1)/2);
        for(size_t k=0;k<pv.size();k++)
            printf(" (%d,%d)->(%d,%d)", pv[k].fr,pv[k].fc,pv[k].tr,pv[k].tc);
        printf("\n");
    } else {
        printf("    未能在 %d 回合内证明连照杀\n", maxRounds);
    }
}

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
        if(ln.empty()){
            if(!name.empty() && bd.size()==90) out.push_back({name,bd});
            name.clear(); bd.clear();
            continue;
        }
        if(bd.empty() && name.empty()){ name=ln; continue; }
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

// ---------- 候选局面生成 ----------
static void buildShell(int idx, int* bd){
    for(int i=0;i<90;i++) bd[i]=0;
    // 四种合法防守壳(士只用九宫斜线点; 象只用 7 个合法象位, 见 EgCore::elephantSpot)
    // 关键: 将帅不能照面, 故 将(0,4) 时帅在 (9,3), 将(0,3) 时帅在 (9,5)
    if(idx==0){
        bd[0*9+4]=-KING; bd[0*9+3]=-ADVISOR; bd[0*9+5]=-ADVISOR;
        bd[0*9+2]=-ELEPHANT; bd[4*9+6]=-ELEPHANT;
        bd[9*9+3]=KING;
    } else if(idx==1){
        bd[0*9+4]=-KING; bd[2*9+3]=-ADVISOR; bd[2*9+5]=-ADVISOR;
        bd[2*9+0]=-ELEPHANT; bd[4*9+6]=-ELEPHANT;
        bd[9*9+3]=KING;
    } else if(idx==2){
        bd[0*9+4]=-KING; bd[0*9+3]=-ADVISOR; bd[2*9+5]=-ADVISOR;
        bd[2*9+4]=-ELEPHANT; bd[0*9+6]=-ELEPHANT;
        bd[9*9+1]=KING;
    } else {
        bd[0*9+3]=-KING; bd[1*9+4]=-ADVISOR; bd[2*9+5]=-ADVISOR;
        bd[0*9+2]=-ELEPHANT; bd[2*9+4]=-ELEPHANT;
        bd[9*9+5]=KING;
    }
}

static int genCandidates(int argc,char** argv){
    // argv: gen 子力 数量 [最大回合] [起始种子]
    std::string mat = argc>2? argv[2] : "RR";
    int want = argc>3? atoi(argv[3]) : 10;
    int maxRounds = argc>4? atoi(argv[4]) : 6;
    unsigned seed = argc>5? (unsigned)atoi(argv[5]) : 20261126u;

    std::vector<int> pieces;
    for(char ch: mat){
        switch(ch){
            case 'R': pieces.push_back(ROOK); break;
            case 'H': pieces.push_back(HORSE); break;
            case 'C': pieces.push_back(CANNON); break;
            case 'P': pieces.push_back(PAWN); break;
            case 'A': pieces.push_back(ADVISOR); break;
            case 'E': pieces.push_back(ELEPHANT); break;
            default: break;
        }
    }
    std::mt19937 rng(seed);

    printf("== 生成候选: 子力=%s 目标=%d 回合上限=%d ==\n", mat.c_str(), want, maxRounds);
    int found=0;
    for(int iter=0; iter<200000 && found<want; iter++){
        int bd[90]; buildShell((int)(rng()%4), bd);
        std::vector<int> placed;
        for(int k=0;k<(int)pieces.size();k++){
            bool ok=false; int sq=0;
            for(int tries=0;tries<60 && !ok;tries++){
                int r=(int)(rng()%6), c=(int)(rng()%9);   // 行 0..5: 红方进攻半场
                sq=r*9+c;
                if(bd[sq]) continue;
                ok=true;
            }
            if(!ok) break;
            bd[sq]=pieces[k]; placed.push_back(sq);
        }
        if(placed.size()!=pieces.size()) continue;

        Board b = makeBoard(bd);
        if(auditPosition(b,false)!=0) continue;
        Move bmv[256];
        if(b.genLegal(-1,bmv,256)<5) continue;      // 黑方有足够应着
        int plies=mateDepth(b,maxRounds*2,4000000);
        if(plies<6) continue;                        // 至少 3 回合, 留出实战过程
        if(plies>16) continue;                       // 太长的不利于练习
        std::vector<Move> pv; mainLine(b,plies,pv);
        printf("--- %s #%d  必杀 %d 层(%d 回合) ---\n", mat.c_str(), ++found, plies,(plies+1)/2);
        dumpBoard(bd);
        printf("主变:");
        for(size_t k=0;k<pv.size();k++) printf(" (%d,%d)->(%d,%d)", pv[k].fr,pv[k].fc,pv[k].tr,pv[k].tc);
        printf("\n");
    }
    return found?0:1;
}

int main(int argc,char** argv){
    setbuf(stdout,nullptr);
    if(argc>=2 && std::string(argv[1])=="gen") return genCandidates(argc,argv);

    int maxRounds=12;
    const char* file=nullptr;
    for(int i=1;i<argc;i++){
        if(argv[i][0]>='0'&&argv[i][0]<='9') maxRounds=atoi(argv[i]);
        else file=argv[i];
    }
    printf("== 残局审计 + 连照杀求解 (上限 %d 回合) ==\n", maxRounds);
    if(file){
        std::vector<std::pair<std::string,std::vector<int>>> list;
        int n=parseBoardFile(file,list);
        printf("读到 %d 个局面\n", n);
        for(int i=0;i<n;i++) solve(list[i].first.c_str(), list[i].second.data(), maxRounds, true);
        return 0;
    }
    for(int i=0;i<NUM_ENDGAMES;i++){
        std::string name=wideToUtf8(ENDGAMES[i].name);
        solve(name.c_str(), ENDGAMES[i].bd, maxRounds);
    }
    return 0;
}
