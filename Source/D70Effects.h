#pragma once
#include "D70Library.h"
#include "D70Calibration.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace d70
{
class DelayLine
{
public:
    void init (int n) { buf.assign ((size_t) std::max (n, 4), 0.0f); w = 0; }
    void clear()      { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float x) { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
    float read (float d) const      // d em amostras (>= 1), interpolacao linear
    {
        const int size = (int) buf.size();
        d = std::clamp (d, 1.0f, (float) (size - 2));
        float p = (float) w - d;
        if (p < 0.0f) p += (float) size;
        const int i0 = (int) p; const float f = p - (float) i0;
        const int i1 = i0 + 1 >= size ? 0 : i0 + 1;
        return buf[(size_t) i0] + (buf[(size_t) i1] - buf[(size_t) i0]) * f;
    }
private:
    std::vector<float> buf;
    int w = 0;
};

// Chorus estereo: 0 Chorus 1, 1 Chorus 2, 2 FB-Chorus, 3 Flanger, 4 Short Delay. Saida = so o sinal molhado * level.
class Chorus
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const int n = (int) (0.4 * sr) + 8;
        l.init (n); r.init (n); phase = 0.0f;
        set (EffectParams{});
    }
    void set (const EffectParams& e)
    {
        type = e.chorusType;
        level = cal::effectLevel (e.chorusLevel);
        baseS = (float) (cal::chorusBaseMs (type, e.chorusDelayTime) * 0.001 * sr);
        depthS = baseS * (float) cal::chorusDepthFrac (type, e.chorusDepth);
        rateInc = (float) (cal::chorusRateHz (e.chorusRate) / sr);
        fb = cal::chorusFeedback (type, e.chorusFeedback);
    }
    void process (const float* inL, const float* inR, float* wetL, float* wetR, int n)
    {
        const float offR = type == 0 ? 0.5f : 0.25f;
        for (int i = 0; i < n; ++i)
        {
            phase += rateInc; if (phase >= 1.0f) phase -= 1.0f;
            float pr = phase + offR; if (pr >= 1.0f) pr -= 1.0f;
            float dL = baseS + depthS * std::sin (6.28318531f * phase);
            float dR = baseS + depthS * std::sin (6.28318531f * pr);
            if (type == 4) { dL = baseS; dR = baseS * 1.33f; }       // short delay: sem modulacao
            const float yL = l.read (dL), yR = r.read (dR);
            l.push (inL[i] + fb * yL);
            r.push (inR[i] + fb * yR);
            wetL[i] = yL * level; wetR[i] = yR * level;
        }
    }
private:
    double sr = 44100.0;
    DelayLine l, r;
    int type = 0;
    float phase = 0, rateInc = 0, baseS = 1, depthS = 0, fb = 0, level = 0;
};

// Reverb: 0-2 Room, 3-4 Hall, 5 Gate (rede de combs/allpass tipo Freeverb), 6 Delay, 7 Cross Delay.
class Reverb
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const double k = sr / 44100.0;
        for (int c = 0; c < 8; ++c) { combL[c].init ((int) (kCombBase[c] * 1.8 * k) + 8); combR[c].init ((int) ((kCombBase[c] + 23) * 1.8 * k) + 8); }
        for (int a = 0; a < 4; ++a) { apL[a].init ((int) (kApBase[a] * 1.8 * k) + 8); apR[a].init ((int) ((kApBase[a] + 23) * 1.8 * k) + 8); }
        pre.init ((int) (0.12 * sr) + 8);
        dlL.init ((int) (0.8 * sr) + 8); dlR.init ((int) (0.8 * sr) + 8);
        set (EffectParams{});
    }
    void set (const EffectParams& e)
    {
        type = e.reverbType;
        level = cal::effectLevel (e.reverbLevel);
        fb = cal::delayFeedback (e.reverbFeedback);
        delayS = (float) (cal::delayTimeSeconds (e.reverbDelayTime) * sr);
        preS = (float) (cal::reverbPredelaySeconds (e.reverbDelayTime) * sr);
        gateEnv = 0.0f; gateGain = 1.0f; gateHold = 0;
        gateDecay = (float) std::pow (0.001, 1.0 / (0.05 * sr)); gateSlew = (float) (1.0 / (0.03 * sr)); gateHoldSamples = (int) (0.18 * sr);
        if (type <= 5)
        {
            const auto spec = cal::roomSpec (type);
            const double k = sr / 44100.0 * spec.size;
            for (int c = 0; c < 8; ++c)
            {
                combL[c].setLen ((int) (kCombBase[c] * k));       combR[c].setLen ((int) ((kCombBase[c] + 23) * k));
                combL[c].g = combR[c].g = (float) std::pow (10.0, -3.0 * combL[c].len / (spec.rt60 * kRtCompensation * sr));   // compensa o amortecimento dos combs
            }
            for (int a = 0; a < 4; ++a) { apL[a].setLen ((int) (kApBase[a] * k)); apR[a].setLen ((int) ((kApBase[a] + 23) * k)); }
            pre.clear();
        }
        else { dlL.clear(); dlR.clear(); }
    }
    void process (const float* inL, const float* inR, float* wetL, float* wetR, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const float mono = 0.5f * (inL[i] + inR[i]);
            float oL, oR;
            if (type <= 5)
            {
                pre.push (mono);
                const float x = (preS >= 1.0f ? pre.read (preS) : mono) * 0.042f;
                oL = oR = 0.0f;
                for (int c = 0; c < 8; ++c) { oL += combL[c].process (x, 0.25f); oR += combR[c].process (x, 0.25f); }
                for (int a = 0; a < 4; ++a) { oL = apL[a].process (oL); oR = apR[a].process (oR); }
                if (type == 5)                                     // Gate: corta a cauda ~0,2 s depois que a entrada acaba
                {
                    gateEnv = std::max (std::abs (mono), gateEnv * gateDecay);
                    if (gateEnv > 0.02f) gateHold = gateHoldSamples; else if (gateHold > 0) --gateHold;
                    gateGain += ((gateHold > 0 ? 1.0f : 0.0f) - gateGain) * gateSlew;
                    oL *= gateGain; oR *= gateGain;
                }
            }
            else if (type == 6)                                    // delay (mono, centralizado)
            {
                const float y = dlL.read (delayS);
                dlL.push (mono + fb * y);
                oL = oR = y;
            }
            else                                                   // cross delay (ping-pong)
            {
                const float yL = dlL.read (delayS), yR = dlR.read (delayS);
                dlL.push (mono + fb * yR);
                dlR.push (yL);
                oL = yL; oR = yR;
            }
            wetL[i] = oL * level; wetR[i] = oR * level;
        }
    }
private:
    static constexpr double kRtCompensation = 1.27;   // medido: sem isso o RT60 real fica ~78% do especificado
    static constexpr int kCombBase[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    static constexpr int kApBase[4]   = { 556, 441, 341, 225 };

    struct Comb
    {
        std::vector<float> b; int len = 1, i = 0; float g = 0.8f, lp = 0.0f;
        void init (int cap) { b.assign ((size_t) cap, 0.0f); len = 1; i = 0; lp = 0.0f; }
        void setLen (int L) { len = std::clamp (L, 1, (int) b.size()); i = 0; lp = 0.0f; std::fill (b.begin(), b.end(), 0.0f); }
        float process (float x, float damp)
        {
            const float y = b[(size_t) i];
            lp = y * (1.0f - damp) + lp * damp;
            b[(size_t) i] = x + lp * g;
            if (++i >= len) i = 0;
            return y;
        }
    };
    struct Allpass
    {
        std::vector<float> b; int len = 1, i = 0;
        void init (int cap) { b.assign ((size_t) cap, 0.0f); len = 1; i = 0; }
        void setLen (int L) { len = std::clamp (L, 1, (int) b.size()); i = 0; std::fill (b.begin(), b.end(), 0.0f); }
        float process (float x)
        {
            const float y = b[(size_t) i];
            b[(size_t) i] = x + y * 0.5f;
            if (++i >= len) i = 0;
            return y - x;
        }
    };

    double sr = 44100.0;
    Comb combL[8], combR[8];
    Allpass apL[4], apR[4];
    DelayLine pre, dlL, dlR;
    int type = 0;
    float level = 0, fb = 0, delayS = 1, preS = 0;
    float gateEnv = 0, gateGain = 1, gateDecay = 0.99f, gateSlew = 0.01f;
    int gateHold = 0, gateHoldSamples = 0;
};

// Barramentos: dry / reverb / chorus (secoes com output assign Dry+Direct / Reverb / Chorus).
// chorus "pre reverb" = a saida do chorus tambem entra no reverb.
class Effects
{
public:
    static constexpr int kMax = 1024;

    void prepare (double sampleRate)
    {
        chorus.prepare (sampleRate); reverb.prepare (sampleRate);
        for (auto* v : { &cwL, &cwR, &riL, &riR, &rwL, &rwR }) v->assign ((size_t) kMax, 0.0f);
    }
    void setParams (const EffectParams& e) { params = e; chorus.set (e); reverb.set (e); }
    void setTrims (float chorusTrimIn, float reverbTrimIn) { chorusTrim = chorusTrimIn; reverbTrim = reverbTrimIn; }   // ganho de retorno (knobs do painel)

    // Soma na saida: dry + reverb bus + chorus bus + retornos dos efeitos. n <= kMax.
    void process (int n, const float* dryL, const float* dryR, const float* rvL, const float* rvR,
                  const float* chL, const float* chR, float* outL, float* outR)
    {
        chorus.process (chL, chR, cwL.data(), cwR.data(), n);
        const bool pre = params.chorusOutputMode == 0;
        for (int i = 0; i < n; ++i)
        {
            riL[(size_t) i] = rvL[i] + (pre ? chL[i] + cwL[(size_t) i] : 0.0f);
            riR[(size_t) i] = rvR[i] + (pre ? chR[i] + cwR[(size_t) i] : 0.0f);
        }
        reverb.process (riL.data(), riR.data(), rwL.data(), rwR.data(), n);
        for (int i = 0; i < n; ++i)
        {
            outL[i] += dryL[i] + rvL[i] + chL[i] + cwL[(size_t) i] * chorusTrim + rwL[(size_t) i] * reverbTrim;
            outR[i] += dryR[i] + rvR[i] + chR[i] + cwR[(size_t) i] * chorusTrim + rwR[(size_t) i] * reverbTrim;
        }
    }
private:
    Chorus chorus; Reverb reverb; EffectParams params;
    float chorusTrim = 1.0f, reverbTrim = 1.0f;
    std::vector<float> cwL, cwR, riL, riR, rwL, rwR;
};
}
