#pragma once
#include "PluginProcessor.h"

//==============================================================================
class MiningLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MiningLookAndFeel();
    juce::Font pixel (float h) const;
    juce::Colour accent { 0xff5ff0e4 };

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return pixel (9.0f); }
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override;
private:
    juce::Typeface::Ptr typeface;
};

//==============================================================================
struct Icons
{
    std::vector<juce::Image> textures, icons;  // 16x16 block textures, 40x40 cube icons
    juce::Image pickaxe, wall;
    static void drawCube (juce::Graphics&, const juce::Image& tex, float cx, float cy, float S);
    void build();
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (MiningProcessor&, const juce::String& id, const juce::String& label, bool small);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    MiningProcessor& proc; juce::String id, label; bool small;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Stepper : public juce::Component
{
public:
    Stepper (MiningProcessor& p, const juce::String& id, const juce::String& label) : proc (p), id (id), label (label) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    MiningProcessor& proc; juce::String id, label;
};

//==============================================================================
class Scene : public juce::Component
{
public:
    Scene (MiningProcessor& p, Icons& ic) : proc (p), icons (ic) { setOpaque (true); }
    void tick (double dt, double nowMs, float level);
    void strike();
    void presetChanged();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    std::function<void (int)> onWheel;
private:
    MiningProcessor& proc; Icons& icons;
    struct Particle { float x, y, vx, vy, l, s; juce::Colour c; };
    struct FloatText { juce::String t; float y, l; };
    struct Mote { float x, y, v, s, o; };
    std::vector<Particle> parts; std::vector<FloatText> floats; std::vector<Mote> motes;
    juce::Image face { juce::Image::ARGB, 16, 16, true };
    int stage = -1, hits = 0; float lift = 1, stick = 0, shake = 0, pop = 1, respawn = 0, glow = 0;
    double now = 0; std::vector<int> chord;
    juce::Random rnd;
    void burst (int n, float spd);
    void buildFace();
};

//==============================================================================
class PresetBrowser : public juce::Component
{
public:
    PresetBrowser (MiningProcessor&, Icons&);
    void open();
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void (int)> onSelect;
    std::function<void()> onClose;
    bool keyFromSearch (const juce::KeyPress&);
private:
    struct Row { bool header; int idx; juce::String text; juce::Rectangle<int> r; };
    class List : public juce::Component
    {
    public:
        explicit List (PresetBrowser& b) : owner (b) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        int hover = -1;
    private:
        PresetBrowser& owner;
    };
    class Search : public juce::TextEditor
    {
    public:
        explicit Search (PresetBrowser& b) : owner (b) {}
        bool keyPressed (const juce::KeyPress& k) override { return owner.keyFromSearch (k) || juce::TextEditor::keyPressed (k); }
    private:
        PresetBrowser& owner;
    };
    MiningProcessor& proc; Icons& icons;
    Search search { *this };
    juce::OwnedArray<juce::TextButton> chips;
    juce::Viewport viewport; List list { *this };
    std::vector<Row> rows; std::vector<int> visible;
    juce::String category = "ALL"; int hl = 0;
    void refilter();
    void layoutRows();
    void setHl (int k);
};

//==============================================================================
class PresetDisplay : public juce::Component
{
public:
    PresetDisplay (MiningProcessor& p, Icons& ic) : proc (p), icons (ic) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    std::function<void()> onClick;
private:
    MiningProcessor& proc; Icons& icons;
};

//==============================================================================
class MiningKeyboard : public juce::MidiKeyboardComponent
{
public:
    MiningKeyboard (juce::MidiKeyboardState& s, MiningLookAndFeel& l) : juce::MidiKeyboardComponent (s, horizontalKeyboard), lf (l) {}
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool down, bool over, juce::Colour, juce::Colour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool down, bool over, juce::Colour) override;
private:
    MiningLookAndFeel& lf;
};

//==============================================================================
class MiningPanel : public juce::Component, private juce::Timer
{
public:
    explicit MiningPanel (MiningProcessor&);
    ~MiningPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    void refreshPreset();
    void updateKeyboardRange();
    MiningProcessor& proc;
    MiningLookAndFeel lnf;
    Icons icons;
    Scene scene { proc, icons };
    PresetDisplay display { proc, icons };
    PresetBrowser browser { proc, icons };
    juce::TextButton prevBtn { juce::String::fromUTF8 ("\xe2\x97\x80") }, nextBtn { juce::String::fromUTF8 ("\xe2\x96\xb6") };
    juce::TextButton octDn { juce::String::fromUTF8 ("OCT \xe2\x88\x92") }, octUp { "OCT +" }, monoBtn { "MONO" }, stopBtn { "STOP" };
    juce::TextButton arpOnBtn { "ON" }, latchBtn { "LATCH" }, syncBtn { "HOST SYNC" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAtt, arpAtt, latchAtt, syncAtt;
    Stepper modeSt { proc, "arpMode", "MODE" }, rateSt { proc, "arpRate", "RATE" }, octSt { proc, "arpOct", "OCTAVES" };
    juce::OwnedArray<Knob> knobs;
    MiningKeyboard keyboard { proc.keyboardState, lnf };
    int shownPreset = -1, shownOct = 99, lastStrikes = 0; bool shownArp = false;
    double lastTime = 0;
    juce::Rectangle<int> gSound, gPlay, gFx;
};

//==============================================================================
// The editor scales the fixed-size panel, so it fits small laptop screens and can be resized.
class MiningEditor : public juce::AudioProcessorEditor
{
public:
    explicit MiningEditor (MiningProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
private:
    MiningProcessor& proc;
    MiningPanel panel;
};
