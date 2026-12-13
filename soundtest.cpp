// soundtest.cpp - 音效单元验证: 验证 6 种音效数据有效且播放调用不崩溃
// 编译: g++ -std=c++17 -O2 soundtest.cpp -o soundtest.exe -lwinmm
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <mmsystem.h>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <vector>
#include "sound_jiang.h"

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

class SoundT {
    std::vector<unsigned char> mv, cap, winS, loseS, drawS;
    void build(std::vector<unsigned char>& w, int f0,int f1,int ms){
        int sr=22050, n=(int)(sr*ms/1000.0);
        WavHeader h; h.sampleRate=sr; h.byteRate=sr; h.dataSize=n; h.size=36+n;
        w.resize(sizeof(h)+n,0);
        memcpy(w.data(),&h,sizeof(h));
        unsigned char* p=w.data()+sizeof(h);
        for(int i=0;i<n;i++){
            double t=(double)i/sr;
            double freq=f0+(f1-f0)*t/((double)ms/1000.0);
            double env = (i < n*0.04)? (i/(n*0.04)) : (1.0-(double)(i-n*0.04)/(n*0.30));
            if(env<0) env=0;
            double v=sin(2*3.14159265358979*freq*t)*env;
            p[i]=(unsigned char)(128+v*96);
        }
    }
    void buildMelody(std::vector<unsigned char>& w, const float* freqs, int n, int noteMs, int gapMs){
        int sr=22050;
        int N = sr*(n*noteMs + (n-1)*gapMs)/1000;
        WavHeader h; h.sampleRate=sr; h.byteRate=sr; h.dataSize=N; h.size=36+N;
        w.resize(sizeof(h)+N,0);
        memcpy(w.data(),&h,sizeof(h));
        unsigned char* p=w.data()+sizeof(h);
        int pos=0;
        for(int i=0;i<n;i++){
            double f=freqs[i];
            int cnt=sr*noteMs/1000;
            for(int k=0;k<cnt && pos<N;k++){
                double t=(double)pos/sr;
                double env = (k<cnt*0.12)? (k/(cnt*0.12)) : (1.0-(double)(k-cnt*0.12)/(cnt*0.55));
                if(env<0) env=0;
                double v=sin(2*3.14159265358979*f*t)*env;
                p[pos++]=(unsigned char)(128+v*96);
            }
            int gap=sr*gapMs/1000;
            for(int k=0;k<gap && pos<N;k++) p[pos++]=128;
        }
    }
    void play(const std::vector<unsigned char>& w){ if(!w.empty()) PlaySoundW((LPCWSTR)w.data(),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT); }
public:
    SoundT(){
        build(mv,900,1400,70); build(cap,520,300,130);
        static const float winF[4]={261.6f,329.6f,392.0f,523.2f};
        buildMelody(winS,winF,4,130,20);
        static const float loseF[4]={261.6f,196.0f,164.8f,130.8f};
        buildMelody(loseS,loseF,4,180,30);
        static const float drawF[2]={329.6f,220.0f};
        buildMelody(drawS,drawF,2,260,60);
    }
    void move(){ play(mv); }
    void capture(){ play(cap); }
    void check(){ PlaySoundW((LPCWSTR)jiang_wav,nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT); }
    void winRed(){ play(winS); }
    void winBlack(){ play(loseS); }
    void drawGame(){ play(drawS); }
    const std::vector<unsigned char>& getMove()const{ return mv; }
    const std::vector<unsigned char>& getCap()const{ return cap; }
    const std::vector<unsigned char>& getWin()const{ return winS; }
    const std::vector<unsigned char>& getLose()const{ return loseS; }
    const std::vector<unsigned char>& getDraw()const{ return drawS; }
};

bool checkWav(const char* name, const std::vector<unsigned char>& w){
    bool ok = w.size()>44
        && memcmp(w.data(),"RIFF",4)==0
        && memcmp(w.data()+8,"WAVE",4)==0
        && memcmp(w.data()+36,"data",4)==0;
    unsigned int dataSize = *(unsigned int*)(w.data()+40);
    bool sizeOk = dataSize + 44 == w.size();
    printf("%-12s size=%6u data=%6u fmt=%s\n", name, (unsigned)w.size(), dataSize, ok&&sizeOk?"OK":"BAD");
    return ok && sizeOk;
}

int main(){
    printf("== 音效单元验证 ==\n");
    SoundT s;
    bool all = true;
    all &= checkWav("落子", s.getMove());
    all &= checkWav("吃子", s.getCap());
    all &= checkWav("红胜", s.getWin());
    all &= checkWav("黑胜", s.getLose());
    all &= checkWav("和棋", s.getDraw());
    // "将"人声(嵌入数据)
    bool jok = jiang_wav_len>44
        && memcmp(jiang_wav,"RIFF",4)==0
        && memcmp(jiang_wav+8,"WAVE",4)==0
        && memcmp(jiang_wav+36,"data",4)==0;
    printf("%-12s size=%6u data=%6u fmt=%s\n","将(人声)", jiang_wav_len, *(unsigned int*)(jiang_wav+40), jok?"OK":"BAD");
    all &= jok;
    // 实际播放(异步, 验证调用不崩溃)
    printf("-- 播放测试 --\n");
    s.move(); Sleep(250);
    s.capture(); Sleep(250);
    s.check(); Sleep(400);
    s.winRed(); Sleep(400);
    s.winBlack(); Sleep(400);
    s.drawGame(); Sleep(400);
    printf("== %s ==\n", all?"全部通过":"存在失败");
    return all?0:1;
}
