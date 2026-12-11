#include "PluginEditor.h"
#include "BinaryData.h"
#include "Lang.h"

// ======================= font =======================
static juce::Typeface::Ptr pixelFace()
{
    static auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::PressStart2PRegular_ttf, BinaryData::PressStart2PRegular_ttfSize);
    return t;
}
static juce::Typeface::Ptr vtFace()
{
    static auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::VT323Regular_ttf, BinaryData::VT323Regular_ttfSize);
    return t;
}
static juce::Typeface::Ptr jpFace()
{
    static auto t = juce::Typeface::createSystemTypefaceFor (BinaryData::DotGothic16Regular_ttf, BinaryData::DotGothic16Regular_ttfSize);
    return t;
}
juce::Font RetroFonts::pixel (float h) { return juce::Font (juce::FontOptions (pixelFace()).withHeight (h)); }
juce::Font RetroFonts::vt (float h)    { return juce::Font (juce::FontOptions (vtFace()).withHeight (h)); }
juce::Font RetroFonts::jp (float h)    { return juce::Font (juce::FontOptions (jpFace()).withHeight (h)); }

// i due font pixel coprono l'alfabeto latino con gli accenti; kana e kanji stanno nel font giapponese
bool RetroFonts::hasWide (const juce::String& s)
{
    for (auto p = s.getCharPointer(); ! p.isEmpty();) if (p.getAndAdvance() >= 0x2E80) return true;
    return false;
}
juce::Font RetroFonts::text (const juce::String& content, float h) { return hasWide (content) ? jp (h * 0.74f) : vt (h); }

// testo a pixel: se nella lingua scelta è più lungo dello spazio, si rimpicciolisce invece di tagliarsi
static void pixelText (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, float size, juce::Colour c,
                       juce::Justification j = juce::Justification::centredLeft)
{
    const bool wide = RetroFonts::hasWide (t);
    float h = wide ? juce::jmax (13.0f, size * 2.0f) : size;       // il giapponese a pixel ha bisogno di più altezza per leggersi
    auto f = wide ? RetroFonts::jp (h) : RetroFonts::pixel (h);
    const float avail = (float) r.getWidth();
    if (avail > 8.0f)
    {
        const float minH = wide ? 10.0f : 5.0f;
        while (h > minH && juce::GlyphArrangement::getStringWidth (f, t) > avail)
        {
            h -= 1.0f;
            f = wide ? RetroFonts::jp (h) : RetroFonts::pixel (h);
        }
        const float w = juce::GlyphArrangement::getStringWidth (f, t);
        if (w > avail) f.setHorizontalScale (juce::jmax (0.6f, avail / w));
    }
    g.setFont (f); g.setColour (c);
    g.drawText (t, r, j, false);
}

// ======================= look and feel =======================
RetroLNF::RetroLNF()
{
    setColour (juce::ResizableWindow::backgroundColourId, pal::body);
    // menu dei preset e finestra "salva" nello stesso stile del pannello
    setColour (juce::PopupMenu::backgroundColourId, pal::bg);
    setColour (juce::PopupMenu::textColourId, pal::yellow);
    setColour (juce::PopupMenu::headerTextColourId, pal::orange);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pal::orange);
    setColour (juce::PopupMenu::highlightedTextColourId, pal::bg);
    setColour (juce::AlertWindow::backgroundColourId, pal::panel);
    setColour (juce::AlertWindow::textColourId, pal::cream);
    setColour (juce::AlertWindow::outlineColourId, pal::orange);
    setColour (juce::TextEditor::backgroundColourId, pal::screen);
    setColour (juce::TextEditor::textColourId, pal::yellow);
    setColour (juce::TextEditor::outlineColourId, pal::orange);
    setColour (juce::TextEditor::focusedOutlineColourId, pal::yellow);
    setColour (juce::TextEditor::highlightColourId, pal::orange.withAlpha (0.5f));
    setColour (juce::CaretComponent::caretColourId, pal::yellow);
    setColour (juce::TextButton::buttonColourId, pal::orange);
    setColour (juce::TextButton::buttonOnColourId, pal::yellow);
    setColour (juce::TextButton::textColourOffId, pal::bg);
    setColour (juce::TextButton::textColourOnId, pal::bg);
}

// in giapponese menu e finestre usano il font pixel giapponese (che ha anche le lettere latine)
static bool japanese() { return lang::get() == lang::JA; }
juce::Font RetroLNF::getPopupMenuFont() { return japanese() ? RetroFonts::jp (17.0f) : RetroFonts::vt (22.0f); }
juce::Font RetroLNF::getAlertWindowMessageFont() { return japanese() ? RetroFonts::jp (16.0f) : RetroFonts::vt (22.0f); }
juce::Font RetroLNF::getAlertWindowTitleFont() { return japanese() ? RetroFonts::jp (15.0f) : RetroFonts::pixel (11.0f); }
juce::Font RetroLNF::getTextButtonFont (juce::TextButton&, int) { return japanese() ? RetroFonts::jp (14.0f) : RetroFonts::pixel (9.0f); }

void RetroLNF::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    float d = juce::jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (d, d);
    // ombra a gradino
    g.setColour (pal::edge);
    g.fillEllipse (c.translated (0, 3));
    // arco valore
    juce::Path arc;
    arc.addCentredArc (c.getCentreX(), c.getCentreY(), d * 0.5f + 1.5f, d * 0.5f + 1.5f, 0, start, start + (end - start) * pos, true);
    // corpo
    juce::ColourGradient grad (juce::Colour (0xfffff3d6), c.getX() + d * 0.35f, c.getY() + d * 0.3f,
                               juce::Colour (0xff7a4a10), c.getRight(), c.getBottom(), true);
    grad.addColour (0.3, pal::yellow);
    grad.addColour (0.75, juce::Colour (0xffc9861b));
    g.setGradientFill (grad);
    g.fillEllipse (c);
    g.setColour (pal::edge);
    g.drawEllipse (c, 3.0f);
    // tacca
    float ang = start + (end - start) * pos;
    juce::Path notch;
    notch.addRectangle (-2.0f, -d * 0.5f + 3.0f, 4.0f, d * 0.3f);
    g.fillPath (notch, juce::AffineTransform::rotation (ang).translated (c.getCentreX(), c.getCentreY()));
    // pallini della scala
    g.setColour (pal::aqua.withAlpha (0.85f));
    for (int i = 0; i <= 10; ++i)
    {
        float a = start + (end - start) * (float) i / 10.0f;
        if (a > ang + 0.001f) g.setColour (pal::rim.brighter (0.4f));
        float rr = d * 0.5f + 5.0f;
        g.fillRect (juce::Rectangle<float> (2.0f, 2.0f).withCentre ({ c.getCentreX() + std::sin (a) * rr, c.getCentreY() - std::cos (a) * rr }));
    }
}

// ======================= manopola =======================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& l) : label (l)
{
    param = s.getParameter (id);
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (180);
    slider.setVelocityBasedMode (false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    if (param != nullptr) slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void Knob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop (48).withSizeKeepingCentre (48, 48));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    r.removeFromTop (50);
    pixelText (g, label, r.removeFromTop (11), 7.0f, pal::cream, juce::Justification::centred);
    g.setFont (RetroFonts::vt (18.0f)); g.setColour (pal::aqua);
    g.drawText (param != nullptr ? param->getCurrentValueAsText() : juce::String(), r.removeFromTop (16), juce::Justification::centred, false);
}

// ======================= scelte a pixel =======================
PixelChoice::PixelChoice (juce::AudioProcessorValueTreeState& s, const juce::String& id, juce::StringArray l, juce::Array<int> v)
    : labels (std::move (l)), values (std::move (v))
{
    param = s.getParameter (id);
    if (values.isEmpty()) for (int i = 0; i < labels.size(); ++i) values.add (i);
    att = std::make_unique<juce::ParameterAttachment> (*param, [this] (float val) { current = juce::roundToInt (val); repaint(); });
    att->sendInitialUpdate();
}

int PixelChoice::preferredWidth() const
{
    int w = 0;
    for (auto& l : labels) w += l.length() * 7 + 10;
    return w + (labels.size() - 1) * 4;
}

void PixelChoice::paint (juce::Graphics& g)
{
    int x = 0;
    for (int i = 0; i < labels.size(); ++i)
    {
        int w = labels[i].length() * 7 + 10;
        juce::Rectangle<int> r (x, 0, w, getHeight());
        bool on = labels.size() == 1 ? current == 1 : values[i] == current;
        g.setColour (on ? pal::aqua : pal::panel);
        g.fillRect (r);
        g.setColour (on ? pal::aqua : pal::rim.brighter (0.2f));
        g.drawRect (r, 2);
        pixelText (g, labels[i], r, 7.0f, on ? pal::bg : pal::tan, juce::Justification::centred);
        x += w + 4;
    }
}

void PixelChoice::mouseDown (const juce::MouseEvent& e)
{
    int x = 0;
    for (int i = 0; i < labels.size(); ++i)
    {
        int w = labels[i].length() * 7 + 10;
        if (e.x >= x && e.x < x + w)
        {
            att->setValueAsCompleteGesture (labels.size() == 1 ? (current == 1 ? 0.0f : 1.0f) : (float) values[i]);
            return;
        }
        x += w + 4;
    }
}

void PixelButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().withTrimmedBottom (3);
    if (down) r.translate (0, 2);
    g.setColour (pal::edge);
    g.fillRect (r.translated (0, down ? 1 : 3));
    g.setColour (over ? colour.brighter (0.15f) : colour);
    g.fillRect (r);
    g.setColour (pal::edge);
    g.drawRect (r, 3);
    pixelText (g, getButtonText(), r.reduced (5, 0), 8.0f, pal::bg, juce::Justification::centred);
}

void Section::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (pal::panel); g.fillRect (r);
    g.setColour (pal::edge); g.drawRect (r, 3);
    g.setColour (pal::rim); g.drawRect (r.reduced (3), 3);
    g.setFont (RetroFonts::pixel (9.0f));
    int tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), title) + 16;
    int extra = 16 + (chainPos > 0 ? 12 : 0);                 // spia (+ numero nella catena)
    juce::Rectangle<int> tag (12, 12, tw + extra, 20);
    if (led) { g.setColour (colour.withAlpha (0.30f)); g.fillRect (tag.expanded (3)); }
    g.setColour (colour); g.fillRect (tag);
    // spia dentro la targhetta: accesa quando l'effetto sta lavorando
    juce::Rectangle<int> ledR (tag.getX() + 6, tag.getY() + 6, 8, 8);
    g.setColour (led ? juce::Colours::white : colour.darker (0.55f)); g.fillRect (ledR);
    g.setColour (pal::edge); g.drawRect (ledR, 1);
    pixelText (g, title, { ledR.getRight() + 4, tag.getY(), tw, tag.getHeight() }, 9.0f, pal::bg, juce::Justification::centred);
    // posizione nella catena effetti (pannello ROUTING)
    if (chainPos > 0)
        pixelText (g, juce::String (chainPos), { tag.getRight() - 13, tag.getY(), 10, tag.getHeight() }, 7.0f, colour.darker (0.75f), juce::Justification::centred);
    // viti negli angoli
    for (auto p : { juce::Point<float> (7.5f, 7.5f), juce::Point<float> ((float) getWidth() - 7.5f, 7.5f),
                    juce::Point<float> (7.5f, (float) getHeight() - 7.5f), juce::Point<float> ((float) getWidth() - 7.5f, (float) getHeight() - 7.5f) })
    {
        g.setColour (pal::rim.brighter (0.25f)); g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
        g.setColour (pal::edge); g.drawLine (p.x - 1.8f, p.y + 1.8f, p.x + 1.8f, p.y - 1.8f, 1.0f);
    }
}

// ======================= pannello ROUTING =======================
static juce::Colour fxColour (int b)
{
    switch (b)
    {
        case PaffettiProcessor::fxFilter:  return pal::green;
        case PaffettiProcessor::fxPhaser:  return pal::red;
        case PaffettiProcessor::fxFlanger: return pal::aqua;
        case PaffettiProcessor::fxDelay:   return pal::orange;
        case PaffettiProcessor::fxSpring:  return pal::cream;
        default:                           return pal::yellow;
    }
}

void RoutingPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (pal::bg); g.fillRect (r);
    g.setColour (pal::orange); g.drawRect (r, 3);
    g.setColour (pal::rim); g.drawRect (r.reduced (5), 2);
    pixelText (g, TR ("FX ORDER"), { 16, 16, getWidth() - 32, 16 }, 12.0f, pal::yellow);
    const auto hint = TR ("Top to bottom: drag or use the arrows");
    g.setFont (RetroFonts::text (hint, 19.0f)); g.setColour (pal::tan);
    g.drawText (hint, 16, 38, getWidth() - 32, 20, juce::Justification::centredLeft, true);

    auto box = [&] (juce::Rectangle<int> b, const juce::String& t, juce::Colour c)
    {
        g.setColour (pal::panel); g.fillRect (b);
        g.setColour (c); g.drawRect (b, 2);
        pixelText (g, t, b.reduced (10, 0), 8.0f, c);
    };
    box ({ 14, 70, getWidth() - 28, 30 }, TR ("STAB  (SAMPLE + VOICES)"), pal::cream);

    auto order = proc.getFxOrder();
    for (int i = 0; i < PaffettiProcessor::numFx; ++i)
    {
        auto rr = rowRect (i);
        // freccia tra un blocco e l'altro
        g.setColour (pal::rim.brighter (0.4f));
        juce::Path ar; float cx = 40.0f, y0 = (float) rr.getY() - 10.0f;
        ar.addTriangle (cx - 6, y0, cx + 6, y0, cx, y0 + 7);
        g.fillPath (ar);
        g.fillRect (cx - 1.5f, y0 - 8.0f, 3.0f, 8.0f);

        int b = order[(size_t) i];
        auto col = fxColour (b);
        bool drag = i == dragging;
        g.setColour (drag ? col.withAlpha (0.25f) : pal::panel); g.fillRect (rr);
        g.setColour (drag ? col : pal::rim); g.drawRect (rr, 2);
        juce::Rectangle<int> tag (rr.getX() + 8, rr.getY() + 9, 150, 24);
        g.setColour (col); g.fillRect (tag);
        pixelText (g, juce::String (i + 1) + " " + PaffettiProcessor::fxName (b), tag.reduced (6, 0), 8.0f, pal::bg);
        juce::String d;
        switch (b)
        {
            case PaffettiProcessor::fxFilter:
                d = i == 0 ? TR ("on every hit") : TR ("on mix and echoes"); break;
            case PaffettiProcessor::fxPhaser:  d = TR ("swirling phase"); break;
            case PaffettiProcessor::fxFlanger: d = TR ("metallic jet"); break;
            case PaffettiProcessor::fxDelay:   d = TR ("tape echo"); break;
            case PaffettiProcessor::fxSpring:  d = TR ("spring reverb"); break;
            default:                           d = TR ("tape and hiss"); break;
        }
        const int dw = upRect (i).getX() - tag.getRight() - 12;
        auto df = RetroFonts::text (d, 19.0f);
        for (float fh = 18.0f; fh >= 14.0f && juce::GlyphArrangement::getStringWidth (df, d) > (float) dw; fh -= 1.0f) df = RetroFonts::text (d, fh);
        g.setFont (df); g.setColour (pal::cream);
        g.drawText (d, tag.getRight() + 8, rr.getY(), dw, rr.getHeight(), juce::Justification::centredLeft, true);
        for (int k = 0; k < 2; ++k)
        {
            auto br = k == 0 ? upRect (i) : downRect (i);
            bool enabled = k == 0 ? i > 0 : i < PaffettiProcessor::numFx - 1;
            g.setColour (enabled ? pal::yellow : pal::rim); g.fillRect (br);
            g.setColour (pal::edge); g.drawRect (br, 2);
            juce::Path t; auto c2 = br.toFloat().getCentre();
            if (k == 0) t.addTriangle (c2.x - 6, c2.y + 4, c2.x + 6, c2.y + 4, c2.x, c2.y - 5);
            else        t.addTriangle (c2.x - 6, c2.y - 4, c2.x + 6, c2.y - 4, c2.x, c2.y + 5);
            g.fillPath (t);
        }
    }
    auto last = rowRect (PaffettiProcessor::numFx - 1);
    {
        g.setColour (pal::rim.brighter (0.4f));
        juce::Path ar; float cx = 40.0f, y0 = (float) last.getBottom() + 2.0f;
        ar.addTriangle (cx - 6, y0 + 4, cx + 6, y0 + 4, cx, y0 + 11);
        g.fillPath (ar);
    }
    box ({ 14, last.getBottom() + 14, getWidth() - 28, 30 }, TR ("EQ + VOLUME  >  OUTPUT"), pal::cream);

    for (int k = 0; k < 2; ++k)
    {
        auto br = k == 0 ? resetRect() : closeRect();
        g.setColour (pal::edge); g.fillRect (br.translated (0, 3));
        g.setColour (k == 0 ? pal::green : pal::orange); g.fillRect (br);
        g.setColour (pal::edge); g.drawRect (br, 3);
        pixelText (g, k == 0 ? TR ("RESET") : TR ("CLOSE"), br.reduced (6, 0), 8.0f, pal::bg, juce::Justification::centred);
    }
}

void RoutingPanel::move (int from, int to)
{
    auto o = proc.getFxOrder();
    if (from == to || ! juce::isPositiveAndBelow (to, (int) o.size())) return;
    int v = o[(size_t) from];
    if (from < to) for (int i = from; i < to; ++i) o[(size_t) i] = o[(size_t) (i + 1)];
    else           for (int i = from; i > to; --i) o[(size_t) i] = o[(size_t) (i - 1)];
    o[(size_t) to] = v;
    proc.setFxOrder (o);
    if (onChange) onChange();
    repaint();
}

void RoutingPanel::mouseDown (const juce::MouseEvent& e)
{
    auto p = e.getPosition();
    if (resetRect().contains (p)) { proc.setFxOrder (PaffettiProcessor::defaultFxOrder()); if (onChange) onChange(); repaint(); return; }
    if (closeRect().contains (p)) { if (onClose) onClose(); return; }
    for (int i = 0; i < PaffettiProcessor::numFx; ++i)
    {
        if (upRect (i).contains (p))   { move (i, i - 1); return; }
        if (downRect (i).contains (p)) { move (i, i + 1); return; }
        if (rowRect (i).contains (p))  { dragging = i; repaint(); return; }
    }
}

void RoutingPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    int target = juce::jlimit (0, PaffettiProcessor::numFx - 1, (e.y - 120 + 26) / 52);
    if (target != dragging) { move (dragging, target); dragging = target; }
}

void RoutingPanel::mouseUp (const juce::MouseEvent&) { dragging = -1; repaint(); }

void Meter::paint (juce::Graphics& g)
{
    float pk = proc.meterPeak.load();
    float dbv = juce::Decibels::gainToDecibels (pk, -60.0f);
    int lit = juce::jlimit (0, 8, (int) std::ceil ((dbv + 48.0f) / 6.0f));
    const juce::Colour cols[] = { pal::green, pal::green, pal::green, pal::yellow, pal::yellow, pal::orange, pal::orange, pal::red };
    int bw = 8, gap = 3;
    for (int i = 0; i < 8; ++i)
    {
        int h = 10 + i * 6;
        g.setColour (i < lit ? cols[i] : pal::rim);
        g.fillRect (i * (bw + gap), getHeight() - h, bw, h);
    }
}

// ======================= schermo CRT =======================
CRTScreen::CRTScreen (PaffettiProcessor& p) : proc (p)
{
    category = proc.getSelectedCategory();
    refresh();
    startTimerHz (30);
}

void CRTScreen::refresh()
{
    entries = proc.getLibrary().getEntries (category);
    int sel = -1;
    for (int i = 0; i < entries.size(); ++i) if (category == proc.getSelectedCategory() && entries[i].name == proc.getSelectedName()) sel = i;
    if (sel >= 0) scroll = juce::jlimit (0, juce::jmax (0, entries.size() - rows), sel - rows / 2);
    else scroll = 0;
    buildWave();
    repaint();
}

void CRTScreen::showCategory (const juce::String& id) { category = id; refresh(); }

void CRTScreen::buildWave()
{
    wave.clear();
    if (auto s = proc.getCurrentSample())
    {
        auto& b = s->buffer; int n = b.getNumSamples(); const int cols = 96;
        for (int c = 0; c < cols; ++c)
        {
            int a = n * c / cols, e = n * (c + 1) / cols; float m = 0;
            for (int i = a; i < e; i += 4) m = juce::jmax (m, std::abs (b.getSample (0, i)));
            wave.add (m);
        }
    }
    seenVersion = proc.sampleVersion.load();
}

juce::Colour CRTScreen::textColour() const
{
    // colore dei "fosfori" (doppio clic sul titolo per cambiarlo)
    return phosphor == 1 ? pal::green.brighter (0.2f) : (phosphor == 2 ? pal::aqua : pal::yellow);
}

void CRTScreen::timerCallback()
{
    ++frame;
    if (frame % 3 == 0) ++blink;
    int notes = proc.notesPlayed.load();
    if (notes != lastNotes) { lastNotes = notes; idleTicks = 0; }
    else ++idleTicks;
    if (invaders > 0) --invaders;
    if (seenVersion != proc.sampleVersion.load()) { category = proc.getSelectedCategory(); refresh(); return; }
    bool attract = idleTicks > 30 * 45;                  // dopo 45 secondi fermo: modalità "insert coin"
    bool playing = proc.playheads[0].load() >= 0.0f;
    if (attract || invaders > 0 || idleTicks == 30 * 45 + 1) repaint();
    else if (playing || frame % 3 == 0) repaint (getLocalBounds().removeFromBottom (96));
}

void CRTScreen::paintWave (juce::Graphics& g, juce::Rectangle<float> wr)
{
    // schermino: forma d'onda dello stab con i cursori delle voci che suonano
    g.setColour (juce::Colour (0xff140904)); g.fillRect (wr);
    g.setColour (pal::rim); g.drawRect (wr, 1.0f);
    for (int k = 1; k < 4; ++k) { g.setColour (pal::rim.withAlpha (0.5f)); g.fillRect (wr.getX() + wr.getWidth() * k / 4.0f, wr.getY(), 1.0f, wr.getHeight()); }
    g.setColour (pal::rim.withAlpha (0.6f)); g.fillRect (wr.getX(), wr.getCentreY(), wr.getWidth(), 1.0f);
    float ph0 = proc.playheads[0].load();
    if (! wave.isEmpty())
    {
        float bw = wr.getWidth() / (float) wave.size();
        for (int i = 0; i < wave.size(); ++i)
        {
            float x = wr.getX() + i * bw, frac = (float) i / (float) wave.size();
            float h = juce::jmax (2.0f, wave[i] * (wr.getHeight() - 6.0f));
            bool played = ph0 >= 0.0f && frac <= ph0;
            g.setColour (played ? textColour() : pal::aqua.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (x, wr.getCentreY() - h * 0.5f, juce::jmax (1.0f, bw - 1.0f), h));
        }
    }
    for (int k = 3; k >= 0; --k)
    {
        float p = proc.playheads[k].load();
        if (p < 0.0f || p > 1.0f) continue;
        float x = wr.getX() + p * wr.getWidth();
        g.setColour ((k == 0 ? pal::orange : pal::red).withAlpha (k == 0 ? 1.0f : 0.55f));
        g.fillRect (x - 1.0f, wr.getY() + 2.0f, 2.0f, wr.getHeight() - 4.0f);
        juce::Path t; t.addTriangle (x - 4, wr.getY() + 1, x + 4, wr.getY() + 1, x, wr.getY() + 6);
        g.fillPath (t);
    }
}

void CRTScreen::paintAttract (juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour (pal::screen); g.fillRect (area);
    juce::Random r (1986);
    for (int i = 0; i < 70; ++i)
    {
        float speed = 0.5f + r.nextFloat() * 2.5f;
        float x = std::fmod (r.nextFloat() * area.getWidth() - frame * speed + 100000.0f * area.getWidth(), (float) area.getWidth());
        float y = area.getY() + r.nextFloat() * area.getHeight();
        g.setColour ((speed > 2.2f ? pal::yellow : pal::orange).withAlpha (0.35f + speed * 0.2f));
        g.fillRect (area.getX() + x, y, speed > 2.0f ? 3.0f : 2.0f, speed > 2.0f ? 3.0f : 2.0f);
    }
    auto mid = area.withSizeKeepingCentre (area.getWidth(), 140);
    if ((frame / 20) % 2 == 0) pixelText (g, "INSERT COIN", mid.removeFromTop (40), 20.0f, textColour(), juce::Justification::centred);
    else mid.removeFromTop (40);
    pixelText (g, "PRESS ANY KEY", mid.removeFromTop (30), 9.0f, pal::orange, juce::Justification::centred);
    pixelText (g, "HI-SCORE  " + juce::String (proc.notesPlayed.load()).paddedLeft ('0', 6), mid.removeFromTop (30), 8.0f, pal::aqua, juce::Justification::centred);
    const juce::String marquee = "   PAFFETTI DUB CHORDS  -  POWERED BY BLACK LOOPS  -  DUB TECHNO SINCE 1993  -  PLAY ME   ";
    g.setFont (RetroFonts::pixel (8.0f));
    int tw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), marquee);
    int x = area.getRight() - (frame * 2) % (tw + area.getWidth());
    g.setColour (pal::cream);
    g.drawSingleLineText (marquee, x, area.getBottom() - 16);
}

void CRTScreen::paintInvaders (juce::Graphics& g, juce::Rectangle<int> area)
{
    // DUB INVADERS: compare con il codice segreto
    static const char* sprite[2][8] = {
        { "..X.....X..", "...X...X...", "..XXXXXXX..", ".XX.XXX.XX.", "XXXXXXXXXXX", "X.XXXXXXX.X", "X.X.....X.X", "...XX.XX..." },
        { "..X.....X..", "X..X...X..X", "X.XXXXXXX.X", "XXX.XXX.XXX", "XXXXXXXXXXX", ".XXXXXXXXX.", "..X.....X..", ".X.......X." } };
    g.setColour (pal::screen); g.fillRect (area);
    const int px = 3, sw = 11 * px, cols = 6, rowsN = 3;
    int step = (frame / 8);
    int span = area.getWidth() - cols * (sw + 14) - 20;
    int ox = area.getX() + 10 + std::abs ((step * 6) % (2 * span) - span);
    int oy = area.getY() + 40 + (frame / 90) * 8;
    const juce::Colour cols3[3] = { pal::red, pal::orange, pal::yellow };
    for (int rr = 0; rr < rowsN; ++rr)
        for (int cc = 0; cc < cols; ++cc)
        {
            g.setColour (cols3[rr]);
            int sx = ox + cc * (sw + 14), sy = oy + rr * (8 * px + 12);
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 11; ++x)
                    if (sprite[step % 2][y][x] == 'X') g.fillRect (sx + x * px, sy + y * px, px, px);
        }
    // il "cannone" in basso è uno stab
    int cx = area.getCentreX() + (int) (std::sin (frame * 0.07f) * 120.0f);
    g.setColour (pal::green); g.fillRect (cx - 12, area.getBottom() - 30, 24, 8); g.fillRect (cx - 3, area.getBottom() - 38, 6, 8);
    if ((frame / 10) % 2 == 0) pixelText (g, "DUB INVADERS!", { area.getX(), area.getY() + 6, area.getWidth(), 20 }, 12.0f, textColour(), juce::Justification::centred);
    pixelText (g, "BLACK LOOPS MODE", { area.getX(), area.getBottom() - 18, area.getWidth(), 14 }, 7.0f, pal::aqua, juce::Justification::centred);
}

juce::Rectangle<int> CRTScreen::tabRect (int i) const
{
    auto& cats = proc.getLibrary().getCategories();
    int x = 10;
    for (int k = 0; k < i; ++k) x += (cats[k].id == "MY" ? 42 : 30) + 4;
    return { x, 12, cats[i].id == "MY" ? 42 : 30, 22 };
}

void CRTScreen::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (pal::screen);
    g.fillRoundedRectangle (r, 14.0f);

    auto& cats = proc.getLibrary().getCategories();
    for (int i = 0; i < cats.size(); ++i)
    {
        auto t = tabRect (i);
        bool on = cats[i].id == category;
        auto col = cats[i].id == "MY" ? pal::aqua : pal::orange;
        if (on) { g.setColour (col); g.fillRect (t); }
        g.setColour (col); g.drawRect (t, 2);
        pixelText (g, cats[i].id == "MY" ? "USER" : cats[i].id, t, 7.0f, on ? pal::bg : col, juce::Justification::centred);
    }

    juce::String catName;
    for (auto& c : cats) if (c.id == category) catName = c.id == "MY" ? TR ("My samples") : c.name;
    pixelText (g, catName.toUpperCase() + "  " + juce::String (entries.size()) + " STABS", { 14, 42, getWidth() - 28, 14 }, 8.0f, pal::red);

    int y = 62;
    if (entries.isEmpty())
    {
        const auto msg = category == "MY" ? TR ("Press + MY SAMPLES\nand choose your folder") : TR ("Library not found");
        g.setFont (RetroFonts::text (msg, 22.0f)); g.setColour (pal::yellow);
        g.drawFittedText (msg, { 14, y + 10, getWidth() - 28, 60 }, juce::Justification::topLeft, 3);
    }
    for (int i = 0; i < rows && scroll + i < entries.size(); ++i)
    {
        auto& e = entries.getReference (scroll + i);
        bool sel = category == proc.getSelectedCategory() && e.name == proc.getSelectedName();
        juce::Rectangle<int> row (10, y + i * 24, getWidth() - 20, 23);
        if (sel) { g.setColour (textColour()); g.fillRect (row); }
        auto nm = e.name.fromFirstOccurrenceOf ("-", false, false);
        if (nm.isEmpty()) nm = e.name;
        g.setFont (RetroFonts::text (nm, 24.0f));
        g.setColour (sel ? pal::bg : textColour());
        g.drawText ((sel ? "> " : "  ") + nm, row.withTrimmedLeft (6), juce::Justification::centredLeft, true);
    }
    // barra di scorrimento
    if (entries.size() > rows)
    {
        float frac = (float) rows / (float) entries.size();
        float top = (float) scroll / (float) entries.size();
        auto track = juce::Rectangle<float> ((float) getWidth() - 8.0f, (float) y, 3.0f, rows * 24.0f);
        g.setColour (pal::rim); g.fillRect (track);
        g.setColour (pal::orange); g.fillRect (track.withY (track.getY() + top * track.getHeight()).withHeight (frac * track.getHeight()));
    }

    // schermino della forma d'onda (con i cursori mentre suona)
    {
        auto info = juce::Rectangle<int> (14, getHeight() - 92, getWidth() - 28, 14);
        bool playing = proc.playheads[0].load() >= 0.0f;
        pixelText (g, playing ? "> PLAY" : "WAVE", info, 7.0f, playing ? pal::green : pal::tan);
        if (! playing && (blink / 6) % 2 == 0)
            pixelText (g, TR ("PRESS A KEY"), info.withTrimmedLeft (60), 7.0f, textColour(), juce::Justification::centredRight);
        else if (playing)
        {
            int nv = 0; for (auto& p : proc.playheads) if (p.load() >= 0.0f) ++nv;
            pixelText (g, TR ("VOICES") + " " + juce::String (nv), info.withTrimmedLeft (60), 7.0f, pal::orange, juce::Justification::centredRight);
        }
        paintWave (g, juce::Rectangle<float> (14.0f, (float) getHeight() - 74.0f, (float) getWidth() - 28.0f, 60.0f));
    }

    // easter egg e modalità attesa sopra la lista
    auto listArea = juce::Rectangle<int> (6, 38, getWidth() - 12, rows * 24 + 28);
    if (invaders > 0) paintInvaders (g, listArea);
    else if (idleTicks > 30 * 45) paintAttract (g, listArea);

    // scanline e bagliore
    g.setColour (juce::Colours::black.withAlpha (0.28f));
    for (int yy = 0; yy < getHeight(); yy += 3) g.fillRect (0, yy, getWidth(), 1);
    juce::ColourGradient glow (pal::orange.withAlpha (0.0f), r.getCentreX(), r.getCentreY(), pal::orange.withAlpha (0.16f), 0, 0, true);
    g.setGradientFill (glow);
    g.fillRoundedRectangle (r, 14.0f);
    g.setColour (juce::Colour (0xff2e1608));
    g.drawRoundedRectangle (r.reduced (1.0f), 14.0f, 2.0f);
}

void CRTScreen::mouseDown (const juce::MouseEvent& e)
{
    if (auto* p = getParentComponent()) p->grabKeyboardFocus();
    if (idleTicks > 30 * 45 || invaders > 0) { idleTicks = 0; invaders = 0; repaint(); return; }
    wake();
    auto& cats = proc.getLibrary().getCategories();
    for (int i = 0; i < cats.size(); ++i)
        if (tabRect (i).contains (e.getPosition())) { showCategory (cats[i].id); return; }
    int y = 62;
    int idx = (e.y - y) / 24;
    if (e.y >= y && idx >= 0 && idx < rows && scroll + idx < entries.size())
    {
        proc.selectSample (category, entries[scroll + idx].name);
        buildWave(); repaint();
    }
}

void CRTScreen::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    int d = w.deltaY > 0 ? -1 : (w.deltaY < 0 ? 1 : 0);
    scroll = juce::jlimit (0, juce::jmax (0, entries.size() - rows), scroll + d);
    repaint();
}

void CRTScreen::step (int delta)
{
    // suono appena cambiato da fuori (un preset) e schermo non ancora aggiornato: le frecce partono da lì.
    // Se invece hai sfogliato tu un'altra categoria (frecce destra/sinistra o linguette), si resta in quella.
    if (seenVersion != proc.sampleVersion.load()) { category = proc.getSelectedCategory(); refresh(); }
    if (entries.isEmpty()) return;
    int sel = -1;
    for (int i = 0; i < entries.size(); ++i) if (category == proc.getSelectedCategory() && entries[i].name == proc.getSelectedName()) sel = i;
    sel = (sel < 0 ? 0 : (sel + delta + entries.size()) % entries.size());
    proc.selectSample (category, entries[sel].name);
    refresh();
}

void CRTScreen::stepCategory (int delta)
{
    auto& cats = proc.getLibrary().getCategories();
    int idx = 0;
    for (int i = 0; i < cats.size(); ++i) if (cats[i].id == category) idx = i;
    idx = (idx + delta + cats.size()) % cats.size();
    showCategory (cats[idx].id);
}

void CRTScreen::randomPick()
{
    // pesca da tutte le categorie (anche dai tuoi sample, se c'è una cartella)
    juce::Array<LibraryEntry> all;
    for (auto& cat : proc.getLibrary().getCategories()) all.addArray (proc.getLibrary().getEntries (cat.id));
    if (all.isEmpty()) return;
    auto& e = all.getReference (juce::Random::getSystemRandom().nextInt (all.size()));
    proc.selectSample (e.category, e.name);
    category = e.category;
    refresh();
    wake();
}

// ======================= tastiera =======================
KeyboardView::KeyboardView (PaffettiProcessor& p) : proc (p) { startTimerHz (25); }

static bool isBlack (int n) { int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

void KeyboardView::paint (juce::Graphics& g)
{
    float kw = (float) getWidth() / (float) numWhite, h = (float) getHeight();
    int wi = 0;
    for (int n = lowNote; wi < numWhite; ++n)
    {
        if (isBlack (n)) continue;
        juce::Rectangle<float> r (wi * kw, 0, kw, h);
        bool on = proc.keyboardState.isNoteOnForChannels (0xffff, n);
        g.setColour (on ? pal::yellow : pal::cream); g.fillRect (r);
        g.setColour (pal::edge); g.drawRect (r, 2.0f);
        if (n % 12 == 0) { g.setFont (RetroFonts::pixel (6.0f)); g.setColour (pal::tan); g.drawText ("C" + juce::String (n / 12 - 2), r.withTrimmedBottom (4), juce::Justification::centredBottom); }
        ++wi;
    }
    wi = 0;
    for (int n = lowNote; wi < numWhite; ++n)
    {
        if (isBlack (n)) { juce::Rectangle<float> r (wi * kw - kw * 0.33f, 0, kw * 0.66f, h * 0.6f);
            bool on = proc.keyboardState.isNoteOnForChannels (0xffff, n);
            g.setColour (on ? pal::orange : pal::panel); g.fillRect (r);
            g.setColour (pal::edge); g.drawRect (r, 2.0f); }
        else ++wi;
    }
}

int KeyboardView::noteAt (juce::Point<float> p) const
{
    float kw = (float) getWidth() / (float) numWhite, h = (float) getHeight();
    int wi = 0;
    if (p.y < h * 0.6f)
        for (int n = lowNote; wi < numWhite; ++n)
        {
            if (isBlack (n)) { if (juce::Rectangle<float> (wi * kw - kw * 0.33f, 0, kw * 0.66f, h * 0.6f).contains (p)) return n; }
            else ++wi;
        }
    wi = 0;
    for (int n = lowNote; wi < numWhite; ++n)
    {
        if (isBlack (n)) continue;
        if (p.x >= wi * kw && p.x < (wi + 1) * kw) return n;
        ++wi;
    }
    return -1;
}

void KeyboardView::mouseDown (const juce::MouseEvent& e)
{
    mouseNote = noteAt (e.position);
    if (mouseNote >= 0) proc.keyboardState.noteOn (1, mouseNote, 0.85f);
}
void KeyboardView::mouseDrag (const juce::MouseEvent& e)
{
    int n = noteAt (e.position);
    if (n != mouseNote) { if (mouseNote >= 0) proc.keyboardState.noteOff (1, mouseNote, 0.0f); mouseNote = n; if (n >= 0) proc.keyboardState.noteOn (1, n, 0.85f); }
}
void KeyboardView::mouseUp (const juce::MouseEvent&)
{
    if (mouseNote >= 0) proc.keyboardState.noteOff (1, mouseNote, 0.0f);
    mouseNote = -1;
}

// ======================= preset =======================
void PresetBar::timerCallback()
{
    if (proc.getPresetIndex() != seenIndex || proc.isPresetModified() != seenMod || proc.getPresets().size() != seenCount)
    {
        seenIndex = proc.getPresetIndex(); seenMod = proc.isPresetModified(); seenCount = proc.getPresets().size();
        repaint();
    }
}

void PresetBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (pal::edge); g.fillRect (r);
    auto lcd = r.reduced (3);
    g.setColour (pal::screen); g.fillRect (lcd);
    auto left = lcd.removeFromLeft (26), right = lcd.removeFromRight (26);
    for (auto* b : { &left, &right })
    {
        g.setColour (pal::orange); g.fillRect (b->reduced (3));
        juce::Path tri;
        auto c = b->toFloat().getCentre();
        if (b == &left) tri.addTriangle (c.x + 4, c.y - 6, c.x + 4, c.y + 6, c.x - 5, c.y);
        else            tri.addTriangle (c.x - 4, c.y - 6, c.x - 4, c.y + 6, c.x + 5, c.y);
        g.setColour (pal::bg); g.fillPath (tri);
    }
    auto& ps = proc.getPresets();
    int idx = proc.getPresetIndex();
    juce::String top = "PRESET", name = TR ("- CHOOSE A PRESET -");
    if (juce::isPositiveAndBelow (idx, ps.size()))
    {
        juce::String catName;
        for (auto& c : proc.getLibrary().getCategories()) if (c.id == ps[idx].category) catName = c.name;
        if (ps[idx].user) catName = TR ("My presets");
        int n = 0, k = 0;
        for (int i = 0; i < ps.size(); ++i)
            if (ps[i].user == ps[idx].user && (ps[i].user || ps[i].category == ps[idx].category)) { ++n; if (i <= idx) k = n; }
        top = "PRESET " + juce::String (k).paddedLeft ('0', 2) + "/" + juce::String (n) + "  " + catName.toUpperCase();
        name = ps[idx].name.toUpperCase() + (proc.isPresetModified() ? " *" : "");
    }
    lcd.reduce (8, 0);
    pixelText (g, top, lcd.removeFromTop (lcd.getHeight() / 2).withTrimmedTop (4), 7.0f, pal::orange, juce::Justification::centredLeft);
    g.setFont (RetroFonts::text (name, 24.0f)); g.setColour (pal::yellow);
    g.drawText (name, lcd.withTrimmedBottom (2), juce::Justification::centredLeft, true);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    for (int yy = 3; yy < getHeight() - 3; yy += 3) g.fillRect (3, yy, getWidth() - 6, 1);
}

void PresetBar::step (int delta)
{
    auto& ps = proc.getPresets();
    if (ps.isEmpty()) return;
    int idx = proc.getPresetIndex();
    idx = idx < 0 ? (delta > 0 ? 0 : ps.size() - 1) : (idx + delta + ps.size()) % ps.size();
    proc.loadPreset (idx);
    repaint();
}

void PresetBar::showMenu()
{
    auto& ps = proc.getPresets();
    const int cur = proc.getPresetIndex();
    juce::PopupMenu menu;
    menu.addSectionHeader ("PRESET");
    for (auto& c : proc.getLibrary().getCategories())
    {
        juce::PopupMenu sub;
        bool here = false;
        for (int i = 0; i < ps.size(); ++i)
            if (! ps[i].user && ps[i].category == c.id) { sub.addItem (i + 1, ps[i].name, true, i == cur); here = here || i == cur; }
        if (sub.getNumItems() > 0) menu.addSubMenu (c.name.toUpperCase(), sub, true, nullptr, here);
    }
    juce::PopupMenu mine, del;
    bool hereMine = false;
    for (int i = 0; i < ps.size(); ++i)
        if (ps[i].user) { mine.addItem (i + 1, ps[i].name, true, i == cur); del.addItem (100000 + i, ps[i].name); hereMine = hereMine || i == cur; }
    if (mine.getNumItems() == 0) mine.addItem (-1, TR ("(press SAVE to create one)"), false);
    else { mine.addSeparator(); mine.addSubMenu (TR ("Delete..."), del); }
    menu.addSeparator();
    menu.addSubMenu (TR ("MY PRESETS"), mine, true, nullptr, hereMine);
    menu.addItem (99999, TR ("Random preset"));
    juce::Component::SafePointer<PresetBar> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                        [safe] (int r)
                        {
                            if (safe == nullptr || r <= 0) return;
                            if (r == 99999) safe->randomPreset();
                            else if (r >= 100000) safe->proc.deleteUserPreset (r - 100000);
                            else safe->proc.loadPreset (r - 1);
                            safe->repaint();
                        });
}

void PresetBar::randomPreset()
{
    auto& ps = proc.getPresets();
    if (ps.isEmpty()) return;
    int idx = proc.getPresetIndex();
    for (int tries = 0; tries < 8; ++tries) { int r = juce::Random::getSystemRandom().nextInt (ps.size()); if (r != idx) { idx = r; break; } }
    proc.loadPreset (idx);
    repaint();
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    if (e.x < 29) step (-1);
    else if (e.x > getWidth() - 29) step (1);
    else showMenu();
    if (auto* p = getParentComponent()) p->grabKeyboardFocus();
}

// ======================= scope del filtro =======================
void FilterScope::timerCallback()
{
    float fc = proc.displayCutoff.load();
    float v = juce::jlimit (0.0f, 1.0f, (std::log2 (juce::jmax (40.0f, fc)) - std::log2 (40.0f)) / (std::log2 (16000.0f) - std::log2 (40.0f)));
    hist.remove (0); hist.add (v);
    repaint();
}

void FilterScope::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (pal::screen); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (pal::rim); g.drawRoundedRectangle (r.reduced (1.0f), 6.0f, 2.0f);
    auto in = r.reduced (8.0f, 8.0f);
    float px = in.getWidth() / (float) hist.size();
    for (int i = 0; i < hist.size(); ++i)
    {
        float y = in.getBottom() - hist[i] * in.getHeight();
        g.setColour ((i == hist.size() - 1 ? pal::yellow : pal::aqua).withAlpha (0.35f + 0.65f * (float) i / (float) hist.size()));
        g.fillRect (juce::Rectangle<float> (in.getX() + i * px, y - 1.5f, juce::jmax (2.0f, px), 3.0f));
    }
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    for (int yy = 0; yy < getHeight(); yy += 3) g.fillRect (0, yy, getWidth(), 1);
    float fc = proc.displayCutoff.load();
    auto txt = fc >= 19000 ? juce::String ("OPEN") : (fc >= 1000 ? juce::String (fc / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (fc)));
    g.setFont (RetroFonts::pixel (7.0f)); g.setColour (pal::yellow);
    g.drawText ("CUTOFF " + txt, getLocalBounds().reduced (8, 6), juce::Justification::topRight);
}

// ======================= pannello principale =======================
MainPanel::MainPanel (PaffettiProcessor& p)
    : proc (p), screen (p),
      dlySync (p.apvts, "dlySync", { "SYNC" }),
      dlyPing (p.apvts, "dlyPing", { "PING" }),
      dlySweepDiv (p.apvts, "dlySweepDiv", { "2", "8", "32" }),
      phSync (p.apvts, "phSync", { "SYNC" }),
      phStages (p.apvts, "phStages", { "4", "8", "12" }),
      flSync (p.apvts, "flSync", { "SYNC" }),
      poly (p.apvts, "poly", { "1", "4", "8" }),
      fltMode (p.apvts, "fltMode", { "LP", "BP", "HP" }),
      lfoShape (p.apvts, "lfoShape", { "SIN", "TRI", "RMP", "S&H" }),
      lfoSync (p.apvts, "lfoSync", { "SYNC" }),
      spType (p.apvts, "spType", { "TANK", "LONG", "MK1" }),
      presetBar (p), langChips (p), routing (p), scope (p), meter (p), keyboard (p)
{
    for (auto* s : { &sStab, &sDelay, &sFilter, &sPhaser, &sFlanger, &sSpring, &sOut }) addAndMakeVisible (s);
    addAndMakeVisible (screen);
    addAndMakeVisible (presetBar);
    setWantsKeyboardFocus (true);
    for (auto* b : { &prevB, &nextB, &randB, &mineB, &routeB, &saveB, &diceB }) addAndMakeVisible (b);
    routeB.onClick = [this] { toggleRouting(); };
    saveB.onClick = [this] { askSavePreset(); };
    diceB.onClick = [this] { presetBar.randomPreset(); screen.wake(); };
    addAndMakeVisible (langChips);
    langChips.onChange = [this] { applyLanguage(); };
    addChildComponent (routing);
    routing.onClose = [this] { toggleRouting(); };
    routing.onChange = [this] { timerCallback(); };
    prevB.onClick = [this] { screen.step (-1); };
    nextB.onClick = [this] { screen.step (1); };
    randB.onClick = [this] { screen.randomPick(); };
    mineB.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (TR ("Choose the folder with your samples"), proc.getLibrary().getUserFolder());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f.isDirectory()) { proc.setUserFolder (f); screen.showCategory ("MY"); }
            });
    };

    auto mk = [&] (Section& s, const char* id, const char* label) -> Knob*
    {
        auto* k = knobs.add (new Knob (proc.apvts, id, label));
        s.addAndMakeVisible (k);
        return k;
    };
    mk (sStab, "attack", "ATTACK"); mk (sStab, "decay", "DECAY"); mk (sStab, "release", "REL");
    mk (sStab, "tune", "TUNE"); mk (sStab, "drift", "DRIFT");
    dlyDiv = mk (sDelay, "dlyDiv", "TIME"); dlyMs = mk (sDelay, "dlyMs", "TIME");
    mk (sDelay, "dlyFeed", "FEED"); mk (sDelay, "dlyWow", "WOW"); mk (sDelay, "dlyTone", "TONE"); mk (sDelay, "dlySweep", "SWEEP"); mk (sDelay, "dlyMix", "MIX");
    mk (sFilter, "cutoff", "CUTOFF"); mk (sFilter, "reso", "RESO"); mk (sFilter, "fltEnv", "ENV"); mk (sFilter, "fltDecay", "E.DEC");
    mk (sFilter, "fltRand", "RANDOM");
    lfoDiv = mk (sFilter, "lfoDiv", "LFO"); lfoHz = mk (sFilter, "lfoHz", "LFO"); mk (sFilter, "lfoDepth", "DEPTH");
    phDiv = mk (sPhaser, "phDiv", "RATE"); phHz = mk (sPhaser, "phHz", "RATE");
    mk (sPhaser, "phDepth", "DEPTH"); mk (sPhaser, "phFeed", "FEED"); mk (sPhaser, "phMix", "MIX");
    flDiv = mk (sFlanger, "flDiv", "RATE"); flHz = mk (sFlanger, "flHz", "RATE");
    mk (sFlanger, "flDepth", "DEPTH"); mk (sFlanger, "flFeed", "FEED"); mk (sFlanger, "flMix", "MIX");
    mk (sSpring, "spMix", "SPRING"); mk (sSpring, "spDecay", "DECAY"); mk (sSpring, "sat", "SATUR"); mk (sSpring, "hiss", "HISS");
    mk (sOut, "low", "LOW"); mk (sOut, "high", "HIGH"); mk (sOut, "volume", "VOLUME");

    sDelay.addAndMakeVisible (dlySync); sDelay.addAndMakeVisible (dlyPing); sDelay.addAndMakeVisible (dlySweepDiv);
    sFilter.addAndMakeVisible (fltMode); sFilter.addAndMakeVisible (lfoShape); sFilter.addAndMakeVisible (lfoSync); sFilter.addAndMakeVisible (scope);
    sPhaser.addAndMakeVisible (phSync); sPhaser.addAndMakeVisible (phStages);
    sFlanger.addAndMakeVisible (flSync);
    sSpring.addAndMakeVisible (spType);
    sOut.addAndMakeVisible (meter);
    addAndMakeVisible (poly);
    addAndMakeVisible (keyboard);
    applyLanguage();
    timerCallback();
    startTimerHz (10);
}

void MainPanel::applyLanguage()
{
    seenLang = lang::get();
    mineB.setButtonText (TR ("+ MY SAMPLES"));
    saveB.setButtonText (TR ("SAVE"));
    routeB.setButtonText (routing.isVisible() ? TR ("CLOSE") : juce::String ("ROUTING"));
    randB.setTooltip (TR ("Random stab from the whole library"));
    diceB.setTooltip (TR ("Random preset"));
    repaint();
}

// ======================= lingua =======================
void LangChips::paint (juce::Graphics& g)
{
    for (int i = 0; i < lang::count; ++i)
    {
        auto r = chipRect (i);
        const bool on = i == lang::get();
        g.setColour (on ? pal::aqua : pal::panel); g.fillRect (r);
        g.setColour (on ? pal::aqua : pal::rim.brighter (0.2f)); g.drawRect (r, 2);
        pixelText (g, lang::chip (i), r, 6.0f, on ? pal::bg : pal::tan, juce::Justification::centred);
    }
}

void LangChips::mouseDown (const juce::MouseEvent& e)
{
    for (int i = 0; i < lang::count; ++i)
        if (chipRect (i).contains (e.getPosition()))
        {
            proc.setLanguage (i);
            if (onChange) onChange();
            repaint();
            return;
        }
}

bool MainPanel::keyPressed (const juce::KeyPress& k)
{
    const int code = k.getKeyCode();
    screen.wake();
    // su su giu giu sinistra destra sinistra destra B A
    keyTrail.add (code);
    if (keyTrail.size() > 10) keyTrail.remove (0);
    static const int secret[10] = { juce::KeyPress::upKey, juce::KeyPress::upKey, juce::KeyPress::downKey, juce::KeyPress::downKey,
                                    juce::KeyPress::leftKey, juce::KeyPress::rightKey, juce::KeyPress::leftKey, juce::KeyPress::rightKey, 'B', 'A' };
    if (keyTrail.size() == 10)
    {
        bool match = true;
        for (int i = 0; i < 10; ++i) if (juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) keyTrail[i]) != secret[i]) match = false;
        if (match) { screen.startInvaders(); keyTrail.clear(); return true; }
    }
    if (code == juce::KeyPress::escapeKey && routing.isVisible()) { toggleRouting(); return true; }
    if (code == juce::KeyPress::downKey)     { screen.step (1);  return true; }
    if (code == juce::KeyPress::upKey)       { screen.step (-1); return true; }
    if (code == juce::KeyPress::rightKey)    { screen.stepCategory (1);  return true; }
    if (code == juce::KeyPress::leftKey)     { screen.stepCategory (-1); return true; }
    if (code == juce::KeyPress::pageDownKey) { presetBar.step (1);  return true; }
    if (code == juce::KeyPress::pageUpKey)   { presetBar.step (-1); return true; }
    return false;
}

void MainPanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    // doppio clic sul titolo: cambia il colore dei fosfori dello schermo (ambra, verde, acqua)
    if (e.y < 64 && e.x < 440) screen.cyclePhosphor();
}

void MainPanel::toggleRouting()
{
    bool show = ! routing.isVisible();
    routing.setVisible (show);
    if (show) routing.toFront (false);
    routeB.setButtonText (show ? TR ("CLOSE") : juce::String ("ROUTING"));
    grabKeyboardFocus();
}

void MainPanel::askSavePreset()
{
    auto* aw = new juce::AlertWindow (TR ("SAVE PRESET"), TR ("Name of your preset (sound, knobs and FX order):"), juce::MessageBoxIconType::NoIcon, this);
    auto& ps = proc.getPresets();
    juce::String suggest = juce::isPositiveAndBelow (proc.getPresetIndex(), ps.size()) ? ps[proc.getPresetIndex()].name + " BL" : proc.getSelectedName();
    aw->addTextEditor ("name", suggest);
    aw->addButton (TR ("SAVE"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton (TR ("CANCEL"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<MainPanel> safe (this);
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([safe, aw] (int r)
    {
        if (safe == nullptr || r != 1) return;
        auto name = aw->getTextEditorContents ("name");
        if (! safe->proc.saveUserPreset (name))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, TR ("SAVE PRESET"), TR ("Could not save the preset."));
        safe->presetBar.repaint();
    }), true);
}

void MainPanel::timerCallback()
{
    // lingua cambiata (anche da un'altra finestra del plugin): si aggiornano i testi
    if (seenLang != lang::get()) applyLanguage();
    // spie e posizione nella catena effetti
    {
        auto g = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
        auto order = proc.getFxOrder();
        auto posOf = [&] (int b) { for (int i = 0; i < (int) order.size(); ++i) if (order[(size_t) i] == b) return i + 1; return 0; };
        bool filterOn = ! (g ("fltMode") < 0.5f && g ("cutoff") >= 19000.0f && g ("fltEnv") < 0.01f && g ("lfoDepth") < 0.01f && g ("reso") < 0.05f);
        struct S { Section* s; bool on; int pos; };
        const S st[] = {
            { &sStab, proc.playheads[0].load() >= 0.0f, 0 },
            { &sDelay, g ("dlyMix") > 0.001f, posOf (PaffettiProcessor::fxDelay) },
            { &sFilter, filterOn, posOf (PaffettiProcessor::fxFilter) },
            { &sPhaser, g ("phMix") > 0.001f, posOf (PaffettiProcessor::fxPhaser) },
            { &sFlanger, g ("flMix") > 0.001f, posOf (PaffettiProcessor::fxFlanger) },
            { &sSpring, g ("spMix") > 0.001f || g ("sat") > 0.001f || g ("hiss") > 0.001f, juce::jmin (posOf (PaffettiProcessor::fxSpring), posOf (PaffettiProcessor::fxTape)) },
            { &sOut, proc.meterPeak.load() > 0.001f, 0 } };
        for (auto& x : st)
            if (x.s->led != x.on || x.s->chainPos != x.pos) { x.s->led = x.on; x.s->chainPos = x.pos; x.s->repaint(); }
        auto sc = "1UP " + juce::String (proc.notesPlayed.load()).paddedLeft ('0', 6);
        if (sc != scoreText) { scoreText = sc; repaint (150, 8, 200, 16); }
    }
    auto on = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    dlyDiv->setVisible (on ("dlySync")); dlyMs->setVisible (! on ("dlySync"));
    phDiv->setVisible (on ("phSync"));   phHz->setVisible (! on ("phSync"));
    flDiv->setVisible (on ("flSync"));   flHz->setVisible (! on ("flSync"));
    lfoDiv->setVisible (on ("lfoSync")); lfoHz->setVisible (! on ("lfoSync"));

    auto bt = "SYNC " + juce::String (proc.hostBpm.load(), 1);
    juce::String ct;
    int ln = proc.lastNote.load();
    static const char* names[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    if (auto s = proc.getCurrentSample())
    {
        auto chord = s->name.fromFirstOccurrenceOf (" ", false, false);
        if (chord.isEmpty()) chord = s->name;
        if (ln >= 0)
        {
            int home = 60 + s->rootMidi % 12;
            int shift = ln - home + (int) proc.apvts.getRawParameterValue ("tune")->load();
            int rootPc = ((s->rootMidi % 12) + shift % 12 + 24) % 12;
            // sostituisce la nota iniziale del nome con quella suonata
            int skip = (chord.length() > 1 && (chord[1] == 'b' || chord[1] == '#')) ? 2 : 1;
            auto qual = chord.substring (skip);
            ct = juce::String (names[ln % 12]) + juce::String (ln / 12 - 2) + " > " + names[rootPc] + qual;
        }
        else ct = "C3 > " + chord;
    }
    if (bt != bpmText || ct != chordText) { bpmText = bt; chordText = ct; repaint(); }
}

void MainPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.fillAll (pal::body);
    // testata
    auto head = r.removeFromTop (70);
    g.setColour (pal::bg); g.fillRect (head);
    g.setColour (pal::edge); g.fillRect (head.removeFromBottom (6));
    const juce::Colour stripes[] = { pal::yellow, pal::orange, pal::red, pal::aqua, pal::green };
    for (int i = 0; i < 5; ++i) { g.setColour (stripes[i]); g.fillRect (22 + i * 26, 13, 26, 6); }
    g.setFont (RetroFonts::pixel (20.0f));
    const juce::String title = "PAFFETTI DUB CHORDS";
    g.setColour (juce::Colour (0xff6b2a0c)); g.drawText (title, 28, 30, 600, 26, juce::Justification::centredLeft);
    g.setColour (pal::red);                  g.drawText (title, 25, 27, 600, 26, juce::Justification::centredLeft);
    g.setColour (pal::yellow);               g.drawText (title, 22, 24, 600, 26, juce::Justification::centredLeft);

    pixelText (g, scoreText, { 162, 8, 190, 14 }, 7.0f, (proc.notesPlayed.load() / 16) % 2 ? pal::orange : pal::red);
    pixelText (g, "POWERED BY", { 852, 20, 136, 12 }, 8.0f, pal::tan, juce::Justification::centredRight);
    pixelText (g, "BLACK LOOPS", { 852, 36, 136, 12 }, 8.0f, pal::cream, juce::Justification::centredRight);
    g.setColour (pal::green.withAlpha (0.35f)); g.fillEllipse (995.0f, 23.0f, 22.0f, 22.0f);
    g.setColour (pal::green); g.fillRect (1000, 28, 12, 12);
    g.setColour (pal::edge); g.drawRect (1000, 28, 12, 12, 2);
    pixelText (g, bpmText.replace ("SYNC ", ""), { 1020, 22, 90, 12 }, 8.0f, pal::green);
    pixelText (g, "BPM SYNC", { 1020, 36, 90, 12 }, 6.0f, pal::tan);

    // viti del pannello
    for (auto p : { juce::Point<float> (8.0f, 78.0f), juce::Point<float> ((float) getWidth() - 8.0f, 78.0f),
                    juce::Point<float> (8.0f, (float) getHeight() - 8.0f), juce::Point<float> ((float) getWidth() - 8.0f, (float) getHeight() - 8.0f) })
    {
        g.setColour (pal::edge); g.fillEllipse (p.x - 5.0f, p.y - 4.0f, 10.0f, 10.0f);
        g.setColour (pal::rim.brighter (0.5f)); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (pal::edge); g.drawLine (p.x - 3.0f, p.y + 3.0f, p.x + 3.0f, p.y - 3.0f, 1.5f);
    }
    // linea incisa sotto la testata
    g.setColour (juce::Colour (0xff4a2c15)); g.fillRect (0, 72, getWidth(), 2);

    // cornice dello schermo
    auto frame = juce::Rectangle<int> (18, 84, 430, 526);
    g.setColour (pal::red); g.fillRect (frame.expanded (3));
    g.setColour (pal::edge); g.fillRect (frame);
    g.setColour (juce::Colour (0xff6b3d18)); g.drawRect (frame.reduced (2), 3);

    // area tastiera
    pixelText (g, TR ("KEY = CHORD"), { 18, 650, 140, 14 }, 7.0f, pal::tan);
    pixelText (g, TR ("LANGUAGE"), { 1028, 634, 76, 12 }, 6.0f, pal::tan);
    g.setFont (RetroFonts::vt (22.0f)); g.setColour (pal::yellow);
    g.drawFittedText (chordText, { 18, 668, 136, 44 }, juce::Justification::topLeft, 2);
    pixelText (g, "POLY", { 1040, 696, 60, 12 }, 7.0f, pal::tan, juce::Justification::centredRight);
    pixelText (g, "MODEL PDC-86  -  BLACK LOOPS ELECTRONICS", { 166, 768, 600, 10 }, 6.0f, pal::rim.brighter (0.7f));
    pixelText (g, "COLOR DISPLAY", { 18, 600, 430, 10 }, 6.0f, pal::rim.brighter (0.7f), juce::Justification::centred);
    pixelText (g, "v0.4", { 1040, 752, 60, 12 }, 6.0f, pal::rim.brighter (0.5f), juce::Justification::centredRight);
}

void MainPanel::resized()
{
    screen.setBounds (30, 96, 406, 452);
    presetBar.setBounds (450, 10, 280, 48);
    diceB.setBounds (736, 14, 38, 40);
    saveB.setBounds (780, 14, 66, 40);
    routeB.setBounds (212, 560, 82, 36);
    routing.setBounds (18, 84, 430, 526);
    prevB.setBounds (30, 560, 40, 36); nextB.setBounds (76, 560, 40, 36); randB.setBounds (122, 560, 84, 36);
    mineB.setBounds (300, 560, 136, 36);
    langChips.setBounds (1028, 649, 76, 43);

    const int gx = 462, gy = 84, cw = 315, gap = 10, rh = 124, rs = 134;
    sStab.setBounds    (gx,            gy,          cw, rh);
    sDelay.setBounds   (gx + cw + gap, gy,          cw, rh);
    sFilter.setBounds  (gx,            gy + rs,     cw * 2 + gap, rh);
    sPhaser.setBounds  (gx,            gy + rs * 2, cw, rh);
    sFlanger.setBounds (gx + cw + gap, gy + rs * 2, cw, rh);
    sSpring.setBounds  (gx,            gy + rs * 3, cw, rh);
    sOut.setBounds     (gx + cw + gap, gy + rs * 3, cw, rh);

    auto knobsOf = [this] (Section& s) { juce::Array<Knob*> a; for (auto* k : knobs) if (k->getParentComponent() == &s) a.add (k); return a; };
    auto row = [] (juce::Array<Knob*> ks, int x0, int step, int y)
    {
        int x = x0;
        for (auto* k : ks) { k->setBounds (x, y, 48, 78); x += step; }
    };
    row (knobsOf (sStab), 12, 58, 38);

    // delay: TIME (div e ms sovrapposti) + 5 manopole
    dlyDiv->setBounds (12, 38, 48, 78); dlyMs->setBounds (12, 38, 48, 78);
    { auto ks = knobsOf (sDelay); int x = 61; for (int i = 2; i < ks.size(); ++i) { ks[i]->setBounds (x, 38, 48, 78); x += 49; } }
    {
        int w3 = dlySweepDiv.preferredWidth(), w2 = dlyPing.preferredWidth(), w1 = dlySync.preferredWidth();
        int x = sDelay.getWidth() - 12 - w3; dlySweepDiv.setBounds (x, 12, w3, 20);
        x -= 6 + w2; dlyPing.setBounds (x, 12, w2, 20);
        x -= 6 + w1; dlySync.setBounds (x, 12, w1, 20);
    }

    // dub filter: 6 manopole + LFO (div/hz sovrapposti) + scope
    {
        auto ks = knobsOf (sFilter);   // cutoff, reso, env, e.dec, random, lfoDiv, lfoHz, depth
        int x = 12;
        for (int i = 0; i < 5; ++i) { ks[i]->setBounds (x, 38, 48, 78); x += 56; }
        lfoDiv->setBounds (x, 38, 48, 78); lfoHz->setBounds (x, 38, 48, 78); x += 56;
        ks[7]->setBounds (x, 38, 48, 78); x += 64;
        scope.setBounds (x, 40, sFilter.getWidth() - x - 14, 72);
        int w3 = lfoSync.preferredWidth(), w2 = lfoShape.preferredWidth(), w1 = fltMode.preferredWidth();
        int cx = sFilter.getWidth() - 12 - w3; lfoSync.setBounds (cx, 12, w3, 20);
        cx -= 8 + w2; lfoShape.setBounds (cx, 12, w2, 20);
        cx -= 14 + w1; fltMode.setBounds (cx, 12, w1, 20);
    }

    phDiv->setBounds (12, 38, 48, 78); phHz->setBounds (12, 38, 48, 78);
    { auto ks = knobsOf (sPhaser); int x = 61; for (int i = 2; i < ks.size(); ++i) { ks[i]->setBounds (x, 38, 48, 78); x += 49; } }
    phSync.setBounds (sPhaser.getWidth() - 12 - phSync.preferredWidth() - phStages.preferredWidth() - 8, 12, phSync.preferredWidth(), 20);
    phStages.setBounds (sPhaser.getWidth() - 12 - phStages.preferredWidth(), 12, phStages.preferredWidth(), 20);

    flDiv->setBounds (12, 38, 48, 78); flHz->setBounds (12, 38, 48, 78);
    { auto ks = knobsOf (sFlanger); int x = 61; for (int i = 2; i < ks.size(); ++i) { ks[i]->setBounds (x, 38, 48, 78); x += 49; } }
    flSync.setBounds (sFlanger.getWidth() - 12 - flSync.preferredWidth(), 12, flSync.preferredWidth(), 20);

    row (knobsOf (sSpring), 12, 49, 38);
    spType.setBounds (sSpring.getWidth() - 12 - spType.preferredWidth(), 12, spType.preferredWidth(), 20);
    row (knobsOf (sOut), 12, 49, 38);
    meter.setBounds (200, 48, 90, 62);

    keyboard.setBounds (166, 632, 856, 134);
    poly.setBounds (1100 - poly.preferredWidth(), 714, poly.preferredWidth(), 20);
}

// ======================= editor =======================
PaffettiEditor::PaffettiEditor (PaffettiProcessor& p) : AudioProcessorEditor (p), panel (p)
{
    setLookAndFeel (&lnf);
    setOpaque (true);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, W, H);
    constrainer.setFixedAspectRatio ((double) W / H);
    constrainer.setSizeLimits (W * 3 / 5, H * 3 / 5, W * 3 / 2, H * 3 / 2);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (W, H);
}

PaffettiEditor::~PaffettiEditor() { setLookAndFeel (nullptr); }

void PaffettiEditor::parentHierarchyChanged()
{
    // appena la finestra è sullo schermo, il pannello prende i tasti (frecce)
    juce::Component::SafePointer<MainPanel> safe (&panel);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr && safe->isShowing()) safe->grabKeyboardFocus(); });
}

void PaffettiEditor::paint (juce::Graphics& g) { g.fillAll (pal::body); }

void PaffettiEditor::resized()
{
    float s = (float) getWidth() / (float) W;
    panel.setTransform (juce::AffineTransform::scale (s));
}
