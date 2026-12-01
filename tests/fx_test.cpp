#include "D70Effects.h"
#include <cstdio>
#include <random>
using namespace d70;

static double rt60Measured (int type, double sr)
{
    Reverb rv; rv.prepare (sr);
    EffectParams e; e.reverbType = type; e.reverbLevel = 31; e.reverbDelayTime = 0; rv.set (e);
    const int N = (int) (sr * 8);
    std::vector<float> in ((size_t) N, 0.0f), wl ((size_t) N), wr ((size_t) N);
    in[0] = 1.0f;
    rv.process (in.data(), in.data(), wl.data(), wr.data(), N);
    // Schroeder backward integration (EDC)
    std::vector<double> edc ((size_t) N);
    double acc = 0; for (int i = N - 1; i >= 0; --i) { acc += (double) wl[(size_t) i] * wl[(size_t) i]; edc[(size_t) i] = acc; }
    auto tAt = [&] (double dB) { for (int i = 0; i < N; ++i) if (10.0 * std::log10 (edc[(size_t) i] / edc[0]) <= dB) return i / sr; return -1.0; };
    const double t5 = tAt (-5), t25 = tAt (-25);
    return (t25 - t5) / 20.0 * 60.0;       // extrapola a inclinacao -5..-25 dB para 60 dB
}

int main()
{
    const double sr = 44100.0;
    const char* names[6] = { "Room 1", "Room 2", "Room 3", "Hall 1", "Hall 2", "Gate" };
    for (int t = 0; t < 5; ++t)
        std::printf ("%-7s RT60 especificado %.2fs | medido %.2fs\n", names[t], cal::roomSpec (t).rt60, rt60Measured (t, sr));
    std::printf ("(48k) Hall 2 medido %.2fs\n", rt60Measured (4, 48000.0));

    int gfail = 0;
    // Gate: a cauda e cortada ~0,2 s depois do som; Room 1 (mesmo tamanho de sala) segue soando
    { auto tailRatio = [&] (int type) { Reverb rv; rv.prepare (sr); EffectParams e; e.reverbType = type; e.reverbLevel = 31; rv.set (e);
        const int M = (int) (sr * 1.0); std::vector<float> in ((size_t) M, 0.f), a ((size_t) M), b ((size_t) M); in[0] = 1.0f;
        rv.process (in.data(), in.data(), a.data(), b.data(), M);
        double e1 = 0, e2 = 0; for (int i = 0; i < (int) (0.15 * sr); ++i) e1 += (double) a[(size_t) i] * a[(size_t) i];
        for (int i = (int) (0.45 * sr); i < (int) (0.55 * sr); ++i) e2 += (double) a[(size_t) i] * a[(size_t) i];
        return 10.0 * std::log10 ((e2 + 1e-30) / (e1 + 1e-30)); };
      const double g = tailRatio (5), r = tailRatio (0);
      std::printf ("Gate: energia da cauda (0.45-0.55 s) relativa ao inicio: %.0f dB | Room 1: %.0f dB\n", g, r);
      if (g > r - 20.0) { std::printf ("  [FALHA] o gate deveria cortar a cauda\n"); ++gfail; } else std::printf ("  [ok] gate corta a cauda\n"); }

    // nivel: ruido branco -> reverb (level 31) e chorus (level 31)
    std::mt19937 rng (1); std::uniform_real_distribution<float> U (-1.0f, 1.0f);
    const int N = (int) (sr * 6);
    std::vector<float> x ((size_t) N), wl ((size_t) N), wr ((size_t) N);
    for (auto& v : x) v = 0.3f * U (rng);
    auto rms = [&] (const std::vector<float>& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i]; return std::sqrt (s / (b - a)); };
    for (int t : { 0, 2, 4 })
    {
        Reverb rv; rv.prepare (sr); EffectParams e; e.reverbType = t; e.reverbLevel = 31; rv.set (e);
        rv.process (x.data(), x.data(), wl.data(), wr.data(), N);
        std::printf ("%-7s ruido: rms entrada %.3f -> saida %.3f (razao %.2f) | L vs R decorrelacionados: %s\n", names[t],
                     rms (x, N / 2, N), rms (wl, N / 2, N), rms (wl, N / 2, N) / rms (x, N / 2, N), (rms (wl, N/2, N) > 0 && std::abs (wl[(size_t) N - 5] - wr[(size_t) N - 5]) > 1e-6f) ? "sim" : "nao");
    }

    // chorus: todos os tipos, feedback maximo/minimo, 12 s de ruido
    int bad = 0; double maxpk = 0;
    for (int type = 0; type < 5; ++type)
        for (int fbraw : { 0, 31, 62 })
            for (int dt : { 0, 16, 31 })
                for (int rate : { 0, 15, 31 })
                {
                    Chorus c; c.prepare (sr); EffectParams e; e.chorusType = type; e.chorusLevel = 31; e.chorusDelayTime = dt; e.chorusRate = rate; e.chorusDepth = 31; e.chorusFeedback = fbraw; c.set (e);
                    std::vector<float> y ((size_t) N), yr ((size_t) N);
                    for (int rep = 0; rep < 2; ++rep) c.process (x.data(), x.data(), y.data(), yr.data(), N);
                    for (float v : y) { if (! std::isfinite (v)) { ++bad; break; } maxpk = std::max (maxpk, (double) std::abs (v)); }
                }
    std::printf ("chorus: 135 combinacoes, problemas=%d, pico maximo=%.2f (entrada 0.30)\n", bad, maxpk);

    // delay / cross delay: espacamento dos ecos
    for (int type : { 6, 7 })
    {
        Reverb rv; rv.prepare (sr); EffectParams e; e.reverbType = type; e.reverbLevel = 31; e.reverbDelayTime = 9; e.reverbFeedback = 20; rv.set (e);
        const int M = (int) sr * 3; std::vector<float> in ((size_t) M, 0.f), a ((size_t) M), b ((size_t) M); in[0] = 1.f;
        rv.process (in.data(), in.data(), a.data(), b.data(), M);
        std::printf ("%s: esperado a cada %.0f ms | ecos L (ms):", type == 6 ? "Delay" : "Cross Delay", cal::delayTimeSeconds (9) * 1000);
        int shown = 0; for (int i = 1; i < M && shown < 3; ++i) if (std::abs (a[(size_t) i]) > 0.05f) { std::printf (" %.0f", i * 1000.0 / sr); ++shown; i += 200; }
        std::printf (" | ecos R:"); shown = 0; for (int i = 1; i < M && shown < 2; ++i) if (std::abs (b[(size_t) i]) > 0.05f) { std::printf (" %.0f", i * 1000.0 / sr); ++shown; i += 200; }
        std::printf ("\n");
    }

    // agregador: performance real (D Piano+ 1): hall 2 + chorus 1, post reverb
    Effects fx; fx.prepare (sr); EffectParams e; e.reverbType = 4; e.reverbDelayTime = 4; e.reverbLevel = 12; e.chorusType = 0; e.chorusLevel = 31; e.chorusDepth = 5; e.chorusFeedback = 31; fx.setParams (e);
    std::vector<float> z (1024, 0.0f), oL (1024), oR (1024); for (int i = 0; i < 1024; ++i) z[(size_t) i] = 0.2f * U (rng);
    bool ok = true; for (int b = 0; b < 400; ++b) { std::fill (oL.begin(), oL.end(), 0.f); std::fill (oR.begin(), oR.end(), 0.f);
        fx.process (1024, z.data(), z.data(), z.data(), z.data(), z.data(), z.data(), oL.data(), oR.data()); for (float v : oL) if (! std::isfinite (v) || std::abs (v) > 8.0f) ok = false; }
    std::printf ("agregador (400 blocos de 1024, 3 barramentos ativos): %s\n", ok ? "estavel" : "PROBLEMA");
    return gfail ? 1 : 0;
}
