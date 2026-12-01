#pragma once
// Stub MINIMO do JUCE, so para compilar e testar a logica (D70Library.cpp, PluginProcessor.cpp) fora do JUCE.
// NAO reproduz a API completa: serve para pegar erros nossos, nao divergencias com o JUCE real.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <sys/stat.h>
#include <vector>

#define JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(x)
#define JUCE_CALLTYPE
#define JUCE_MAJOR_VERSION 8

namespace juce
{
using juce_wchar = char; using uint8 = std::uint8_t; using int64 = long long;
template <class T> T jlimit (T lo, T hi, T v) { return v < lo ? lo : (v > hi ? hi : v); }
template <class T> T jmin (T a, T b) { return a < b ? a : b; }
template <class T> T jmax (T a, T b) { return a > b ? a : b; }
inline int roundToInt (double v) { return (int) std::lround (v); }
template <class A, class B> bool isPositiveAndBelow (A v, B u) { return v >= 0 && v < (A) u; }
template <class T> struct MathConstants { static constexpr T pi = (T) 3.14159265358979323846, halfPi = pi / 2; };

class String
{
public:
    String() = default;
    String (const char* c) : s (c ? c : "") {}
    String (const std::string& x) : s (x) {}
    String (int v) : s (std::to_string (v)) {}
    String (double v, int dp) { std::ostringstream o; o.setf (std::ios::fixed); o.precision (dp); o << v; s = o.str(); }
    bool isEmpty() const { return s.empty(); } bool isNotEmpty() const { return ! s.empty(); }
    int length() const { return (int) s.size(); }
    String paddedLeft (char c, int n) const { String r = *this; while ((int) r.s.size() < n) r.s.insert (r.s.begin(), c); return r; }
    String paddedRight (char c, int n) const { String r = *this; while ((int) r.s.size() < n) r.s.push_back (c); return r; }
    String substring (int a) const { return String (s.substr ((size_t) a)); }
    String toString() const { return *this; }
    const std::string& str() const { return s; }
    static String fromUTF8 (const char* p, int n) { return String (std::string (p, (size_t) n)); }
    bool operator== (const String& o) const { return s == o.s; } bool operator!= (const String& o) const { return s != o.s; }
    bool operator< (const String& o) const { return s < o.s; }
    String operator+ (const String& o) const { return String (s + o.s); }
    String& operator+= (const String& o) { s += o.s; return *this; }
    friend String operator+ (const char* a, const String& b) { return String (std::string (a) + b.s); }
private:
    std::string s;
};
class Identifier { public: Identifier() = default; Identifier (const char* c) : n (c) {} Identifier (const String& x) : n (x) {} String toString() const { return n; } private: String n; };
typedef const char* StringRef;

class StringArray
{
public:
    void add (const String& x) { v.push_back (x); } int size() const { return (int) v.size(); } bool isEmpty() const { return v.empty(); }
    const String& operator[] (int i) const { return v[(size_t) i]; }
private: std::vector<String> v;
};
template <class T> class Array
{
public:
    void add (const T& x) { v.push_back (x); } int size() const { return (int) v.size(); }
    const T& operator[] (int i) const { return v[(size_t) i]; }
    typename std::vector<T>::const_iterator begin() const { return v.begin(); } typename std::vector<T>::const_iterator end() const { return v.end(); }
    typename std::vector<T>::iterator begin() { return v.begin(); } typename std::vector<T>::iterator end() { return v.end(); }
private: std::vector<T> v;
};

class File
{
public:
    enum SpecialLocationType { userApplicationDataDirectory };
    File() = default; File (const String& p) : path (p) {}
    static File getSpecialLocation (SpecialLocationType) { return File ("/nonexistent_appdata"); }
    File getChildFile (const String& c) const { return File (path + "/" + c); }
    bool existsAsFile() const { std::ifstream f (path.str(), std::ios::binary); return f.good(); }
    bool isDirectory() const { struct stat st; return stat (path.str().c_str(), &st) == 0 && S_ISDIR (st.st_mode); }
    String getFileName() const { auto p = path.str(); auto i = p.find_last_of ('/'); return String (i == std::string::npos ? p : p.substr (i + 1)); }
    String getFullPathName() const { return path; }
private: String path;
};

class var;
class DynamicObject;
class var
{
public:
    enum Kind { Void, Number, Str, Arr, Obj };
    var() = default; var (double d) : kind (Number), num (d) {} var (int i) : kind (Number), num (i) {} var (const String& s) : kind (Str), str (s) {}
    var operator[] (const char* key) const;
    operator int() const { return (int) num; } operator double() const { return num; }
    String toString() const { return kind == Str ? str : (kind == Number ? String (std::to_string ((long long) num)) : String()); }
    Array<var>* getArray() const { return kind == Arr ? arr.get() : nullptr; }
    DynamicObject* getDynamicObject() const { return kind == Obj ? obj.get() : nullptr; }
    Kind kind = Void; double num = 0; String str; std::shared_ptr<Array<var>> arr; std::shared_ptr<DynamicObject> obj;
};
struct NamedValue { Identifier name; var value; };
class NamedValueSet
{
public:
    int size() const { return (int) items.size(); }
    std::vector<NamedValue>::const_iterator begin() const { return items.begin(); } std::vector<NamedValue>::const_iterator end() const { return items.end(); }
    std::vector<NamedValue> items;
};
class DynamicObject { public: const NamedValueSet& getProperties() const { return props; } NamedValueSet props; };
inline var var::operator[] (const char* key) const
{
    if (kind != Obj) return var();
    for (auto& nv : obj->props.items) if (nv.name.toString() == String (key)) return nv.value;
    return var();
}

struct JSON
{
    static var parse (const String& text) { const std::string& t = text.str(); size_t i = 0; return value (t, i); }
    static var parse (const File& f) { std::ifstream in (f.getFullPathName().str(), std::ios::binary); std::stringstream ss; ss << in.rdbuf(); return parse (String (ss.str())); }
private:
    static void ws (const std::string& t, size_t& i) { while (i < t.size() && (t[i] == ' ' || t[i] == '\n' || t[i] == '\r' || t[i] == '\t')) ++i; }
    static std::string strLit (const std::string& t, size_t& i)
    {
        std::string out; ++i;
        while (i < t.size() && t[i] != '"')
        {
            if (t[i] == '\\') { ++i; char c = t[i]; out.push_back (c == 'n' ? '\n' : (c == 't' ? '\t' : c)); }
            else out.push_back (t[i]);
            ++i;
        }
        ++i; return out;
    }
    static var value (const std::string& t, size_t& i)
    {
        ws (t, i);
        if (t[i] == '{')
        {
            var v; v.kind = var::Obj; v.obj = std::make_shared<DynamicObject>(); ++i; ws (t, i);
            while (t[i] != '}') { ws (t, i); auto k = strLit (t, i); ws (t, i); ++i; auto val = value (t, i); v.obj->props.items.push_back ({ Identifier (String (k)), val }); ws (t, i); if (t[i] == ',') ++i; ws (t, i); }
            ++i; return v;
        }
        if (t[i] == '[')
        {
            var v; v.kind = var::Arr; v.arr = std::make_shared<Array<var>>(); ++i; ws (t, i);
            while (t[i] != ']') { v.arr->add (value (t, i)); ws (t, i); if (t[i] == ',') ++i; ws (t, i); }
            ++i; return v;
        }
        if (t[i] == '"') return var (String (strLit (t, i)));
        if (t.compare (i, 4, "true") == 0) { i += 4; return var (1); }
        if (t.compare (i, 5, "false") == 0) { i += 5; return var (0); }
        if (t.compare (i, 4, "null") == 0) { i += 4; return var(); }
        size_t j = i; while (j < t.size() && (std::isdigit ((unsigned char) t[j]) || t[j] == '-' || t[j] == '+' || t[j] == '.' || t[j] == 'e' || t[j] == 'E')) ++j;
        double d = std::stod (t.substr (i, j - i)); i = j; return var (d);
    }
};

template <class T> class AudioBuffer
{
public:
    void setSize (int ch, int n) { data.assign ((size_t) ch, std::vector<T> ((size_t) n, T (0))); }
    int getNumSamples() const { return data.empty() ? 0 : (int) data[0].size(); }
    const T* getReadPointer (int c) const { return data[(size_t) c].data(); }
    T* getWritePointer (int c) { return data[(size_t) c].data(); }
    void clear() { for (auto& c : data) std::fill (c.begin(), c.end(), T (0)); }
    void applyGain (int start, int num, T g) { for (auto& c : data) for (int i = 0; i < num; ++i) c[(size_t) (start + i)] *= g; }
    T getMagnitude (int c, int start, int n) const { T m = 0; for (int i = 0; i < n; ++i) m = std::max (m, std::abs (data[(size_t) c][(size_t) (start + i)])); return m; }
    std::vector<std::vector<T>> data;
};

class AudioFormatReader
{
public:
    double sampleRate = 44100.0; int64 lengthInSamples = 0; std::vector<float> samples;
    bool read (AudioBuffer<float>* dest, int destStart, int n, int64 readerStart, bool, bool)
    { for (int i = 0; i < n; ++i) dest->getWritePointer (0)[destStart + i] = samples[(size_t) (readerStart + i)]; return true; }
};
class AudioFormatManager
{
public:
    void registerBasicFormats() {}
    AudioFormatReader* createReaderFor (const File& f)
    {
        std::ifstream in (f.getFullPathName().str(), std::ios::binary); if (! in) return nullptr;
        std::vector<char> b ((std::istreambuf_iterator<char> (in)), std::istreambuf_iterator<char>());
        if (b.size() < 44 || std::memcmp (b.data(), "RIFF", 4) != 0) return nullptr;
        auto* r = new AudioFormatReader(); size_t p = 12;
        while (p + 8 <= b.size())
        {
            std::uint32_t sz; std::memcpy (&sz, &b[p + 4], 4);
            if (std::memcmp (&b[p], "fmt ", 4) == 0) { std::uint32_t sr; std::memcpy (&sr, &b[p + 12], 4); r->sampleRate = sr; }
            else if (std::memcmp (&b[p], "data", 4) == 0)
            {
                r->lengthInSamples = sz / 2; r->samples.resize ((size_t) r->lengthInSamples);
                for (int64 i = 0; i < r->lengthInSamples; ++i) { std::int16_t v; std::memcpy (&v, &b[p + 8 + (size_t) i * 2], 2); r->samples[(size_t) i] = v / 32768.0f; }
                break;
            }
            p += 8 + sz + (sz & 1);
        }
        return r;
    }
};

// ---- MIDI
class MidiMessage
{
public:
    MidiMessage() = default;
    static MidiMessage noteOn (int ch, int n, float vel) { MidiMessage m; m.t = 0x90; m.ch = ch; m.d1 = n; m.d2 = jlimit (0, 127, (int) std::lround (vel * 127)); return m; }
    static MidiMessage noteOff (int ch, int n) { MidiMessage m; m.t = 0x80; m.ch = ch; m.d1 = n; return m; }
    static MidiMessage pitchWheel (int ch, int pos) { MidiMessage m; m.t = 0xE0; m.ch = ch; m.d1 = pos; return m; }
    static MidiMessage controllerEvent (int ch, int cc, int v) { MidiMessage m; m.t = 0xB0; m.ch = ch; m.d1 = cc; m.d2 = v; return m; }
    static MidiMessage allNotesOff (int ch) { return controllerEvent (ch, 123, 0); }
    static MidiMessage allSoundOff (int ch) { return controllerEvent (ch, 120, 0); }
    static MidiMessage programChange (int ch, int p) { MidiMessage m; m.t = 0xC0; m.ch = ch; m.d1 = p; return m; }
    static MidiMessage channelPressureChange (int ch, int v) { MidiMessage m; m.t = 0xD0; m.ch = ch; m.d1 = v; return m; }
    bool isNoteOn() const { return t == 0x90 && d2 > 0; } bool isNoteOff() const { return t == 0x80 || (t == 0x90 && d2 == 0); }
    bool isPitchWheel() const { return t == 0xE0; } bool isChannelPressure() const { return t == 0xD0; }
    bool isController() const { return t == 0xB0; } bool isProgramChange() const { return t == 0xC0; }
    int getChannel() const { return ch; } int getNoteNumber() const { return d1; } float getFloatVelocity() const { return d2 / 127.0f; }
    int getPitchWheelValue() const { return d1; } int getChannelPressureValue() const { return d1; }
    int getControllerNumber() const { return d1; } int getControllerValue() const { return d2; } int getProgramChangeNumber() const { return d1; }
private: int t = 0, ch = 1, d1 = 0, d2 = 0;
};
struct MidiMessageMetadata { MidiMessage msg; int samplePosition; MidiMessage getMessage() const { return msg; } };
class MidiBuffer
{
public:
    void addEvent (const MidiMessage& m, int pos)
    { auto it = ev.begin(); while (it != ev.end() && it->samplePosition <= pos) ++it; ev.insert (it, { m, pos }); }
    void clear() { ev.clear(); }
    std::vector<MidiMessageMetadata>::const_iterator begin() const { return ev.begin(); } std::vector<MidiMessageMetadata>::const_iterator end() const { return ev.end(); }
    std::vector<MidiMessageMetadata> ev;
};
class MidiKeyboardState { public: void processNextMidiBuffer (MidiBuffer&, int, int, bool) {} };

// ---- concorrencia
class CriticalSection { public: std::recursive_mutex m; };
struct ScopedLock { explicit ScopedLock (const CriticalSection& c) : l (const_cast<CriticalSection&> (c).m) {} std::lock_guard<std::recursive_mutex> l; };
class SpinLock
{
public:
    struct ScopedLockType { explicit ScopedLockType (SpinLock& s) : l (s.m) {} std::lock_guard<std::mutex> l; };
    struct ScopedTryLockType { explicit ScopedTryLockType (SpinLock& s) : l (s.m, std::try_to_lock) {} bool isLocked() const { return l.owns_lock(); } std::unique_lock<std::mutex> l; };
    std::mutex m;
};
struct ScopedNoDenormals {};
class ThreadPool { public: explicit ThreadPool (int) {} void addJob (std::function<void()> f) { f(); } };   // sincrono no stub
class Timer { public: void startTimer (int) {} void startTimerHz (int) {} void stopTimer() {} virtual void timerCallback() = 0; virtual ~Timer() = default; };

// ---- parametros e processador
class UndoManager {};
struct ParameterID { ParameterID (const String& i, int v) : id (i), version (v) {} String id; int version; };
template <class T> struct NormalisableRange
{
    NormalisableRange (T s, T e, T = 0) : start (s), end (e) {}
    void setSkewForCentre (T) {}
    T start, end;
};
class AudioParameterFloatAttributes { public: AudioParameterFloatAttributes withStringFromValueFunction (std::function<String (float, int)>) { return *this; } };
class RangedAudioParameter
{
public:
    virtual ~RangedAudioParameter() = default;
    float convertTo0to1 (float v) const { return (v - lo) / (hi - lo); } float convertFrom0to1 (float n) const { return lo + n * (hi - lo); }
    float getValue() const { return convertTo0to1 (value.load()); } float getDefaultValue() const { return convertTo0to1 (def); }
    void setValueNotifyingHost (float n) { value.store (convertFrom0to1 (n)); }
    void beginChangeGesture() {} void endChangeGesture() {}
    std::atomic<float> value { 0.0f }; float lo = 0, hi = 1, def = 0; String id;
};
class AudioParameterFloat : public RangedAudioParameter
{ public: AudioParameterFloat (const ParameterID& i, const String&, NormalisableRange<float> r, float d, const AudioParameterFloatAttributes& = {}) { id = i.id; lo = r.start; hi = r.end; def = d; value = d; } };
class AudioParameterInt : public RangedAudioParameter
{ public: AudioParameterInt (const ParameterID& i, const String&, int a, int b, int d) { id = i.id; lo = (float) a; hi = (float) b; def = (float) d; value = (float) d; } };

class AudioChannelSet { public: static AudioChannelSet stereo() { AudioChannelSet s; s.n = 2; return s; } bool operator== (const AudioChannelSet& o) const { return n == o.n; } int n = 0; };
class XmlElement { public: bool hasTagName (const String&) const { return true; } };
class MemoryBlock {};
class ValueTree
{
public:
    String getType() const { return "STATE"; } void setProperty (const Identifier&, const var&, UndoManager*) {}
    std::unique_ptr<XmlElement> createXml() const { return std::make_unique<XmlElement>(); } static ValueTree fromXml (const XmlElement&) { return {}; }
    var operator[] (const Identifier&) const { return var(); }
};

// ================= GUI (so declaracoes, sem comportamento) =================
template <class T> struct Point { T x {}, y {}; Point() = default; Point (T a, T b) : x (a), y (b) {} };
template <class T> struct Rectangle
{
    T x {}, y {}, w {}, h {};
    Rectangle() = default; Rectangle (T X, T Y, T W, T H) : x (X), y (Y), w (W), h (H) {}
    T getX() const { return x; } T getY() const { return y; } T getWidth() const { return w; } T getHeight() const { return h; }
    T getRight() const { return x + w; } T getBottom() const { return y + h; } T getCentreX() const { return x + w / 2; } T getCentreY() const { return y + h / 2; }
    Point<T> getCentre() const { return { x + w / 2, y + h / 2 }; }
    Rectangle reduced (T d) const { return { x + d, y + d, w - 2 * d, h - 2 * d }; }
    Rectangle reduced (T dx, T dy) const { return { x + dx, y + dy, w - 2 * dx, h - 2 * dy }; }
    Rectangle removeFromTop (T a) { Rectangle r { x, y, w, a }; y += a; h -= a; return r; }
    Rectangle removeFromBottom (T a) { Rectangle r { x, y + h - a, w, a }; h -= a; return r; }
    Rectangle removeFromRight (T a) { Rectangle r { x + w - a, y, a, h }; w -= a; return r; }
    Rectangle removeFromLeft (T a) { Rectangle r { x, y, a, h }; x += a; w -= a; return r; }
    Rectangle withHeight (T a) const { return { x, y, w, a }; } Rectangle withWidth (T a) const { return { x, y, a, h }; }
    Rectangle withTrimmedRight (T a) const { return { x, y, w - a, h }; } Rectangle translated (T dx, T dy) const { return { x + dx, y + dy, w, h }; }
    Rectangle<float> toFloat() const { return { (float) x, (float) y, (float) w, (float) h }; }
};
struct Colour
{
    Colour() = default; Colour (std::uint32_t) {}
    Colour withAlpha (float) const { return *this; } Colour brighter (float = 0.4f) const { return *this; } Colour darker (float = 0.4f) const { return *this; }
};
namespace Colours { inline const Colour transparentBlack, black, white, lightgrey; }
struct ColourGradient { template <class C> static ColourGradient vertical (Colour, C, Colour, C) { return {}; } };
struct AffineTransform
{
    static AffineTransform rotation (float) { return {}; } static AffineTransform scale (float) { return {}; }
    AffineTransform translated (float, float) const { return *this; }
};
struct Path
{
    void addCentredArc (float, float, float, float, float, float, float, bool) {}
    void addRoundedRectangle (float, float, float, float, float) {}
};
struct PathStrokeType
{
    enum JointStyle { mitered, curved, beveled }; enum EndCapStyle { butt, square, rounded };
    PathStrokeType (float, JointStyle = mitered, EndCapStyle = butt) {}
};
struct FontOptions { FontOptions (float, int) {} FontOptions (const String&, float, int) {} };
struct Font
{
    enum FontStyleFlags { plain = 0, bold = 1, italic = 2, underlined = 4 };
    Font() = default; Font (const FontOptions&) {} Font (const String&, float, int) {} Font (float, int) {}
    static String getDefaultMonospacedFontName() { return "mono"; }
};
struct Justification
{
    Justification (int v = 0) : f (v) {} int f;
    static const Justification centred, centredLeft, centredRight;
};
inline const Justification Justification::centred (1);
inline const Justification Justification::centredLeft (2);
inline const Justification Justification::centredRight (3);
struct Decibels { static float gainToDecibels (float g, float minusInf) { return g > 0 ? 20.0f * std::log10 (g) : minusInf; } };
enum NotificationType { dontSendNotification, sendNotification };

struct Graphics
{
    void setColour (Colour) {} void setGradientFill (const ColourGradient&) {} void fillAll() {} void setFont (const Font&) {}
    void fillRoundedRectangle (Rectangle<float>, float) {} void fillRoundedRectangle (float, float, float, float, float) {}
    void drawRoundedRectangle (Rectangle<float>, float, float) {} void drawRoundedRectangle (float, float, float, float, float, float) {}
    void fillEllipse (float, float, float, float) {} void drawEllipse (float, float, float, float, float) {}
    void strokePath (const Path&, const PathStrokeType&) {} void fillPath (const Path&, const AffineTransform& = {}) {}
    void drawLine (float, float, float, float) {} void drawLine (float, float, float, float, float) {}
    void drawHorizontalLine (int, float, float) {}
    void fillRect (float, float, float, float) {} void fillRect (int, int, int, int) {} void fillRect (Rectangle<float>) {} void fillRect (Rectangle<int>) {}
    void drawText (const String&, Rectangle<float>, Justification, bool) {}
    void drawText (const String&, int, int, int, int, Justification, bool) {}
};
struct MouseEvent { Point<float> position; };
struct MouseWheelDetails { float deltaY = 0; };

class LookAndFeel { public: virtual ~LookAndFeel() = default; void setColour (int, Colour) {} };
class Component;
class Slider;
class Button;
class TextButton;
class LookAndFeel_V4 : public LookAndFeel
{
public:
    virtual void drawRotarySlider (Graphics&, int, int, int, int, float, float, float, Slider&) {}
    virtual void drawButtonBackground (Graphics&, Button&, const Colour&, bool, bool) {}
    virtual Font getTextButtonFont (TextButton&, int) { return {}; }
};

class Component
{
public:
    virtual ~Component() = default;
    template <class T> struct SafePointer { SafePointer (T* p) : ptr (p) {} bool operator!= (std::nullptr_t) const { return ptr != nullptr; } T* operator->() const { return ptr; } T* ptr; };
    void setBounds (int, int, int, int) {} void setBounds (Rectangle<int>) {}
    int getWidth() const { return 0; } int getHeight() const { return 0; }
    Rectangle<int> getLocalBounds() const { return {}; }
    void addAndMakeVisible (Component&) {} void setTransform (const AffineTransform&) {} void setSize (int, int) {} void repaint() {}
    void setLookAndFeel (LookAndFeel*) {} void setColour (int, Colour) {}
    virtual void paint (Graphics&) {} virtual void resized() {}
    virtual void mouseDown (const MouseEvent&) {} virtual void mouseDrag (const MouseEvent&) {} virtual void mouseUp (const MouseEvent&) {}
    virtual void mouseDoubleClick (const MouseEvent&) {} virtual void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) {}
};
class Button : public Component { public: std::function<void()> onClick; };
class TextButton : public Button
{
public:
    enum ColourIds { buttonColourId = 1, textColourOffId, textColourOnId };
    TextButton (const String&) {}
};
class Label : public Component
{
public:
    enum ColourIds { textColourId = 1 };
    void setText (const String&, NotificationType) {} void setFont (const Font&) {} void setJustificationType (Justification) {}
};
class ComboBox : public Component
{
public:
    enum ColourIds { backgroundColourId = 1, textColourId, outlineColourId, arrowColourId };
    void addItem (const String&, int) {} void setSelectedId (int, NotificationType) {} int getSelectedId() const { return 0; }
    std::function<void()> onChange;
};
class Slider : public Component
{
public:
    enum SliderStyle { RotaryHorizontalVerticalDrag }; enum TextEntryBoxPosition { TextBoxBelow };
    enum ColourIds { textBoxTextColourId = 1, textBoxOutlineColourId, textBoxBackgroundColourId };
    void setSliderStyle (SliderStyle) {} void setTextBoxStyle (TextEntryBoxPosition, bool, int, int) {}
    void setRotaryParameters (float, float, bool) {} void setDoubleClickReturnValue (bool, double) {}
};
class PopupMenu
{
public:
    enum ColourIds { backgroundColourId = 1, textColourId, highlightedBackgroundColourId };
    struct Options { Options withTargetComponent (Component*) const { return *this; } Options withMinimumWidth (int) const { return *this; } };
    void addItem (int, const String&, bool, bool) {}
    void showMenuAsync (const Options&, std::function<void (int)>) {}
};
class FileBrowserComponent { public: enum FileChooserFlags { openMode = 1, canSelectDirectories = 4 }; };
class FileChooser
{
public:
    FileChooser (const String&, const File&, const String&) {}
    void launchAsync (int, std::function<void (const FileChooser&)>) {}
    File getResult() const { return {}; }
};
class MidiKeyboardComponent : public Component
{
public:
    enum Orientation { horizontalKeyboard };
    enum ColourIds { whiteNoteColourId = 1, blackNoteColourId, keySeparatorLineColourId, mouseOverKeyOverlayColourId, keyDownOverlayColourId };
    MidiKeyboardComponent (MidiKeyboardState&, Orientation) {}
    void setKeyWidth (float) {} void setAvailableRange (int, int) {} void setLowestVisibleKey (int) {} void setScrollButtonsVisible (bool) {}
    void setOctaveForMiddleC (int) {} void setVelocity (float, bool) {} void setMidiChannel (int) {}
};
class ParameterAttachment
{
public:
    ParameterAttachment (RangedAudioParameter&, std::function<void (float)>, UndoManager* = nullptr) {}
    void sendInitialUpdate() {}
};

class AudioProcessor;
class AudioProcessorValueTreeState
{
public:
    struct ParameterLayout { void add (std::unique_ptr<RangedAudioParameter> p) { ps.push_back (std::move (p)); } std::vector<std::unique_ptr<RangedAudioParameter>> ps; };
    AudioProcessorValueTreeState (AudioProcessor&, UndoManager*, const Identifier&, ParameterLayout l) : layout (std::move (l)) {}
    std::atomic<float>* getRawParameterValue (const char* id) { return &find (id)->value; }
    RangedAudioParameter* getParameter (const char* id) { return find (id); }
    ValueTree copyState() { return state; } void replaceState (const ValueTree&) {}
    struct SliderAttachment { SliderAttachment (AudioProcessorValueTreeState&, const String&, Slider&) {} };
    ValueTree state;
private:
    ParameterLayout layout;
    RangedAudioParameter* find (const char* id) { for (auto& p : layout.ps) if (p->id == String (id)) return p.get(); return nullptr; }
};
struct ComponentBoundsConstrainer { void setFixedAspectRatio (double) {} };
class AudioProcessor;

class AudioProcessorEditor : public Component
{
public:
    explicit AudioProcessorEditor (AudioProcessor*) {} virtual ~AudioProcessorEditor() = default;
    void setResizable (bool, bool) {} void setResizeLimits (int, int, int, int) {} ComponentBoundsConstrainer* getConstrainer() { return &cons; }
private: ComponentBoundsConstrainer cons;
};
class AudioProcessor
{
public:
    struct BusesLayout { AudioChannelSet out; const AudioChannelSet& getMainOutputChannelSet() const { return out; } };
    struct BusesProperties { BusesProperties withOutput (const char*, AudioChannelSet, bool) const { return *this; } };
    AudioProcessor (const BusesProperties&) {}
    virtual ~AudioProcessor() = default;
    virtual void prepareToPlay (double, int) = 0; virtual void releaseResources() = 0;
    virtual bool isBusesLayoutSupported (const BusesLayout&) const { return true; }
    virtual void processBlock (AudioBuffer<float>&, MidiBuffer&) = 0;
    virtual AudioProcessorEditor* createEditor() = 0; virtual bool hasEditor() const = 0;
    virtual const String getName() const = 0; virtual bool acceptsMidi() const = 0; virtual bool producesMidi() const = 0; virtual bool isMidiEffect() const = 0;
    virtual double getTailLengthSeconds() const = 0; virtual int getNumPrograms() = 0; virtual int getCurrentProgram() = 0; virtual void setCurrentProgram (int) = 0;
    virtual const String getProgramName (int) = 0; virtual void changeProgramName (int, const String&) = 0;
    virtual void getStateInformation (MemoryBlock&) = 0; virtual void setStateInformation (const void*, int) = 0;
    static void copyXmlToBinary (const XmlElement&, MemoryBlock&) {}
    static std::unique_ptr<XmlElement> getXmlFromBinary (const void*, int) { return nullptr; }
};
}
