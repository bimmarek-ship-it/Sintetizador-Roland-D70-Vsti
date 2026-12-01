#include "D70Voice.h"
#include <cstdio>
#include <vector>
using namespace d70;

static Sample makeSample()
{   // serra band-limited simples, 1 s, root C4 (60), loop 0.2s..0.9s
    Sample s; s.sampleRate = 44100; s.rootKey = 60;
    s.data.setSize (1, 44100);
    float* w = s.data.getWritePointer (0);
    for (int i = 0; i < 44100; ++i)
    {
        float ph = std::fmod (i * 261.63f / 44100.0f, 1.0f); w[i] = 0.5f * (2.0f * ph - 1.0f);
    }
    s.loopStart = 8820; s.loopEnd = 39690;
    return s;
}

struct Result { float peak; bool nan; int endedAtBlock; double rmsEarly, rmsLate; };

static Result run (const Tone& tone, const Section& sec, const Patch& patch, int note, float vel, double noteOffSec, double sr = 44100.0)
{
    Sample s = makeSample();
    Voice v; Voice::StartParams p;
    p.sample = &s; p.loop = true; p.tone = &tone; p.sec = &sec; p.patch = &patch; p.note = note; p.velocity = vel; p.sampleRate = sr; p.age = 1;
    v.start (p);
    const int block = 256; const int totalBlocks = (int) (sr * 20 / block);
    std::vector<float> l (block), r (block);
    Result res { 0, false, -1, 0, 0 };
    double eE = 0, eL = 0; long nE = 0, nL = 0;
    for (int b = 0; b < totalBlocks; ++b)
    {
        std::fill (l.begin(), l.end(), 0.f); std::fill (r.begin(), r.end(), 0.f);
        const double t = b * block / sr;
        if (t >= noteOffSec && ! v.released) v.noteOff();
        if (! v.active) { res.endedAtBlock = b; break; }
        v.render (l.data(), r.data(), block);
        for (int i = 0; i < block; ++i)
        {
            float x = l[(size_t) i];
            if (! std::isfinite (x)) res.nan = true;
            res.peak = std::max (res.peak, std::abs (x));
            if (t < 0.5) { eE += x * x; ++nE; } else if (t >= 1.0 && t < 1.5) { eL += x * x; ++nL; }
        }
    }
    res.rmsEarly = nE ? std::sqrt (eE / nE) : 0; res.rmsLate = nL ? std::sqrt (eL / nL) : 0;
    return res;
}

int main()
{
    Patch patch; patch.level = 127;
    Section sec; sec.toneSwitch = 1; sec.pan = 7;

    // Tone 0 "A.Piano p1" (valores do dump)
    Tone piano;
    piano.tvfMode = 0; piano.tvfCutoff = 84; piano.tvfResonance = 4; piano.tvfCutoffKF = 0; piano.tvfEnvDepth = 91; piano.tvfEnvDepthVelo = 77;
    piano.tvfAttackTime = 0; piano.tvfAttackLevel = 127; piano.tvfDecay1Time = 0; piano.tvfDecayBP = 127; piano.tvfDecay2Time = 51; piano.tvfSustainLevel = 46; piano.tvfReleaseTime = 127;
    piano.tvaLevel = 127; piano.tvaVelSens = 127; piano.tvaEnvTimeKF = 4;
    piano.tvaAttackTime = 0; piano.tvaAttackLevel = 127; piano.tvaDecay1Time = 0; piano.tvaDecayBP = 127; piano.tvaDecay2Time = 63; piano.tvaSustainLevel = 0; piano.tvaReleaseTime = 10;
    piano.lfoRate = 104;
    auto r1 = run (piano, sec, patch, 60, 1.0f, 100.0);   // segura a nota
    std::printf("piano (nota segurada): peak=%.3f nan=%d fim no bloco=%d rmsEarly=%.4f rmsLate(1-1.5s)=%.4f\n", r1.peak, r1.nan, r1.endedAtBlock, r1.rmsEarly, r1.rmsLate);
    auto r2 = run (piano, sec, patch, 60, 1.0f, 0.3);     // solta em 0.3 s
    std::printf("piano (solta 0.3s):    peak=%.3f nan=%d fim no bloco=%d (=%.2fs)\n", r2.peak, r2.nan, r2.endedAtBlock, r2.endedAtBlock * 256 / 44100.0);
    auto r3 = run (piano, sec, patch, 60, 0.2f, 100.0);
    std::printf("piano vel 0.2:         peak=%.3f (vs vel 1.0 peak=%.3f)\n", r3.peak, r1.peak);

    // Tone 40 "WetDigital": HPF (modo 2), attack, LFO
    Tone wet;
    wet.tvfMode = 2; wet.tvfCutoff = 120; wet.tvfResonance = 0; wet.tvfCutoffKF = 10; wet.tvfEnvDepth = 44; wet.tvfEnvDepthVelo = 25;
    wet.tvfAttackTime = 16; wet.tvfAttackLevel = 94; wet.tvfDecay1Time = 34; wet.tvfDecayBP = 127; wet.tvfDecay2Time = 98; wet.tvfSustainLevel = 20; wet.tvfReleaseTime = 0;
    wet.tvaAttackTime = 4; wet.tvaDecay1Time = 33; wet.tvaDecayBP = 126; wet.tvaDecay2Time = 85; wet.tvaSustainLevel = 0; wet.tvaReleaseTime = 74;
    wet.lfoWaveform = 1; wet.lfoRate = 105; wet.lfoDelay = 2; wet.lfoRise = 2; wet.lfoPitchDepth = 70;
    auto r4 = run (wet, sec, patch, 72, 0.8f, 1.0);
    std::printf("WetDigital (HPF):      peak=%.3f nan=%d fim no bloco=%d (=%.2fs)\n", r4.peak, r4.nan, r4.endedAtBlock, r4.endedAtBlock * 256 / 44100.0);

    // Estresse: ressonancia maxima nos 3 modos, cutoff alto e baixo, notas extremas, 48k
    int bad = 0;
    for (int mode = 0; mode < 4; ++mode)
        for (int cutoff : { 0, 40, 127 })
            for (int note : { 0, 60, 127 })
                for (double sr : { 44100.0, 48000.0, 96000.0 })
                {
                    Tone t; t.tvfMode = mode; t.tvfCutoff = cutoff; t.tvfResonance = 127; t.tvfEnvDepth = 127; t.tvfEnvDepthVelo = 0;
                    t.tvaSustainLevel = 127; t.tvaReleaseTime = 20; t.lfoWaveform = 4; t.lfoRate = 127; t.lfoPitchDepth = 127; t.lfoTvfDepth = 127; t.lfoTvaDepth = 127;
                    auto r = run (t, sec, patch, note, 1.0f, 0.5, sr);
                    if (r.nan || r.peak > 20.0f || r.endedAtBlock < 0) { ++bad; std::printf(" PROBLEMA modo=%d cutoff=%d nota=%d sr=%.0f peak=%.2f nan=%d fim=%d\n", mode, cutoff, note, sr, r.peak, r.nan, r.endedAtBlock); }
                }
    std::printf("estresse (108 casos): %d problemas\n", bad);
    return 0;
}
