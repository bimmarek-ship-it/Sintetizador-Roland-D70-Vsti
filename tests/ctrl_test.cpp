#include "D70Voice.h"
#include <cstdio>
#include <vector>
using namespace d70;

static Sample makeSaw (double hz = 261.63, int n = 44100)
{
    Sample s; s.sampleRate = 44100; s.rootKey = 60; s.data.setSize (1, n);
    float* w = s.data.getWritePointer (0);
    for (int i = 0; i < n; ++i) { float ph = std::fmod ((float) (i * hz / 44100.0), 1.0f); w[i] = 0.5f * (2.0f * ph - 1.0f); }
    s.loopStart = 4410; s.loopEnd = n - 100;
    return s;
}
static Sample makeSine (double hz = 261.63, int n = 44100)
{
    Sample s = makeSaw (hz, n); float* w = s.data.getWritePointer (0);
    for (int i = 0; i < n; ++i) w[i] = 0.5f * std::sin (6.28318531f * (float) (hz * i / 44100.0));
    return s;
}
struct Setup { Patch patch; Section sec; Tone tone; Setup() { sec.toneSwitch = 1; tone.tvfMode = 3; tone.tvaSustainLevel = 127; tone.tvaAttackTime = 0; } };

static std::vector<float> render (Voice& v, int n) { std::vector<float> l ((size_t) n, 0.f), r ((size_t) n, 0.f); v.render (l.data(), r.data(), n); return l; }
static double freqIn (const std::vector<float>& x, int a, int b)
{ int c = 0; for (int i = a + 1; i < b; ++i) if (x[(size_t) i - 1] < 0 && x[(size_t) i] >= 0) ++c; return c * 44100.0 / (b - a); }
static double rms (const std::vector<float>& x, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (s / (b - a)); }
static double hfEnergy (const std::vector<float>& x, int a, int b) { double s = 0; for (int i = a + 1; i < b; ++i) { double d = x[(size_t) i] - x[(size_t) i - 1]; s += d * d; } return std::sqrt (s / (b - a)); }

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  [%s] %s\n", ok ? "ok" : "FALHA", what); if (! ok) ++fails; };
    Sample sine = makeSine(), saw = makeSaw();

    // 1) mod wheel -> vibrato (func 2, LFO pitch). LFO 5 Hz-ish; compara variacao de frequencia com roda em 0 e em 1
    { auto run = [&] (float wheel) { Setup S; S.tone.lfoWaveform = 1; S.tone.lfoRate = 70; S.tone.lfoPitchDepth = 64;
        float ctrl[kNumCtrl] = { 0, 0, wheel, 1, 1, 1 };
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 1; p.note = 60; p.ctrl = ctrl;
        p.routes[0].src = kCtrlModWheel; p.routes[0].func = 2; p.routes[0].amount = 1.0f; p.numRoutes = 1;
        v.start (p); auto x = render (v, 44100);
        double lo = 1e9, hi = 0; for (int w = 0; w < 18; ++w) { double f = freqIn (x, 2205 + w * 2205, 2205 + (w + 1) * 2205); lo = std::min (lo, f); hi = std::max (hi, f); }
        return hi - lo; };
      const double d0 = run (0.0f), d1 = run (1.0f);
      std::printf ("vibrato: variacao de frequencia roda=0 -> %.1f Hz | roda=1 -> %.1f Hz\n", d0, d1);
      check (d1 > d0 + 6.0, "mod wheel aumenta o vibrato (LFO pitch)"); }

    // 2) portamento: comeca uma oitava abaixo e sobe ate a nota em 0.5 s
    { Setup S; Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 2; p.note = 60;
      p.glideSemis = -12.0f; p.glideSeconds = 0.5f; v.start (p); auto x = render (v, 44100);
      const double f0 = freqIn (x, 0, 2205), f1 = freqIn (x, 38000, 44000);
      std::printf ("portamento: inicio %.0f Hz | fim %.0f Hz (alvo 262)\n", f0, f1);
      check (f0 < 190 && std::abs (f1 - 261.6) < 6.0, "glide sobe de uma oitava abaixo ate a nota"); }

    // 3) controles globais: cutoff +4 oitavas deixa o LPF mais brilhante; attack scale; tune
    { auto bright = [&] (float oct) { Setup S; S.tone.tvfMode = 0; S.tone.tvfCutoff = 60; GlobalControls g; g.cutoffOct = oct;
        Voice v; Voice::StartParams p; p.sample = &saw; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 3; p.note = 60; p.glob = &g; v.start (p);
        auto x = render (v, 22050); return hfEnergy (x, 11025, 22050); };
      const double b0 = bright (0.0f), b4 = bright (4.0f);
      std::printf ("cutoff global: brilho %.4f -> %.4f\n", b0, b4);
      check (b4 > b0 * 1.5, "cutoff global abre o filtro"); }
    { auto peakAt = [&] (float scale) { Setup S; S.tone.tvaAttackTime = 60; GlobalControls g; g.attackScale = scale;
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 4; p.note = 60; p.glob = &g; v.start (p);
        auto x = render (v, 22050); return rms (x, 0, 2205); };
      const double a1 = peakAt (1.0f), a5 = peakAt (5.0f);
      std::printf ("attack global: nivel nos primeiros 50 ms %.4f (x1) -> %.4f (x5)\n", a1, a5);
      check (a5 < a1 * 0.7, "attack scale alonga o attack"); }
    { Setup S; GlobalControls g; g.tuneSemis = 1.0f; Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 5; p.note = 60; p.glob = &g; v.start (p);
      auto x = render (v, 22050); const double f = freqIn (x, 4000, 22000); std::printf ("tune +1 semitom: %.1f Hz (esperado 277.2)\n", f);
      check (std::abs (f - 277.2) < 5.0, "tune global afina em semitons"); }

    // 4) volume por CC7 (quadratico) e pedal com rota invertida no filtro
    { auto lvl = [&] (float vol) { Setup S; float ctrl[kNumCtrl] = { 0, 0, 0, 1, 1, vol };
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 6; p.note = 60; p.ctrl = ctrl; p.useVolume = true; v.start (p);
        auto x = render (v, 8820); return rms (x, 2000, 8820); };
      const double r = lvl (0.5f) / lvl (1.0f); std::printf ("CC7: razao de nivel em 50%% = %.3f (esperado 0.250)\n", r);
      check (std::abs (r - 0.25) < 0.03, "CC7 escala o volume da parte"); }
    { auto bright = [&] (float pedal) { Setup S; S.tone.tvfMode = 0; S.tone.tvfCutoff = 100; float ctrl[kNumCtrl] = { 0, 0, 0, pedal, 1, 1 };
        Voice v; Voice::StartParams p; p.sample = &saw; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 7; p.note = 60; p.ctrl = ctrl;
        p.routes[0].src = kCtrlPedal1; p.routes[0].func = 0; p.routes[0].amount = 1.0f; p.routes[0].invert = true; p.numRoutes = 1; v.start (p);
        auto x = render (v, 22050); return hfEnergy (x, 11025, 22050); };
      const double up = bright (1.0f), down = bright (0.0f); std::printf ("pedal EXP: brilho pedal cheio %.4f | pedal no calcanhar %.4f\n", up, down);
      check (down < up * 0.6, "pedal de expressao fecha o filtro quando solto"); }

    // 5) estresse com todos os controles no extremo: sem NaN
    { Setup S; S.tone.tvfMode = 1; S.tone.tvfResonance = 127; S.tone.lfoWaveform = 4; S.tone.lfoRate = 127; float ctrl[kNumCtrl] = { 1, 1, 1, 0, 0, 1 };
      GlobalControls g; g.cutoffOct = 6; g.resonanceAdd = 127; g.tuneSemis = 12; g.attackScale = 10; g.releaseScale = 10;
      Voice v; Voice::StartParams p; p.sample = &saw; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 8; p.note = 127; p.ctrl = ctrl; p.glob = &g; p.useVolume = true;
      for (int i = 0; i < Voice::kMaxRoutes; ++i) { p.routes[i].src = i % 5; p.routes[i].func = i % 6; p.routes[i].amount = 1.0f; p.routes[i].invert = (i & 1); }
      p.numRoutes = Voice::kMaxRoutes; p.glideSemis = 24; p.glideSeconds = 0.2f; v.start (p);
      auto x = render (v, 88200); bool ok = true; for (float f : x) if (! std::isfinite (f) || std::abs (f) > 50.0f) ok = false;
      check (ok, "todos os controles no extremo: sem NaN/estouro"); }


    // 6) velocity: tempo de envelope por velocity, release por velocity e sensibilidade do patch
    { auto attackLevel = [&] (float vel) { Setup S; S.tone.tvaVelSens = 0; S.tone.tvaAttackTime = 50; S.tone.tvaEnvTimeOnVel = 127;
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 9; p.note = 60; p.velocity = vel; v.start (p);
        auto x = render (v, 22050); return rms (x, 0, 4410); };
      const double hi = attackLevel (1.0f), lo = attackLevel (0.1f);
      std::printf ("attack por velocity: nivel nos primeiros 100 ms vel 1.0 -> %.4f | vel 0.1 -> %.4f\n", hi, lo);
      check (hi > lo * 1.5, "velocity alta encurta o attack (time vel)"); }
    { auto releaseSamples = [&] (float relVel) { Setup S; S.tone.tvaReleaseTime = 70; S.tone.tvaEnvTimeRelVel = 127;
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 10; p.note = 60; v.start (p);
        render (v, 4410); v.noteOff (relVel); int n = 0; std::vector<float> l (256), r (256);
        while (v.active && n < 200000) { std::fill (l.begin(), l.end(), 0.f); v.render (l.data(), r.data(), 256); n += 256; } return n; };
      const int fast = releaseSamples (1.0f), slow = releaseSamples (0.0f);
      std::printf ("release por velocity: velocity de soltura 1.0 -> %.2f s | 0.0 -> %.2f s\n", fast / 44100.0, slow / 44100.0);
      check (fast < slow, "velocity de soltura alta encurta o release"); }
    { auto peak = [&] (float vel, int sens) { Setup S; S.patch.velocitySens = sens; S.tone.tvaVelSens = 127;
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 11; p.note = 60; p.velocity = vel; v.start (p);
        auto x = render (v, 8820); double m = 0; for (float f : x) m = std::max (m, (double) std::abs (f)); return m; };
      const double dyn = peak (0.2f, 127) / peak (1.0f, 127), flat = peak (0.2f, 0) / peak (1.0f, 0);
      std::printf ("sensibilidade do patch: razao de nivel vel 0.2/1.0 -> sens 127: %.2f | sens 0: %.2f\n", dyn, flat);
      check (dyn < 0.4 && std::abs (flat - 1.0) < 0.05, "patch com sensibilidade 0 ignora a velocity"); }

    // 7) escalas globais de DECAY e TIME: alongam o decay sem mexer no attack; TIME alonga tudo
    { auto endSamples = [&] (float decayScale, float timeScale) { Setup S; S.tone.tvaDecay2Time = 40; S.tone.tvaSustainLevel = 0; S.tone.tvaReleaseTime = 0;
        GlobalControls g; g.decayScale = decayScale; g.timeScale = timeScale;
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 12; p.note = 60; p.glob = &g; v.start (p);
        int n = 0; std::vector<float> l (256), r (256); while (v.active && n < 44100 * 60) { std::fill (l.begin(), l.end(), 0.f); v.render (l.data(), r.data(), 256); n += 256; } return n / 44100.0; };
      const double base = endSamples (1.0f, 1.0f), dec3 = endSamples (3.0f, 1.0f), time3 = endSamples (1.0f, 3.0f);
      std::printf ("escalas globais: decay ate silencio x1 -> %.2f s | DECAY x3 -> %.2f s | TIME x3 -> %.2f s\n", base, dec3, time3);
      check (std::abs (dec3 / base - 3.0) < 0.2 && std::abs (time3 / base - 3.0) < 0.2, "DECAY e TIME multiplicam o tempo de decay (x3 -> ~3x)"); }
    { auto attackLvl = [&] (float decayScale) { Setup S; S.tone.tvaAttackTime = 50; GlobalControls g; g.decayScale = decayScale;
        Voice v; Voice::StartParams p; p.sample = &sine; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 13; p.note = 60; p.glob = &g; v.start (p);
        auto x = render (v, 22050); return rms (x, 0, 4410); };
      check (std::abs (attackLvl (1.0f) - attackLvl (4.0f)) < 1e-9, "DECAY nao altera o attack"); }

    // 8) qualidade da interpolacao: seno de 3 kHz tocado +7 semitons (razao 1.498, sem posicoes inteiras) -> mede a relacao sinal/erro
    { Sample hi = makeSine (3000.0); hi.loopStart = 4410; hi.loopEnd = 44000;
      Setup S; Voice v; Voice::StartParams p; p.sample = &hi; p.tone = &S.tone; p.sec = &S.sec; p.patch = &S.patch; p.age = 14; p.note = 67; v.start (p);
      const int N = 22050; auto x = render (v, N + 2000);
      const double f = 3000.0 * std::pow (2.0, 7.0 / 12.0) / 44100.0; double sxx = 0, sxy = 0, syy = 0, scc = 0, scy = 0, ssc = 0; const int a = 2000;
      for (int i = 0; i < N; ++i) { const double sn = std::sin (6.283185307 * f * i), cs = std::cos (6.283185307 * f * i), y = x[(size_t) (a + i)];
          sxx += sn * sn; scc += cs * cs; ssc += sn * cs; sxy += sn * y; scy += cs * y; syy += y * y; }
      const double det = sxx * scc - ssc * ssc, A = (sxy * scc - scy * ssc) / det, B = (scy * sxx - sxy * ssc) / det;
      const double fit = A * sxy + B * scy; const double snrDb = 10.0 * std::log10 (fit / std::max (1e-30, syy - fit));
      std::printf ("interpolacao cubica: relacao sinal/erro de um seno de 4.5 kHz = %.1f dB (a linear mede ~43 dB nesse mesmo caso)\n", snrDb);
      check (snrDb > 55.0, "interpolacao cubica mantem erro abaixo de -55 dB"); }

    std::printf ("%s\n", fails ? "FALHAS" : "tudo ok");
    return fails;
}
