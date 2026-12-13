// app.cpp - 中国象棋 美观界面 (Win32 + GDI+)
// 编译: g++ -std=c++17 -O2 -mwindows app.cpp -o xiangqi.exe -lgdiplus -lgdi32 -luser32 -lole32 -luuid -lwinmm
// 注意: 必须定义 UNICODE，否则 WndProc 里的 DefWindowProc/GetMessage 会走 ANSI 版本，
//       导致 Unicode 窗口的标题等宽字符串被当字节串截断而乱码。
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <mmsystem.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
#include <cmath>
#include "xiangqi.hpp"
#include "sound_jiang.h"   // 将军"将"人声音效(嵌入, 22050Hz mono 16bit)
#include "endgames.hpp"    // 经典残局练习局面(红先)

using namespace Gdiplus;
using Xq::Board;
using Xq::Move;
using Xq::Engine;
using Xq::KING, Xq::ADVISOR, Xq::ELEPHANT, Xq::HORSE, Xq::ROOK, Xq::CANNON, Xq::PAWN;
using Xq::absv, Xq::sideOf;

#define WM_APP_AIDONE  (WM_APP+1)
#define WM_APP_HINTDONE (WM_APP+2)

// ---------- 音效(合成WAV内存播放) ----------
struct WavHeader {
    char  riff[4]={'R','I','F','F'};
    unsigned int size=0;
    char  wave[4]={'W','A','V','E'};
    char  fmt[4]={'f','m','t',' '};
    unsigned int fmtSize=16;
    unsigned short audioFormat=1;
    unsigned short numChannels=1;
    unsigned int sampleRate=0;
    unsigned int byteRate=0;
    unsigned short blockAlign=1;
    unsigned short bitsPerSample=8;
    char  data[4]={'d','a','t','a'};
    unsigned int dataSize=0;
};
class Sound {
    std::vector<BYTE> mv, cap, winS, loseS, drawS;
    void build(std::vector<BYTE>& w, int f0,int f1,int ms){
        int sr=22050, n=(int)(sr*ms/1000.0);
        WavHeader h; h.sampleRate=sr; h.byteRate=sr; h.dataSize=n; h.size=36+n;
        w.resize(sizeof(h)+n,0);
        memcpy(w.data(),&h,sizeof(h));
        BYTE* p=w.data()+sizeof(h);
        for(int i=0;i<n;i++){
            double t=(double)i/sr;
            double freq=f0+(f1-f0)*t/((double)ms/1000.0);
            double env = (i < n*0.04)? (i/(n*0.04)) : (1.0-(double)(i-n*0.04)/(n*0.30));
            if(env<0) env=0;
            double v=sin(2*3.14159265358979*freq*t)*env;
            p[i]=(BYTE)(128+v*96);
        }
    }
    // 终局旋律: 若干音符, 每音符 noteMs 毫秒, 音符间 gapMs 静音
    void buildMelody(std::vector<BYTE>& w, const float* freqs, int n, int noteMs, int gapMs){
        int sr=22050;
        int N = sr*(n*noteMs + (n-1)*gapMs)/1000;
        WavHeader h; h.sampleRate=sr; h.byteRate=sr; h.dataSize=N; h.size=36+N;
        w.resize(sizeof(h)+N,0);
        memcpy(w.data(),&h,sizeof(h));
        BYTE* p=w.data()+sizeof(h);
        int pos=0;
        for(int i=0;i<n;i++){
            double f=freqs[i];
            int cnt=sr*noteMs/1000;
            for(int k=0;k<cnt && pos<N;k++){
                double t=(double)pos/sr;
                double env = (k<cnt*0.12)? (k/(cnt*0.12)) : (1.0-(double)(k-cnt*0.12)/(cnt*0.55));
                if(env<0) env=0;
                double v=sin(2*3.14159265358979*f*t)*env;
                p[pos++]=(BYTE)(128+v*96);
            }
            int gap=sr*gapMs/1000;
            for(int k=0;k<gap && pos<N;k++) p[pos++]=128;
        }
    }
    void play(const std::vector<BYTE>& w){ if(!w.empty()) PlaySoundW((LPCWSTR)w.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT); }
public:
    Sound(){
        build(mv,900,1400,70); build(cap,520,300,130);
        // 红方胜: 上行琶音 C-E-G-C
        static const float winF[4]={261.6f,329.6f,392.0f,523.2f};
        buildMelody(winS,winF,4,130,20);
        // 黑方胜: 下行低音 C-G-E-C
        static const float loseF[4]={261.6f,196.0f,164.8f,130.8f};
        buildMelody(loseS,loseF,4,180,30);
        // 和棋: 柔和双音 E-A
        static const float drawF[2]={329.6f,220.0f};
        buildMelody(drawS,drawF,2,260,60);
    }
    void move(){ play(mv); }
    void capture(){ play(cap); }
    void check(){ PlaySoundW((LPCWSTR)jiang_wav,nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT); } // 喊"将"
    void winRed(){ play(winS); }
    void winBlack(){ play(loseS); }
    void drawGame(){ play(drawS); }
};
static Sound g_sound;

// ---------- 布局(动态, 窗口缩放时由 layout() 重算) ----------
int CELL=64, X0=28, Y0=28;
int BOARDW=8*CELL, BOARDH=9*CELL;
int PANELX=X0+BOARDW+28;
int CLIENTW=900, CLIENTH=640;

// ---------- 界面常量 ----------
const wchar_t* REDCH=L"帅仕相马车炮兵";
const wchar_t* BLKCH=L"将士象马车炮卒";
const wchar_t* CNUM=L"一二三四五六七八九";
const wchar_t* LEVELNAMES[6]={L"入门",L"初级",L"进阶",L"高级",L"大师",L"国手"};

// ---------- 控件 ----------
struct Ctrl { int id; RECT rc; std::wstring label; bool sel; bool hover; };
enum { CID_LV1=100, CID_MODE_RED=200, CID_MODE_BLACK=201, CID_MODE_2P=202, CID_NEW=300, CID_UNDO=301, CID_HINT=302, CID_EG=303 };

// 字体回退: 楷体→隶书→宋体(全局, 供主窗与残局对话框共用)
static const wchar_t* pickFamilyName(){
    if(FontFamily(L"楷体").IsAvailable()) return L"楷体";
    if(FontFamily(L"隶书").IsAvailable()) return L"隶书";
    return L"宋体";
}

class GameApp {
public:
    HWND hwnd=nullptr;
    Board board;
    Engine engine;
    std::thread aiThread;
    std::atomic<bool> aiThinking{false};
    std::atomic<int> gen{0};
    // 提示(建议着法, 异步搜索)
    std::thread hintThread;
    std::atomic<bool> hintThinking{false};
    Move hintMove{-1,-1,-1,-1,0};
    int hintSide=0;
    int currentEg=-1;         // -1=标准对局, >=0=残局练习索引
    int sideToMove=1;         // 1红 -1黑
    int mode=0;               // 0=红人机(AI黑) 1=AI红(人黑) 2=双人
    int difficulty=2;         // 1..6 (默认初级: 新手开箱不至于被碾压)
    int winner=0;             // 0无 1红胜 -1黑胜 2和棋
    bool gameOver=false;
    int checkSide=0;          // 被将军方
    Move aiBest{0,0,0,0,0};
    std::vector<Move> history;
    std::vector<std::wstring> moveLog;   // 走法记录文本(走子前生成, 避免起始格已空)
    std::vector<uint64_t> hashHist;
    int noCapPly=0;
    int selR=-1,selC=-1;      // 选中
    std::vector<Move> selTargets;
    Move lastMove{-1,-1,-1,-1,0};
    // 动画
    struct Anim { bool active=false; int fr,fc,tr,tc; float t=0; int side=1; };
    Anim anim;
    POINT mouse{-1,-1};
    // 木纹装饰(随窗口尺寸在 layout() 中重建; 存完整线段避免绘制时随机闪烁)
    std::vector<std::tuple<int,int,int,int>> grains;
    // 控件
    std::vector<Ctrl> ctls;
    std::wstring status;
    bool statusCheck=false;

    GameApp(){ engine.level=2; status=L"红方走棋"; }

    // 根据客户区尺寸重排：棋盘占左侧，面板占右侧，格子随窗口缩放
    // 注: cell 必须为"9行网格+两侧棋子半径"与"8列+两侧棋子半径"预留空间,
    // 否则窗口相对宽时 cell 由高度决定、第9行棋子圆底会超出客户区(棋子出边)。
    void layout(int cw, int ch){
        CLIENTW=cw>320?cw:320; CLIENTH=ch>280?ch:280;
        int margin=20;
        int panelW = CLIENTW/3; if(panelW<280) panelW=280; if(panelW>340) panelW=340;
        int availW = CLIENTW - panelW - margin*2;
        int availH = CLIENTH - margin*2;
        // 棋子半径系数取 0.45(略大于实际 0.44, 涵盖阴影与描边余量):
        //   横向: 8格 + 2*0.45c = 8.9c; 纵向: 9格 + 2*0.45c = 9.9c
        int cell = (int)std::min((double)(availW - margin) / 8.9, (double)(availH - margin) / 9.9);
        if(cell<24) cell=24;
        CELL=cell; BOARDW=8*CELL; BOARDH=9*CELL;
        X0 = margin + std::max(0,(availW-BOARDW)/2);
        Y0 = margin + std::max(0,(availH-BOARDH)/2);
        PANELX = CLIENTW - panelW - margin;
        if(PANELX < X0+BOARDW+margin) PANELX = X0+BOARDW+margin;
        // 木纹装饰随窗口尺寸重建(与客户区同步, 避免缩放后错位/出界)
        grains.clear();
        srand(7);
        for(int i=0;i<60;i++){
            int gx=rand()%CLIENTW, gy=rand()%CLIENTH;
            grains.push_back({gx,gy,gx+(rand()%60-30),gy+6});
        }
        buildCtls();
    }
    void onResize(int w,int h){
        layout(w,h);
        InvalidateRect(hwnd,nullptr,FALSE);
    }

    // ---------- 走法记录(中式记谱 + 详细坐标/吃子) ----------
    std::wstring notate(const Move& m,int side){
        int ap=absv(board.b[m.fr][m.fc]);
        wchar_t piece=(side>0?REDCH:BLKCH)[ap-1];
        int of=(side>0)?(8-m.fc):m.fc;
        int tf=(side>0)?(8-m.tc):m.tc;
        std::wstring s; s+=piece; s+=CNUM[of];
        if(m.tc!=m.fc){
            // 只有直线兵种(车/炮/兵)平走记"平"; 马/相/仕/帅斜走或日字永远记进/退+目标列
            if(ap==HORSE||ap==ELEPHANT||ap==ADVISOR||ap==KING){
                bool fwd=(side==1)?(m.tr<m.fr):(m.tr>m.fr);
                s+=fwd?L"进":L"退"; s+=CNUM[tf];
            } else { s+=L"平"; s+=CNUM[tf]; }
        }
        else{
            bool fwd=(side==1)?(m.tr<m.fr):(m.tr>m.fr);
            if(ap==KING){ s+=fwd?L"进":L"退"; s+=CNUM[0]; }   // 帅/将直走必为一格, 记"进一/退一"
            else if(ap==HORSE||ap==ELEPHANT||ap==ADVISOR){ s+=fwd?L"进":L"退"; s+=CNUM[tf]; }
            else{ s+=fwd?L"进":L"退"; s+=CNUM[abs(m.tr-m.fr)-1]; }  // 直线兵种记"格数"(CNUM 从"一"起, 索引=格数-1)
        }
        // 详细: 棋盘坐标(行,列)起止 + 吃子兵种
        s+=L" ("+std::to_wstring(m.fr)+L","+std::to_wstring(m.fc)+L")→("+std::to_wstring(m.tr)+L","+std::to_wstring(m.tc)+L")";
        if(m.captured!=0){
            wchar_t pc=(sideOf(m.captured)>0?REDCH:BLKCH)[absv(m.captured)-1];
            s+=L" x"+std::wstring(1,pc);
        }
        return s;
    }

    // ---------- 走棋核心 ----------
    bool applyMove(const Move& m){
        if(gameOver) return false;
        Move mm=m;
        // 校验
        Move mv[256]; int nm=board.genLegal(sideToMove,mv,256);
        bool ok=false; for(int i=0;i<nm;i++) if(mv[i].fr==m.fr&&mv[i].fc==m.fc&&mv[i].tr==m.tr&&mv[i].tc==m.tc){ ok=true; mm=mv[i]; break; }
        if(!ok) return false;
        selR=selC=-1; selTargets.clear();   // 走子后清除选中残留
        hintMove={-1,-1,-1,-1,0}; hintSide=0;  // 玩家走出后清除提示
        // 动画
        anim={true,m.fr,m.fc,m.tr,m.tc,0,sideToMove};
        lastMove=mm;
        // 走法记录: 必须在 makeMove 之前生成(此时起始格棋子仍在, notate 才能取到兵种)
        moveLog.push_back(std::to_wstring((int)history.size()+1)+L". "+
            std::wstring(sideToMove>0?L"红":L"黑")+L" "+notate(mm,sideToMove));
        board.makeMove(mm);
        history.push_back(mm);
        hashHist.push_back(board.computeHash());
        if(mm.captured!=0){ noCapPly=0; g_sound.capture(); } else { noCapPly++; g_sound.move(); }
        // 交换
        int mover=sideToMove;
        sideToMove=-sideToMove;
        // 兜底: 任何路径下将/帅被吃或丢失, 立即终局(正常合法对局不会触发)
        int nrx,ncx,nrk,nck;
        board.findKing(1,nrx,ncx); board.findKing(-1,nrk,nck);
        if(absv(mm.captured)==KING || nrx<0 || nrk<0){
            gameOver=true; winner=mover;
            if(winner==1) g_sound.winRed(); else g_sound.winBlack();
            status = winner==1? L"红方胜！" : L"黑方胜！";
            return true;
        }
        // 将军/胜负/和棋
        checkSide = board.inCheck(sideToMove)?sideToMove:0;
        if(!board.hasLegal(sideToMove)){
            gameOver=true; winner=mover;
            if(winner==1) g_sound.winRed(); else g_sound.winBlack();
            status = winner==1? L"红方胜！" : L"黑方胜！";
            return true;
        }
        if(checkSide) g_sound.check();   // 将军(未将死)时喊"将"
        // 和棋判定
        int cnt=0; for(auto h:hashHist) if(h==hashHist.back()) cnt++;
        if(cnt>=3){ gameOver=true; winner=2; g_sound.drawGame(); status=L"和棋（局面重复三次）"; return true; }
        if(noCapPly>=120){ gameOver=true; winner=2; g_sound.drawGame(); status=L"和棋（无吃子60回合）"; return true; }
        if(checkSide) status=L"将军！";
        else status = sideToMove==1? L"红方走棋" : L"黑方走棋";
        return true;
    }

    void afterMoveRefresh(){
        if(gameOver) { RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE); return; }
        if(isAITurn()){
            startAI();
        }
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
    }

    bool isAITurn()const{
        if(mode==0) return sideToMove==-1;
        if(mode==1) return sideToMove==1;
        return false;
    }

    void startAI(){
        if(gameOver) return;
        if(aiThread.joinable()){ engine.stop=true; aiThread.join(); }
        aiThinking=true;
        gen++;
        int g=gen;
        Board snap=board;
        int stm=sideToMove;
        aiThread=std::thread([this,snap,g,stm](){
            engine.stop=false;
            engine.think(snap,stm);
            aiBest=engine.best;
            if(g==gen && hwnd) PostMessage(hwnd,WM_APP_AIDONE,g,0);
        });
        status= L"AI 思考中…";
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
    }

    void newGame(){
        if(aiThread.joinable()){ engine.stop=true; aiThread.join(); }
        if(hintThread.joinable()){ engine.stop=true; hintThread.join(); }
        aiThinking=false; hintThinking=false;
        gen++;
        board.reset();
        sideToMove=1; gameOver=false; winner=0; checkSide=0;
        history.clear(); moveLog.clear(); hashHist.clear(); noCapPly=0;
        selR=selC=-1; selTargets.clear(); lastMove={-1,-1,-1,-1,0};
        anim.active=false;
        hintMove={-1,-1,-1,-1,0}; hintSide=0; hintThinking=false; currentEg=-1;
        status= L"红方走棋";
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
        if(isAITurn()) startAI();
    }

    void undoMove(){
        if(aiThread.joinable()){ engine.stop=true; aiThread.join(); }
        if(hintThread.joinable()){ engine.stop=true; hintThread.join(); }
        aiThinking=false; hintThinking=false;
        gen++;
        hintMove={-1,-1,-1,-1,0}; hintThinking=false;
        int n=(mode==2)?1:2;   // 双人退1步，人机退2步(回到自己回合)
        if((int)history.size()==0) return;
        for(int k=0;k<n;k++){
            if(history.empty()) break;
            Move m=history.back(); history.pop_back();
            if(!moveLog.empty()) moveLog.pop_back();
            board.unmakeMove(m);
            if(!hashHist.empty()) hashHist.pop_back();
            noCapPly=0;
            sideToMove=-sideToMove;
        }
        gameOver=false; winner=0; checkSide=board.inCheck(sideToMove)?sideToMove:0;
        selR=selC=-1; selTargets.clear();
        lastMove = history.empty()? Move{-1,-1,-1,-1,0} : history.back();
        anim.active=false;
        status = checkSide? L"将军！" : (sideToMove==1? L"红方走棋" : L"黑方走棋");
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
        if(isAITurn() && !gameOver) startAI();
    }

    // ---------- 提示(建议着法) ----------
    void requestHint(){
        if(gameOver || aiThinking || hintThinking) return;
        // 仅提示"轮到玩家"的回合: 双人模式任意方, 人机模式轮到人
        int stm=sideToMove;
        if(mode==0 && stm!=1) return;
        if(mode==1 && stm!=-1) return;
        hintThinking=true;
        hintMove={-1,-1,-1,-1,0}; hintSide=0;
        Board snap=board; int g=++gen;
        hintThread=std::thread([this,snap,g,stm](){
            engine.stop=false;
            engine.think(snap,stm);
            aiBest=engine.best;   // 与 AI 线程一致: 持久化本次最佳走法供 HINTDONE 使用
            if(g==gen && hwnd) PostMessage(hwnd,WM_APP_HINTDONE,g,0);
        });
        status=L"思考提示中…";
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
    }

    // ---------- 残局练习 ----------
    void loadEndgame(int i){
        if(aiThread.joinable()){ engine.stop=true; aiThread.join(); }
        if(hintThread.joinable()){ engine.stop=true; hintThread.join(); }
        aiThinking=false; hintThinking=false;
        gen++;
        const Endgame& eg=ENDGAMES[i];
        for(int r=0;r<10;r++) for(int c=0;c<9;c++) board.b[r][c]=eg.bd[r*9+c];
        board.syncKings();   // 直接改写 b[][] 后必须重建将帅缓存, 否则将军/吃将判定会用到错位坐标
        sideToMove=1; gameOver=false; winner=0; checkSide=0;
        history.clear(); moveLog.clear(); hashHist.clear(); noCapPly=0;
        selR=selC=-1; selTargets.clear(); lastMove={-1,-1,-1,-1,0};
        anim.active=false;
        hintMove={-1,-1,-1,-1,0}; hintSide=0; hintThinking=false;
        currentEg=i;
        hashHist.push_back(board.computeHash());
        // 状态栏宽度约 274px(18px 粗体): 险局用更短的提示语, 避免折行 "败)" 掉到第二行
        status = eg.danger ? (std::wstring(eg.name)+L"（红先·一错即败）")
                           : (std::wstring(L"残局：")+eg.name+L"（红先）");
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
        // 残局默认红先手走; 若玩家执黑(AI红)模式则 AI 先行
        if(isAITurn() && !gameOver) startAI();
    }
    void openEndgameDialog();

    // ---------- 点击棋盘 ----------
    void onBoardClick(int r,int c){
        if(gameOver || aiThinking) return;
        // 轮到谁？
        bool humanTurn;
        if(mode==2) humanTurn=true;
        else humanTurn = (sideToMove==1)?(mode==0):(mode==1);
        if(!humanTurn) return;
        int p=board.b[r][c];
        if(selR>=0 && selC>=0){
            // 已选中：是否合法目标
            for(auto&m: selTargets){
                if(m.tr==r&&m.tc==c){
                    applyMove(m); afterMoveRefresh(); return;
                }
            }
            // 改选己方子
            if(sideOf(p)==sideToMove){ selectPiece(r,c); return; }
            clearSel(); return;
        }
        if(sideOf(p)==sideToMove){ selectPiece(r,c); }
    }
    void selectPiece(int r,int c){
        selR=r; selC=c;
        selTargets.clear();
        Move mv[256]; int nm=board.genLegal(sideToMove,mv,256);
        for(int i=0;i<nm;i++) if(mv[i].fr==r&&mv[i].fc==c) selTargets.push_back(mv[i]);
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
    }
    void clearSel(){ selR=selC=-1; selTargets.clear(); RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE); }

    // ---------- 控件构建/命中 ----------
    void buildCtls(){
        ctls.clear();
        auto add=[&](int id,int x,int y,int w,int h,const std::wstring& l){ Ctrl c; c.id=id; c.rc={x,y,x+w,y+h}; c.label=l; c.sel=false; c.hover=false; ctls.push_back(c); };
        int P=PANELX; // 面板左缘
        // 按钮统一宽 88、间距 6: 3 列 = 276 <= 面板最小宽 280, 任意窗口下不溢出
        int bw=88, gap=6;
        // 模式(3按钮)
        add(CID_MODE_RED,  P,        92, bw, 34, L"执红(AI黑)");
        add(CID_MODE_BLACK,P+bw+gap, 92, bw, 34, L"执黑(AI红)");
        add(CID_MODE_2P,   P+2*(bw+gap), 92, bw, 34, L"双人对弈");
        // 难度(2行x3列)
        for(int i=0;i<6;i++){ int col=i%3, row=i/3; add(CID_LV1+i, P+col*(bw+gap), 172+row*38, bw, 34, LEVELNAMES[i]); }
        // 操作1: 新对局 / 悔棋
        add(CID_NEW,  P,        248, bw, 34, L"新对局");
        add(CID_UNDO, P+bw+gap, 248, bw, 34, L"悔棋");
        // 操作2: 提示 / 残局
        add(CID_HINT, P,        286, bw, 34, L"提示");
        add(CID_EG,   P+bw+gap, 286, bw, 34, L"残局");
    }
    Ctrl* hitCtrl(POINT pt){
        for(auto&c: ctls) if(PtInRect(&c.rc,pt)) return &c;
        return nullptr;
    }
    void onCtrl(Ctrl& c){
        if(c.id>=CID_LV1 && c.id<CID_LV1+6){ difficulty=c.id-CID_LV1+1; engine.level=difficulty; }
        else if(c.id==CID_MODE_RED){ mode=0; newGame(); return; }
        else if(c.id==CID_MODE_BLACK){ mode=1; newGame(); return; }
        else if(c.id==CID_MODE_2P){ mode=2; newGame(); return; }
        else if(c.id==CID_NEW){ newGame(); return; }
        else if(c.id==CID_UNDO){ undoMove(); return; }
        else if(c.id==CID_HINT){ requestHint(); return; }
        else if(c.id==CID_EG){ openEndgameDialog(); return; }
        RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE);
    }

    // ---------- 绘制 ----------
    void paint(Graphics& g){
        // 背景
        RectF all(0,0,(REAL)CLIENTW,(REAL)CLIENTH);
        LinearGradientBrush bg(all, Color(255,246,242,235), Color(255,232,222,205), LinearGradientModeVertical);
        g.FillRectangle(&bg, all);
        drawBoard(g);
        drawPieces(g);
        drawPanel(g);
    }

    void drawBoard(Graphics& g){
        // 棋盘木底板
        RectF brd(X0-6,Y0-6,(REAL)BOARDW+12,(REAL)BOARDH+12);
        LinearGradientBrush wood(brd, Color(255,226,196,150), Color(255,198,156,100), LinearGradientModeVertical);
        g.FillRectangle(&wood, brd);
        // 木纹
        Pen gpen(Color(30,140,90,40));
        gpen.SetWidth(1);
        for(auto&p: grains){ g.DrawLine(&gpen,std::get<0>(p),std::get<1>(p),std::get<2>(p),std::get<3>(p)); }
        // 内边框
        Pen line(Color(210,110,60,30));
        line.SetWidth(2);
        g.DrawRectangle(&line, X0,Y0,BOARDW,BOARDH);
        // 网格线 (浅色)
        Pen grid(Color(200,90,50,25)); grid.SetWidth(1.5f);
        for(int r=0;r<=9;r++) g.DrawLine(&grid,(REAL)X0,(REAL)(Y0+r*CELL),(REAL)(X0+BOARDW),(REAL)(Y0+r*CELL));
        for(int c=0;c<=8;c++){ // 竖线在楚河处断开
            g.DrawLine(&grid,(REAL)(X0+c*CELL),(REAL)Y0,(REAL)(X0+c*CELL),(REAL)(Y0+4*CELL));
            g.DrawLine(&grid,(REAL)(X0+c*CELL),(REAL)(Y0+5*CELL),(REAL)(X0+c*CELL),(REAL)(Y0+9*CELL));
        }
        // 九宫斜线
        for(int p=0;p<2;p++){
            int r0=p?7:0;
            g.DrawLine(&grid,(REAL)(X0+3*CELL),(REAL)(Y0+r0*CELL),(REAL)(X0+5*CELL),(REAL)(Y0+(r0+2)*CELL));
            g.DrawLine(&grid,(REAL)(X0+5*CELL),(REAL)(Y0+r0*CELL),(REAL)(X0+3*CELL),(REAL)(Y0+(r0+2)*CELL));
        }
        // 楚河汉界
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        FontFamily fam(pickFamilyName());
        Font font(&fam, (REAL)(CELL*0.5f), FontStyleBold, UnitPixel);
        SolidBrush tbr(Color(120,90,40,20));
        RectF river(X0, Y0+4*CELL, BOARDW, CELL);
        g.DrawString(L"\u695A \u6CB3       \u6F22 \u754C", -1, &font, river, &sf, &tbr);
    }

    void drawPieceAt(Graphics& g, float cx,float cy, int piece, float rad){
        if(piece==0) return;
        int s=sideOf(piece), t=absv(piece);
        Color surround = (s>0)? Color(255,196,60,45) : Color(255,55,55,55);
        Color center   = (s>0)? Color(255,250,225,215) : Color(255,150,150,150);
        Color rim      = (s>0)? Color(255,140,30,25)   : Color(255,20,20,20);
        Color txt      = (s>0)? Color(255,120,10,10)   : Color(255,235,235,235);
        // 阴影
        SolidBrush sh(Color(60,0,0,0));
        g.FillEllipse(&sh, cx-rad+2, cy-rad+3, rad*2, rad*2);
        // 立体圆
        GraphicsPath gp;
        gp.AddEllipse(cx-rad, cy-rad, rad*2, rad*2);
        PathGradientBrush pgb(&gp);
        pgb.SetCenterColor(center);
        Color sc[1]={surround}; int nsc=1;
        pgb.SetSurroundColors(sc,&nsc);
        pgb.SetCenterPoint(PointF(cx, cy-rad*0.3f));
        g.FillPath(&pgb,&gp);
        // 外描边
        Pen rp(rim,2.5f);
        g.DrawEllipse(&rp, cx-rad, cy-rad, rad*2, rad*2);
        Pen inr(Color(180,255,255,255),1);
        g.DrawEllipse(&inr, cx-rad+3, cy-rad+3, rad*2-6, rad*2-6);
        // 文字
        wchar_t ch=(s>0?REDCH:BLKCH)[t-1];
        std::wstring str(1,ch);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        FontFamily fam(pickFamilyName());
        Font font(&fam, rad*1.15f, FontStyleBold, UnitPixel);
        SolidBrush tb(txt);
        RectF rc(cx-rad, cy-rad+2, rad*2, rad*2);
        g.DrawString(str.c_str(),-1,&font,rc,&sf,&tb);
    }

    void drawPieces(Graphics& g){
        float rad=CELL*0.44f;
        // 动画中移动的棋子
        if(anim.active){
            float t=std::min(1.0f,anim.t);
            float sx=(float)(X0+anim.fc*CELL), sy=(float)(Y0+anim.fr*CELL);
            float ex=(float)(X0+anim.tc*CELL), ey=(float)(Y0+anim.tr*CELL);
            float cx=sx+(ex-sx)*t, cy=sy+(ey-sy)*t;
            int piece=board.b[anim.tr][anim.tc];
            drawPieceAt(g,cx,cy,piece,rad);
        }
        // 最后一步标记
        if(lastMove.fr>=0){
            SolidBrush mk(Color(120,230,120,40));
            float ax=(float)(X0+lastMove.fc*CELL), ay=(float)(Y0+lastMove.fr*CELL);
            float bx=(float)(X0+lastMove.tc*CELL), by=(float)(Y0+lastMove.tr*CELL);
            float s=10; PointF a[4]={{ax-s,ay-s},{ax+s,ay-s},{ax+s,ay+s},{ax-s,ay+s}};
            g.FillPolygon(&mk,a,4);
            SolidBrush mk2(Color(200,230,120,40));
            PointF b[4]={{bx-s,by-s},{bx+s,by-s},{bx+s,by+s},{bx-s,by+s}};
            g.FillPolygon(&mk2,b,4);
        }
        // 合法目标点
        if(selR>=0){
            SolidBrush dot(Color(90,0,120,220));
            for(auto&m: selTargets){
                float dx=(float)(X0+m.tc*CELL), dy=(float)(Y0+m.tr*CELL);
                if(board.b[m.tr][m.tc]==0){ g.FillEllipse(&dot, dx-7, dy-7, (REAL)14, (REAL)14); }
                else { Pen capPen(Color(160,220,40,40),3); g.DrawEllipse(&capPen, dx-rad, dy-rad, rad*2, rad*2); }
            }
        }
        // 提示高亮(建议着法): 起点绿圈 + 终点绿圈 + 连线
        if(hintMove.fr>=0 && hintSide==sideToMove){
            float rad=CELL*0.44f;
            float sx=(float)(X0+hintMove.fc*CELL), sy=(float)(Y0+hintMove.fr*CELL);
            float tx=(float)(X0+hintMove.tc*CELL), ty=(float)(Y0+hintMove.tr*CELL);
            Pen hp(Color(255,40,170,60),3.5f);
            g.DrawEllipse(&hp, sx-rad-2, sy-rad-2, rad*2+4, rad*2+4);
            g.DrawEllipse(&hp, tx-rad-2, ty-rad-2, rad*2+4, rad*2+4);
            Pen hl(Color(120,40,170,60),2.5f);
            g.DrawLine(&hl, sx, sy, tx, ty);
        }
        // 棋子本体
        for(int r=0;r<10;r++)for(int c=0;c<9;c++){
            int p=board.b[r][c];
            if(p==0) continue;
            bool isAnimSource = anim.active && anim.fr==r&&anim.fc==c;
            if(isAnimSource) continue; // 动画源不画(由动画绘制)
            float cx=(float)(X0+c*CELL), cy=(float)(Y0+r*CELL);
            drawPieceAt(g,cx,cy,p,rad);
        }
        // 选中高亮
        if(selR>=0){
            float cx=(float)(X0+selC*CELL), cy=(float)(Y0+selR*CELL);
            Pen sel(Color(255,40,120,255),3);
            g.DrawEllipse(&sel, cx-rad-3, cy-rad-3, rad*2+6, rad*2+6);
        }
        // 被将军方王冠警示
        if(checkSide){
            int kr,kc; board.findKing(checkSide,kr,kc);
            if(kr>=0){
                float cx=(float)(X0+kc*CELL), cy=(float)(Y0+kr*CELL);
                Pen warn(Color(255,220,30,30),4);
                float pulse=4+2*(float)sin(GetTickCount()/120.0);
                g.DrawEllipse(&warn, cx-rad-pulse, cy-rad-pulse, rad*2+pulse*2, rad*2+pulse*2);
            }
        }
    }

    void roundedRect(Graphics& g,const RECT& rc,float r,const Color& fill,const Color& border,bool hover){
        GraphicsPath gp;
        float x=rc.left,y=rc.top,w=rc.right-rc.left,h=rc.bottom-rc.top;
        gp.AddArc(x,y,r,r,180,90); gp.AddArc(x+w-r,y,r,r,270,90);
        gp.AddArc(x+w-r,y+h-r,r,r,0,90); gp.AddArc(x,y+h-r,r,r,90,90); gp.CloseFigure();
        if(hover){ SolidBrush hb(Color(255,255,255,255)); g.FillPath(&hb,&gp); }
        else { SolidBrush fb(fill); g.FillPath(&fb,&gp); }
        Pen bp(border,2); g.DrawPath(&bp,&gp);
    }

    void drawPanel(Graphics& g){
        int P=PANELX;
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        FontFamily fam(pickFamilyName());
        // 标题
        Font title(&fam, 26, FontStyleBold, UnitPixel);
        SolidBrush tbr(Color(255,120,60,20));
        RectF tr(P,16,CLIENTW-P-16,36);
        g.DrawString(L"中 国 象 棋", -1, &title, tr, &sf, &tbr);

        // 模式标签
        Font lab(&fam, 14, FontStyleBold, UnitPixel);
        SolidBrush lbr(Color(255,90,60,30));
        g.DrawString(L"对战模式", -1, &lab, RectF(P,62,120,20), &sf, &lbr);
        // 难度标签
        g.DrawString(L"棋力等级", -1, &lab, RectF(P,146,120,20), &sf, &lbr);

        // 控件
        for(auto&c: ctls){
            bool active=false;
            if(c.id>=CID_LV1&&c.id<CID_LV1+6) active=(difficulty==c.id-CID_LV1+1);
            if(c.id==CID_MODE_RED) active=(mode==0);
            if(c.id==CID_MODE_BLACK) active=(mode==1);
            if(c.id==CID_MODE_2P) active=(mode==2);
            Color fill = active? Color(255,190,80,50) : Color(255,250,246,238);
            Color bord = active? Color(255,140,40,30) : (c.hover?Color(255,190,150,100):Color(255,200,170,130));
            roundedRect(g,c.rc,8,fill,bord,c.hover);
            Color tcol = active? Color(255,255,255,255) : Color(255,90,60,40);
            SolidBrush cb(tcol);
            Font cf(&fam, c.id==CID_NEW||c.id==CID_UNDO?16:14, FontStyleBold, UnitPixel);
            RectF cr((REAL)c.rc.left,(REAL)c.rc.top,(REAL)(c.rc.right-c.rc.left),(REAL)(c.rc.bottom-c.rc.top));
            g.DrawString(c.label.c_str(),-1,&cf,cr,&sf,&cb);
        }

        // 状态
        Font st(&fam, 18, FontStyleBold, UnitPixel);
        SolidBrush stb(statusCheck? Color(255,200,30,30): Color(255,80,60,40));
        RectF stR(P,330,CLIENTW-P-16,30);
        g.DrawString(status.c_str(),-1,&st,stR,&sf,&stb);

        // 走法记录
        Font mh(&fam, 14, FontStyleBold, UnitPixel);
        SolidBrush mhb(Color(255,110,70,40));
        g.DrawString(L"走法记录", -1, &mh, RectF(P,368,120,20), &sf, &mhb);
        // 记录区背景
        RectF logBg(P,390,CLIENTW-P-16, CLIENTH-390-16);
        SolidBrush lbg(Color(255,250,246,238));
        g.FillRectangle(&lbg, logBg);
        Pen lgb(Color(255,210,180,140)); g.DrawRectangle(&lgb, logBg);
        // 最近若干步(详细记录)
        Font lf(&fam, 12, FontStyleRegular, UnitPixel);
        SolidBrush lfb(Color(255,60,50,40));
        StringFormat left; left.SetAlignment(StringAlignmentNear); left.SetLineAlignment(StringAlignmentCenter);
        int start = (int)moveLog.size()-12; if(start<0) start=0;
        float ly=398, lh=20;
        for(int i=start;i<(int)moveLog.size();i++){
            g.DrawString(moveLog[i].c_str(),-1,&lf,RectF((REAL)P+8,ly,CLIENTW-P-30,20),&left,&lfb);
            ly+=lh;
            if(ly>CLIENTH-22) break;
        }
    }

    // ---------- 消息循环辅助 ----------
    void onTimer(){
        bool changed=false;
        if(anim.active){
            anim.t+=0.06f;
            if(anim.t>=1.0f){ anim.t=1.0f; anim.active=false; clearSel(); }
            changed=true;
        }
        // 检查鼠标 hover
        POINT p; GetCursorPos(&p); ScreenToClient(hwnd,&p);
        if(p.x!=mouse.x||p.y!=mouse.y){ mouse=p; changed=true; }
        if(changed) InvalidateRect(hwnd,nullptr,FALSE);
    }
};

// ---------- 残局选择对话框 ----------
// 轻量自绘弹窗: 列出内置残局(红先), 点击即载入
GameApp* g_app=nullptr;
enum { EGD_BASE=400, EGD_CANCEL=410 };
static bool egDlgOpen=false;

// 弹窗内按钮布局(3 列, 行数随残局数量自适应; 末行不足 3 个则整行居中)
enum { EGC_COLS=3 };
static const int EGC_BW=118, EGC_BH=38, EGC_GX=12, EGC_GY=10, EGC_Y0=62;
static int egRows(){ return (NUM_ENDGAMES+EGC_COLS-1)/EGC_COLS; }
static RECT egItemRect(int cw,int i){
    int rows=egRows();
    int totalW=EGC_COLS*EGC_BW+(EGC_COLS-1)*EGC_GX;
    int mx=(cw-totalW)/2;
    int row=i/EGC_COLS, col=i%EGC_COLS;
    int inRow=(row==rows-1)?(NUM_ENDGAMES-row*EGC_COLS):EGC_COLS;
    int sx=mx+((EGC_COLS-inRow)*(EGC_BW+EGC_GX))/2;   // 末行居中
    int x=sx+col*(EGC_BW+EGC_GX), y=EGC_Y0+row*(EGC_BH+EGC_GY);
    RECT r{x,y,x+EGC_BW,y+EGC_BH};
    return r;
}
static RECT egCancelRect(int cw){
    int w=EGC_BW*2+EGC_GX;
    int mx=(cw-w)/2;
    int y=EGC_Y0+egRows()*(EGC_BH+EGC_GY)+8;
    RECT r{mx,y,mx+w,y+EGC_BH};
    return r;
}
static int egDlgWidth(){ return EGC_COLS*EGC_BW+(EGC_COLS-1)*EGC_GX+32; }
// 客户区高度: 标题 + 按钮区 + 取消按钮 + 底部留白
static int egDlgClientH(){ return EGC_Y0+egRows()*(EGC_BH+EGC_GY)+8+EGC_BH+14; }
static void egRoundRect(Graphics& g,RECT r,Color fill,Color border){
    REAL rad=8, a=180, b=270, d=0, e=90;
    GraphicsPath gp;
    gp.AddArc((REAL)r.left,(REAL)r.top,rad,rad,a,e);
    gp.AddArc((REAL)r.right-rad,(REAL)r.top,rad,rad,b,e);
    gp.AddArc((REAL)r.right-rad,(REAL)r.bottom-rad,rad,rad,d,e);
    gp.AddArc((REAL)r.left,(REAL)r.bottom-rad,rad,rad,e,e);
    gp.CloseFigure();
    SolidBrush fb(fill); g.FillPath(&fb,&gp);
    Pen bp(border,2); g.DrawPath(&bp,&gp);
}
static void egLabel(Graphics& g,RECT r,const wchar_t* s,Font& fn,Color c){
    StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
    SolidBrush br(c);
    RectF cr((REAL)r.left,(REAL)r.top,(REAL)(r.right-r.left),(REAL)(r.bottom-r.top));
    g.DrawString(s,-1,&fn,cr,&sf,&br);
}
static LRESULT CALLBACK EgWndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    GameApp& app=*g_app;
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONDOWN:{
        int x=(short)LOWORD(l), y=(short)HIWORD(l);
        RECT rc; GetClientRect(h,&rc);
        for(int i=0;i<NUM_ENDGAMES;i++){
            RECT r=egItemRect(rc.right,i);
            if(PtInRect(&r,{x,y})){ app.loadEndgame(i); DestroyWindow(h); return 0; }
        }
        RECT rc2=egCancelRect(rc.right);
        if(PtInRect(&rc2,{x,y})){ DestroyWindow(h); return 0; }
        return 0;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        RECT rc; GetClientRect(h,&rc);
        Bitmap bmp(rc.right>0?rc.right:1, rc.bottom>0?rc.bottom:1, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        RectF all(0,0,(REAL)rc.right,(REAL)rc.bottom);
        LinearGradientBrush bg(all, Color(255,246,242,235), Color(255,232,222,205), LinearGradientModeVertical);
        g.FillRectangle(&bg, all);
        StringFormat sf; sf.SetAlignment(StringAlignmentCenter); sf.SetLineAlignment(StringAlignmentCenter);
        FontFamily fam(pickFamilyName());
        Font title(&fam, 20, FontStyleBold, UnitPixel);
        SolidBrush tbr(Color(255,120,60,20));
        RectF tr(0,18,(REAL)rc.right,28);
        g.DrawString(L"经典残局（红先）", -1, &title, tr, &sf, &tbr);
        Font fn(&fam, 14, FontStyleBold, UnitPixel);
        Font fbadge(&fam, 11, FontStyleBold, UnitPixel);
        for(int i=0;i<NUM_ENDGAMES;i++){
            RECT r=egItemRect(rc.right,i);
            egRoundRect(g, r, Color(255,250,246,238), Color(255,200,170,130));
            if(ENDGAMES[i].danger){
                // 惊险局角标: 红底"险"字; 文字区右缩, 保证名字不被角标压住
                RECT tr=r; tr.right-=20;
                egLabel(g, tr, ENDGAMES[i].name, fn, Color(255,90,60,40));
                int cx=r.right-12, cy=r.top+11, rr=10;
                SolidBrush bbr(Color(255,170,40,30));
                g.FillEllipse(&bbr, cx-rr, cy-rr, rr*2, rr*2);
                egLabel(g, RECT{cx-rr,cy-rr,cx+rr,cy+rr}, L"险", fbadge, Color(255,255,255,255));
            } else {
                egLabel(g, r, ENDGAMES[i].name, fn, Color(255,90,60,40));
            }
        }
        RECT rc2=egCancelRect(rc.right);
        egRoundRect(g, rc2, Color(255,190,80,50), Color(255,140,40,30));
        egLabel(g, rc2, L"取消", fn, Color(255,255,255,255));
        Graphics gd(dc);
        gd.DrawImage(&bmp,0,0,rc.right,rc.bottom);
        EndPaint(h,&ps);
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        egDlgOpen=false;
        return 0;
    }
    return DefWindowProc(h,m,w,l);
}

void GameApp::openEndgameDialog(){
    if(egDlgOpen) return;
    egDlgOpen=true;
    int cw=egDlgWidth(), ch=egDlgClientH();
    RECT wr{0,0,cw,ch};
    AdjustWindowRect(&wr,WS_POPUP|WS_CAPTION|WS_SYSMENU,FALSE);
    int ww=wr.right-wr.left, wh=wr.bottom-wr.top;
    int sw=GetSystemMetrics(SM_CXSCREEN), sh=GetSystemMetrics(SM_CYSCREEN);
    HWND hw=CreateWindowExW(0,L"XQEndgameDlg",L"经典残局",
        WS_POPUP|WS_CAPTION|WS_SYSMENU,
        (sw-ww)/2,(sh-wh)/2, ww, wh,nullptr,nullptr,GetModuleHandle(nullptr),nullptr);
    if(hw) ShowWindow(hw,SW_SHOW);
    else egDlgOpen=false;   // 创建失败需复位标志, 否则以后无法再打开
}

// ---------- 窗口过程 ----------
LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    GameApp& app=*g_app;
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_CREATE:
        SetTimer(h,1,16,nullptr);
        return 0;
    case WM_GETMINMAXINFO:{
        MINMAXINFO* mm=(MINMAXINFO*)l;
        mm->ptMinTrackSize={640,500};
        return 0;
    }
    case WM_SIZE:
        if(w!=SIZE_MINIMIZED){
            app.onResize((short)LOWORD(l),(short)HIWORD(l));
        }
        return 0;
    case WM_TIMER:
        app.onTimer();
        return 0;
    case WM_MOUSEMOVE:{
        POINT p={(short)LOWORD(l),(short)HIWORD(l)};
        bool ch=false;
        for(auto&c:app.ctls){ bool hv=PtInRect(&c.rc,p); if(hv!=c.hover){ c.hover=hv; ch=true; } }
        if(ch) InvalidateRect(h,nullptr,FALSE);
        return 0;
    }
    case WM_LBUTTONDOWN:{
        int x=(short)LOWORD(l), y=(short)HIWORD(l);
        POINT p{x,y};
        if(Ctrl* c=app.hitCtrl(p)){ app.onCtrl(*c); return 0; }
        // 棋盘命中:
        //   1) 点在棋盘矩形内 —— 按最近的交叉点处理;
        //   2) 点在棋盘矩形外, 但落在该交叉点棋子的圆盘上 —— 边线棋子的圆盘有一半
        //      压在棋盘线之外, 点到圆盘的任何部分都应能选中该棋子。
        float fx=(float)(x-X0)/CELL, fy=(float)(y-Y0)/CELL;
        int c=(int)round(fx), r=(int)round(fy);
        if(c>=0&&c<=8&&r>=0&&r<=9){
            bool inRect  = (x>=X0&&x<=X0+BOARDW&&y>=Y0&&y<=Y0+BOARDH);
            bool onPiece = false;
            if(!inRect && app.board.b[r][c]!=0){
                float dx=(float)x-(float)(X0+c*CELL), dy=(float)y-(float)(Y0+r*CELL);
                float rad=CELL*0.47f;   // 略大于绘制半径 0.44, 容忍描边与阴影
                // 右侧不得越进面板区域, 避免点面板空白误选最后一列棋子
                if(dx*dx+dy*dy<=rad*rad && x<PANELX-2) onPiece=true;
            }
            if(inRect||onPiece) app.onBoardClick(r,c);
        }
        return 0;
    }
    case WM_APP_AIDONE:{
        int g=(int)w;
        if(g!=app.gen){
            // 陈旧通知(悔棋/新局/提示等已让 gen 前进): 必须复位标志, 否则 aiThinking 永久卡 true 导致棋盘点击全部失效
            if(app.aiThread.joinable()) app.aiThread.join();
            app.aiThinking=false;
            return 0;
        }
        if(app.aiThread.joinable()) app.aiThread.join();
        app.aiThinking=false;
        if(!app.gameOver){
            if(app.aiBest.fr>=0){
                app.applyMove(app.aiBest);
                app.afterMoveRefresh();
            } else {
                // 兜底: AI 无合法走法(被将死)却未判胜 → 判定玩家胜(正常流程玩家走杀棋时已判, 此处防遗漏)
                Move mv[256]; int nm=app.board.genLegal(app.sideToMove,mv,256);
                if(nm==0){
                    app.gameOver=true; app.winner=-app.sideToMove;
                    if(app.winner==1) g_sound.winRed(); else g_sound.winBlack();
                    app.status=app.winner==1?L"红方胜！":L"黑方胜！";
                    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE);
                }
            }
        }
        return 0;
    }
    case WM_APP_HINTDONE:{
        int g=(int)w;
        if(g!=app.gen){
            // 陈旧通知同样必须复位, 否则 hintThinking 永久卡 true 导致提示按钮失效
            if(app.hintThread.joinable()) app.hintThread.join();
            app.hintThinking=false;
            return 0;
        }
        if(app.hintThread.joinable()) app.hintThread.join();
        app.hintThinking=false;
        // 兜底: 只接受当前局面下真正合法的着法。规则层以前漏判"过河卒横向控制"时,
        // 提示曾给出 帅六进一(9,3)->(8,3) 这种送将着法; 以后再出现同类漏洞也不会显示出来。
        bool legal=false;
        if(!app.gameOver && app.aiBest.fr>=0){
            Move mv[256];
            int nm=app.board.genLegal(app.sideToMove,mv,256);
            for(int i=0;i<nm;i++)
                if(mv[i].fr==app.aiBest.fr&&mv[i].fc==app.aiBest.fc&&mv[i].tr==app.aiBest.tr&&mv[i].tc==app.aiBest.tc){ legal=true; break; }
        }
        if(legal){
            app.hintMove=app.aiBest;
            app.hintSide=app.sideToMove;
            app.status=L"提示："+app.notate(app.aiBest, app.sideToMove);
            RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE);
        } else if(!app.gameOver){
            app.hintMove={-1,-1,-1,-1,0}; app.hintSide=0;
            app.status=L"提示：此局面没有可用的建议";
            RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE);
        }
        return 0;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps; HDC dc=BeginPaint(h,&ps);
        RECT cr; GetClientRect(h,&cr);
        Bitmap bmp(cr.right>0?cr.right:1, cr.bottom>0?cr.bottom:1, PixelFormat32bppARGB);
        Graphics g(&bmp);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAlias);
        app.paint(g);
        Graphics gd(dc);
        gd.SetSmoothingMode(SmoothingModeAntiAlias);
        gd.DrawImage(&bmp,0,0,cr.right,cr.bottom);
        EndPaint(h,&ps);
        return 0;
    }
    case WM_CLOSE:
        KillTimer(h,1);
        if(app.aiThread.joinable()){ app.engine.stop=true; app.aiThread.join(); }
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(h,m,w,l);
}

int WINAPI WinMain(HINSTANCE hInst,HINSTANCE,LPSTR,int){
    GdiplusStartupInput gsi; ULONG_PTR token;
    GdiplusStartup(&token,&gsi,nullptr);

    GameApp app; g_app=&app;
    WNDCLASSW wc{};
    wc.lpfnWndProc=WndProc; wc.hInstance=hInst; wc.lpszClassName=L"XiangQiGame";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hbrBackground=nullptr;
    RegisterClassW(&wc);

    WNDCLASSW wce{};
    wce.lpfnWndProc=EgWndProc; wce.hInstance=hInst; wce.lpszClassName=L"XQEndgameDlg";
    wce.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wce.hbrBackground=nullptr;
    RegisterClassW(&wce);

    RECT rc{0,0,CLIENTW,CLIENTH};
    AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);
    int scrW=GetSystemMetrics(SM_CXSCREEN), scrH=GetSystemMetrics(SM_CYSCREEN);
    int w=rc.right-rc.left, h=rc.bottom-rc.top;
    app.hwnd=CreateWindowExW(0,L"XiangQiGame",L"\u4E2D\u56FD\u8C61\u68CB",
        WS_OVERLAPPEDWINDOW, (scrW-w)/2,(scrH-h)/2, w,h, nullptr,nullptr,hInst,nullptr);
    if(!app.hwnd){
        FILE* f=fopen("wndfail.txt","w");
        if(f){ fprintf(f,"create_fail err=%lu\n",GetLastError()); fclose(f); }
        return 0;
    }
    // 用显式码点强制设置标题，规避任何源编码歧义 (中 国 象 棋)
    wchar_t g_title[] = {0x4E2D,0x56FD,0x8C61,0x68CB,0};
    SetWindowTextW(app.hwnd, g_title);
    RECT cr; GetClientRect(app.hwnd,&cr);
    app.layout(cr.right,cr.bottom);   // 依据真实客户区初始化布局
    ShowWindow(app.hwnd,SW_SHOW);
    UpdateWindow(app.hwnd);

    MSG msg;
    while(GetMessage(&msg,nullptr,0,0)>0){
        TranslateMessage(&msg); DispatchMessage(&msg);
    }
    GdiplusShutdown(token);
    return (int)msg.wParam;
}
