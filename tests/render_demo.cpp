// Renderiza demos em WAV tocando o D70Processor inteiro (headless, stub do JUCE) com a biblioteca real.
// Uso: render_demo <pasta_saida> <sufixo> <cenario,cenario,...> [param=valor,...]   (ex.: decay=3,time=1,cutoff=-1)      (D70_LIB deve apontar para a pasta d70_extract)
// Cenarios: piano rhodes organ pad strings brass lead bass drums layered
#include "PluginProcessor.h"
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>

using juce::MidiMessage;
struct Event { double t; MidiMessage m; };
struct Note { double t, dur; int ch, note; float vel; };

struct Host
{
    D70Processor proc;
    int block = 512;
    void setParam (const std::string& id, float v) { if (auto* p = proc.apvts.getParameter (id.c_str())) p->setValueNotifyingHost (p->convertTo0to1 (v)); }
    void setPerformance (int i) { auto* p = proc.apvts.getParameter ("preset"); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); }
    std::vector<float> render (double seconds, const std::vector<Note>& notes, std::vector<float>& R)
    {
        std::vector<Event> ev;
        for (auto& n : notes) { ev.push_back ({ n.t, MidiMessage::noteOn (n.ch, n.note, n.vel) }); ev.push_back ({ n.t + n.dur, MidiMessage::noteOff (n.ch, n.note) }); }
        std::sort (ev.begin(), ev.end(), [] (const Event& a, const Event& b) { return a.t < b.t; });
        const int total = (int) (seconds * 44100.0); std::vector<float> L; R.clear(); size_t e = 0;
        for (int pos = 0; pos < total; pos += block)
        {
            juce::MidiBuffer mb;
            while (e < ev.size() && (int) (ev[e].t * 44100.0) < pos + block) { mb.addEvent (ev[e].m, std::max (0, (int) (ev[e].t * 44100.0) - pos)); ++e; }
            juce::AudioBuffer<float> buf; buf.setSize (2, block);
            proc.processBlock (buf, mb);
            L.insert (L.end(), buf.getReadPointer (0), buf.getReadPointer (0) + block);
            R.insert (R.end(), buf.getReadPointer (1), buf.getReadPointer (1) + block);
        }
        return L;
    }
};

static void writeWav (const std::string& path, std::vector<float>& L, std::vector<float>& R)
{
    float pk = 1e-9f; for (size_t i = 0; i < L.size(); ++i) pk = std::max ({ pk, std::abs (L[i]), std::abs (R[i]) });
    const float g = 0.7f / pk;                                           // normaliza o pico em ~ -3 dBFS
    std::vector<std::int16_t> pcm; pcm.reserve (L.size() * 2);
    for (size_t i = 0; i < L.size(); ++i) { pcm.push_back ((std::int16_t) std::lround (L[i] * g * 32767.0f)); pcm.push_back ((std::int16_t) std::lround (R[i] * g * 32767.0f)); }
    std::ofstream o (path, std::ios::binary); std::uint32_t dataBytes = (std::uint32_t) (pcm.size() * 2), riff = 36 + dataBytes, fmtLen = 16, sr = 44100, br = sr * 4;
    std::uint16_t fmt = 1, ch = 2, ba = 4, bits = 16;
    o.write ("RIFF", 4); o.write ((char*) &riff, 4); o.write ("WAVEfmt ", 8); o.write ((char*) &fmtLen, 4); o.write ((char*) &fmt, 2); o.write ((char*) &ch, 2);
    o.write ((char*) &sr, 4); o.write ((char*) &br, 4); o.write ((char*) &ba, 2); o.write ((char*) &bits, 2); o.write ("data", 4); o.write ((char*) &dataBytes, 4);
    o.write ((char*) pcm.data(), (std::streamsize) dataBytes);
    std::printf ("  %-34s %.1f s, ganho de normalizacao x%.1f\n", path.substr (path.find_last_of ('/') + 1).c_str(), (double) L.size() / 44100.0, g);
}

// ---------- frases
static std::vector<Note> pianoPhrase (int ch)
{
    std::vector<Note> n; const int arp[] = { 60, 64, 67, 72, 67, 64 };
    for (int i = 0; i < 6; ++i) n.push_back ({ i * 0.4, 0.55, ch, arp[i], 0.40f + 0.09f * i });                  // arpejo em crescendo
    for (int k : { 48, 60, 64, 67, 72 }) n.push_back ({ 2.8, 2.0, ch, k, 0.85f });                              // acorde de Do
    n.push_back ({ 5.2, 0.5, ch, 76, 0.7f }); n.push_back ({ 5.8, 0.5, ch, 74, 0.6f });
    n.push_back ({ 6.4, 1.4, ch, 72, 0.8f }); n.push_back ({ 6.4, 1.4, ch, 55, 0.7f }); n.push_back ({ 6.4, 1.4, ch, 64, 0.7f });
    return n;
}
static std::vector<Note> chords (int ch, double step, double dur, float vel)                                      // Am F C G
{
    std::vector<Note> n; const std::vector<std::vector<int>> prog = { { 45, 57, 60, 64 }, { 41, 53, 57, 60 }, { 48, 60, 64, 67 }, { 43, 55, 59, 62 } };
    for (size_t c = 0; c < prog.size(); ++c) for (int k : prog[c]) n.push_back ({ (double) c * step, dur, ch, k, vel });
    return n;
}
static std::vector<Note> drums (double start, int bars)                                                           // 120 bpm
{
    std::vector<Note> n;
    for (int b = 0; b < bars; ++b)
    {
        const double t0 = start + b * 2.0;
        n.push_back ({ t0, 0.2, 10, 36, 0.95f }); n.push_back ({ t0 + 1.0, 0.2, 10, 36, 0.9f }); n.push_back ({ t0 + 1.25, 0.2, 10, 36, 0.7f });
        n.push_back ({ t0 + 0.5, 0.2, 10, 38, 0.9f }); n.push_back ({ t0 + 1.5, 0.2, 10, 38, 0.95f });
        for (int h = 0; h < 8; ++h) n.push_back ({ t0 + h * 0.25, 0.1, 10, (b % 2 == 1 && h == 7) ? 46 : 42, 0.55f + 0.2f * (h % 2 == 0) });
        if (b == 0) n.push_back ({ t0, 0.2, 10, 49, 0.9f });
        if (b == bars - 1) { n.push_back ({ t0 + 1.5, 0.1, 10, 50, 0.9f }); n.push_back ({ t0 + 1.625, 0.1, 10, 47, 0.9f }); n.push_back ({ t0 + 1.75, 0.1, 10, 45, 0.95f }); }
    }
    return n;
}

int main (int argc, char** argv)
{
    const char* lib = std::getenv ("D70_LIB");
    if (! lib || argc < 4) { std::printf ("uso: D70_LIB=<d70_extract> render_demo <saida> <sufixo> <cenarios>\n"); return 1; }
    const std::string out = argv[1], suffix = argv[2]; std::set<std::string> want; { std::stringstream ss (argv[3]); std::string k; while (std::getline (ss, k, ',')) want.insert (k); }

    Host h; h.proc.loadLibraryAsync (juce::File (lib)); h.proc.prepareToPlay (44100.0, 512);
    if (argc > 4) { std::stringstream ps (argv[4]); std::string kv; while (std::getline (ps, kv, ',')) { auto eq = kv.find ('='); if (eq != std::string::npos) h.setParam (kv.substr (0, eq), std::stof (kv.substr (eq + 1))); } }
    auto names = h.proc.getPresetNames();
    auto find = [&] (const char* what) { for (int i = 0; i < names.size(); ++i) if (names[i].str().find (what) != std::string::npos) return i; std::printf ("  (performance '%s' nao encontrada, usando a 1)\n", what); return 0; };

    struct Scn { const char* key; const char* file; const char* perf; double len; std::vector<Note> notes; };
    std::vector<Scn> list;
    list.push_back ({ "piano",  "01_piano_Grandioso",    "Grandioso",  10.5, pianoPhrase (1) });
    list.push_back ({ "rhodes", "02_rhodes",             "Rhodes 1",   10.5, pianoPhrase (1) });
    list.push_back ({ "organ",  "03_organ",              "Organ",       9.0, chords (1, 2.0, 1.9, 0.8f) });
    list.push_back ({ "pad",    "04_pad_MotherPad",      "Mother Pad", 13.0, chords (1, 3.0, 2.9, 0.8f) });
    list.push_back ({ "strings","05_strings_canal3",     "D Piano+ 1", 13.0, chords (3, 3.0, 2.9, 0.8f) });
    list.push_back ({ "brass",  "06_brass_canal5",       "D Piano+ 1",  7.0, { { 0.0, 0.35, 5, 67, 0.9f }, { 0.0, 0.35, 5, 62, 0.9f }, { 0.0, 0.35, 5, 55, 0.9f }, { 1.0, 0.3, 5, 69, 0.85f }, { 1.0, 0.3, 5, 64, 0.85f }, { 1.0, 0.3, 5, 57, 0.85f },
                                                                                                { 1.5, 1.6, 5, 71, 0.95f }, { 1.5, 1.6, 5, 66, 0.95f }, { 1.5, 1.6, 5, 59, 0.95f }, { 4.0, 0.5, 5, 72, 0.9f }, { 4.0, 0.5, 5, 67, 0.9f }, { 4.0, 0.5, 5, 60, 0.9f } } });
    std::vector<Note> lead; { const int m[] = { 67, 69, 72, 71, 69, 67, 64, 67 }; const double t[] = { 0, 0.5, 1.0, 1.5, 2.0, 3.0, 3.5, 4.0 }, d[] = { 0.56, 0.56, 0.56, 0.56, 1.06, 0.56, 0.56, 1.8 };
        for (int i = 0; i < 8; ++i) lead.push_back ({ t[i], d[i], 1, m[i], 0.75f }); }
    list.push_back ({ "lead",   "07_lead_LeadSynth1",    "LeadSynth1",  8.0, lead });
    std::vector<Note> bass; { const int line[] = { 40, 40, 52, 40, 43, 45, 47, 43 }; for (int bar = 0; bar < 2; ++bar) for (int i = 0; i < 8; ++i) bass.push_back ({ bar * 2.0 + i * 0.25, 0.22, 1, line[i], 0.6f + 0.3f * (i % 4 == 0) }); }
    list.push_back ({ "bass",   "08_bass_SlapBass",      "Slap Bass",   5.5, bass });
    list.push_back ({ "drums",  "09_drums_rhythm_canal10", "Drum Kit",  9.0, drums (0.0, 4) });
    std::vector<Note> all = chords (1, 2.0, 1.95, 0.75f); { auto s = chords (3, 2.0, 2.0, 0.7f); auto d = drums (0.0, 4); all.insert (all.end(), s.begin(), s.end()); all.insert (all.end(), d.begin(), d.end());
        for (int c = 0; c < 4; ++c) for (int k : { 60, 64, 67 }) all.push_back ({ c * 2.0, 0.3, 5, k + (c % 2 ? -1 : 0), 0.8f }); }
    list.push_back ({ "layered","10_performance_completa_D_Piano_1", "D Piano+ 1", 11.0, all });

    for (auto& s : list)
    {
        if (! want.count (s.key)) continue;
        h.setPerformance (find (s.perf));
        std::vector<float> R; { std::vector<float> flush; h.render (4.0, {}, flush); }                    // zera caudas de efeito
        for (int ch = 1; ch <= 16; ++ch) { std::vector<float> f; h.render (0.05, { }, f); }
        auto L = h.render (s.len, s.notes, R);
        writeWav (out + "/" + s.file + suffix + ".wav", L, R);
    }
    return 0;
}
