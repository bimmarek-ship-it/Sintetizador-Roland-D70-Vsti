#include "PluginEditor.h"
#include <cmath>

using d70ui::accent;

D70Panel::D70Panel (D70Processor& p)
    : proc (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard),
      presetAttach (*p.apvts.getParameter ("preset"), [this] (float v) { selected = (int) std::lround (v); updateLcd(); })
{
    setLookAndFeel (&laf);
    setSize (kW, kH);

    // ---- LCD
    lcd.setBounds (28, 86, 560, 262);
    lcd.onClick = [this] { showPerformanceMenu(); };
    lcd.onWheel = [this] (int d) { setPerformance (selected + d); };
    addAndMakeVisible (lcd);

    // ---- botoes sob o LCD
    auto setupButton = [this] (juce::TextButton& b, int x, int w)
    {
        b.setBounds (x, 360, w, 30);
        addAndMakeVisible (b);
    };
    setupButton (prevButton, 28, 96);
    setupButton (nextButton, 132, 96);
    setupButton (listButton, 236, 140);
    setupButton (loadButton, 384, 116);
    setupButton (panicButton, 508, 80);
    prevButton.onClick  = [this] { setPerformance (selected - 1); };
    nextButton.onClick  = [this] { setPerformance (selected + 1); };
    listButton.onClick  = [this] { showPerformanceMenu(); };
    loadButton.onClick  = [this] { chooseLibrary(); };
    panicButton.onClick = [this] { proc.uiPanic = true; };
    panicButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff6a2f2b));

    status.setBounds (28, 396, 560, 20);
    status.setFont (d70ui::sansFont (12.0f, juce::Font::plain));
    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);

    // ---- knobs (2 linhas de 5)
    static const char* const ids[10]    = { "master", "reverb", "chorus", "tune", "time", "cutoff", "reso", "attack", "decay", "release" };
    static const char* const labels[10] = { "MASTER", "REVERB", "CHORUS", "TUNE", "TIME", "CUTOFF", "RESO", "ATTACK", "DECAY", "RELEASE" };
    for (int i = 0; i < 10; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.label = labels[i];
        k.cell = juce::Rectangle<int> (612 + (i % 5) * 80, (i / 5) == 0 ? 106 : 242, 80, 112);
        auto& s = k.slider;
        s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (s);
        k.attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], s);
        if (auto* prm = proc.apvts.getParameter (ids[i]))
            s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        s.setBounds (k.cell.getX(), k.cell.getY() + 14, k.cell.getWidth(), k.cell.getHeight() - 14);
    }

    // ---- canal MIDI do teclado/rodas da tela e medidor
    for (int c = 1; c <= 16; ++c) channelBox.addItem ("Ch " + juce::String (c), c);
    channelBox.setSelectedId (1, juce::dontSendNotification);
    channelBox.onChange = [this]
    {
        const int ch = juce::jlimit (1, 16, channelBox.getSelectedId());
        proc.uiChannel = ch;
        keyboard.setMidiChannel (ch);
    };
    channelBox.setBounds (676, 360, 90, 30);
    addAndMakeVisible (channelBox);
    meter.setBounds (812, 360, 200, 30);
    addAndMakeVisible (meter);

    // ---- transposicao em oitavas (parte melodica; o rhythm nao muda)
    octDown.setBounds (612, 394, 34, 24); octUp.setBounds (774, 394, 34, 24); octLabel.setBounds (650, 394, 120, 24);
    octDown.onClick = [this] { shiftOctave (-1); };
    octUp.onClick   = [this] { shiftOctave (+1); };
    octLabel.setJustificationType (juce::Justification::centred);
    octLabel.setFont (d70ui::sansFont (12.0f));
    addAndMakeVisible (octDown); addAndMakeVisible (octUp); addAndMakeVisible (octLabel);

    // ---- rodas
    pitchWheel.setBounds (36, 440, 44, 168);
    modWheel.setBounds (96, 440, 44, 168);
    pitchWheel.onValue = [this] (float v) { proc.uiBend = v; };
    modWheel.onValue   = [this] (float v) { proc.uiMod = v; };
    addAndMakeVisible (pitchWheel);
    addAndMakeVisible (modWheel);

    // ---- teclado (36 teclas brancas de 24 px = 864 px: C2 a C7)
    keyboard.setKeyWidth (24.0f);
    keyboard.setAvailableRange (36, 96);
    keyboard.setLowestVisibleKey (36);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setVelocity (0.8f, true);
    keyboard.setMidiChannel (1);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xfff2f4f5));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff15171a));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff9aa1a8));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, accent().withAlpha (0.7f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, accent().withAlpha (0.25f));
    keyboard.setBounds (156, 480, 864, 130);
    addAndMakeVisible (keyboard);

    names = proc.getPresetNames();
    presetAttach.sendInitialUpdate();
    updateLcd();
    startTimerHz (30);
}

D70Panel::~D70Panel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void D70Panel::paint (juce::Graphics& g)
{
    // chassi
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff2a2d34), 0.0f, juce::Colour (0xff131519), (float) kH));
    g.fillAll();
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine (1, 0.0f, (float) kW);
    for (auto pt : { juce::Point<float> (14, 14), juce::Point<float> ((float) kW - 14, 14), juce::Point<float> (14, (float) kH - 14),
                     juce::Point<float> ((float) kW - 14, (float) kH - 14) })
    {
        g.setColour (juce::Colour (0xff0c0d0f)); g.fillEllipse (pt.x - 5.0f, pt.y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colour (0xff5a606a)); g.fillEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f);
        g.setColour (juce::Colour (0xff1a1c20)); g.drawLine (pt.x - 2.5f, pt.y + 1.0f, pt.x + 2.5f, pt.y - 1.0f, 1.2f);
    }

    // titulo
    g.setColour (juce::Colour (0xfff1f4f6));
    g.setFont (d70ui::sansFont (36.0f, juce::Font::bold | juce::Font::italic));
    g.drawText ("D-70 CLONE", 28, 8, 420, 44, juce::Justification::centredLeft, false);
    g.setColour (accent());
    g.setFont (d70ui::sansFont (12.0f));
    g.drawText ("SUPER LA SYNTHESIZER  -  64 PERFORMANCES  -  RHYTHM PART", 30, 54, 520, 18, juce::Justification::centredLeft, false);
    g.setColour (juce::Colour (0xff7e8791));
    g.drawText ("PCM + TVF / TVA  -  CHORUS / REVERB", 612, 54, 400, 18, juce::Justification::centredRight, false);
    g.setColour (accent().withAlpha (0.5f));
    g.fillRect (28, 76, 984, 1);

    // sombra do LCD e painel dos knobs
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (22.0f, 82.0f, 572.0f, 274.0f, 12.0f);
    g.setColour (juce::Colour (0xff1a1c21));
    g.fillRoundedRectangle (604.0f, 84.0f, 416.0f, 272.0f, 8.0f);
    g.setColour (juce::Colour (0xff0a0b0d));
    g.drawRoundedRectangle (604.0f, 84.0f, 416.0f, 272.0f, 8.0f, 1.0f);

    auto section = [&] (const juce::String& text, int y)
    {
        g.setColour (accent());
        g.setFont (d70ui::sansFont (11.0f));
        g.drawText (text, 618, y, 200, 14, juce::Justification::centredLeft, false);
        g.setColour (juce::Colour (0xff2e3239));
        g.fillRect (790, y + 7, 218, 1);
    };
    section ("OUTPUT / EFFECTS / TIME", 90);
    section ("TONE SHAPING / ENVELOPE", 226);

    g.setFont (d70ui::sansFont (11.0f));
    for (auto& k : knobs)
    {
        g.setColour (juce::Colour (0xffc7cdd3));
        g.drawText (k.label, k.cell.getX(), k.cell.getY(), k.cell.getWidth(), 14, juce::Justification::centred, false);
    }

    // rotulos da faixa inferior
    g.setColour (juce::Colour (0xffc7cdd3));
    g.drawText ("KBD CH", 612, 360, 60, 30, juce::Justification::centredLeft, false);
    g.drawText ("OUT", 772, 360, 36, 30, juce::Justification::centredRight, false);
    g.drawText ("PITCH", 28, 612, 60, 16, juce::Justification::centred, false);
    g.drawText ("MOD", 88, 612, 60, 16, juce::Justification::centred, false);

    // moldura do teclado
    g.setColour (juce::Colour (0xff08090b));
    g.fillRoundedRectangle (150.0f, 474.0f, 876.0f, 142.0f, 6.0f);
}

void D70Panel::updateLcd()
{
    const bool ready = names.size() > 0;
    const int idx = juce::jlimit (0, juce::jmax (0, names.size() - 1), selected);
    juce::StringArray lines;
    juce::String header, title;

    if (ready)
    {
        header = "PERFORMANCE  " + juce::String (idx + 1).paddedLeft ('0', 2) + " / " + juce::String (names.size());
        title = names[idx].substring (3);
        lines = proc.getPerformanceLines (idx);
    }
    else
    {
        header = "D-70 CLONE";
        title = "No library";
        lines.add ("Biblioteca nao carregada.");
        lines.add ("");
        lines.add ("Clique em LOAD LIBRARY e escolha");
        lines.add ("a pasta d70_extract (com os");
        lines.add ("arquivos d70_map.json e wavs/).");
        lines.add ("");
        lines.add ("Ou copie a pasta para:");
        lines.add ("%APPDATA%\\D70Clone\\library");
    }
    lcd.setContent (header, title, lines, activity, ready);
}

void D70Panel::timerCallback()
{
    const int rev = proc.getLibraryRevision();
    if (rev != shownRevision)
    {
        shownRevision = rev;
        names = proc.getPresetNames();
    }
    for (size_t i = 0; i < activity.size(); ++i)
        activity[i] = std::max (activity[i] * 0.88f, proc.partActivity[i].exchange (0.0f));

    meter.setLevels (proc.peakL.load(), proc.peakR.load());
    status.setText (proc.getStatus(), juce::dontSendNotification);
    { const int o = currentOctave(); octLabel.setText ("OCTAVE  " + juce::String (o > 0 ? "+" : "") + juce::String (o), juce::dontSendNotification); }
    updateLcd();
}

void D70Panel::setPerformance (int index)
{
    const int count = names.size() > 0 ? names.size() : 64;
    const int wrapped = ((index % count) + count) % count;          // anda em circulo
    if (auto* p = proc.apvts.getParameter ("preset"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) wrapped));
        p->endChangeGesture();
    }
}

int D70Panel::currentOctave() const
{
    if (auto* p = proc.apvts.getParameter ("octave")) return (int) std::lround (p->convertFrom0to1 (p->getValue()));
    return 0;
}

void D70Panel::shiftOctave (int delta)
{
    if (auto* p = proc.apvts.getParameter ("octave"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) juce::jlimit (-2, 2, currentOctave() + delta)));
        p->endChangeGesture();
    }
}

void D70Panel::showPerformanceMenu()
{
    if (names.isEmpty()) return;
    juce::PopupMenu menu;
    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, i == selected);

    juce::Component::SafePointer<D70Panel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lcd).withMinimumWidth (200),
                        [safe] (int result) { if (safe != nullptr && result > 0) safe->setPerformance (result - 1); });
}

void D70Panel::chooseLibrary()
{
    chooser = std::make_unique<juce::FileChooser> ("Escolha a pasta d70_extract (com d70_map.json e wavs/)", juce::File(), "");
    juce::Component::SafePointer<D70Panel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (safe != nullptr && f.isDirectory()) safe->proc.loadLibraryAsync (f);
                          });
}

// ---------------------------------------------------------------------------------------------
D70Editor::D70Editor (D70Processor& p)
    : juce::AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, true);
    setResizeLimits (650, 400, 1560, 960);
    getConstrainer()->setFixedAspectRatio ((double) D70Panel::kW / (double) D70Panel::kH);
    setSize (D70Panel::kW, D70Panel::kH);
}

void D70Editor::resized()
{
    panel.setBounds (0, 0, D70Panel::kW, D70Panel::kH);
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) D70Panel::kW));
}
