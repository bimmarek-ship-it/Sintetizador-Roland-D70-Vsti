#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "D70Library.h"
#include "D70Voice.h"
#include "D70Effects.h"

class D70Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    D70Processor();
    ~D70Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "D-70 Clone"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // o host enxerga as 64 performances como programas
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- biblioteca (pasta com d70_map.json + wavs/)
    void loadLibraryAsync (const juce::File& folder);
    juce::StringArray getPresetNames() const;                    // as 64 performances ("01 D Piano+ 1")
    juce::StringArray getPerformanceLines (int index) const;     // texto do LCD (partes, rhythm, efeitos)
    juce::String getStatus() const;
    bool hasLibrary() const { return libraryRevision.load() > 0; }
    int getLibraryRevision() const { return libraryRevision.load(); }

    // ---- interface -> audio (lidos na thread de audio)
    juce::MidiKeyboardState keyboardState;                       // teclado da tela
    std::atomic<float> uiBend { 0.0f }, uiMod { 0.0f };          // rodas da tela (-1..1 / 0..1)
    std::atomic<int> uiChannel { 1 };                            // canal MIDI do teclado e das rodas (1..16)
    std::atomic<bool> uiPanic { false };

    // ---- audio -> interface
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };
    std::array<std::atomic<float>, 6> partActivity;              // partes 1-5 e rhythm: velocity do ultimo note on

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void timerCallback() override;                 // libera biblioteca antiga fora da thread de audio
    void adoptStagedLibrary();
    void applyPerformance (int index);
    void updateGlobals();
    void injectUiMidi (juce::MidiBuffer&, int numSamples);
    void resetControllers();
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int channel, int note, float velocity);
    void startPart (int partIndex, int channel, int note, float velocity, bool retrigger = false);
    void startRhythm (int channel, int note, float velocity);
    void noteOff (int channel, int note, float releaseVelocity);
    void clearSolo();
    void soloPush (int part, int group, int note, int channel, float velocity);
    void renderRange (juce::AudioBuffer<float>&, int start, int num);
    void setStatus (const juce::String&);

    static constexpr int numVoices = 64;           // cada nota usa ate 4 vozes (secoes do patch) por parte
    static constexpr int kChunk = d70::Effects::kMax;
    std::array<d70::Voice, numVoices> voices;
    std::uint64_t voiceCounter = 0;
    bool sustainDown = false;
    double sampleRate = 44100.0;
    int appliedPerformance = -1;
    std::array<std::array<float, d70::kNumCtrl>, 16> ctrl {};    // fontes de controle por canal MIDI
    std::array<std::array<int, 2>, 5> lastNote {};               // ultima nota por parte e grupo (portamento)
    // modo solo: notas seguradas por parte e grupo (a mais recente soa; ao solta-la, volta a anterior)
    struct HeldNote { int note = -1, channel = 0; float vel = 0.0f; };
    std::array<std::array<std::array<HeldNote, 8>, 2>, 5> soloStack {};
    std::array<std::array<int, 2>, 5> soloCount {};
    d70::GlobalControls globals;
    float lastUiBend = 0.0f, lastUiMod = 0.0f;

    // barramentos: 0 dry, 1 reverb, 2 chorus
    std::array<std::array<float, kChunk>, 3> busL {}, busR {};
    d70::Effects effects;

    // Posse da biblioteca: 'current' so e tocado pela thread de audio.
    std::shared_ptr<const d70::Library> current, staged;
    juce::SpinLock libLock;
    std::atomic<bool> stagedPending { false };
    std::atomic<int> libraryRevision { 0 };

    mutable juce::CriticalSection infoLock;
    juce::StringArray presetNames;
    juce::Array<juce::StringArray> performanceLines;
    juce::String status { "Nenhuma biblioteca carregada" };
    juce::String libraryPath;

    std::atomic<float>* masterParam = nullptr;
    std::atomic<float>* presetParam = nullptr;
    std::atomic<float>* reverbParam = nullptr;
    std::atomic<float>* chorusParam = nullptr;
    std::atomic<float>* tuneParam = nullptr;
    std::atomic<float>* cutoffParam = nullptr;
    std::atomic<float>* resoParam = nullptr;
    std::atomic<float>* attackParam = nullptr;
    std::atomic<float>* releaseParam = nullptr;
    std::atomic<float>* octaveParam = nullptr;
    std::atomic<float>* decayParam = nullptr;
    std::atomic<float>* timeParam = nullptr;

    juce::ThreadPool loader;                       // por ultimo: destruido primeiro
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (D70Processor)
};
