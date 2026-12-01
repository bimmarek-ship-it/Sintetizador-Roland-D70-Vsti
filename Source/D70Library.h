#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>
#include <vector>

namespace d70
{
struct Sample
{
    juce::AudioBuffer<float> data;      // mono, -1..1
    double sampleRate = 44100.0;
    int rootKey = 60;
    int loopStart = 0;
    int loopEnd = 0;                    // exclusivo
};

struct Zone { int keyLo = 0, keyHi = 127; int sample = -1; };

// Tone de ROM (I1/I2/I3): so mapeia teclas -> samples.
struct RomPreset
{
    juce::String name;
    bool loop = true;                   // false = one-shot (banco I3; suposicao)
    std::vector<Zone> zones;
};

// Tone do D-70 (Tabela 6 do manual). Valores crus do SysEx.
struct Tone
{
    juce::String name;
    int romPreset = -1;                 // indice em Library::romPresets
    int dlmSwitch = 0, dlmMode = 0 /*0 A, 1 B*/, dlmStart = 0, dlmLoop = 0;
    int pitchCoarse = 48, pitchFine = 64, pitchKeyFollow = 12, pitchEnvTimeKF = 2;
    int pitchATime = 0, pitchADepth = 20, pitchRTime = 0, pitchRDepth = 20;
    int tvfMode = 0, tvfCutoff = 127, tvfResonance = 0, tvfVelCurve = 0, tvfCutoffKF = 4;
    int tvfEnvDepth = 64, tvfEnvDepthVelo = 0, tvfEnvTimeKF = 2, tvfEnvTimeVel = 0, tvfEnvTimeRelVel = 0;
    int tvfAttackTime = 0, tvfAttackLevel = 127, tvfDecay1Time = 0, tvfDecayBP = 127, tvfDecay2Time = 0, tvfSustainLevel = 127, tvfReleaseTime = 0;
    int tvaLevel = 127, tvaVelCurve = 0, tvaVelSens = 127, tvaEnvTimeKF = 2, tvaEnvTimeOnVel = 0, tvaEnvTimeRelVel = 0;
    int tvaAttackTime = 0, tvaAttackLevel = 127, tvaDecay1Time = 0, tvaDecayBP = 127, tvaDecay2Time = 0, tvaSustainLevel = 127, tvaReleaseTime = 0;
    int lfoWaveform = 0, lfoRate = 64, lfoDelay = 0, lfoRise = 0, lfoOffset = 2, lfoPitchDepth = 64, lfoTvfDepth = 64, lfoTvaDepth = 64;
};

// Secao de patch (Tabela 5-2).
struct Section
{
    int tone = 0, level = 127, keyShift = 24, fineTune = 64, cutoff = 64, resonance = 64;
    int attackTime = 64, releaseTime = 64, outputAssign = 0, pan = 7, toneSwitch = 0, zoneLower = 0, zoneUpper = 127;
};

struct VelGroup
{
    int velocityMode = 0 /*0 normal, 1 switch, 2 mix*/, thresholdSens = 64;
    int keyAssign = 0 /*0 poly, 1 solo*/, soloLegato = 0, portaSw = 0, portaMode = 0 /*0 normal, 1 auto*/, portaTime = 0;
};

struct Patch
{
    juce::String name;
    int level = 127, velocityCurve = 0, velocitySens = 127;
    int keyMode = 0;                    // 0 layer, 1 split, 2 zone
    int splitPoint = 60;
    VelGroup lower, upper;              // lower = secoes 1-2, upper = secoes 3-4
    Section sections[4];
};

// Ajustes de efeitos de uma performance (valores crus do SysEx).
struct EffectParams
{
    int reverbType = 0, reverbDelayTime = 0, reverbLevel = 0, reverbFeedback = 0;
    int chorusType = 0, chorusOutputMode = 1 /*0 pre reverb, 1 post reverb*/, chorusLevel = 0;
    int chorusDelayTime = 0, chorusRate = 0, chorusDepth = 0, chorusFeedback = 31;
};

// Rota de controlador de uma parte: funcao (0 TVF, 1 TVA, 2 LFO pitch, 3 LFO TVF, 4 LFO TVA, 5 Pitch), destino (0 off, 1 low, 2 up, 3 both), valor 0..127.
struct CtlRoute { int func = 0, dest = 0, value = 0; };

// Uma parte da performance (Tabela 41).
struct PartSetup
{
    CtlRoute bender2, atouch1, atouch2, mod1, mod2;
    int hold1Dest = 3, midiVolumeRx = 1;
    int rxChannel = 16 /*0..15 = canal 1..16, 16 = off*/, patch = 0, outputLevel = 127, zoneLower = 0, zoneUpper = 127, effect = 1;
    int benderDest = 3 /*0 off, 1 low, 2 up, 3 both*/, benderUp = 2, benderDown = 46 /*0..48 => -48..0*/;
};

struct Performance
{
    juce::String name;
    int keyboardPart = 0;               // 0..4 = partes 1-5, 5 = rhythm, 6 = off
    PartSetup parts[5];
    struct Rhythm { int rxChannel = 16, outputLevel = 127, zoneLower = 0, zoneUpper = 127, effect = 1; } rhythm;
    CtlRoute exp1, exp2;                // pedais C1/EXP (funcao, destino, valor)
    EffectParams fx;
};

// Tecla do Rhythm setup (Tabela 7-1): uma tone de ROM tocada numa "source key" fixa, com TVF/TVA proprios.
struct RhythmKey
{
    Tone tone;                          // sintetizada a partir dos parametros da tecla (sem LFO nem key follow)
    Section sec;                        // pan e output assign da tecla; o resto neutro
    int romPreset = -1;
    int sourceKey = 0;                  // 0 = off (usa a nota tocada)
    int mute = 76;                      // indice (0..75) da tecla que esta corta; 76 = off
    bool noSustain = true;              // envelope mode: ignora note off e libera ao fim do decay
};

struct Library
{
    std::vector<Sample> samples;
    std::vector<RomPreset> romPresets;
    std::vector<Tone> tones;            // 128
    std::vector<Patch> patches;         // 128
    std::vector<Performance> performances; // 64
    std::vector<RhythmKey> rhythmKeys;  // 76 teclas: E1 (nota 28) ... G7 (nota 103)
    int rhythmShift = 0;                // semitons (cru - 28)
    Patch rhythmPatch;                  // patch neutro usado pelas vozes do rhythm

    const Zone* findZone (const RomPreset& p, int note) const;

    // Le <pasta>/d70_map.json + wavs/. Os parametros de tones/patches vem embutidos no plugin,
    // ou de <pasta>/d70_syx_decoded.json se esse arquivo existir.
    static std::shared_ptr<const Library> load (const juce::File& folder, juce::String& error);
};
}
