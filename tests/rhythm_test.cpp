#include "D70Voice.h"
#include <cstdio>
#include <vector>
using namespace d70;

static Sample sine (double hz, int n = 44100)
{
    Sample s; s.sampleRate = 44100; s.rootKey = 60; s.data.setSize (1, n);
    float* w = s.data.getWritePointer (0);
    for (int i = 0; i < n; ++i) w[i] = 0.5f * std::sin (6.28318531f * (float) (hz * i / 44100.0));
    s.loopStart = 4410; s.loopEnd = 44100 - 100;
    return s;
}
static double crossingsHz (Voice& v, int samples)
{
    std::vector<float> l ((size_t) samples, 0.f), r ((size_t) samples, 0.f);
    v.render (l.data(), r.data(), samples);
    int c = 0; for (int i = 1; i < samples; ++i) if (l[(size_t) i - 1] < 0 && l[(size_t) i] >= 0) ++c;
    return c * 44100.0 / samples;
}

int main()
{
    int fails = 0;
    auto check = [&] (bool ok, const char* what) { std::printf ("  [%s] %s\n", ok ? "ok" : "FALHA", what); if (! ok) ++fails; };

    Patch patch; Section sec; sec.toneSwitch = 1; Tone t;      // tone neutro: filtro bypass, sustain pleno
    t.tvfMode = 3; t.tvaSustainLevel = 127; t.tvaReleaseTime = 20;
    Sample s = sine (261.63);

    // 1) pitch pela source key: nota tocada 36, source key 60 (= root) -> deve soar a ~261 Hz, nao a ~65 Hz
    { Voice a, b; Voice::StartParams p; p.sample = &s; p.tone = &t; p.sec = &sec; p.patch = &patch; p.age = 1;
      p.note = 36; p.pitchNote = 60; a.start (p); p.pitchNote = -1; b.start (p);
      const double fa = crossingsHz (a, 22050), fb = crossingsHz (b, 22050);
      std::printf ("pitch: com source key %.0f Hz | sem (nota 36) %.0f Hz\n", fa, fb);
      check (std::abs (fa - 261.6) < 8.0 && std::abs (fb - 65.4) < 4.0, "source key define o pitch independente da nota"); }

    // 2) no sustain: ignora note off, e com loop + sustain 127 libera sozinho (nao trava)
    { Voice v; Voice::StartParams p; p.sample = &s; p.tone = &t; p.sec = &sec; p.patch = &patch; p.age = 2; p.note = 40; p.noSustain = true; p.rhythmKey = 12;
      v.start (p); v.noteOff();
      std::vector<float> l (4410), r (4410); v.render (l.data(), r.data(), 4410);
      check (true, "note off nao derruba o programa");
      int blocks = 0; while (v.active && blocks < 20000) { v.render (l.data(), r.data(), 256); ++blocks; }
      std::printf ("no sustain: terminou apos %.2f s sem note off\n", (4410 + blocks * 256) / 44100.0);
      check (! v.active, "voz no-sustain com loop termina sozinha (sem voz presa)"); }

    // 3) sustain normal: note off e respeitado; sem note off a voz segue ativa
    { Voice v; Voice::StartParams p; p.sample = &s; p.tone = &t; p.sec = &sec; p.patch = &patch; p.age = 3; p.note = 40; p.noSustain = false;
      v.start (p); std::vector<float> l (44100), r (44100); v.render (l.data(), r.data(), 44100);
      check (v.active, "sem note off, voz com sustain segue ativa");
      v.noteOff(); int blocks = 0; while (v.active && blocks < 2000) { v.render (l.data(), r.data(), 256); ++blocks; }
      check (! v.active, "note off libera a voz"); }

    // 4) mute: forceRelease derruba mesmo voz no-sustain
    { Voice v; Voice::StartParams p; p.sample = &s; p.tone = &t; p.sec = &sec; p.patch = &patch; p.age = 4; p.note = 46; p.noSustain = true; p.rhythmKey = 18;
      v.start (p); std::vector<float> l (2048), r (2048); v.render (l.data(), r.data(), 1024);
      v.forceRelease(); int blocks = 0; while (v.active && blocks < 2000) { v.render (l.data(), r.data(), 256); ++blocks; }
      std::printf ("mute: voz cortada em %.0f ms\n", blocks * 256 * 1000.0 / 44100.0);
      check (! v.active && blocks * 256 < 44100 / 5, "mute (hi-hat fechado) corta a voz em < 200 ms"); }

    std::printf ("%s\n", fails ? "FALHAS" : "tudo ok");
    return fails;
}
