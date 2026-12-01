#include "D70Library.h"
#include <BinaryData.h>
#include <algorithm>
#include <map>

namespace d70
{
const Zone* Library::findZone (const RomPreset& p, int note) const
{
    for (auto& z : p.zones)
        if (note >= z.keyLo && note <= z.keyHi)
            return &z;
    return nullptr;
}

static int I (const juce::var& v, const char* key) { return (int) v[key]; }

std::shared_ptr<const Library> Library::load (const juce::File& folder, juce::String& error)
{
    auto mapFile = folder.getChildFile ("d70_map.json");
    if (! mapFile.existsAsFile())
    {
        error = "d70_map.json nao encontrado em " + folder.getFullPathName();
        return nullptr;
    }

    const auto root = juce::JSON::parse (mapFile);
    auto* samplesObj = root["samples"].getDynamicObject();
    auto* presetsArr = root["presets"].getArray();
    if (samplesObj == nullptr || presetsArr == nullptr) { error = "d70_map.json invalido"; return nullptr; }

    auto lib = std::make_shared<Library>();
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    // ---- samples
    std::map<juce::String, int> sampleIndex;
    lib->samples.reserve ((size_t) samplesObj->getProperties().size());
    for (auto& nv : samplesObj->getProperties())
    {
        const auto& info = nv.value;
        auto wav = folder.getChildFile (info["file"].toString());
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (wav));
        if (reader == nullptr) { error = "Nao consegui abrir " + wav.getFileName(); return nullptr; }

        Sample s;
        const int len = (int) reader->lengthInSamples;
        s.data.setSize (1, len);
        reader->read (&s.data, 0, len, 0, true, false);
        s.sampleRate = reader->sampleRate;
        s.rootKey    = I (info, "root_key");
        s.loopStart  = I (info, "loop_start");
        s.loopEnd    = juce::jmin (I (info, "loop_end"), len);
        if (s.loopEnd - s.loopStart < 2) { s.loopStart = 0; s.loopEnd = 0; }
        sampleIndex[nv.name.toString()] = (int) lib->samples.size();
        lib->samples.push_back (std::move (s));
    }

    // ---- tones de ROM (nome -> zonas)
    std::map<juce::String, int> romIndex;
    for (auto& pv : *presetsArr)
    {
        RomPreset p;
        p.name = pv["name"].toString();
        p.loop = (pv["bank"].toString() != "I3");
        if (auto* zs = pv["zones"].getArray())
            for (auto& zv : *zs)
            {
                auto it = sampleIndex.find (zv["sample"].toString());
                if (it == sampleIndex.end()) continue;
                Zone z; z.keyLo = I (zv, "key_lo"); z.keyHi = I (zv, "key_hi"); z.sample = it->second;
                p.zones.push_back (z);
            }
        romIndex[p.name] = (int) lib->romPresets.size();
        lib->romPresets.push_back (std::move (p));
    }

    // ---- parametros decodificados (embutidos, ou arquivo ao lado como override)
    juce::var decoded;
    auto overrideFile = folder.getChildFile ("d70_syx_decoded.json");
    if (overrideFile.existsAsFile()) decoded = juce::JSON::parse (overrideFile);
    else decoded = juce::JSON::parse (juce::String::fromUTF8 (BinaryData::d70_syx_decoded_json,
                                                              BinaryData::d70_syx_decoded_jsonSize));
    auto* tonesArr = decoded["tones"].getArray();
    auto* patchesArr = decoded["patches"].getArray();
    auto* perfsArr = decoded["performances"].getArray();
    auto* rhythmArr = decoded["rhythm_setup"]["keys"].getArray();
    if (rhythmArr == nullptr || rhythmArr->size() != 76) { error = "rhythm setup invalido"; return nullptr; }
    if (tonesArr == nullptr || patchesArr == nullptr || perfsArr == nullptr
        || tonesArr->size() != 128 || patchesArr->size() != 128 || perfsArr->size() != 64)
    { error = "dados de tones/patches invalidos"; return nullptr; }

    for (auto& tv : *tonesArr)
    {
        Tone t;
        t.name = tv["name"].toString();
        auto it = romIndex.find (tv["rom_preset"].toString());
        t.romPreset = it != romIndex.end() ? it->second : -1;
#define F(field, key) t.field = I (tv, key)
        F(dlmSwitch,"dlm_sw"); F(dlmMode,"dlm_mode"); F(dlmStart,"dlm_start"); F(dlmLoop,"dlm_loop");
        F(pitchCoarse,"pitch_coarse"); F(pitchFine,"pitch_fine"); F(pitchKeyFollow,"pitch_keyfollow"); F(pitchEnvTimeKF,"pitch_env_time_kf");
        F(pitchATime,"pitch_a_time"); F(pitchADepth,"pitch_a_depth"); F(pitchRTime,"pitch_r_time"); F(pitchRDepth,"pitch_r_depth");
        F(tvfMode,"tvf_mode"); F(tvfCutoff,"tvf_cutoff"); F(tvfResonance,"tvf_resonance"); F(tvfVelCurve,"tvf_vel_curve");
        F(tvfCutoffKF,"tvf_cutoff_keyfollow"); F(tvfEnvDepth,"tvf_env_depth"); F(tvfEnvDepthVelo,"tvf_env_depth_velo");
        F(tvfEnvTimeKF,"tvf_env_time_kf"); F(tvfEnvTimeVel,"tvf_env_time_vel"); F(tvfEnvTimeRelVel,"tvf_env_time_rel_vel");
        F(tvfAttackTime,"tvf_attack_time"); F(tvfAttackLevel,"tvf_attack_level"); F(tvfDecay1Time,"tvf_decay1_time");
        F(tvfDecayBP,"tvf_decay_bp"); F(tvfDecay2Time,"tvf_decay2_time"); F(tvfSustainLevel,"tvf_sustain_level"); F(tvfReleaseTime,"tvf_release_time");
        F(tvaLevel,"tva_level"); F(tvaVelCurve,"tva_vel_curve"); F(tvaVelSens,"tva_vel_sens"); F(tvaEnvTimeKF,"tva_env_time_kf");
        F(tvaEnvTimeOnVel,"tva_env_time_on_vel"); F(tvaEnvTimeRelVel,"tva_env_time_rel_vel");
        F(tvaAttackTime,"tva_attack_time"); F(tvaAttackLevel,"tva_attack_level"); F(tvaDecay1Time,"tva_decay1_time");
        F(tvaDecayBP,"tva_decay_bp"); F(tvaDecay2Time,"tva_decay2_time"); F(tvaSustainLevel,"tva_sustain_level"); F(tvaReleaseTime,"tva_release_time");
        F(lfoWaveform,"lfo_waveform"); F(lfoRate,"lfo_rate"); F(lfoDelay,"lfo_delay"); F(lfoRise,"lfo_rise"); F(lfoOffset,"lfo_offset");
        F(lfoPitchDepth,"lfo_pitch_depth"); F(lfoTvfDepth,"lfo_tvf_depth"); F(lfoTvaDepth,"lfo_tva_depth");
#undef F
        lib->tones.push_back (std::move (t));
    }

    for (auto& pv : *patchesArr)
    {
        Patch p;
        p.name = pv["name"].toString();
        p.level = I (pv, "level"); p.velocityCurve = I (pv, "velocity_curve"); p.velocitySens = I (pv, "velocity_sens");
        p.keyMode = I (pv, "key_mode"); p.splitPoint = I (pv, "split_point");
        p.lower.velocityMode = I (pv["lower"], "velocity_mode"); p.lower.thresholdSens = I (pv["lower"], "threshold_sens");
        p.upper.velocityMode = I (pv["upper"], "velocity_mode"); p.upper.thresholdSens = I (pv["upper"], "threshold_sens");
        for (auto* g : { &p.lower, &p.upper })
        {
            const auto& gv = pv[g == &p.lower ? "lower" : "upper"];
            g->keyAssign = I (gv, "key_assign"); g->soloLegato = I (gv, "solo_legato"); g->portaSw = I (gv, "portamento_sw");
            g->portaMode = I (gv, "portamento_mode"); g->portaTime = I (gv, "portamento_time");
        }
        if (auto* secs = pv["sections"].getArray())
            for (int s = 0; s < 4 && s < secs->size(); ++s)
            {
                const auto& sv = (*secs)[s]; auto& d = p.sections[s];
                d.tone = juce::jlimit (0, 127, I (sv, "tone_select")); d.level = I (sv, "level"); d.keyShift = I (sv, "key_shift");
                d.fineTune = I (sv, "fine_tune"); d.cutoff = I (sv, "cutoff"); d.resonance = I (sv, "resonance");
                d.attackTime = I (sv, "attack_time"); d.releaseTime = I (sv, "release_time"); d.outputAssign = I (sv, "output_assign");
                d.pan = I (sv, "pan"); d.toneSwitch = I (sv, "tone_switch"); d.zoneLower = I (sv, "zone_lower"); d.zoneUpper = I (sv, "zone_upper");
            }
        lib->patches.push_back (std::move (p));
    }

    for (auto& pv : *perfsArr)
    {
        Performance p;
        p.name = pv["name"].toString();
        p.keyboardPart = I (pv, "keyboard_part");
        if (auto* parts = pv["parts"].getArray())
            for (int n = 0; n < 5 && n < parts->size(); ++n)
            {
                const auto& qv = (*parts)[n]; auto& d = p.parts[n];
                d.rxChannel = I (qv, "rx_channel"); d.patch = juce::jlimit (0, 127, I (qv, "patch_select"));
                d.outputLevel = I (qv, "output_level"); d.zoneLower = I (qv, "zone_lower"); d.zoneUpper = I (qv, "zone_upper");
                auto R = [&] (CtlRoute& r, const char* f, const char* de, const char* va) { r.func = I (qv, f); r.dest = I (qv, de); r.value = I (qv, va); };
                R (d.bender2, "bender2_func", "bender2_dest", "bender2_value"); R (d.atouch1, "atouch1_func", "atouch1_dest", "atouch1_value");
                R (d.atouch2, "atouch2_func", "atouch2_dest", "atouch2_value"); R (d.mod1, "mod1_func", "mod1_dest", "mod1_value");
                R (d.mod2, "mod2_func", "mod2_dest", "mod2_value");
                d.hold1Dest = I (qv, "hold1_dest"); d.midiVolumeRx = I (qv, "midi_volume_rx");
                d.effect = I (qv, "effect"); d.benderDest = I (qv, "bender_dest"); d.benderUp = I (qv, "bender_up"); d.benderDown = I (qv, "bender_down");
            }
        {
            const auto& rv = pv["rhythm"];
            p.rhythm.rxChannel = I (rv, "rx_channel"); p.rhythm.outputLevel = I (rv, "output_level");
            p.rhythm.zoneLower = I (rv, "zone_lower"); p.rhythm.zoneUpper = I (rv, "zone_upper"); p.rhythm.effect = I (rv, "effect");
        }
        {
            const auto& pd = pv["pedals"];
            p.exp1.func = I (pd, "exp1_func"); p.exp1.dest = I (pd, "exp1_dest"); p.exp1.value = I (pd, "exp1_value");
            p.exp2.func = I (pd, "exp2_func"); p.exp2.dest = I (pd, "exp2_dest"); p.exp2.value = I (pd, "exp2_value");
        }
        const auto& fv = pv["effects"]; auto& f = p.fx;
        f.reverbType = I (fv, "reverb_type"); f.reverbDelayTime = I (fv, "reverb_delay_time"); f.reverbLevel = I (fv, "reverb_level");
        f.reverbFeedback = I (fv, "reverb_feedback"); f.chorusType = I (fv, "chorus_type"); f.chorusOutputMode = I (fv, "chorus_output_mode");
        f.chorusLevel = I (fv, "chorus_level"); f.chorusDelayTime = I (fv, "chorus_delay_time"); f.chorusRate = I (fv, "chorus_rate");
        f.chorusDepth = I (fv, "chorus_depth"); f.chorusFeedback = I (fv, "chorus_feedback");
        lib->performances.push_back (std::move (p));
    }

    // ---- rhythm setup
    lib->rhythmShift = I (decoded["rhythm_setup"], "shift_raw") - 28;
    for (auto& kv : *rhythmArr)
    {
        RhythmKey k;
        auto it = romIndex.find (kv["rom_preset"].toString());
        k.romPreset = it != romIndex.end() ? it->second : -1;
        k.sourceKey = I (kv, "source_key"); k.mute = I (kv, "mute"); k.noSustain = I (kv, "envelope_mode") == 1;
        k.sec.pan = I (kv, "pan"); k.sec.outputAssign = I (kv, "output_assign"); k.sec.toneSwitch = 1;
        auto& t = k.tone;
        t.name = kv["rom_preset"].toString();
        t.pitchCoarse = 48 + (I (kv, "pitch_coarse") - 12);          // cru 0..24 (centro 12) -> escala do tone (centro 48)
        t.pitchFine = I (kv, "pitch_fine"); t.pitchATime = I (kv, "pitch_a_time"); t.pitchADepth = I (kv, "pitch_a_depth");
        t.pitchKeyFollow = 12;                                       // +100%: a nota e escolhida pela source key
        t.tvfMode = I (kv, "tvf_mode"); t.tvfCutoff = I (kv, "tvf_cutoff"); t.tvfResonance = I (kv, "tvf_resonance");
        t.tvfVelCurve = I (kv, "tvf_vel_curve"); t.tvfEnvDepth = I (kv, "tvf_env_depth"); t.tvfEnvDepthVelo = I (kv, "tvf_env_depth_velo");
        t.tvfAttackTime = I (kv, "tvf_attack_time"); t.tvfAttackLevel = I (kv, "tvf_attack_level"); t.tvfDecay1Time = I (kv, "tvf_decay1_time");
        t.tvfDecayBP = I (kv, "tvf_decay_bp"); t.tvfDecay2Time = I (kv, "tvf_decay2_time"); t.tvfSustainLevel = I (kv, "tvf_sustain_level");
        t.tvfReleaseTime = I (kv, "tvf_release_time");
        t.tvaLevel = I (kv, "tva_level"); t.tvaVelCurve = I (kv, "tva_vel_curve"); t.tvaVelSens = I (kv, "tva_vel_sens");
        t.tvaAttackTime = I (kv, "tva_attack_time"); t.tvaAttackLevel = I (kv, "tva_attack_level"); t.tvaDecay1Time = I (kv, "tva_decay1_time");
        t.tvaDecayBP = I (kv, "tva_decay_bp"); t.tvaDecay2Time = I (kv, "tva_decay2_time"); t.tvaSustainLevel = I (kv, "tva_sustain_level");
        t.tvaReleaseTime = I (kv, "tva_release_time");
        lib->rhythmKeys.push_back (std::move (k));
    }
    return lib;
}
}
