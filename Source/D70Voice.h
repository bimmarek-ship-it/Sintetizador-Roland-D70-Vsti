#pragma once
#include "D70Library.h"
#include "D70Calibration.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace d70
{
// Controles globais do painel (knobs do plugin). Atualizados pela thread de audio antes de renderizar.
struct GlobalControls
{
    float cutoffOct = 0.0f;       // oitavas somadas ao cutoff de todos os tones
    float resonanceAdd = 0.0f;    // somado a ressonancia (0..127)
    float attackScale = 1.0f;     // multiplica tempos de attack (na hora do note on)
    float releaseScale = 1.0f;    // multiplica tempos de release (na hora do note on)
    float decayScale = 1.0f;      // multiplica tempos de decay 1 e 2 (na hora do note on)
    float timeScale = 1.0f;       // multiplica TODOS os tempos de envelope (attack, decay, release)
    float tuneSemis = 0.0f;       // afinacao geral em semitons
    float octaveSemis = 0.0f;     // transposicao em oitavas (x12), so partes melodicas (nao o rhythm)
};

// Fontes de controle por canal MIDI (valores 0..1; bender -1..1). Pedais comecam em 1 (pedal "pressionado" = sem efeito).
enum CtrlSource { kCtrlBender = 0, kCtrlAftertouch, kCtrlModWheel, kCtrlPedal1, kCtrlPedal2, kCtrlVolume, kNumCtrl };

// Uma rota de controlador (Tabela 41): fonte -> funcao. func: 0 TVF, 1 TVA, 2 LFO pitch, 3 LFO TVF, 4 LFO TVA, 5 Pitch.
struct Route { int src = 0, func = 0; float amount = 0.0f; bool invert = false; };

// Envelope de 5 estagios do D-70 (TVA e TVF): 0 -> attack level -> break point -> sustain; release -> 0.
// Segmentos lineares no dominio "nivel" (0..1). Tempo 0 = salto imediato.
struct Envelope
{
    enum class Stage { attack, decay1, decay2, sustain, release, done };
    Stage stage = Stage::done;
    float value = 0.0f;

    void start (float aT, float aL, float d1T, float bp, float d2T, float sus, float relT, double sampleRate)
    {
        sr = sampleRate; tAttack = aT; lAttack = aL; tDecay1 = d1T; lBP = bp; tDecay2 = d2T; lSustain = sus; tRelease = relT;
        value = 0.0f;
        enter (Stage::attack);
    }
    void release (float timeScale = 1.0f) { if (stage != Stage::done) { tRelease *= timeScale; enter (Stage::release); } }

    float tick()
    {
        if (stage == Stage::done) return 0.0f;
        if (stage == Stage::sustain)
        {
            if (value <= 1.0e-5f) stage = Stage::done;
            return value;
        }
        value += inc;
        if (inc >= 0.0f ? value >= target : value <= target)
        {
            value = target;
            enter (next (stage));
        }
        return value;
    }

private:
    double sr = 44100.0;
    float tAttack = 0, lAttack = 1, tDecay1 = 0, lBP = 1, tDecay2 = 0, lSustain = 1, tRelease = 0;
    float target = 0.0f, inc = 0.0f;

    static Stage next (Stage s)
    {
        switch (s)
        {
            case Stage::attack:  return Stage::decay1;
            case Stage::decay1:  return Stage::decay2;
            case Stage::decay2:  return Stage::sustain;
            default:             return Stage::done;
        }
    }

    void enter (Stage s)
    {
        for (;;)
        {
            stage = s;
            float tgt = 0.0f, t = 0.0f;
            switch (stage)
            {
                case Stage::attack:  tgt = lAttack;  t = tAttack;  break;
                case Stage::decay1:  tgt = lBP;      t = tDecay1;  break;
                case Stage::decay2:  tgt = lSustain; t = tDecay2;  break;
                case Stage::release: tgt = 0.0f;     t = tRelease; break;
                case Stage::sustain: inc = 0.0f; target = value; return;
                case Stage::done:    inc = 0.0f; target = value; return;
            }
            target = tgt;
            if ((double) t * sr < 1.0) { value = tgt; s = next (stage); continue; }   // salto
            inc = (float) ((tgt - value) / ((double) t * sr));
            return;
        }
    }
};

// Filtro de estado variavel (TPT/Zavalishin): modo 0 = LPF, 1 = BPF, 2 = HPF.
struct StateVariableFilter
{
    void reset() { s1 = s2 = 0.0f; }
    void set (double fc, float q, double sr)
    {
        g = (float) std::tan (3.14159265358979323846 * fc / sr);
        R = 1.0f / (2.0f * q);
        h = 1.0f / (1.0f + 2.0f * R * g + g * g);
    }
    float process (float x, int mode)
    {
        const float hp = (x - (2.0f * R + g) * s1 - s2) * h;
        const float v1 = g * hp;
        const float bp = v1 + s1;
        s1 = bp + v1;
        const float v2 = g * bp;
        const float lp = v2 + s2;
        s2 = lp + v2;
        return mode == 0 ? lp : (mode == 1 ? 2.0f * R * bp : hp);
    }
private:
    float s1 = 0, s2 = 0, g = 0.1f, R = 0.7f, h = 1.0f;
};

// Uma voz = uma secao de patch tocando uma nota: sample + pitch env + LFO + TVF + TVA + controladores.
struct Voice
{
    static constexpr int kBlock = 16;   // taxa de controle (amostras)
    static constexpr int kMaxRoutes = 8;

    struct StartParams
    {
        const Sample* sample = nullptr;
        bool loop = true;
        const Tone* tone = nullptr;
        const Section* sec = nullptr;
        const Patch* patch = nullptr;
        int note = 60;
        float velocity = 1.0f;          // 0..1
        float groupGain = 1.0f;         // mix de velocity entre secoes
        double sampleRate = 44100.0;
        std::uint64_t age = 0;
        float partGain = 1.0f;          // output level da parte
        int bus = 0;                    // 0 dry, 1 reverb, 2 chorus
        int channel = 0;                // canal MIDI de origem (0..15)
        bool bendEnabled = false;       // destino do bender cobre esta secao
        float bendUp = 0.0f, bendDown = 0.0f, bendValue = 0.0f;   // semitons e posicao atual (-1..1)
        int pitchNote = -1;             // nota usada para o pitch (rhythm: source key); -1 = a nota tocada
        bool noSustain = false;         // rhythm "no sustain": ignora note off e libera sozinho
        int rhythmKey = -1;             // indice da tecla do rhythm (para mute); -1 = nao e rhythm
        int part = 0, group = 0;        // parte (0..4) e grupo (0 lower, 1 upper) de origem: usados pelo modo solo
        const GlobalControls* glob = nullptr;
        const float* ctrl = nullptr;    // kNumCtrl valores do canal de origem
        Route routes[kMaxRoutes];
        int numRoutes = 0;
        bool useVolume = false;         // obedece CC7 (MIDI volume RX switch)
        float glideSemis = 0.0f;        // portamento: desvio inicial (semitons) ...
        float glideSeconds = 0.0f;      // ... que decai ate 0 neste tempo
    };

    bool active = false, released = false, pedalHeld = false;
    int note = -1, bus = 0, channel = 0, rhythmKey = -1, part = 0, group = 0;
    std::uint64_t age = 0;

    void start (const StartParams& p)
    {
        sr = p.sampleRate; sample = p.sample; tone = p.tone; sec = p.sec; note = p.note; age = p.age;
        active = true; released = false; pedalHeld = false;
        bus = p.bus; channel = p.channel; rhythmKey = p.rhythmKey; noSustain = p.noSustain; part = p.part; group = p.group;
        bendEnabled = p.bendEnabled; bendUp = p.bendUp; bendDown = p.bendDown; bendValue = p.bendValue;
        glob = p.glob != nullptr ? p.glob : &defaultGlobal();
        ctrl = p.ctrl; numRoutes = std::min (p.numRoutes, kMaxRoutes); useVolume = p.useVolume;
        for (int i = 0; i < numRoutes; ++i) routes[i] = p.routes[i];
        loopS = sample->loopStart; loopE = sample->loopEnd;
        looping = p.loop && loopE > loopS;
        pos = 0.0; dir = 1.0;
        pingPong = false;
        if (tone->dlmSwitch != 0)       // DLM: le uma secao da onda PCM (Start, Length) em loop. Aproximacao: modo A = direto, B = vai-e-volta
        {
            const int len = sample->data.getNumSamples();
            loopS = std::clamp ((int) std::lround (tone->dlmStart / 128.0 * len), 0, std::max (0, len - 16));
            loopE = std::min (len, loopS + std::max (8, (int) std::lround ((tone->dlmLoop + 1) / 128.0 * len)));
            looping = loopE - loopS >= 8;
            pingPong = looping && tone->dlmMode == 1;
            pos = loopS;
        }
        rng = (std::uint32_t) (p.age * 2654435761u + 12345u);

        const float velSens = std::clamp (p.patch->velocitySens, 0, 127) / 127.0f;      // sens 0 = velocity fixa
        const float vel = (1.0f - velSens) * cal::kFixedVelocity + velSens * cal::velocityCurve (p.velocity, p.patch->velocityCurve);
        relVelAmtTva = tone->tvaEnvTimeRelVel; relVelAmtTvf = tone->tvfEnvTimeRelVel;

        // --- pitch (semitons relativos a root key)
        const double keyFollow = cal::pitchKeyFollow (tone->pitchKeyFollow);
        const int pitchNote = p.pitchNote >= 0 ? p.pitchNote : note;
        baseSemis = (pitchNote - sample->rootKey) * keyFollow
                  + (tone->pitchCoarse - 48) + (tone->pitchFine - 64) * (50.0 / 64.0) / 100.0
                  + (sec->keyShift - 24)     + (sec->fineTune - 64)   * (50.0 / 64.0) / 100.0;
        glide = p.glideSemis;
        glideInc = (p.glideSeconds * sr >= 1.0 && p.glideSemis != 0.0f) ? (float) (-p.glideSemis / (p.glideSeconds * sr)) : 0.0f;
        if (glideInc == 0.0f) glide = 0.0f;

        // --- nivel
        const float vs = tone->tvaVelSens / 127.0f;
        const float velAmp = (1.0f - vs) + vs * cal::velocityCurve (vel, tone->tvaVelCurve);
        staticGain = velAmp * cal::levelGain (tone->tvaLevel) * cal::levelGain (sec->level)
                   * cal::levelGain (p.patch->level) * p.groupGain * p.partGain;

        const float pan = (sec->pan - 7) / 7.0f;
        const float ang = (pan + 1.0f) * 3.14159265f * 0.25f;
        gainL = std::cos (ang) * 1.41421356f;
        gainR = std::sin (ang) * 1.41421356f;

        // --- TVF
        tvfMode = tone->tvfMode;
        cutoffParam = (float) std::clamp (tone->tvfCutoff + (sec->cutoff - 64), 0, 127);
        resBase = std::clamp (tone->tvfResonance + (sec->resonance - 64), 0, 127);
        const float ds = tone->tvfEnvDepthVelo / 127.0f;
        envDepthOct = ((tone->tvfEnvDepth - 64) / 63.0f) * (float) cal::kTvfEnvOct
                    * ((1.0f - ds) + ds * cal::velocityCurve (vel, tone->tvfVelCurve));
        kfOct = (note - 60) / 12.0f * cal::cutoffKeyFollow (tone->tvfCutoffKF);
        filter.reset();

        // --- envelopes (time key follow + offsets de attack/release da secao + escalas globais)
        const float tvaMul = timeMul (tone->tvaEnvTimeKF), tvfMul = timeMul (tone->tvfEnvTimeKF);
        auto atk = [&] (int v) { return (float) cal::timeSeconds (std::clamp (v + (sec->attackTime - 64), 0, 127)) * glob->attackScale * glob->timeScale; };
        auto rel = [&] (int v) { return (float) cal::timeSeconds (std::clamp (v + (sec->releaseTime - 64), 0, 127)) * glob->releaseScale * glob->timeScale; };
        auto t   = [&] (int v) { return (float) cal::timeSeconds (v) * glob->decayScale * glob->timeScale; };
        const float tvaVel = (float) cal::velocityTimeMul (vel, tone->tvaEnvTimeOnVel);   // velocity alta encurta attack/decay
        const float tvfVel = (float) cal::velocityTimeMul (vel, tone->tvfEnvTimeVel);
        tva.start (atk (tone->tvaAttackTime) * tvaMul * tvaVel, cal::levelLin (tone->tvaAttackLevel), t (tone->tvaDecay1Time) * tvaMul * tvaVel,
                   cal::levelLin (tone->tvaDecayBP), t (tone->tvaDecay2Time) * tvaMul * tvaVel, cal::levelLin (tone->tvaSustainLevel),
                   rel (tone->tvaReleaseTime) * tvaMul, sr);
        tvf.start (atk (tone->tvfAttackTime) * tvfMul * tvfVel, cal::levelLin (tone->tvfAttackLevel), t (tone->tvfDecay1Time) * tvfMul * tvfVel,
                   cal::levelLin (tone->tvfDecayBP), t (tone->tvfDecay2Time) * tvfMul * tvfVel, cal::levelLin (tone->tvfSustainLevel),
                   rel (tone->tvfReleaseTime) * tvfMul, sr);

        // --- envelope de pitch: parte do desvio "A depth" e volta a 0 em "A time"
        pitchTimeMul = timeMul (tone->pitchEnvTimeKF);
        penv = (float) cal::pitchEnvSemis (tone->pitchADepth);
        const double aT = cal::timeSeconds (tone->pitchATime) * pitchTimeMul;
        penvTarget = 0.0f;
        if (aT * sr >= 1.0) penvInc = (float) (-penv / (aT * sr)); else { penv = 0.0f; penvInc = 0.0f; }

        // --- LFO
        lfoPhase = 0.0f; lfoTime = 0.0; lfoRandom = 0.0f;

        dynGain = 1.0f; pitchInc = 1.0;
    }

    void setBend (float b) { bendValue = b; }

    // relVel: velocity de soltura (0..1; 0.5 = neutra). Velocity alta encurta o release conforme "rel vel" do tone.
    void noteOff (float relVel = 0.5f) { if (! noSustain) forceRelease (relVel); }    // rhythm "no sustain" ignora o note off

    void forceRelease (float relVel = 0.5f)                 // tambem usado pelo mute do rhythm e pelo modo solo
    {
        if (! active || released) return;
        released = true;
        tva.release ((float) cal::velocityTimeMul (relVel, relVelAmtTva));
        tvf.release ((float) cal::velocityTimeMul (relVel, relVelAmtTvf));
        const float rD = (float) cal::pitchEnvSemis (tone->pitchRDepth);
        const double rT = cal::timeSeconds (tone->pitchRTime) * pitchTimeMul;
        penvTarget = rD;
        if (rT * sr >= 1.0) penvInc = (float) ((rD - penv) / (rT * sr)); else { penv = rD; penvInc = 0.0f; }
    }

    void render (float* l, float* r, int num)
    {
        const float* d = sample->data.getReadPointer (0);
        const int len = sample->data.getNumSamples();
        int i = 0;
        while (i < num && active)
        {
            updateControl();
            const int n = std::min (kBlock, num - i);
            for (int k = 0; k < n && active; ++k, ++i)
            {
                const int i0 = (int) pos;
                const float frac = (float) (pos - i0);

                // interpolacao cubica de Hermite (4 pontos, respeitando loop e bordas)
                const float xm1 = at (d, len, i0 - 1), x0 = at (d, len, i0), x1 = at (d, len, i0 + 1), x2 = at (d, len, i0 + 2);
                const float c1 = 0.5f * (x1 - xm1);
                const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
                const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
                float x = ((c3 * frac + c2) * frac + c1) * frac + x0;
                if (tvfMode != 3) x = filter.process (x, tvfMode);

                const float a = tva.tick();
                tvf.tick();
                const float o = x * (a * a) * staticGain * dynGain;
                l[i] += o * gainL;
                r[i] += o * gainR;

                if (penvInc != 0.0f)
                {
                    penv += penvInc;
                    if ((penvInc > 0.0f && penv >= penvTarget) || (penvInc < 0.0f && penv <= penvTarget))
                    { penv = penvTarget; penvInc = 0.0f; }
                }

                pos += pitchInc * dir;
                if (looping && pingPong)
                {
                    if (pos >= loopE - 1)      { pos = 2.0 * (loopE - 1) - pos; dir = -1.0; }
                    else if (pos <= loopS)     { pos = 2.0 * loopS - pos;       dir = 1.0; }
                    pos = std::clamp (pos, (double) loopS, (double) (loopE - 1));
                }
                else if (looping)
                {
                    const double loopLen = loopE - loopS;
                    while (pos >= loopE) pos -= loopLen;
                }
                else if (pos >= len - 1)
                    active = false;

                if (noSustain && ! released && tva.stage == Envelope::Stage::sustain) forceRelease();   // libera ao fim do decay
                if (tva.stage == Envelope::Stage::done) active = false;
            }
        }
    }

private:
    static const GlobalControls& defaultGlobal() { static const GlobalControls g; return g; }

    int relVelAmtTva = 0, relVelAmtTvf = 0;
    bool bendEnabled = false, noSustain = false, useVolume = false;
    float bendUp = 0.0f, bendDown = 0.0f, bendValue = 0.0f;
    const GlobalControls* glob = nullptr;
    const float* ctrl = nullptr;
    Route routes[kMaxRoutes];
    int numRoutes = 0;
    float glide = 0.0f, glideInc = 0.0f;

    double sr = 44100.0;
    const Sample* sample = nullptr;
    const Tone* tone = nullptr;
    const Section* sec = nullptr;
    bool looping = false, pingPong = false;
    int loopS = 0, loopE = 0;
    double pos = 0.0, dir = 1.0, pitchInc = 1.0, baseSemis = 0.0;
    float staticGain = 1.0f, gainL = 1.0f, gainR = 1.0f, dynGain = 1.0f;

    Envelope tva, tvf;
    StateVariableFilter filter;
    int tvfMode = 0, resBase = 0;
    float cutoffParam = 127.0f, envDepthOct = 0.0f, kfOct = 0.0f;

    float penv = 0.0f, penvTarget = 0.0f, penvInc = 0.0f;
    double pitchTimeMul = 1.0;

    float lfoPhase = 0.0f, lfoRandom = 0.0f;
    double lfoTime = 0.0;
    std::uint32_t rng = 1;

    // amostra no indice i, com a regra de loop (para a frente) ou de vai-e-volta e limites da onda
    float at (const float* d, int len, int i) const
    {
        if (looping)
        {
            if (pingPong) i = std::clamp (i, loopS, loopE - 1);
            else if (i >= loopE) i = loopS + (i - loopE) % std::max (1, loopE - loopS);
        }
        return d[std::clamp (i, 0, len - 1)];
    }

    float timeMul (int kfIndex) const
    {
        return (float) std::pow (2.0, -(note - 60) / 12.0 * cal::timeKeyFollow (kfIndex));
    }

    float nextRandom()
    {
        rng = rng * 1664525u + 1013904223u;
        return ((rng >> 8) & 0xFFFF) / 32768.0f - 1.0f;
    }

    float lfoWave() const
    {
        switch (tone->lfoWaveform)
        {
            case 0:  return 4.0f * std::abs (lfoPhase - 0.5f) - 1.0f;                 // triangulo
            case 1:  return std::sin (6.28318531f * lfoPhase);                        // senoide
            case 2:  return lfoPhase < 0.5f ? 1.0f : -1.0f;                           // quadrada
            case 3:  return 2.0f * lfoPhase - 1.0f;                                   // dente de serra
            default: return lfoRandom;                                                // aleatoria
        }
    }

    void updateControl()
    {
        // LFO (delay -> rise -> pleno)
        const double dt = kBlock / sr;
        lfoTime += dt;
        lfoPhase += (float) (cal::lfoRateHz (tone->lfoRate) * dt);
        if (lfoPhase >= 1.0f) { lfoPhase -= std::floor (lfoPhase); lfoRandom = nextRandom(); }
        const double since = lfoTime - cal::lfoSeconds (tone->lfoDelay);
        const double riseT = cal::lfoSeconds (tone->lfoRise);
        const float fade = since <= 0.0 ? 0.0f : (riseT <= 0.0 ? 1.0f : (float) std::min (1.0, since / riseT));
        const float offset = (tone->lfoOffset - 2) * 0.5f;
        const float lv = std::clamp (lfoWave() + offset, -1.0f, 1.0f) * fade;

        // controladores (mod wheel, aftertouch, pedais, bender-2) -> funcoes da parte
        double pitchExtra = 0.0, lfoPitchExtra = 0.0, lfoTvfExtra = 0.0, lfoTvaExtra = 0.0, tvfExtraOct = 0.0;
        float gainMod = 1.0f;
        if (ctrl != nullptr)
            for (int i = 0; i < numRoutes; ++i)
            {
                const auto& rt = routes[i];
                const float s = ctrl[rt.src];
                switch (rt.func)
                {
                    case 0:  tvfExtraOct += (rt.invert ? (s - 1.0f) : s) * rt.amount * cal::kModTvfOct; break;
                    case 1:  gainMod *= rt.invert ? (1.0f - rt.amount * (1.0f - s)) : (1.0f + 0.5f * rt.amount * s); break;
                    case 2:  lfoPitchExtra += s * rt.amount * cal::kModLfoPitchSemis; break;
                    case 3:  lfoTvfExtra += s * rt.amount * cal::kLfoTvfOct; break;
                    case 4:  lfoTvaExtra += s * rt.amount * cal::kLfoTvaFrac; break;
                    case 5:  pitchExtra += s * rt.amount * cal::kModPitchSemis; break;
                    default: break;
                }
            }
        const float volume = (useVolume && ctrl != nullptr) ? ctrl[kCtrlVolume] * ctrl[kCtrlVolume] : 1.0f;

        if (glideInc != 0.0f)
        {
            glide += glideInc * (float) kBlock;
            if ((glideInc > 0.0f && glide >= 0.0f) || (glideInc < 0.0f && glide <= 0.0f)) { glide = 0.0f; glideInc = 0.0f; }
        }

        const double bend = bendEnabled ? (bendValue >= 0.0f ? bendValue * bendUp : bendValue * bendDown) : 0.0;
        const double semis = baseSemis + penv + bend + glide + glob->tuneSemis + (rhythmKey < 0 ? glob->octaveSemis : 0.0f) + pitchExtra
                           + lv * (((tone->lfoPitchDepth - 64) / 63.0) * cal::kLfoPitchSemis + lfoPitchExtra);
        pitchInc = std::pow (2.0, semis / 12.0) * sample->sampleRate / sr;

        dynGain = std::max (0.0f, 1.0f + lv * (((tone->lfoTvaDepth - 64) / 63.0f) * (float) cal::kLfoTvaFrac + (float) lfoTvaExtra))
                * std::max (0.0f, gainMod) * volume;

        if (tvfMode != 3)
        {
            const float q = cal::resonanceQ (std::clamp ((int) std::lround (resBase + glob->resonanceAdd), 0, 127));
            const double oct = cutoffParam / 127.0 * cal::kCutoffOctaves + cal::kCutoffBiasOct + envDepthOct * tvf.value + kfOct
                             + lv * (((tone->lfoTvfDepth - 64) / 63.0) * cal::kLfoTvfOct + lfoTvfExtra)
                             + tvfExtraOct + glob->cutoffOct;
            const double fc = std::clamp (20.0 * std::pow (2.0, oct), 20.0, 0.45 * sr);
            filter.set (fc, q, sr);
        }
    }
};
}
