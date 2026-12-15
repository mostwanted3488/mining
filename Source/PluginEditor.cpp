#include "PluginEditor.h"
#if MINING_HAS_FONT
 #include "BinaryData.h"
#endif

using namespace mining;

namespace
{
constexpr int W = 960, H = 824, SCENE_Y = 90, SCENE_H = 360;
const juce::Colour panelBg (0xff17151b), rowBg (0xff121016), edge (0xff3a3542), dim (0xff8d8799), ink (0xffeae6f0), lcdBg (0xff06110f);
constexpr float CX = 410, CY = 175, SZ = 96;
const float WC = SZ * 0.866f;
constexpr float PS = 11;
const juce::Point<float> HIT { CX + 0.5f * WC, CY + 0.02f * SZ };
constexpr float AH = 0.38f, AR = 1.18f;

juce::Point<float> rot (juce::Point<float> p, float a) { return { p.x * std::cos (a) - p.y * std::sin (a), p.x * std::sin (a) + p.y * std::cos (a) }; }
const juce::Point<float> TIP { -(14.0f - 2.6f) * PS, (13.0f - 13.4f) * PS };
const juce::Point<float> HAND_HIT = HIT - rot (TIP, AH);
const juce::Point<float> HAND_REST = HAND_HIT + juce::Point<float> (55, -25);

juce::Image imageFrom (const std::array<juce::uint32, 256>& px)
{
    juce::Image img (juce::Image::ARGB, 16, 16, true);
    for (int y = 0; y < 16; ++y)
        for (int x = 0; x < 16; ++x)
            img.setPixelAt (x, y, juce::Colour (px[(size_t) (y * 16 + x)]));
    return img;
}
const Preset& presetAt (int i) { return getBank().presets[(size_t) juce::jlimit (0, (int) getBank().presets.size() - 1, i)]; }
juce::Colour glowOf (int i) { return juce::Colour (presetAt (i).glow); }
juce::String num3 (int i) { return juce::String (i + 1).paddedLeft ('0', 3); }
}

static MiningLookAndFeel& mlf (juce::Component& c)
{
    if (auto* m = dynamic_cast<MiningLookAndFeel*> (&c.getLookAndFeel())) return *m;
    static MiningLookAndFeel fallback;
    return fallback;
}

//==============================================================================
MiningLookAndFeel::MiningLookAndFeel()
{
   #if MINING_HAS_FONT
    typeface = juce::Typeface::createSystemTypefaceFor (BinaryData::PressStart2PRegular_ttf, BinaryData::PressStart2PRegular_ttfSize);
   #endif
    setColour (juce::TextEditor::textColourId, ink);
    setColour (juce::TextEditor::highlightColourId, juce::Colour (0x665ff0e4));
    setColour (juce::CaretComponent::caretColourId, ink);
    setColour (juce::TextButton::textColourOffId, ink);
}

juce::Font MiningLookAndFeel::pixel (float h) const
{
    if (typeface != nullptr) return juce::Font (juce::FontOptions (typeface).withHeight (h));
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h * 1.25f, juce::Font::bold));
}

void MiningLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2);
    const float d = juce::jmin (b.getWidth(), b.getHeight());
    auto c = b.withSizeKeepingCentre (d, d);
    g.setColour (edge); g.fillEllipse (c);
    auto inner = c.reduced (2);
    g.setColour (juce::Colours::black); g.fillEllipse (inner);
    auto body = inner.reduced (3);
    juce::ColourGradient grad (juce::Colour (0xff4a4454), body.getX() + body.getWidth() * 0.35f, body.getY() + body.getHeight() * 0.3f,
                               juce::Colour (0xff1a171e), body.getRight(), body.getBottom(), true);
    g.setGradientFill (grad); g.fillEllipse (body);
    const float ang = start + pos * (end - start), r = body.getWidth() * 0.5f;
    const auto ctr = body.getCentre();
    juce::Path p; p.addRoundedRectangle (-2.0f, -r + 1.5f, 4.0f, r * 0.66f, 1.0f);
    p.applyTransform (juce::AffineTransform::rotation (ang).translated (ctr));
    g.setColour (accent.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (3.0f));
    g.setColour (accent); g.fillPath (p);
}

void MiningLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat();
    g.setColour (edge); g.fillRect (r);
    g.setColour (juce::Colours::black); g.fillRect (r.reduced (2));
    const bool on = b.getToggleState() || down;
    g.setColour (on ? accent : juce::Colour (over ? 0xff353040 : 0xff2a2630)); g.fillRect (r.reduced (5));
}

void MiningLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    g.setFont (pixel (9.0f));
    g.setColour (b.getToggleState() || down ? juce::Colours::black : ink);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4), juce::Justification::centred, 1);
}

void MiningLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (juce::Colours::black); g.fillRect (0, 0, w, h);
}

void MiningLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    g.setColour (te.hasKeyboardFocus (true) ? accent : edge); g.drawRect (0, 0, w, h, 3);
}

void MiningLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool, bool)
{
    g.setColour (juce::Colour (0xff0d0c10)); g.fillRect (x, y, w, h);
    g.setColour (edge);
    if (vertical) g.fillRect (x + 2, thumbStart, w - 4, thumbSize); else g.fillRect (thumbStart, y + 2, thumbSize, h - 4);
}

//==============================================================================
void Icons::drawCube (juce::Graphics& g, const juce::Image& tex, float cx, float cy, float S)
{
    const float w = S * 0.866f;
    struct F { float ox, oy, ux, uy, vx, vy, sh; };
    const F faces[] = { { cx - w, cy - S / 2, w, -S / 2, w, S / 2, 0.0f },
                        { cx - w, cy - S / 2, w,  S / 2, 0, S, 0.28f },
                        { cx, cy, w, -S / 2, 0, S, 0.5f } };
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    for (auto& f : faces)
    {
        const juce::AffineTransform t (f.ux / 16.0f, f.vx / 16.0f, f.ox, f.uy / 16.0f, f.vy / 16.0f, f.oy);
        g.setOpacity (1.0f);
        g.drawImageTransformed (tex, t);
        if (f.sh > 0)
        {
            juce::Path q; q.startNewSubPath (f.ox, f.oy); q.lineTo (f.ox + f.ux, f.oy + f.uy); q.lineTo (f.ox + f.ux + f.vx, f.oy + f.uy + f.vy); q.lineTo (f.ox + f.vx, f.oy + f.vy); q.closeSubPath();
            g.setColour (juce::Colours::black.withAlpha (f.sh)); g.fillPath (q);
        }
    }
    juce::Path e;
    e.startNewSubPath (cx, cy - S); e.lineTo (cx + w, cy - S / 2); e.lineTo (cx + w, cy + S / 2); e.lineTo (cx, cy + S); e.lineTo (cx - w, cy + S / 2); e.lineTo (cx - w, cy - S / 2); e.closeSubPath();
    e.startNewSubPath (cx, cy); e.lineTo (cx, cy + S);
    e.startNewSubPath (cx, cy); e.lineTo (cx - w, cy - S / 2);
    e.startNewSubPath (cx, cy); e.lineTo (cx + w, cy - S / 2);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.strokePath (e, juce::PathStrokeType (juce::jmax (1.0f, S / 48.0f)));
}

void Icons::build()
{
    auto& b = getBank();
    for (auto& p : b.presets)
    {
        textures.push_back (imageFrom (p.texture));
        juce::Image ic (juce::Image::ARGB, 40, 40, true);
        { juce::Graphics g (ic); drawCube (g, textures.back(), 20, 20, 18); }
        icons.push_back (ic);
    }
    pickaxe = imageFrom (b.pickaxe);
    wall = juce::Image (juce::Image::RGB, W, SCENE_H, true);
    juce::Graphics g (wall);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    for (int y = 0; y < SCENE_H; y += 64)
        for (int x = 0; x < W; x += 64)
            g.drawImageTransformed (textures[0], juce::AffineTransform::scale (4.0f).translated ((float) x, (float) y));
    juce::ColourGradient gr (juce::Colour::fromFloatRGBA (20 / 255.f, 14 / 255.f, 10 / 255.f, 0.6f), 440, 200,
                             juce::Colour::fromFloatRGBA (0, 0, 0, 0.97f), 440 + 560, 200, true);
    gr.addColour (0.45, juce::Colour::fromFloatRGBA (6 / 255.f, 4 / 255.f, 6 / 255.f, 0.88f));
    g.setGradientFill (gr); g.fillRect (0, 0, W, SCENE_H);
}

//==============================================================================
Knob::Knob (MiningProcessor& p, const juce::String& i, const juce::String& l, bool s) : proc (p), id (i), label (l), small (s)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
    slider.setMouseDragSensitivity (180);
    slider.setVelocityModeParameters (0.3, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
    slider.setTooltip (label + " (drag, Shift = fine, double-click = reset)");
    addAndMakeVisible (slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, slider);
    if (auto* prm = proc.apvts.getParameter (id)) slider.setDoubleClickReturnValue (true, prm->getDefaultValue());
    slider.onValueChange = [this] { repaint(); };
}

void Knob::resized()
{
    const int d = small ? 34 : 46;
    slider.setBounds ((getWidth() - d) / 2, 0, d, d);
}

void Knob::paint (juce::Graphics& g)
{
    auto& lf = mlf (*this);
    const int d = small ? 34 : 46;
    g.setColour (dim); g.setFont (lf.pixel (7.0f));
    g.drawText (label, 0, d + (small ? 5 : 8), getWidth(), 10, juce::Justification::centred);
    g.setColour (ink);
    g.drawText (MiningProcessor::knobText (id, (float) slider.getValue()), 0, d + (small ? 18 : 22), getWidth(), 10, juce::Justification::centred);
}

void Stepper::paint (juce::Graphics& g)
{
    auto& lf = mlf (*this);
    auto r = getLocalBounds();
    g.setColour (edge); g.fillRect (r);
    g.setColour (juce::Colours::black); g.fillRect (r.reduced (2));
    g.setColour (lcdBg); g.fillRect (r.reduced (5));
    g.setColour (dim); g.setFont (lf.pixel (6.0f)); g.drawText (label, 14, 12, getWidth() - 20, 8, juce::Justification::left);
    juce::String v;
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) v = p->getCurrentChoiceName();
    g.setColour (lf.accent); g.setFont (lf.pixel (10.0f)); g.drawText (v, 14, 28, getWidth() - 20, 14, juce::Justification::left);
}

void Stepper::mouseDown (const juce::MouseEvent& e)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
    {
        const int n = p->choices.size(), d = (e.mods.isPopupMenu() || e.mods.isShiftDown()) ? -1 : 1;
        const int idx = (p->getIndex() + d + n) % n;
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) idx)); p->endChangeGesture();
        repaint();
    }
}

//==============================================================================
void Scene::presetChanged() { hits = 0; stage = -1; pop = 0; }

void Scene::buildFace()
{
    const int idx = proc.currentPreset();
    face = icons.textures[(size_t) idx].createCopy();
    const auto& crack = getBank().crack;
    if (stage > 0)
    {
        const int n = (int) std::ceil (crack.size() * stage / 10.0);
        for (int i = 0; i < n && i < (int) crack.size(); ++i)
        {
            auto c = face.getPixelAt (crack[(size_t) i][0], crack[(size_t) i][1]);
            face.setPixelAt (crack[(size_t) i][0], crack[(size_t) i][1], c.interpolatedWith (juce::Colours::black, 0.78f));
        }
    }
}

void Scene::burst (int n, float spd)
{
    const auto& cols = presetAt (proc.currentPreset()).particleColours;
    for (int i = 0; i < n; ++i)
    {
        const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, v = spd * (0.4f + rnd.nextFloat());
        parts.push_back ({ HIT.x + rnd.nextFloat() * 16 - 8, HIT.y + rnd.nextFloat() * 16 - 8, std::cos (a) * v + 2, std::sin (a) * v - 3, 1.0f,
                           3 + rnd.nextFloat() * 6, juce::Colour (cols[(size_t) rnd.nextInt ((int) cols.size())]) });
    }
    if (parts.size() > 400) parts.erase (parts.begin(), parts.begin() + (long) (parts.size() - 400));
}

void Scene::strike()
{
    lift = 0; stick = 0.07f; shake = 5;
    if (respawn > 0) return;
    const auto& p = presetAt (proc.currentPreset());
    ++hits; burst (5, 4);
    if (hits >= p.hardness)
    {
        burst (34, 7);
        floats.push_back ({ "+1 " + p.block.toUpperCase(), CY - SZ - 10, 1.0f });
        hits = 0; respawn = 0.25f; pop = 0;
    }
}

void Scene::tick (double dt, double nowMs, float level)
{
    now = nowMs;
    if (motes.empty()) for (int i = 0; i < 40; ++i) motes.push_back ({ rnd.nextFloat() * W, rnd.nextFloat() * SCENE_H, 6 + rnd.nextFloat() * 14, rnd.nextFloat() * 2 + 1, rnd.nextFloat() * 6 });
    if (respawn > 0) respawn -= (float) dt; else pop = juce::jmin (1.0f, pop + (float) dt * 6);
    if (stick > 0) { stick -= (float) dt; lift = 0; } else lift += (1 - lift) * juce::jmin (1.0f, (float) dt * 6);
    glow += (juce::jmin (1.0f, level * 4) - glow) * 0.12f;
    for (auto& m : motes)
    {
        m.y -= m.v * (float) dt * (1 + glow * 3); m.x += std::sin ((float) (nowMs / 1500.0) + m.o) * 0.3f;
        if (m.y < -5) { m.y = SCENE_H + 5; m.x = rnd.nextFloat() * W; }
    }
    for (auto& p : parts)
    {
        p.vy += 0.35f; p.x += p.vx; p.y += p.vy; p.l -= (float) dt * 1.4f;
        if (p.y > CY + SZ + 14) { p.y = CY + SZ + 14; p.vy *= -0.3f; p.vx *= 0.6f; }
    }
    parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const Particle& p) { return p.l <= 0; }), parts.end());
    for (auto& f : floats) { f.y -= (float) dt * 40; f.l -= (float) dt * 0.9f; }
    floats.erase (std::remove_if (floats.begin(), floats.end(), [] (const FloatText& f) { return f.l <= 0; }), floats.end());
    const int st = juce::jmin (9, (int) std::floor (hits / (double) presetAt (proc.currentPreset()).hardness * 10));
    if (st != stage) { stage = st; buildFace(); }
    shake *= 0.78f;
    repaint();
}

void Scene::paint (juce::Graphics& g)
{
    auto& lf = mlf (*this);
    const int idx = proc.currentPreset();
    const auto gc = glowOf (idx);
    g.setOpacity (1.0f);
    g.drawImageAt (icons.wall, 0, 0);
    {
        const float r = 220 + glow * 160;
        juce::ColourGradient gr (gc.withAlpha (0.18f + glow * 0.35f), CX, CY, gc.withAlpha (0.0f), CX + r, CY, true);
        g.setGradientFill (gr); g.fillRect (0, 0, W, SCENE_H);
    }
    g.setColour (gc.withAlpha (0.25f + glow * 0.5f));
    for (auto& m : motes) g.fillRect (m.x, m.y, m.s, m.s);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (CX - SZ * 1.05f, CY + SZ + 14 - 16, SZ * 2.1f, 32);
    if (respawn <= 0)
    {
        const float sc = 0.6f + 0.4f * (1 - std::pow (1 - pop, 3.0f));
        const float sx = (rnd.nextFloat() - 0.5f) * shake, sy = (rnd.nextFloat() - 0.5f) * shake;
        Icons::drawCube (g, face, CX + sx, CY + sy + (1 - sc) * SZ, SZ * sc);
    }
    for (auto& p : parts) { g.setColour (p.c.withAlpha (juce::jmin (1.0f, p.l * 2))); g.fillRect (p.x, p.y, p.s, p.s); }
    g.setFont (lf.pixel (13.0f));
    for (auto& f : floats)
    {
        const float a = juce::jmin (1.0f, f.l * 2);
        g.setColour (juce::Colours::black.withAlpha (a)); g.drawText (f.t, (int) CX - 300 + 2, (int) f.y - 12 + 2, 600, 16, juce::Justification::centred);
        g.setColour (juce::Colours::white.withAlpha (a)); g.drawText (f.t, (int) CX - 300, (int) f.y - 12, 600, 16, juce::Justification::centred);
    }
    if (hits > 0)
    {
        const float w = 150;
        g.setColour (juce::Colours::black); g.fillRect (CX - w / 2 - 3, CY + SZ + 34, w + 6, 12.0f);
        g.setColour (gc); g.fillRect (CX - w / 2, CY + SZ + 37, w * hits / (float) presetAt (idx).hardness, 6.0f);
    }
    // floating pickaxe: the tip lands exactly on HIT at impact
    const float idle = std::sin ((float) (now / 900.0)) * 0.03f * lift, ang = AH + (AR - AH) * lift + idle;
    const auto hand = HAND_HIT + (HAND_REST - HAND_HIT) * lift;
    const float bob = std::sin ((float) (now / 700.0)) * 6 * lift;
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImageTransformed (icons.pickaxe, juce::AffineTransform::translation (-2.6f, -13.4f).scaled (-PS, PS).rotated (ang).translated (hand.x, hand.y + bob));
    if (lift < 0.15f && respawn <= 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.6f * (1 - lift / 0.15f)));
        for (int i = 0; i < 5; ++i) { const float a = (float) i * 1.25f + (float) (now / 200.0); g.fillRect (HIT.x + std::cos (a) * 14, HIT.y + std::sin (a) * 14, 3.0f, 3.0f); }
    }
}

void Scene::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isLeftButtonDown()) return;
    const int b = 48 + (int) proc.getParamValue ("octave") * 12 + 12;
    chord = { b, b + 7, b + 14, b + 16 };
    for (int n : chord) proc.keyboardState.noteOn (1, n, 0.65f);
}

void Scene::mouseUp (const juce::MouseEvent&)
{
    for (int n : chord) proc.keyboardState.noteOff (1, n, 0.0f);
    chord.clear();
}

void Scene::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (onWheel && std::abs (w.deltaY) > 0.01f) onWheel (w.deltaY < 0 ? 1 : -1);
}

//==============================================================================
PresetBrowser::PresetBrowser (MiningProcessor& p, Icons& ic) : proc (p), icons (ic)
{
    search.setTextToShowWhenEmpty ("Search a sound, block or category...", dim);
    search.onTextChange = [this] { refilter(); };
    search.setEscapeAndReturnKeysConsumed (false);
    addAndMakeVisible (search);
    auto& bank = getBank();
    juce::StringArray keys ("ALL"); keys.addArray (bank.categoryKeys);
    for (auto& k : keys)
    {
        int count = 0;
        for (auto& pr : bank.presets) if (k == "ALL" || pr.category == k) ++count;
        auto* b = chips.add (new juce::TextButton ((k == "ALL" ? juce::String ("All") : bank.categoryName (k)) + " " + juce::String (count)));
        b->setComponentID (k);
        b->onClick = [this, k] { category = k; refilter(); search.grabKeyboardFocus(); };
        addAndMakeVisible (b);
    }
    viewport.setViewedComponent (&list, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
}

void PresetBrowser::open()
{
    refilter();
    const int cur = proc.currentPreset();
    for (int k = 0; k < (int) visible.size(); ++k) if (visible[(size_t) k] == cur) setHl (k);
    search.grabKeyboardFocus(); search.selectAll();
}

void PresetBrowser::resized()
{
    search.setBounds (10, 10, getWidth() - 20, 38);
    search.setFont (mlf (*this).pixel (11.0f));
    search.setIndents (12, 12);
    int x = 10, y = 58;
    for (auto* c : chips)
    {
        const int w = (int) mlf (*this).pixel (7.0f).getStringWidthFloat (c->getButtonText()) + 24;
        if (x + w > getWidth() - 10) { x = 10; y += 30; }
        c->setBounds (x, y, w, 26); x += w + 5;
    }
    viewport.setBounds (10, y + 52, getWidth() - 20, getHeight() - (y + 52) - 10);
    layoutRows();
}

void PresetBrowser::refilter()
{
    const auto t = search.getText().toLowerCase().trim();
    auto& bank = getBank();
    rows.clear(); visible.clear();
    juce::String lastCat;
    for (int i = 0; i < (int) bank.presets.size(); ++i)
    {
        const auto& p = bank.presets[(size_t) i];
        const juce::String key = (p.sound + " " + p.block + " " + bank.categoryName (p.category) + " " + p.category).toLowerCase();
        if (! (category == "ALL" || p.category == category)) continue;
        if (t.isNotEmpty() && ! key.contains (t)) continue;
        if (p.category != lastCat) { rows.push_back ({ true, -1, bank.categoryName (p.category), {} }); lastCat = p.category; }
        rows.push_back ({ false, i, {}, {} });
        visible.push_back (i);
    }
    for (auto* c : chips) c->setToggleState (c->getComponentID() == category, juce::dontSendNotification);
    layoutRows();
    setHl (0);
    repaint();
}

void PresetBrowser::layoutRows()
{
    const int w = juce::jmax (100, viewport.getWidth() - 12), colW = (w - 3) / 2;
    int y = 0, col = 0;
    for (auto& r : rows)
    {
        if (r.header) { if (col) { y += 57; col = 0; } r.r = { 0, y, w, 30 }; y += 32; }
        else { r.r = { col * (colW + 3), y, colW, 54 }; if (++col == 2) { col = 0; y += 57; } }
    }
    if (col) y += 57;
    list.setSize (w, juce::jmax (y, 10));
}

void PresetBrowser::setHl (int k)
{
    hl = juce::jlimit (0, juce::jmax (0, (int) visible.size() - 1), k);
    if (! visible.empty())
        for (auto& r : rows)
            if (! r.header && r.idx == visible[(size_t) hl])
            {
                auto view = viewport.getViewArea();
                if (r.r.getY() < view.getY()) viewport.setViewPosition (0, r.r.getY() - 34);
                else if (r.r.getBottom() > view.getBottom()) viewport.setViewPosition (0, r.r.getBottom() - view.getHeight());
            }
    list.repaint();
}

bool PresetBrowser::keyFromSearch (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::downKey) { setHl (hl + 2); return true; }
    if (k == juce::KeyPress::upKey)   { setHl (hl - 2); return true; }
    if (k == juce::KeyPress::rightKey && search.isEmpty()) { setHl (hl + 1); return true; }
    if (k == juce::KeyPress::leftKey && search.isEmpty())  { setHl (hl - 1); return true; }
    if (k == juce::KeyPress::returnKey) { if (! visible.empty() && onSelect) onSelect (visible[(size_t) hl]); return true; }
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

void PresetBrowser::paint (juce::Graphics& g)
{
    auto& lf = mlf (*this);
    g.setColour (edge); g.fillRect (getLocalBounds());
    g.setColour (juce::Colours::black); g.fillRect (getLocalBounds().reduced (3));
    g.setColour (juce::Colour (0xff0d0c10)); g.fillRect (getLocalBounds().reduced (6));
    g.setColour (dim); g.setFont (lf.pixel (7.0f));
    g.drawText (juce::String ((int) visible.size()) + (visible.size() == 1 ? " instrument" : " instruments"), 10, viewport.getY() - 18, 300, 10, juce::Justification::left);
}

void PresetBrowser::List::paint (juce::Graphics& g)
{
    auto& lf = mlf (owner);
    auto& bank = getBank();
    const int cur = owner.proc.currentPreset();
    const int hlIdx = owner.visible.empty() ? -1 : owner.visible[(size_t) owner.hl];
    const auto clip = g.getClipBounds();
    for (auto& r : owner.rows)
    {
        if (! r.r.intersects (clip)) continue;
        if (r.header)
        {
            g.setColour (lf.accent); g.setFont (lf.pixel (8.0f));
            g.drawText (r.text, r.r.withTrimmedLeft (2).withTrimmedTop (10), juce::Justification::topLeft);
            g.setColour (juce::Colour (0xff2b2732)); g.fillRect (r.r.getX(), r.r.getBottom() - 3, r.r.getWidth(), 2);
            continue;
        }
        const auto& p = bank.presets[(size_t) r.idx];
        g.setColour (r.idx == cur ? juce::Colour (0xff232029) : (hover == r.idx ? juce::Colour (0xff1e1b23) : juce::Colour (0xff17151b)));
        g.fillRect (r.r);
        if (r.idx == hlIdx) { g.setColour (juce::Colours::white); g.drawRect (r.r, 2); }
        g.setOpacity (1.0f);
        g.drawImageAt (owner.icons.icons[(size_t) r.idx], r.r.getX() + 5, r.r.getY() + 7);
        g.setColour (r.idx == cur ? lf.accent : ink); g.setFont (lf.pixel (8.0f));
        g.drawText (p.sound, r.r.getX() + 54, r.r.getY() + 12, r.r.getWidth() - 100, 12, juce::Justification::left, true);
        g.setColour (dim); g.setFont (lf.pixel (7.0f));
        g.drawText (p.block + juce::String::fromUTF8 (" \xc2\xb7 ") + bank.categoryName (p.category), r.r.getX() + 54, r.r.getY() + 32, r.r.getWidth() - 100, 10, juce::Justification::left, true);
        g.setColour (juce::Colour (0xff5d586a));
        g.drawText (num3 (r.idx), r.r.getRight() - 44, r.r.getY() + 22, 36, 10, juce::Justification::right);
    }
}

void PresetBrowser::List::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (auto& r : owner.rows) if (! r.header && r.r.contains (e.getPosition())) h = r.idx;
    if (h != hover) { hover = h; repaint(); }
}

void PresetBrowser::List::mouseUp (const juce::MouseEvent& e)
{
    for (auto& r : owner.rows)
        if (! r.header && r.r.contains (e.getPosition()) && owner.onSelect) { owner.onSelect (r.idx); return; }
}

//==============================================================================
void PresetDisplay::paint (juce::Graphics& g)
{
    auto& lf = mlf (*this);
    const int idx = proc.currentPreset();
    const auto& p = presetAt (idx);
    auto r = getLocalBounds();
    g.setColour (edge); g.fillRect (r);
    g.setColour (juce::Colours::black); g.fillRect (r.reduced (2));
    g.setColour (lcdBg); g.fillRect (r.reduced (5));
    g.setOpacity (1.0f);
    g.drawImageAt (icons.icons[(size_t) idx], 10, (getHeight() - 40) / 2);
    g.setColour (lf.accent); g.setFont (lf.pixel (10.0f));
    g.drawText (p.sound, 60, 14, getWidth() - 100, 14, juce::Justification::left, true);
    g.setColour (dim); g.setFont (lf.pixel (7.0f));
    g.drawText (p.block + juce::String::fromUTF8 (" \xc2\xb7 ") + num3 (idx) + " / " + juce::String ((int) getBank().presets.size()), 60, 34, getWidth() - 100, 10, juce::Justification::left, true);
    g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbe"), getWidth() - 30, 0, 20, getHeight(), juce::Justification::centred);
}

//==============================================================================
void MiningKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool down, bool over, juce::Colour, juce::Colour)
{
    auto r = area.reduced (0.5f, 0);
    if (down) g.setColour (lf.accent);
    else g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9e4ef), 0, r.getY(), juce::Colour (0xffc9c3d2), 0, r.getBottom(), false));
    g.fillRect (r);
    if (over && ! down) { g.setColour (lf.accent.withAlpha (0.25f)); g.fillRect (r); }
    g.setColour (juce::Colours::black); g.drawRect (area, 1.0f);
    if (note % 12 == 0)
    {
        g.setColour (juce::Colour (0xff6b6577)); g.setFont (lf.pixel (6.0f));
        g.drawText ("C" + juce::String (note / 12 - 1), r.withTrimmedTop (r.getHeight() - 16), juce::Justification::centred);
    }
}

void MiningKeyboard::drawBlackNote (int, juce::Graphics& g, juce::Rectangle<float> area, bool down, bool over, juce::Colour)
{
    if (down) g.setColour (lf.accent);
    else g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2833), 0, area.getY(), juce::Colour (0xff0c0b0f), 0, area.getBottom(), false));
    g.fillRect (area);
    if (over && ! down) { g.setColour (lf.accent.withAlpha (0.3f)); g.fillRect (area); }
    g.setColour (juce::Colours::black); g.drawRect (area, 1.0f);
}

//==============================================================================
MiningPanel::MiningPanel (MiningProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    icons.build();

    addAndMakeVisible (scene);
    scene.onWheel = [this] (int d) { proc.selectPreset (proc.currentPreset() + d); };
    addAndMakeVisible (display);
    display.onClick = [this] { if (browser.isVisible()) browser.setVisible (false); else { browser.setVisible (true); browser.toFront (true); browser.open(); } };
    for (auto* b : { &prevBtn, &nextBtn, &octDn, &octUp, &monoBtn, &stopBtn, &arpOnBtn, &latchBtn, &syncBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { proc.selectPreset (proc.currentPreset() - 1); };
    nextBtn.onClick = [this] { proc.selectPreset (proc.currentPreset() + 1); };
    octDn.onClick = [this] { proc.setParam ("octave", juce::jmax (-2.0f, proc.getParamValue ("octave") - 1)); };
    octUp.onClick = [this] { proc.setParam ("octave", juce::jmin (3.0f, proc.getParamValue ("octave") + 1)); };
    stopBtn.onClick = [this] { proc.requestPanic(); };
    for (auto* b : { &monoBtn, &arpOnBtn, &latchBtn, &syncBtn }) b->setClickingTogglesState (true);
    monoAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mono", monoBtn);
    arpAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "arpOn", arpOnBtn);
    latchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "arpLatch", latchBtn);
    syncAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", syncBtn);
    monoBtn.setTooltip ("Mono legato (use with GLIDE)");
    syncBtn.setTooltip ("Follow the host tempo and grid");
    for (auto* s : { &modeSt, &rateSt, &octSt }) addAndMakeVisible (s);

    const char* defs[][3] = { { "attack", "ATTACK", "" }, { "release", "RELEASE", "" }, { "cutoff", "CUTOFF", "" }, { "reso", "RESO", "" },
                              { "motion", "MOTION", "" }, { "glide", "GLIDE", "" }, { "bend", "BEND", "" }, { "velo", "VELOCITY", "" },
                              { "chorus", "CHORUS", "" }, { "delay", "DELAY", "" }, { "space", "SPACE", "" }, { "volume", "VOLUME", "" },
                              { "gate", "GATE", "s" }, { "swing", "SWING", "s" }, { "bpm", "BPM", "s" } };
    for (auto& d : defs) addAndMakeVisible (knobs.add (new Knob (proc, d[0], d[1], juce::String (d[2]) == "s")));

    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffdcd6e3));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1c1a21));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colours::black);
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, rowBg);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setBlackNoteLengthProportion (0.62f);
    keyboard.setWantsKeyboardFocus (true);
    addAndMakeVisible (keyboard);

    browser.onSelect = [this] (int i) { proc.selectPreset (i); browser.setVisible (false); keyboard.grabKeyboardFocus(); };
    browser.onClose = [this] { browser.setVisible (false); keyboard.grabKeyboardFocus(); };
    addChildComponent (browser);

    setSize (W, H);
    refreshPreset(); updateKeyboardRange();
    lastStrikes = proc.engine.strikeCount.load();
    lastTime = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

MiningPanel::~MiningPanel() { stopTimer(); setLookAndFeel (nullptr); }

void MiningPanel::refreshPreset()
{
    shownPreset = proc.currentPreset();
    lnf.accent = glowOf (shownPreset);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, lnf.accent);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, lnf.accent.withAlpha (0.25f));
    scene.presetChanged();
    repaint();
}

void MiningPanel::updateKeyboardRange()
{
    shownOct = (int) proc.getParamValue ("octave");
    const int base = 48 + shownOct * 12;
    keyboard.setAvailableRange (base, base + 24);
    keyboard.setKeyPressBaseOctave ((base + 12) / 12);
    keyboard.setKeyWidth ((float) (W - 36 - 6) / 15.0f);
    repaint();
}

void MiningPanel::timerCallback()
{
    const double t = juce::Time::getMillisecondCounterHiRes(), dt = juce::jlimit (0.0, 0.05, (t - lastTime) / 1000.0);
    lastTime = t;
    if (proc.currentPreset() != shownPreset) refreshPreset();
    if ((int) proc.getParamValue ("octave") != shownOct) updateKeyboardRange();
    const int s = proc.engine.strikeCount.load();
    if (s != lastStrikes) { const int k = juce::jmin (4, s - lastStrikes); for (int i = 0; i < k; ++i) scene.strike(); lastStrikes = s; }
    scene.tick (dt, t, proc.engine.outputLevel.load());
    modeSt.repaint(); rateSt.repaint(); octSt.repaint();
    const bool arpOn = proc.getParamValue ("arpOn") > 0.5f;
    if (arpOn != shownArp) { shownArp = arpOn; repaint (0, SCENE_Y + SCENE_H + 70, 80, 70); }
}

void MiningPanel::mouseDown (const juce::MouseEvent&)
{
    if (browser.isVisible()) browser.setVisible (false);
}

void MiningPanel::resized()
{
    scene.setBounds (0, SCENE_Y, W, SCENE_H);
    const int ry = SCENE_Y + SCENE_H + 12;
    prevBtn.setBounds (18, ry, 50, 54);
    display.setBounds (74, ry, 430, 54);
    nextBtn.setBounds (510, ry, 50, 54);
    octDn.setBounds (W - 18 - 4 * 62 - 3 * 8, ry + 5, 62, 44);
    octUp.setBounds (octDn.getRight() + 8, ry + 5, 62, 44);
    monoBtn.setBounds (octUp.getRight() + 8, ry + 5, 62, 44);
    stopBtn.setBounds (monoBtn.getRight() + 8, ry + 5, 62, 44);
    browser.setBounds (18, 26, 640, ry - 10 - 26);

    const int ay = ry + 54 + 14;  // arp strip
    arpOnBtn.setBounds (70, ay + 6, 54, 44);
    latchBtn.setBounds (130, ay + 6, 70, 44);
    syncBtn.setBounds (206, ay + 6, 98, 44);
    modeSt.setBounds (312, ay + 2, 100, 52);
    rateSt.setBounds (418, ay + 2, 100, 52);
    octSt.setBounds (524, ay + 2, 100, 52);
    knobs[12]->setBounds (W - 18 - 3 * 62, ay, 62, 62);
    knobs[13]->setBounds (W - 18 - 2 * 62, ay, 62, 62);
    knobs[14]->setBounds (W - 18 - 62, ay, 62, 62);

    const int ky = ay + 66;
    keyboard.setBounds (21, ky + 3, W - 42, 90);
    updateKeyboardRange();

    const int gy = ky + 108, gw = (W - 36 - 24) / 3;
    gSound = { 18, gy, gw, 104 }; gPlay = { 18 + gw + 12, gy, gw, 104 }; gFx = { 18 + 2 * (gw + 12), gy, gw, 104 };
    juce::Rectangle<int> groups[] = { gSound, gPlay, gFx };
    for (int gI = 0; gI < 3; ++gI)
        for (int k = 0; k < 4; ++k)
        {
            const int kw = (groups[gI].getWidth() - 12) / 4;
            knobs[gI * 4 + k]->setBounds (groups[gI].getX() + 6 + k * kw, groups[gI].getY() + 14, kw, 84);
        }
}

void MiningPanel::paint (juce::Graphics& g)
{
    auto& lf = lnf;
    g.fillAll (panelBg);
    // header
    juce::ColourGradient hg (juce::Colour (0xff221e28), 0, 0, panelBg, 0, (float) SCENE_Y, false);
    g.setGradientFill (hg); g.fillRect (0, 0, W, SCENE_Y);
    g.setFont (lf.pixel (26.0f));
    g.setColour (juce::Colours::black); g.drawText ("MINING", 24 + 6, 22 + 6, 300, 34, juce::Justification::left);
    g.setColour (lf.accent.darker (1.6f)); g.drawText ("MINING", 24 + 3, 22 + 3, 300, 34, juce::Justification::left);
    g.setColour (lf.accent); g.drawText ("MINING", 24, 22, 300, 34, juce::Justification::left);
    g.setColour (dim); g.setFont (lf.pixel (8.0f)); g.drawText ("by BUYORBEALOSER", 24, 62, 300, 12, juce::Justification::left);
    // LCD
    juce::Rectangle<int> lcd (W - 18 - 430, 12, 430, 66);
    g.setColour (edge); g.fillRect (lcd); g.setColour (juce::Colours::black); g.fillRect (lcd.reduced (2)); g.setColour (lcdBg); g.fillRect (lcd.reduced (5));
    const int idx = proc.currentPreset(); const auto& p = presetAt (idx);
    g.setColour (lf.accent); g.setFont (lf.pixel (12.0f));
    g.drawText (num3 (idx) + juce::String::fromUTF8 (" \xc2\xb7 ") + p.sound.toUpperCase(), lcd.getX() + 14, lcd.getY() + 12, lcd.getWidth() - 28, 14, juce::Justification::left, true);
    g.setFont (lf.pixel (8.0f));
    g.drawText (p.block + juce::String::fromUTF8 (" \xc2\xb7 ") + getBank().categoryName (p.category), lcd.getX() + 14, lcd.getY() + 34, lcd.getWidth() - 28, 10, juce::Justification::left, true);
    g.setColour (juce::Colour (0xff7a8f8c)); g.setFont (lf.pixel (7.0f));
    const int oct = (int) proc.getParamValue ("octave");
    g.drawText ("MIDI IN: HOST", lcd.getX() + 14, lcd.getY() + 50, 200, 8, juce::Justification::left);
    g.drawText ("OCT " + juce::String (oct > 0 ? "+" : "") + juce::String (oct) + juce::String::fromUTF8 (" \xc2\xb7 C") + juce::String (3 + oct), lcd.getRight() - 214, lcd.getY() + 50, 200, 8, juce::Justification::right);

    // rows
    const int ry = SCENE_Y + SCENE_H;
    g.setColour (juce::Colours::black); g.fillRect (0, ry, W, 3);
    g.setColour (rowBg); g.fillRect (0, ry + 3, W, H - ry - 3);
    const int ay = ry + 12 + 54 + 14;
    g.setColour (juce::Colours::black); g.fillRect (0, ay - 8, W, 3);
    const bool arpOn = proc.getParamValue ("arpOn") > 0.5f;
    g.setColour (arpOn ? lf.accent : dim); g.setFont (lf.pixel (10.0f)); g.drawText ("ARP", 18, ay + 22, 44, 12, juce::Justification::left);
    // knob groups
    juce::Rectangle<int> groups[] = { gSound, gPlay, gFx };
    const char* titles[] = { "SOUND", "PLAY", "FX" };
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (juce::Colour (0xff0f0e12)); g.fillRect (groups[i]);
        g.setColour (juce::Colour (0xff2b2732)); g.drawRect (groups[i], 2);
        g.setFont (lf.pixel (7.0f));
        const int tw = (int) lf.pixel (7.0f).getStringWidthFloat (titles[i]) + 12;
        g.setColour (rowBg); g.fillRect (groups[i].getX() + 10, groups[i].getY() - 6, tw, 12);
        g.setColour (lf.accent); g.drawText (titles[i], groups[i].getX() + 16, groups[i].getY() - 5, tw, 10, juce::Justification::left);
    }
}

//==============================================================================
MiningEditor::MiningEditor (MiningProcessor& p) : AudioProcessorEditor (&p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    double s = proc.uiScale;
    if (s <= 0.0)
    {
        s = 1.0;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            s = juce::jmin (1.0, (d->userArea.getHeight() - 90) / (double) H, (d->userArea.getWidth() - 40) / (double) W);
    }
    s = juce::jlimit (0.5, 1.6, s);
    setResizable (true, true);
    setResizeLimits (W / 2, H / 2, (int) (W * 1.6), (int) (H * 1.6));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) W / (double) H);
    setSize (juce::roundToInt (W * s), juce::roundToInt (H * s));
}

void MiningEditor::resized()
{
    const float s = (float) getWidth() / (float) W;
    panel.setBounds (0, 0, W, H);
    panel.setTransform (juce::AffineTransform::scale (s));
    proc.uiScale = s;
}
