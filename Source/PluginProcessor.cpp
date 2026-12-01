#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
const char* const kReverbNames[8] = { "Room 1", "Room 2", "Room 3", "Hall 1", "Hall 2", "Gate", "Delay", "Cross Delay" };
const char* const kChorusNames[5] = { "Chorus 1", "Chorus 2", "FB-Chorus", "Flanger", "Short Delay" };

juce::StringArray makeLines (const d70::Library& lib, const d70::Performance& p)
{
    juce::StringArray lines;
    for (int i = 0; i < 5; ++i)
    {
        const auto& pt = p.parts[i];
        const juce::String ch = pt.rxChannel < 16 ? juce::String (pt.rxChannel + 1) : juce::String ("--");
        lines.add ("P" + juce::String (i + 1) + "  Ch" + ch.paddedLeft (' ', 2) + "  "
                   + lib.patches[(size_t) juce::jlimit (0, 127, pt.patch)].name.paddedRight (' ', 10) + "  Lv" + juce::String (pt.outputLevel));
    }
    const juce::String rch = p.rhythm.rxChannel < 16 ? juce::String (p.rhythm.rxChannel + 1) : juce::String ("--");
    lines.add ("R   Ch" + rch.paddedLeft (' ', 2) + "  " + juce::String ("Rhythm Kit").paddedRight (' ', 10) + "  Lv" + juce::String (p.rhythm.outputLevel));
    lines.add ("REV " + juce::String (kReverbNames[juce::jlimit (0, 7, p.fx.reverbType)]).paddedRight (' ', 11) + " Lv" + juce::String (p.fx.reverbLevel));
    lines.add ("CHO " + juce::String (kChorusNames[juce::jlimit (0, 4, p.fx.chorusType)]).paddedRight (' ', 11) + " Lv" + juce::String (p.fx.chorusLevel)
               + (p.fx.chorusOutputMode == 0 ? "  >REV" : ""));
    return lines;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout D70Processor::createParameterLayout()
{
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct  = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    auto oct  = [] (float v, int) { return juce::String (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " oct"; };
    auto cent = [] (float v, int) { return juce::String (v >= 0.0f ? "+" : "") + juce::String (juce::roundToInt (v)) + " c"; };
    auto sgn  = [] (float v, int) { return juce::String (v >= 0.0f ? "+" : "") + juce::String (juce::roundToInt (v)); };
    auto mult = [] (float v, int) { return "x" + juce::String (v, 2); };

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "master", 1 }, "Master",
                juce::NormalisableRange<float> (0.0f, 1.0f), 0.8f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "preset", 1 }, "Performance", 0, 63, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reverb", 1 }, "Reverb Return",
                juce::NormalisableRange<float> (0.0f, 1.5f), 1.0f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "chorus", 1 }, "Chorus Return",
                juce::NormalisableRange<float> (0.0f, 1.5f), 1.0f, Attr().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tune", 1 }, "Tune",
                juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (cent)));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "cutoff", 1 }, "Cutoff Offset",
                juce::NormalisableRange<float> (-4.0f, 4.0f, 0.01f), 0.0f, Attr().withStringFromValueFunction (oct)));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reso", 1 }, "Resonance Offset",
                juce::NormalisableRange<float> (-64.0f, 63.0f, 1.0f), 0.0f, Attr().withStringFromValueFunction (sgn)));

    layout.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { "octave", 1 }, "Octave", -2, 2, 0));

    juce::NormalisableRange<float> timeRange (0.1f, 4.0f, 0.01f);
    timeRange.setSkewForCentre (1.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "attack", 1 }, "Attack Time", timeRange, 1.0f, Attr().withStringFromValueFunction (mult)));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "release", 1 }, "Release Time", timeRange, 1.0f, Attr().withStringFromValueFunction (mult)));

    juce::NormalisableRange<float> decayRange (0.1f, 8.0f, 0.01f);
    decayRange.setSkewForCentre (1.0f);
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "decay", 1 }, "Decay Time", decayRange, 1.0f, Attr().withStringFromValueFunction (mult)));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "time", 1 }, "Envelope Time (all)", timeRange, 1.0f, Attr().withStringFromValueFunction (mult)));
    return layout;
}

D70Processor::D70Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout()),
      loader (1)
{
    masterParam  = apvts.getRawParameterValue ("master");
    presetParam  = apvts.getRawParameterValue ("preset");
    reverbParam  = apvts.getRawParameterValue ("reverb");
    chorusParam  = apvts.getRawParameterValue ("chorus");
    tuneParam    = apvts.getRawParameterValue ("tune");
    cutoffParam  = apvts.getRawParameterValue ("cutoff");
    resoParam    = apvts.getRawParameterValue ("reso");
    attackParam  = apvts.getRawParameterValue ("attack");
    releaseParam = apvts.getRawParameterValue ("release");
    octaveParam  = apvts.getRawParameterValue ("octave");
    decayParam   = apvts.getRawParameterValue ("decay");
    timeParam    = apvts.getRawParameterValue ("time");
    for (auto& a : partActivity) a.store (0.0f);
    for (auto& row : lastNote) row.fill (-1);
    resetControllers();
    startTimer (1000);

    // Pasta padrao: %APPDATA%/D70Clone/library
    auto def = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("D70Clone").getChildFile ("library");
    if (def.getChildFile ("d70_map.json").existsAsFile())
        loadLibraryAsync (def);
}

D70Processor::~D70Processor()
{
    stopTimer();
}

void D70Processor::resetControllers()
{
    for (auto& c : ctrl)
    {
        c.fill (0.0f);
        c[d70::kCtrlPedal1] = c[d70::kCtrlPedal2] = c[d70::kCtrlVolume] = 1.0f;   // pedais "pressionados" = sem efeito
    }
}

void D70Processor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    for (auto& v : voices) v.active = false;
    for (auto& row : lastNote) row.fill (-1);
    clearSolo();
    sustainDown = false;
    resetControllers();
    effects.prepare (sr);                          // aloca aqui, nunca na thread de audio
    appliedPerformance = -1;
}

bool D70Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// ---------------------------------------------------------------- biblioteca
void D70Processor::loadLibraryAsync (const juce::File& folder)
{
    setStatus ("Carregando " + folder.getFileName() + "...");

    loader.addJob ([this, folder]
    {
        juce::String error;
        auto lib = d70::Library::load (folder, error);
        if (lib == nullptr) { setStatus ("Erro: " + error); return; }

        juce::StringArray names;
        juce::Array<juce::StringArray> lines;
        for (size_t i = 0; i < lib->performances.size(); ++i)
        {
            names.add (juce::String ((int) i + 1).paddedLeft ('0', 2) + " " + lib->performances[i].name);
            lines.add (makeLines (*lib, lib->performances[i]));
        }

        std::shared_ptr<const d70::Library> old;
        {
            juce::SpinLock::ScopedLockType sl (libLock);
            old = std::move (staged);
            staged = lib;
            stagedPending = true;
        }
        old.reset();

        {
            const juce::ScopedLock sl (infoLock);
            presetNames = names;
            performanceLines = lines;
            libraryPath = folder.getFullPathName();
            status = juce::String ((int) lib->performances.size()) + " performances, "
                   + juce::String ((int) lib->patches.size()) + " patches, "
                   + juce::String ((int) lib->samples.size()) + " samples";
        }
        ++libraryRevision;
    });
}

void D70Processor::adoptStagedLibrary()
{
    const juce::SpinLock::ScopedTryLockType sl (libLock);
    if (sl.isLocked() && stagedPending.load())
    {
        for (auto& v : voices) v.active = false;   // voices apontam para a biblioteca antiga
        std::swap (current, staged);               // 'staged' passa a guardar a antiga
        stagedPending = false;
        appliedPerformance = -1;
        for (auto& row : lastNote) row.fill (-1);
        clearSolo();
    }
}

void D70Processor::timerCallback()
{
    std::shared_ptr<const d70::Library> old;
    {
        juce::SpinLock::ScopedLockType sl (libLock);
        if (! stagedPending.load()) old = std::move (staged);
    }
    old.reset();                                   // libera ~80 MB fora da thread de audio
}

juce::StringArray D70Processor::getPresetNames() const { const juce::ScopedLock sl (infoLock); return presetNames; }
juce::String D70Processor::getStatus() const           { const juce::ScopedLock sl (infoLock); return status; }
void D70Processor::setStatus (const juce::String& s)   { const juce::ScopedLock sl (infoLock); status = s; }

int D70Processor::getNumPrograms()           { const juce::ScopedLock sl (infoLock); return juce::jmax (1, presetNames.size()); }
int D70Processor::getCurrentProgram()        { return juce::jlimit (0, 63, (int) std::lround (presetParam->load())); }

void D70Processor::setCurrentProgram (int index)
{
    if (auto* p = apvts.getParameter ("preset"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::jlimit (0, 63, index)));
}

const juce::String D70Processor::getProgramName (int index)
{
    const juce::ScopedLock sl (infoLock);
    return juce::isPositiveAndBelow (index, presetNames.size()) ? presetNames[index] : juce::String();
}

juce::StringArray D70Processor::getPerformanceLines (int index) const
{
    const juce::ScopedLock sl (infoLock);
    return juce::isPositiveAndBelow (index, performanceLines.size()) ? performanceLines[index] : juce::StringArray();
}

// ---------------------------------------------------------------- audio
void D70Processor::applyPerformance (int index)
{
    appliedPerformance = index;
    effects.setParams (current->performances[(size_t) index].fx);
}

void D70Processor::updateGlobals()
{
    globals.cutoffOct = cutoffParam->load();
    globals.resonanceAdd = resoParam->load();
    globals.attackScale = attackParam->load();
    globals.releaseScale = releaseParam->load();
    globals.tuneSemis = tuneParam->load() / 100.0f;
    globals.octaveSemis = octaveParam->load() * 12.0f;
    globals.decayScale = decayParam->load();
    globals.timeScale = timeParam->load();
    effects.setTrims (chorusParam->load(), reverbParam->load());
}

// Teclado e rodas da tela viram MIDI comum (canal escolhido na interface).
void D70Processor::injectUiMidi (juce::MidiBuffer& midi, int numSamples)
{
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    const int ch = juce::jlimit (1, 16, uiChannel.load());
    const float b = uiBend.load(), w = uiMod.load();
    if (b != lastUiBend) { midi.addEvent (juce::MidiMessage::pitchWheel (ch, juce::jlimit (0, 16383, (int) std::lround ((b + 1.0f) * 8192.0f))), 0); lastUiBend = b; }
    if (w != lastUiMod)  { midi.addEvent (juce::MidiMessage::controllerEvent (ch, 1, juce::jlimit (0, 127, (int) std::lround (w * 127.0f))), 0); lastUiMod = w; }
    if (uiPanic.exchange (false))
    {
        midi.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
        midi.addEvent (juce::MidiMessage::allSoundOff (ch), 0);
    }
}

void D70Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    injectUiMidi (midi, buffer.getNumSamples());
    adoptStagedLibrary();
    if (current == nullptr || current->performances.empty()) { midi.clear(); return; }

    updateGlobals();
    const int perf = juce::jlimit (0, (int) current->performances.size() - 1, (int) presetParam->load());
    if (perf != appliedPerformance) applyPerformance (perf);

    const int n = buffer.getNumSamples();
    int cursor = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (cursor, n, meta.samplePosition);
        renderRange (buffer, cursor, t - cursor);
        cursor = t;
        handleMidi (meta.getMessage());
        if ((int) presetParam->load() != appliedPerformance)       // Program Change no meio do bloco
            applyPerformance (juce::jlimit (0, (int) current->performances.size() - 1, (int) presetParam->load()));
    }
    renderRange (buffer, cursor, n - cursor);

    peakL.store (std::max (peakL.load() * 0.9f, buffer.getMagnitude (0, 0, n)));
    peakR.store (std::max (peakR.load() * 0.9f, buffer.getMagnitude (1, 0, n)));
}

void D70Processor::renderRange (juce::AudioBuffer<float>& buffer, int start, int num)
{
    if (num <= 0) return;
    float* outL = buffer.getWritePointer (0) + start;
    float* outR = buffer.getWritePointer (1) + start;

    for (int done = 0; done < num; done += kChunk)
    {
        const int n = juce::jmin (kChunk, num - done);
        for (int b = 0; b < 3; ++b)
        {
            std::fill (busL[(size_t) b].begin(), busL[(size_t) b].begin() + n, 0.0f);
            std::fill (busR[(size_t) b].begin(), busR[(size_t) b].begin() + n, 0.0f);
        }
        for (auto& v : voices)
            if (v.active) v.render (busL[(size_t) v.bus].data(), busR[(size_t) v.bus].data(), n);

        effects.process (n, busL[0].data(), busR[0].data(), busL[1].data(), busR[1].data(),
                         busL[2].data(), busR[2].data(), outL + done, outR + done);
    }
    buffer.applyGain (start, num, masterParam->load() * d70::cal::kOutputGain);
    for (int ch = 0; ch < 2; ++ch)
    {
        float* d = buffer.getWritePointer (ch) + start;
        for (int i = 0; i < num; ++i) d[i] = d70::cal::softLimit (d[i]);
    }
}

void D70Processor::handleMidi (const juce::MidiMessage& m)
{
    const int ch = juce::jlimit (1, 16, m.getChannel()) - 1;

    if (m.isNoteOn())                   noteOn (ch, m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())             noteOff (ch, m.getNoteNumber(), m.getFloatVelocity() > 0.0f ? m.getFloatVelocity() : 0.5f);
    else if (m.isPitchWheel())
    {
        const float b = juce::jlimit (-1.0f, 1.0f, (m.getPitchWheelValue() - 8192) / 8192.0f);
        ctrl[(size_t) ch][d70::kCtrlBender] = b;
        for (auto& v : voices) if (v.active && v.channel == ch) v.setBend (b);
    }
    else if (m.isChannelPressure())
        ctrl[(size_t) ch][d70::kCtrlAftertouch] = m.getChannelPressureValue() / 127.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        const float v = m.getControllerValue() / 127.0f;
        auto& c = ctrl[(size_t) ch];
        if (cc == 1)       c[d70::kCtrlModWheel] = v;
        else if (cc == 4)  c[d70::kCtrlPedal1] = v;
        else if (cc == 11) c[d70::kCtrlPedal2] = v;
        else if (cc == 7)  c[d70::kCtrlVolume] = v;
        else if (cc == 64)
        {
            sustainDown = m.getControllerValue() >= 64;
            if (! sustainDown)
                for (auto& vc : voices)
                    if (vc.active && vc.pedalHeld) { vc.pedalHeld = false; vc.noteOff(); }
        }
        else if (cc == 121)                                      // reset all controllers
        {
            c.fill (0.0f);
            c[d70::kCtrlPedal1] = c[d70::kCtrlPedal2] = c[d70::kCtrlVolume] = 1.0f;
            for (auto& vc : voices) if (vc.active && vc.channel == ch) vc.setBend (0.0f);
        }
        else if (cc == 120)  { for (auto& vc : voices) vc.active = false; clearSolo(); }   // all sound off
        else if (cc == 123)  { for (auto& vc : voices) vc.noteOff(); clearSolo(); }        // all notes off
    }
    else if (m.isProgramChange())
        if (auto* p = apvts.getParameter ("preset"))         // program change N -> performance N+1
            p->setValueNotifyingHost (p->convertTo0to1 ((float) m.getProgramChangeNumber()));
}

// Roteamento por canal MIDI: cada parte da performance escuta o seu canal (rx channel); o rhythm part escuta o seu
// (canal 10 em todas as performances de fabrica). Canal sem parte correspondente cai na parte do teclado.
void D70Processor::noteOn (int channel, int note, float velocity)
{
    const auto& perf = current->performances[(size_t) appliedPerformance];
    bool any = false;
    for (int p = 0; p < 5; ++p)
        if (perf.parts[p].rxChannel == channel) { startPart (p, channel, note, velocity); any = true; }
    if (perf.rhythm.rxChannel == channel) { startRhythm (channel, note, velocity); any = true; }
    if (! any)
    {
        if (perf.keyboardPart >= 0 && perf.keyboardPart <= 4) startPart (perf.keyboardPart, channel, note, velocity);
        else if (perf.keyboardPart == 5)                      startRhythm (channel, note, velocity);
    }
}

void D70Processor::startRhythm (int channel, int note, float velocity)
{
    const auto& perf = current->performances[(size_t) appliedPerformance];
    const auto& rp = perf.rhythm;
    if (note < rp.zoneLower || note > rp.zoneUpper) return;

    const int slot = note - 28 - current->rhythmShift;           // tecla do setup: E1 (nota 28) = slot 0
    if (slot < 0 || slot >= (int) current->rhythmKeys.size()) return;
    const auto& key = current->rhythmKeys[(size_t) slot];
    if (key.romPreset < 0) return;
    const auto& rom = current->romPresets[(size_t) key.romPreset];

    const int sourceKey = key.sourceKey > 0 ? key.sourceKey : note;   // source key fixa escolhe o sample e o pitch
    const auto* zone = current->findZone (rom, sourceKey);
    if (zone == nullptr) return;

    if (key.mute < (int) current->rhythmKeys.size())                  // ex.: hi-hat fechado corta o aberto
        for (auto& v : voices) if (v.active && v.rhythmKey == key.mute) v.forceRelease();

    d70::Voice* target = nullptr;
    for (auto& v : voices) if (! v.active) { target = &v; break; }
    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices) if (v.age < target->age) target = &v;
    }

    int bus = (key.sec.outputAssign == 1 || key.sec.outputAssign == 2) ? key.sec.outputAssign : 0;
    if (rp.effect == 0) bus = 0;

    d70::Voice::StartParams sp;
    sp.sample = &current->samples[(size_t) zone->sample];
    sp.loop = rom.loop;
    sp.tone = &key.tone; sp.sec = &key.sec; sp.patch = &current->rhythmPatch;
    sp.note = note; sp.pitchNote = sourceKey; sp.velocity = velocity;
    sp.sampleRate = sampleRate; sp.age = ++voiceCounter;
    sp.partGain = d70::cal::levelGain (rp.outputLevel);
    sp.bus = bus; sp.channel = channel;
    sp.noSustain = key.noSustain; sp.rhythmKey = slot;
    sp.glob = &globals; sp.ctrl = ctrl[(size_t) channel].data(); sp.useVolume = true;
    target->start (sp);
    partActivity[5].store (velocity);
}

void D70Processor::startPart (int partIndex, int channel, int note, float velocity, bool retrigger)
{
    const auto& perf = current->performances[(size_t) appliedPerformance];
    const auto& part = perf.parts[partIndex];
    if (note < part.zoneLower || note > part.zoneUpper) return;

    const auto& patch = current->patches[(size_t) juce::jlimit (0, (int) current->patches.size() - 1, part.patch)];
    const int velInt = juce::roundToInt (velocity * 127.0f);

    // estado dos grupos antes de criar vozes: ha tecla segurada? (portamento "auto" e legato)
    bool anyHeld[2] = { false, false }, soloCleared[2] = { false, false }, started[2] = { false, false };
    for (auto& v : voices)
        if (v.active && ! v.released && v.part == partIndex && v.rhythmKey < 0) anyHeld[v.group] = true;
    if (retrigger) anyHeld[0] = anyHeld[1] = true;                   // retomada da nota anterior no modo solo = legato (glide)

    for (int s = 0; s < 4; ++s)
    {
        const auto& sec = patch.sections[s];
        if (sec.toneSwitch == 0) continue;

        const bool lowerGroup = s < 2;               // lower = secoes 1-2, upper = secoes 3-4
        const bool firstOfPair = (s % 2) == 0;
        const int g = lowerGroup ? 0 : 1;

        // key mode: 0 layer, 1 split, 2 zone
        if (patch.keyMode == 1)      { if (lowerGroup != (note < patch.splitPoint)) continue; }
        else if (patch.keyMode == 2) { if (note < sec.zoneLower || note > sec.zoneUpper) continue; }

        // velocity mode do grupo: 0 normal, 1 switch, 2 mix
        const auto& grp = lowerGroup ? patch.lower : patch.upper;
        float groupGain = 1.0f;
        if (grp.velocityMode == 1)
        {
            const bool high = velInt >= grp.thresholdSens;
            if (firstOfPair == high) continue;
        }
        else if (grp.velocityMode == 2)
        {
            const float m = juce::jlimit (0.0f, 1.0f, (float) (velInt - (grp.thresholdSens - 32)) / 64.0f);
            groupGain = firstOfPair ? std::cos (m * juce::MathConstants<float>::halfPi)
                                    : std::sin (m * juce::MathConstants<float>::halfPi);
        }

        const auto& tone = current->tones[(size_t) sec.tone];
        if (tone.romPreset < 0) continue;
        const auto& rom = current->romPresets[(size_t) tone.romPreset];
        const auto* zone = current->findZone (rom, note);
        if (zone == nullptr) continue;

        // modo solo: a nota nova corta as anteriores do mesmo grupo
        if (grp.keyAssign == 1 && ! soloCleared[g])
        {
            for (auto& v : voices) if (v.active && v.part == partIndex && v.group == g && v.rhythmKey < 0) v.forceRelease();
            soloCleared[g] = true;
        }

        d70::Voice* target = nullptr;
        for (auto& v : voices) if (! v.active) { target = &v; break; }
        if (target == nullptr)                       // rouba a voz mais antiga
        {
            target = &voices[0];
            for (auto& v : voices) if (v.age < target->age) target = &v;
        }

        // output assign da secao: 0 dry, 1 reverb, 2 chorus, 3 direct; parte com efeito desligado vai seca
        int bus = (sec.outputAssign == 1 || sec.outputAssign == 2) ? sec.outputAssign : 0;
        if (part.effect == 0) bus = 0;

        // bender: destino 0 off, 1 low, 2 up, 3 both
        const bool bendOn = part.benderDest == 3 || (part.benderDest == 1 && lowerGroup) || (part.benderDest == 2 && ! lowerGroup);

        d70::Voice::StartParams sp;
        sp.sample = &current->samples[(size_t) zone->sample];
        sp.loop = rom.loop;
        sp.tone = &tone; sp.sec = &sec; sp.patch = &patch;
        sp.note = note; sp.velocity = velocity; sp.groupGain = groupGain;
        sp.sampleRate = sampleRate; sp.age = ++voiceCounter;
        sp.partGain = d70::cal::levelGain (part.outputLevel);
        sp.bus = bus; sp.channel = channel; sp.part = partIndex; sp.group = g;
        sp.bendEnabled = bendOn;
        sp.bendUp = (float) part.benderUp;
        sp.bendDown = (float) (48 - part.benderDown);   // raw 0..48 => -48..0 semitons (magnitude)
        sp.bendValue = ctrl[(size_t) channel][d70::kCtrlBender];
        sp.glob = &globals; sp.ctrl = ctrl[(size_t) channel].data(); sp.useVolume = part.midiVolumeRx != 0;

        // controladores desta parte e grupo: bender-2, aftertouch 1/2, modulation 1/2 e pedais C1/EXP
        auto addRoute = [&] (const d70::CtlRoute& r, int src, bool invert)
        {
            const bool destOk = r.dest == 3 || (r.dest == 1 && lowerGroup) || (r.dest == 2 && ! lowerGroup);
            if (r.value <= 0 || ! destOk || r.func < 0 || r.func > 5 || sp.numRoutes >= d70::Voice::kMaxRoutes) return;
            auto& rt = sp.routes[sp.numRoutes++];
            rt.src = src; rt.func = r.func; rt.amount = (float) r.value / 127.0f; rt.invert = invert;
        };
        addRoute (part.bender2, d70::kCtrlBender, false);
        addRoute (part.atouch1, d70::kCtrlAftertouch, false); addRoute (part.atouch2, d70::kCtrlAftertouch, false);
        addRoute (part.mod1, d70::kCtrlModWheel, false);      addRoute (part.mod2, d70::kCtrlModWheel, false);
        addRoute (perf.exp1, d70::kCtrlPedal1, true);         addRoute (perf.exp2, d70::kCtrlPedal2, true);

        // portamento: "normal" sempre; "auto" so com tecla segurada (legato)
        const int last = lastNote[(size_t) partIndex][(size_t) g];
        if (grp.portaSw != 0 && last >= 0 && (grp.portaMode == 0 || anyHeld[g]) && last != note)
        {
            sp.glideSemis = (float) (last - note);
            sp.glideSeconds = (float) d70::cal::portaSeconds (grp.portaTime);
        }

        target->start (sp);
        started[g] = true;
    }

    const bool soloGroup[2] = { patch.lower.keyAssign == 1, patch.upper.keyAssign == 1 };
    for (int g = 0; g < 2; ++g)
        if (started[g])
        {
            lastNote[(size_t) partIndex][(size_t) g] = note;
            if (soloGroup[g] && ! retrigger) soloPush (partIndex, g, note, channel, velocity);
        }
    if (started[0] || started[1]) partActivity[(size_t) partIndex].store (velocity);
}

void D70Processor::clearSolo()
{
    for (auto& row : soloCount) row.fill (0);
}

void D70Processor::soloPush (int part, int group, int note, int channel, float velocity)
{
    auto& st = soloStack[(size_t) part][(size_t) group];
    int& n = soloCount[(size_t) part][(size_t) group];
    if (n >= (int) st.size()) { for (int i = 1; i < n; ++i) st[(size_t) i - 1] = st[(size_t) i]; --n; }   // pilha cheia: descarta a mais antiga
    st[(size_t) n++] = { note, channel, velocity };
}

void D70Processor::noteOff (int channel, int note, float releaseVelocity)
{
    for (auto& v : voices)
        if (v.active && ! v.released && v.note == note && v.channel == channel)
        {
            if (sustainDown) v.pedalHeld = true;
            else             v.noteOff (releaseVelocity);
        }

    // modo solo: ao soltar a nota que soa, retoma a anterior que ainda esta segurada
    for (int p = 0; p < 5; ++p)
        for (int g = 0; g < 2; ++g)
        {
            auto& st = soloStack[(size_t) p][(size_t) g];
            int& n = soloCount[(size_t) p][(size_t) g];
            int idx = -1;
            for (int i = 0; i < n; ++i) if (st[(size_t) i].note == note && st[(size_t) i].channel == channel) { idx = i; break; }
            if (idx < 0) continue;
            const bool wasTop = (idx == n - 1);
            for (int i = idx; i < n - 1; ++i) st[(size_t) i] = st[(size_t) i + 1];
            --n;
            if (wasTop && n > 0 && ! sustainDown)
            {
                const HeldNote prev = st[(size_t) n - 1];
                startPart (p, prev.channel, prev.note, prev.vel, true);
            }
        }
}

// ---------------------------------------------------------------- estado
void D70Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (infoLock);
        state.setProperty ("libraryPath", libraryPath, nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void D70Processor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            const auto path = vt["libraryPath"].toString();
            juce::String known;
            { const juce::ScopedLock sl (infoLock); known = libraryPath; }
            if (path.isNotEmpty() && path != known && juce::File (path).isDirectory())
                loadLibraryAsync (juce::File (path));
        }
}

juce::AudioProcessorEditor* D70Processor::createEditor() { return new D70Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new D70Processor(); }
