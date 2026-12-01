#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>
#include <functional>

// Componentes visuais do painel (tudo desenhado em codigo, sem imagens).
namespace d70ui
{
// JUCE 8 usa FontOptions; JUCE 7 usa os construtores antigos de Font (o CMake fixa o JUCE 8.0.4; este desvio permite testar o 7.x)
#if JUCE_MAJOR_VERSION >= 8
inline juce::Font monoFont (float h, bool bold = true)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font sansFont (float h, int style = juce::Font::bold) { return juce::Font (juce::FontOptions (h, style)); }
#else
inline juce::Font monoFont (float h, bool bold = true)
{
    return juce::Font (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain);
}
inline juce::Font sansFont (float h, int style = juce::Font::bold) { return juce::Font (h, style); }
#endif

inline const juce::Colour accent()   { return juce::Colour (0xff35d6c8); }
inline const juce::Colour lcdText()  { return juce::Colour (0xffc9ffb8); }

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffd9e2e6));
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a3e47));
        setColour (juce::TextButton::textColourOffId, juce::Colour (0xffe6eaee));
        setColour (juce::TextButton::textColourOnId, juce::Colour (0xffe6eaee));
        setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff22252b));
        setColour (juce::ComboBox::textColourId, juce::Colour (0xffe6eaee));
        setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff4a4f58));
        setColour (juce::ComboBox::arrowColourId, accent());
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d2025));
        setColour (juce::PopupMenu::textColourId, juce::Colour (0xffe6eaee));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff2a8f88));
        setColour (juce::Label::textColourId, juce::Colour (0xffaab2ba));
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);

        juce::Path track, value;
        track.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, startAngle, endAngle, true);
        value.addCentredArc (c.x, c.y, r - 2.0f, r - 2.0f, 0.0f, startAngle, angle, true);
        g.setColour (juce::Colour (0xff0d0e10));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent());
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = r * 0.74f;                                  // corpo do knob
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (c.x - kr + 1.5f, c.y - kr + 3.0f, kr * 2.0f, kr * 2.0f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff565b66), c.y - kr, juce::Colour (0xff23262c), c.y + kr));
        g.fillEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f);
        g.setColour (juce::Colour (0xff0b0c0e));
        g.drawEllipse (c.x - kr, c.y - kr, kr * 2.0f, kr * 2.0f, 1.2f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.6f, -kr * 0.92f, 3.2f, kr * 0.5f, 1.2f);
        g.setColour (juce::Colour (0xfff4f7f9));
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& bg,
                               bool over, bool down) override
    {
        auto r = button.getLocalBounds().toFloat().reduced (0.5f);
        auto base = bg;
        if (down)      base = base.darker (0.35f);
        else if (over) base = base.brighter (0.12f);
        g.setGradientFill (juce::ColourGradient::vertical (base.brighter (0.18f), r.getY(), base.darker (0.22f), r.getBottom()));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawLine (r.getX() + 5.0f, r.getY() + 1.5f, r.getRight() - 5.0f, r.getY() + 1.5f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override { return sansFont ((float) buttonHeight * 0.42f); }
};

// Roda vertical (pitch bend com retorno por mola; mod wheel sem retorno).
class Wheel : public juce::Component
{
public:
    Wheel (bool springBack, bool bipolarRange) : spring (springBack), bipolar (bipolarRange) {}
    std::function<void (float)> onValue;

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff08090b));
        g.fillRoundedRectangle (b, 7.0f);
        auto w = b.reduced (5.0f, 5.0f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff4b505a), w.getY(), juce::Colour (0xff1e2127), w.getBottom()));
        g.fillRoundedRectangle (w, 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        for (float yy = w.getY() + 4.0f; yy < w.getBottom() - 2.0f; yy += 6.0f)
            g.drawLine (w.getX() + 2.0f, yy, w.getRight() - 2.0f, yy, 1.0f);

        const float pos = bipolar ? (value + 1.0f) * 0.5f : value;
        const float yy = w.getBottom() - 6.0f - pos * (w.getHeight() - 12.0f);
        g.setColour (accent());
        g.fillRoundedRectangle (w.getX() + 1.0f, yy - 3.0f, w.getWidth() - 2.0f, 6.0f, 2.0f);
        if (bipolar)
        {
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawLine (b.getX() + 2.0f, b.getCentreY(), b.getX() + 6.0f, b.getCentreY(), 1.5f);
            g.drawLine (b.getRight() - 6.0f, b.getCentreY(), b.getRight() - 2.0f, b.getCentreY(), 1.5f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { setFromY (e.position.y); }
    void mouseDrag (const juce::MouseEvent& e) override { setFromY (e.position.y); }
    void mouseUp (const juce::MouseEvent&) override { if (spring) set (0.0f); }
    void mouseDoubleClick (const juce::MouseEvent&) override { set (0.0f); }

private:
    bool spring, bipolar;
    float value = 0.0f;

    void setFromY (float y)
    {
        const float pos = juce::jlimit (0.0f, 1.0f, 1.0f - (y - 8.0f) / (float) juce::jmax (1, getHeight() - 16));
        float v = bipolar ? pos * 2.0f - 1.0f : pos;
        if (bipolar && std::abs (v) < 0.05f) v = 0.0f;         // zona morta no centro
        set (v);
    }
    void set (float v) { value = v; repaint(); if (onValue) onValue (v); }
};

// Medidor estereo em segmentos (-48 dB ... 0 dB).
class Meter : public juce::Component
{
public:
    void setLevels (float l, float r) { levelL = toUnit (l); levelR = toUnit (r); repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0a0b0d));
        g.fillRoundedRectangle (b, 4.0f);
        drawBar (g, b.reduced (4.0f).removeFromTop (b.getHeight() * 0.5f - 4.0f), levelL);
        drawBar (g, b.reduced (4.0f).removeFromBottom (b.getHeight() * 0.5f - 4.0f), levelR);
    }
private:
    float levelL = 0.0f, levelR = 0.0f;
    static float toUnit (float a) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (a, -48.0f) + 48.0f) / 48.0f); }
    static void drawBar (juce::Graphics& g, juce::Rectangle<float> r, float level)
    {
        const int segs = 24;
        const float sw = r.getWidth() / (float) segs;
        for (int i = 0; i < segs; ++i)
        {
            const float u = (float) i / (float) segs;
            const bool lit = u < level;
            const auto col = u > 0.9f ? juce::Colour (0xffff5a4e) : (u > 0.72f ? juce::Colour (0xffffd34e) : juce::Colour (0xff3be08a));
            g.setColour (lit ? col : col.withAlpha (0.12f));
            g.fillRect (r.getX() + (float) i * sw + 1.0f, r.getY(), sw - 2.0f, r.getHeight());
        }
    }
};

// LCD verde com cabecalho, titulo grande, linhas de partes/efeitos e barras de atividade.
class Lcd : public juce::Component
{
public:
    std::function<void()> onClick;
    std::function<void (int)> onWheel;

    void setContent (const juce::String& headerText, const juce::String& titleText, const juce::StringArray& bodyLines,
                     const std::array<float, 6>& act, bool libraryReady)
    {
        header = headerText; title = titleText; lines = bodyLines; activity = act; ready = libraryReady;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto bezel = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff050607));
        g.fillRoundedRectangle (bezel, 9.0f);
        auto lcd = bezel.reduced (7.0f);
        g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xff17402f), lcd.getY(), juce::Colour (0xff0d2a1f), lcd.getBottom()));
        g.fillRoundedRectangle (lcd, 5.0f);

        auto in = lcd.reduced (12.0f, 8.0f);
        const auto fg = lcdText();

        // cabecalho em video inverso
        auto bar = in.removeFromTop (24.0f);
        g.setColour (fg.withAlpha (0.9f));
        g.fillRect (bar);
        g.setColour (juce::Colour (0xff0b2218));
        g.setFont (monoFont (15.0f));
        g.drawText (header, bar.reduced (6.0f, 0.0f), juce::Justification::centredLeft, false);
        in.removeFromTop (6.0f);

        // titulo
        auto t = in.removeFromTop (40.0f);
        g.setColour (fg.withAlpha (0.18f));
        g.setFont (monoFont (30.0f));
        g.drawText (title, t.translated (1.5f, 1.5f), juce::Justification::centredLeft, true);
        g.setColour (fg);
        g.drawText (title, t, juce::Justification::centredLeft, true);
        in.removeFromTop (8.0f);

        // linhas
        g.setFont (monoFont (15.0f, false));
        const float lh = 19.5f;
        for (int i = 0; i < lines.size(); ++i)
        {
            auto row = in.removeFromTop (lh);
            const bool partRow = ready && i < 6;
            g.setColour (ready ? fg.withAlpha (i >= 6 ? 0.78f : 1.0f) : fg.withAlpha (0.9f));
            g.drawText (lines[i], row.withTrimmedRight (partRow ? 70.0f : 0.0f), juce::Justification::centredLeft, false);
            if (partRow)
            {
                const float a = juce::jlimit (0.0f, 1.0f, activity[(size_t) i]);
                auto meter = row.removeFromRight (62.0f).reduced (0.0f, 6.0f);
                g.setColour (fg.withAlpha (0.14f));
                g.fillRect (meter);
                g.setColour (fg);
                g.fillRect (meter.withWidth (meter.getWidth() * a));
            }
        }

        // linhas de varredura (efeito LCD)
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        for (float yy = lcd.getY(); yy < lcd.getBottom(); yy += 3.0f) g.drawHorizontalLine ((int) yy, lcd.getX(), lcd.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRoundedRectangle (lcd.withHeight (lcd.getHeight() * 0.45f), 5.0f);        // reflexo
    }

    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (onWheel && std::abs (w.deltaY) > 0.0f) onWheel (w.deltaY > 0.0f ? 1 : -1);
    }

private:
    juce::String header, title;
    juce::StringArray lines;
    std::array<float, 6> activity {};
    bool ready = false;
};
}
