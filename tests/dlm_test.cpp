#include "D70Voice.h"
#include <cstdio>
using namespace d70;
int main(){
    Sample s; s.sampleRate=44100; s.rootKey=60; s.data.setSize(1,20000); float*w=s.data.getWritePointer(0);
    for(int i=0;i<20000;++i) w[i]=0.5f*std::sin(6.28318531f*(float)(i/20000.0*40.0)) * (1.0f - i/20000.0f);   // onda com envelope
    s.loopStart=2000; s.loopEnd=19000;
    Patch patch; Section sec; sec.toneSwitch=1; int bad=0;
    for(int mode=0;mode<2;++mode) for(int start:{0,4,64,127}) for(int loop:{0,16,127}) for(int note:{24,60,120}){
        Tone t; t.tvfMode=3; t.tvaSustainLevel=127; t.dlmSwitch=1; t.dlmMode=mode; t.dlmStart=start; t.dlmLoop=loop;
        Voice v; Voice::StartParams p; p.sample=&s; p.tone=&t; p.sec=&sec; p.patch=&patch; p.age=1; p.note=note; v.start(p);
        std::vector<float> l(44100,0.f),r(44100,0.f); v.render(l.data(),r.data(),44100);
        double pk=0; for(float x:l){ if(!std::isfinite(x)){++bad;break;} pk=std::max(pk,(double)std::abs(x)); }
        if(!v.active || pk<=0.0) { ++bad; std::printf("  caso suspeito modo=%d start=%d loop=%d nota=%d ativo=%d pico=%.3f\n",mode,start,loop,note,(int)v.active,pk); }
    }
    std::printf("DLM: 72 casos (modos A/B, start, length, notas), problemas=%d\n",bad); return bad;
}
