// Teste de integracao headless: carrega a biblioteca REAL (JSON + 489 WAVs), toca notas por MIDI no D70Processor
// e analisa o audio. Usa o stub do JUCE (tests/stub/juce_stub.h). Precisa da variavel de ambiente D70_LIB.
#include "PluginProcessor.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <tuple>

using juce::MidiMessage;
struct Event { double t; MidiMessage m; };

struct Host
{
    D70Processor proc;
    int block = 512;
    std::vector<float> L, R;

    void setParam (const char* id, float real) { auto* p = proc.apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (real)); }
    void setPerformance (int i) { setParam ("preset", (float) i); }

    void run (double seconds, std::vector<Event> ev)
    {
        std::sort (ev.begin(), ev.end(), [] (const Event& a, const Event& b) { return a.t < b.t; });
        const int total = (int) (seconds * 44100.0);
        L.clear(); R.clear();
        size_t e = 0;
        for (int pos = 0; pos < total; pos += block)
        {
            juce::MidiBuffer mb;
            while (e < ev.size() && (int) (ev[e].t * 44100.0) < pos + block) { mb.addEvent (ev[e].m, std::max (0, (int) (ev[e].t * 44100.0) - pos)); ++e; }
            juce::AudioBuffer<float> buf; buf.setSize (2, block);
            proc.processBlock (buf, mb);
            L.insert (L.end(), buf.getReadPointer (0), buf.getReadPointer (0) + block);
            R.insert (R.end(), buf.getReadPointer (1), buf.getReadPointer (1) + block);
        }
    }
    double rms (double t0, double t1) const
    {
        const size_t a = (size_t) (t0 * 44100), b = std::min (L.size(), (size_t) (t1 * 44100)); double s = 0;
        for (size_t i = a; i < b; ++i) s += (double) L[i] * L[i] + (double) R[i] * R[i];
        return b > a ? std::sqrt (s / (2.0 * (double) (b - a))) : 0.0;
    }
    bool finite() const { for (float v : L) if (! std::isfinite (v) || std::abs (v) > 8.0f) return false; for (float v : R) if (! std::isfinite (v) || std::abs (v) > 8.0f) return false; return true; }
    double peak() const { double p = 0; for (float v : L) p = std::max (p, (double) std::abs (v)); return p; }
};

// YIN simplificado
static double pitchOf (const std::vector<float>& x, double t0, double t1)
{
    const size_t a = (size_t) (t0 * 44100), n = (size_t) ((t1 - t0) * 44100);
    if (a + n > x.size()) return 0;
    const int w = (int) n / 2, minLag = 30, maxLag = 1500;
    std::vector<double> d ((size_t) maxLag), cm ((size_t) maxLag);
    for (int t = 1; t < maxLag; ++t) { double s = 0; for (int i = 0; i < w; ++i) { double df = (double) x[a + (size_t) i] - x[a + (size_t) (i + t)]; s += df * df; } d[(size_t) t] = s; }
    double run = 0; for (int t = 1; t < maxLag; ++t) { run += d[(size_t) t]; cm[(size_t) t] = d[(size_t) t] * t / (run + 1e-12); }
    for (int t = minLag; t < maxLag - 1; ++t) if (cm[(size_t) t] < 0.12) { while (t + 1 < maxLag - 1 && cm[(size_t) t + 1] < cm[(size_t) t]) ++t; return 44100.0 / t; }
    return 0;
}

static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("  [%s] %s\n", ok ? "ok" : "FALHA", what); if (! ok) ++fails; }
static Event on (double t, int ch, int note, float vel = 0.8f) { return { t, MidiMessage::noteOn (ch, note, vel) }; }
static Event off (double t, int ch, int note) { return { t, MidiMessage::noteOff (ch, note) }; }
static Event cc (double t, int ch, int c, int v) { return { t, MidiMessage::controllerEvent (ch, c, v) }; }

int main()
{
    const char* lib = std::getenv ("D70_LIB");
    if (! lib) { std::printf ("D70_LIB nao definido: pulando o teste de integracao.\n"); return 0; }

    auto t0 = std::chrono::steady_clock::now();
    Host h;
    h.proc.loadLibraryAsync (juce::File (lib));
    h.proc.prepareToPlay (44100.0, 512);
    auto names = h.proc.getPresetNames();
    std::printf ("carga da biblioteca: %.1f s | %s\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), h.proc.getStatus().str().c_str());
    check (names.size() == 64 && names[0].str() == "01 D Piano+ 1", "64 performances listadas (01 D Piano+ 1 ...)");
    check (h.proc.getPerformanceLines (0).size() == 8, "LCD: 8 linhas (5 partes, rhythm, reverb, chorus)");
    d70::Library direct; juce::String err; auto libp = d70::Library::load (juce::File (lib), err);

    std::printf ("\n[afinacao ponta a ponta: MIDI -> sample -> pitch]\n");
    h.setPerformance (1);                                          // "Grandioso": deslocamento liquido 0 nas duas secoes
    for (auto [note, hz] : { std::pair<int, double> { 60, 261.63 }, { 48, 130.81 }, { 72, 523.25 } })
    {
        h.run (1.4, { on (0.0, 1, note, 0.9f) });
        const double f = pitchOf (h.L, 0.25, 0.65);
        std::printf ("  Grandioso nota %d: medido %.1f Hz | esperado %.1f Hz (%+.0f cents)\n", note, f, hz, f > 0 ? 1200 * std::log2 (f / hz) : 0.0);
        check (f > 0 && std::abs (1200 * std::log2 (f / hz)) < 60.0, "pitch dentro de 60 cents");
        h.run (0.2, { Event { 0.0, MidiMessage::controllerEvent (1, 120, 0) } });
    }
    h.setPerformance (0);                                          // "GrandPf Sw": o dump traz key shift -12 nas duas secoes
    h.run (1.4, { on (0.0, 1, 60, 0.9f) });
    { const double f = pitchOf (h.L, 0.25, 0.65);
      std::printf ("  GrandPf Sw nota 60: medido %.1f Hz (o dump pede -12 semitons => 130.8 Hz)\n", f);
      check (f > 0 && std::abs (1200 * std::log2 (f / 130.81)) < 60.0, "key shift -12 do patch e aplicado como o dump manda"); }
    h.run (0.2, { Event { 0.0, MidiMessage::controllerEvent (1, 120, 0) } });
    h.setPerformance (1);                                          // OCTAVE em timbre simples (mede melhor que o piano)
    for (auto [oct, hz] : { std::pair<int, double> { 1, 523.25 }, { -1, 130.81 }, { 0, 261.63 } })
    {
        h.run (4.0, {});                                           // deixa a cauda do reverb da nota anterior acabar
        h.setParam ("octave", (float) oct); h.run (1.4, { on (0.0, 1, 60, 0.9f) });
        const double f = pitchOf (h.L, 0.25, 0.65);
        std::printf ("  Grandioso nota 60 com OCTAVE %+d: %.1f Hz (esperado %.1f)\n", oct, f, hz);
        check (f > 0 && std::abs (1200 * std::log2 (f / hz)) < 60.0, "controle OCTAVE transpoe a parte melodica");
        h.run (0.2, { cc (0.0, 1, 120, 0) });
    }
    h.setParam ("octave", 1.0f); h.run (3.0, {}); h.run (0.4, { on (0.0, 10, 36, 0.9f) }); const double kickUp = h.rms (0.0, 0.08);
    h.run (0.2, { cc (0.0, 1, 120, 0) });
    h.setParam ("octave", 0.0f); h.run (3.0, {}); h.run (0.4, { on (0.0, 10, 36, 0.9f) }); const double kick0 = h.rms (0.0, 0.08);
    std::printf ("  rhythm (kick) rms 0-80 ms: OCTAVE +1 %.5f | OCTAVE 0 %.5f\n", kickUp, kick0);
    check (kick0 > 1e-4 && std::abs (kickUp - kick0) < 0.05 * kick0, "rhythm nao e transposto pelo controle OCTAVE");
    h.run (0.2, { cc (0.0, 1, 120, 0) });

    std::printf ("\n[canais MIDI e rhythm na performance 1]\n");
    struct Ch { int ch, note; const char* what; };
    for (auto c : { Ch { 1, 60, "canal 1 -> parte 1 (piano)" }, { 3, 60, "canal 3 -> parte 3 (strings)" }, { 4, 60, "canal 4 -> parte 4 (clav)" },
                    { 5, 60, "canal 5 -> parte 5 (brass)" }, { 10, 36, "canal 10 -> rhythm (kick, nota 36)" }, { 10, 38, "canal 10 -> rhythm (caixa, nota 38)" },
                    { 7, 60, "canal 7 sem parte -> cai na parte do teclado" } })
    {
        h.run (0.6, { on (0.0, c.ch, c.note, 0.9f) });
        std::printf ("  %-48s rms=%.4f\n", c.what, h.rms (0.02, 0.4));
        check (h.rms (0.02, 0.4) > 1e-4 && h.finite(), c.what);
        h.run (0.2, { cc (0.0, 1, 120, 0) });
    }

    std::printf ("\n[hi-hat: o fechado corta o aberto]\n");
    h.run (1.0, { on (0.0, 10, 46, 0.9f) });                      const double open = h.rms (0.5, 0.9);
    h.run (0.2, { cc (0.0, 1, 120, 0) });
    h.run (1.0, { on (0.0, 10, 46, 0.9f), on (0.1, 10, 42, 0.9f) }); const double choked = h.rms (0.5, 0.9);
    std::printf ("  energia aos 0.5-0.9 s: aberto sozinho %.5f | aberto + fechado %.5f\n", open, choked);
    check (choked < open * 0.5 || open < 1e-4, "mute reduz a cauda do hi-hat aberto");
    h.run (0.2, { cc (0.0, 1, 120, 0) });

    std::printf ("\n[todas as 64 performances: canal 1 (3 notas) e rhythm (4 notas)]\n");
    int silent = 0, bad = 0, total = 0, slow = 0;
    std::vector<std::string> silentNames;
    for (int p = 0; p < 64; ++p)
    {
        h.setPerformance (p);
        for (int note : { 48, 60, 72 }) { h.run (0.3, { on (0.0, 1, note, 0.8f) }); ++total; if (! h.finite()) ++bad; if (h.rms (0.01, 0.25) < 1e-4) { h.run (2.5, { on (0.0, 1, note, 0.8f) }); if (h.rms (0.25, 2.5) < 1e-4) { ++silent; silentNames.push_back (names[p].str() + " n" + std::to_string (note)); } else ++slow; } h.run (0.1, { cc (0.0, 1, 120, 0) }); }
        for (int note : { 36, 38, 42, 46 }) { h.run (0.3, { on (0.0, 10, note, 0.8f) }); ++total; if (! h.finite()) ++bad; if (h.rms (0.01, 0.25) < 1e-4) { ++silent; silentNames.push_back (names[p].str() + " r" + std::to_string (note)); } h.run (0.1, { cc (0.0, 10, 120, 0) }); }
    }
    std::printf ("  %d casos | mudos: %d | attack lento (soam depois de 0.25 s): %d | com NaN/estouro: %d\n", total, silent, slow, bad);
    for (size_t i = 0; i < std::min<size_t> (6, silentNames.size()); ++i) std::printf ("    mudo: %s\n", silentNames[i].c_str());
    check (bad == 0, "nenhum NaN/estouro em 448 casos");
    check (silent <= total / 100, "no maximo 1% de casos mudos");


    std::printf ("\n[modo solo: soltar a nota mais recente retoma a anterior]\n");
    { int tested = 0, resumed = 0;
      for (size_t pi = 0; pi < libp->performances.size() && tested < 5; ++pi)
      {
          const auto& pf = libp->performances[pi]; const auto& patch = libp->patches[(size_t) pf.parts[0].patch];
          if (pf.parts[0].rxChannel != 0 || (patch.lower.keyAssign != 1 && patch.upper.keyAssign != 1)) continue;
          ++tested; h.setPerformance ((int) pi); h.run (4.0, {});
          h.run (2.0, { on (0.0, 1, 60, 0.9f), on (0.5, 1, 64, 0.9f), off (1.0, 1, 64) });            const double withStack = h.rms (1.15, 1.6);
          h.run (0.2, { cc (0.0, 1, 120, 0) }); h.run (4.0, {});
          h.run (2.0, { on (0.5, 1, 64, 0.9f), off (1.0, 1, 64) });                                   const double alone = h.rms (1.15, 1.6);
          h.run (0.2, { cc (0.0, 1, 120, 0) });
          std::printf ("  %-12s soltando o 2o. toque: com nota anterior segurada %.5f | sem %.5f\n", pf.name.str().c_str(), withStack, alone);
          if (withStack > 1e-4 && withStack > alone * 3.0) ++resumed;
      }
      check (tested > 0 && resumed * 2 >= tested, "solo retoma a nota anterior em pelo menos metade das performances solo testadas"); }

    std::printf ("\n[controladores e efeitos]\n");
    h.setPerformance (0);
    h.run (2.0, { on (0.0, 3, 60, 0.9f), off (0.5, 3, 60) });                                       const double noPedal = h.rms (1.0, 1.4);
    h.run (0.2, { cc (0.0, 1, 120, 0) });
    h.run (2.0, { cc (0.0, 3, 64, 127), on (0.05, 3, 60, 0.9f), off (0.5, 3, 60) });                  const double pedal = h.rms (1.0, 1.4);
    std::printf ("  sustain: strings 1.0-1.4 s apos soltar em 0.5 s: sem pedal %.4f | com pedal %.4f\n", noPedal, pedal);
    check (pedal > noPedal * 1.5, "pedal de sustain mantem a nota");
    h.run (0.2, { cc (0.0, 3, 64, 0), cc (0.0, 1, 120, 0) });
    h.setParam ("reverb", 1.0f); h.run (2.5, { on (0.0, 1, 60, 0.9f), off (0.3, 1, 60) });            const double tailOn = h.rms (1.2, 1.8);
    h.run (0.2, { cc (0.0, 1, 120, 0) });
    h.setParam ("reverb", 0.0f); h.setParam ("chorus", 0.0f); h.run (2.5, { on (0.0, 1, 60, 0.9f), off (0.3, 1, 60) }); const double tailOff = h.rms (1.2, 1.8);
    std::printf ("  cauda 1.2-1.8 s: efeitos ligados %.5f | reverb e chorus no zero %.5f\n", tailOn, tailOff);
    check (tailOn > tailOff, "knobs de reverb/chorus alteram a cauda");
    h.setParam ("reverb", 1.0f); h.setParam ("chorus", 1.0f);
    h.run (1.0, { on (0.0, 1, 60, 0.9f), Event { 0.1, MidiMessage::pitchWheel (1, 16383) }, Event { 0.3, MidiMessage::channelPressureChange (1, 127) },
                  cc (0.35, 1, 1, 127), cc (0.4, 1, 4, 0), cc (0.45, 1, 11, 0), cc (0.5, 1, 7, 20), Event { 0.6, MidiMessage::pitchWheel (1, 0) }, cc (0.7, 1, 121, 0) });
    check (h.finite() && h.rms (0.05, 0.5) > 1e-4, "bender, aftertouch, mod wheel, CC4/11/7 e reset: audio finito");
    h.run (0.2, { cc (0.0, 1, 120, 0) });

    std::printf ("\n[estresse: 600 eventos aleatorios em 8 s, troca de performance e de biblioteca no meio]\n");
    std::mt19937 rng (7); std::vector<Event> ev;
    for (int i = 0; i < 600; ++i)
    {
        const double t = std::uniform_real_distribution<double> (0, 7.5) (rng); const int ch = (int) (rng() % 16) + 1, note = (int) (rng() % 100) + 20; const int k = (int) (rng() % 9);
        if (k < 4) ev.push_back (on (t, ch, note, 0.2f + (rng() % 80) / 100.0f)); else if (k < 7) ev.push_back (off (t, ch, note));
        else if (k == 7) ev.push_back (Event { t, MidiMessage::pitchWheel (ch, (int) (rng() % 16384)) }); else ev.push_back (cc (t, ch, (int) (rng() % 3) == 0 ? 64 : 1, (int) (rng() % 128)));
    }
    for (int i = 0; i < 6; ++i) h.setPerformance ((int) (rng() % 64));
    h.run (4.0, ev);
    const bool ok1 = h.finite();
    h.proc.loadLibraryAsync (juce::File (lib));                                                      // troca a biblioteca com voices ativas
    h.run (4.0, ev);
    check (ok1 && h.finite(), "audio finito durante o estresse e apos trocar a biblioteca");

    std::printf ("\n[desempenho]\n");
    h.setPerformance (3);
    std::vector<Event> poly; for (int i = 0; i < 12; ++i) poly.push_back (on (0.0, 1, 36 + i * 4, 0.8f));
    auto tp = std::chrono::steady_clock::now(); h.run (8.0, poly);
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - tp).count();
    std::printf ("  8 s de audio com 12 notas simultaneas renderizados em %.2f s (%.0fx tempo real, este computador, -O2)\n", secs, 8.0 / secs);
    check (8.0 / secs > 3.0, "bem acima do tempo real");

    std::printf ("\n%s\n", fails ? "FALHAS NO TESTE DE INTEGRACAO" : "teste de integracao: tudo ok");
    return fails ? 1 : 0;
}
