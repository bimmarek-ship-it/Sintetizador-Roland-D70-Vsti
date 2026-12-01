#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>      // MidiKeyboardComponent
#include "PluginProcessor.h"
#include "D70Look.h"

// Painel de tamanho fixo (1040 x 640); o editor o escala com uma transformacao para permitir redimensionar.
class D70Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1040, kH = 640;

    explicit D70Panel (D70Processor&);
    ~D70Panel() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    void updateLcd();
    void setPerformance (int index);
    void showPerformanceMenu();
    void chooseLibrary();
    void shiftOctave (int delta);
    int currentOctave() const;

    struct Knob
    {
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
        juce::String label;
        juce::Rectangle<int> cell;
    };

    D70Processor& proc;
    d70ui::LookAndFeel laf;
    d70ui::Lcd lcd;
    d70ui::Meter meter;
    d70ui::Wheel pitchWheel { true, true }, modWheel { false, false };
    juce::MidiKeyboardComponent keyboard;
    juce::TextButton prevButton { "< PREV" }, nextButton { "NEXT >" }, listButton { "PERFORMANCES" },
                     loadButton { "LOAD LIBRARY" }, panicButton { "PANIC" };
    juce::TextButton octDown { "-" }, octUp { "+" };
    juce::Label octLabel;
    juce::ComboBox channelBox;
    juce::Label status;
    std::array<Knob, 10> knobs;
    int selected = 0;
    juce::ParameterAttachment presetAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    std::array<float, 6> activity {};
    int shownRevision = -1;
    juce::StringArray names;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (D70Panel)
};

class D70Editor : public juce::AudioProcessorEditor
{
public:
    explicit D70Editor (D70Processor&);
    void resized() override;

private:
    D70Panel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (D70Editor)
};
