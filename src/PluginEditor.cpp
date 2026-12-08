#include "PluginEditor.h"
#include "BinaryData.h"

static juce::String U (const char* s) { return juce::String::fromUTF8 (s); }

// ---------------------------------------------------------------------------
// Fontes (Inter + JetBrains Mono, embutidas)

static juce::Typeface::Ptr loadTf (const char* data, int size)
{
    return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
}

static juce::Font makeFont (juce::Typeface::Ptr tf, float h, float kern)
{
    return juce::Font (juce::FontOptions (tf).withHeight (h).withKerningFactor (kern));
}

juce::Font Fonts::light (float h, float k)   { static auto tf = loadTf (BinaryData::InterLight_ttf, BinaryData::InterLight_ttfSize); return makeFont (tf, h, k); }
juce::Font Fonts::regular (float h, float k) { static auto tf = loadTf (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize); return makeFont (tf, h, k); }
juce::Font Fonts::semi (float h, float k)    { static auto tf = loadTf (BinaryData::InterSemiBold_ttf, BinaryData::InterSemiBold_ttfSize); return makeFont (tf, h, k); }
juce::Font Fonts::bold (float h, float k)    { static auto tf = loadTf (BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize); return makeFont (tf, h, k); }
juce::Font Fonts::mono (float h, float k)    { static auto tf = loadTf (BinaryData::JetBrainsMonoMedium_ttf, BinaryData::JetBrainsMonoMedium_ttfSize); return makeFont (tf, h, k); }

// ---------------------------------------------------------------------------
// LookAndFeel

RackLnf::RackLnf()
{
    setColour (juce::PopupMenu::backgroundColourId, Pal::panel);
    setColour (juce::PopupMenu::textColourId, Pal::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Pal::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, Pal::bgBottom);
    setColour (juce::ResizableWindow::backgroundColourId, Pal::bgBottom);
}

juce::Typeface::Ptr RackLnf::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return Fonts::regular (14.0f).getTypefacePtr();
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void RackLnf::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const auto style = b.getProperties()["style"].toString();
    const bool on = b.getToggleState();

    juce::Colour fill = on ? Pal::accent : Pal::panel;
    juce::Colour line = on ? Pal::accent : Pal::border;
    if (style == "outline") { fill = on ? Pal::accent.withAlpha (0.18f) : juce::Colours::transparentBlack; line = Pal::accent; }
    if (style == "ghost")   { fill = on ? Pal::text : juce::Colours::transparentBlack; line = on ? Pal::text : Pal::border; }

    if (over && ! on) fill = fill == juce::Colours::transparentBlack ? Pal::panel.withAlpha (0.6f) : fill.brighter (0.06f);
    if (down) fill = fill.brighter (0.12f);

    g.setColour (fill);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (line);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    if (style.isEmpty() && ! on)
    {
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRect (r.removeFromBottom (2.0f).reduced (4.0f, 0.0f));
    }
}

void RackLnf::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto style = b.getProperties()["style"].toString();
    const bool on = b.getToggleState();
    juce::Colour c = Pal::text.withAlpha (0.85f);
    if (style.isEmpty() && on) c = Pal::bgBottom;
    if (style == "outline") c = Pal::accent;
    if (style == "ghost") c = on ? Pal::bgBottom : Pal::muted;
    if (! b.isEnabled()) c = c.withAlpha (0.35f);
    g.setColour (c);
    g.setFont (Fonts::semi (10.5f, 0.1f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

void RackLnf::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const float size = (float) juce::jmin (w, h);
    const auto c = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).getCentre();
    const float rOuter = size * 0.5f - 2.0f;
    const float rKnob = rOuter - 5.0f;
    const float angle = start + pos * (end - start);

    juce::Path track;
    track.addCentredArc (c.x, c.y, rOuter, rOuter, 0.0f, start, end, true);
    g.setColour (Pal::border);
    g.strokePath (track, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path value;
    value.addCentredArc (c.x, c.y, rOuter, rOuter, 0.0f, start, angle, true);
    g.setColour (Pal::accent);
    g.strokePath (value, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e2f35), c.x, c.y - rKnob, juce::Colour (0xff1d1e22), c.x, c.y + rKnob, false));
    g.fillEllipse (c.x - rKnob, c.y - rKnob, rKnob * 2, rKnob * 2);
    g.setColour (juce::Colour (0xff3a3b41));
    g.drawEllipse (c.x - rKnob, c.y - rKnob, rKnob * 2, rKnob * 2, 1.0f);
    g.setColour (juce::Colour (0xff1a1b1f));
    const float rIn = rKnob * 0.68f;
    g.fillEllipse (c.x - rIn, c.y - rIn, rIn * 2, rIn * 2);

    const float px = c.x + std::sin (angle) * (rKnob - 4.0f);
    const float py = c.y - std::cos (angle) * (rKnob - 4.0f);
    g.setColour (Pal::accent);
    g.drawLine (c.x + std::sin (angle) * rIn * 0.2f, c.y - std::cos (angle) * rIn * 0.2f, px, py, 2.4f);
}

void RackLnf::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                juce::Slider::SliderStyle, juce::Slider&)
{
    const float cx = (float) x + (float) w * 0.5f;
    g.setColour (juce::Colour (0xff0d0e10));
    g.fillRoundedRectangle (cx - 2.0f, (float) y, 4.0f, (float) h, 2.0f);
    g.setColour (Pal::accent.withAlpha (0.85f));
    g.fillRoundedRectangle (cx - 1.5f, pos, 3.0f, (float) (y + h) - pos, 1.5f);

    for (int i = 0; i <= 10; ++i)
    {
        const float ty = (float) y + (float) h * (float) i / 10.0f;
        g.setColour (Pal::dim.withAlpha (0.5f));
        g.drawHorizontalLine ((int) ty, cx + 7.0f, cx + (i % 5 == 0 ? 13.0f : 10.0f));
    }

    juce::Rectangle<float> cap (cx - 11.0f, pos - 6.0f, 22.0f, 12.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45464c), cap.getX(), cap.getY(), juce::Colour (0xff2a2b30), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.5f);
    g.setColour (Pal::text.withAlpha (0.9f));
    g.fillRect (cap.getX() + 3.0f, pos - 0.5f, cap.getWidth() - 6.0f, 1.0f);
}

// ---------------------------------------------------------------------------

void LearnSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (1, U ("Aprender MIDI  (atual: ") + (mapping ? mapping() : juce::String ("--")) + ")");
        m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r) { if (r == 1 && onLearn) onLearn(); });
        return;
    }
    juce::Slider::mouseDown (e);
}

// ---------------------------------------------------------------------------
// Pads

int PadComp::padIndex() const { return editor.proc.viewBank.load() * 16 + index; }

void PadComp::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const auto base = Pal::pad.interpolatedWith (juce::Colour (0xff4a2620), juce::jlimit (0.0f, 1.0f, flash));
    g.setGradientFill (juce::ColourGradient (base.brighter (0.05f), r.getX(), r.getY(), base.darker (0.15f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 7.0f);

    if (selected || scanTarget)
    {
        g.setColour (Pal::accent.withAlpha (0.10f + 0.25f * flash));
        g.fillRoundedRectangle (r, 7.0f);
    }

    g.setColour (juce::Colour (0xff17181b));
    g.fillRoundedRectangle (r.getX() + 5.0f, r.getBottom() - 4.0f, r.getWidth() - 10.0f, 2.0f, 1.0f);

    juce::Colour line = Pal::border;
    float thick = 1.0f;
    if (selected)     { line = Pal::accent; thick = 1.6f; }
    if (scanTarget || learning)
    {
        const float pulse = 0.55f + 0.45f * std::sin ((float) juce::Time::getMillisecondCounter() * 0.008f);
        line = Pal::accent.withAlpha (pulse); thick = 2.0f;
    }
    if (dragOver) { line = Pal::text; thick = 2.0f; }
    g.setColour (line);
    g.drawRoundedRectangle (r, 7.0f, thick);

    g.setColour (Pal::dim);
    g.setFont (Fonts::mono (9.5f));
    g.drawText (noteText, r.reduced (10.0f, 8.0f), juce::Justification::topLeft, false);

    if (custom)
    {
        g.setColour (Pal::accent);
        g.fillEllipse (r.getRight() - 15.0f, r.getY() + 10.0f, 5.0f, 5.0f);
    }

    g.setColour (selected ? Pal::text : Pal::text.withAlpha (0.78f));
    g.setFont (Fonts::semi (10.5f, 0.08f));
    g.drawFittedText (name, r.reduced (8.0f, 0.0f).removeFromBottom (32.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void PadComp::mouseDown (const juce::MouseEvent& e)
{
    const int pad = padIndex();
    if (e.mods.isPopupMenu()) { editor.showPadMenu (pad); return; }
    editor.proc.selectedPad.store (pad);
    editor.proc.triggerFromUI (pad);
}

bool PadComp::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void PadComp::filesDropped (const juce::StringArray& files, int, int)
{
    dragOver = false;
    const int pad = padIndex();
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg"))
        {
            editor.proc.loadCustomSample (pad, juce::File (f));
            editor.proc.selectedPad.store (pad);
            break;
        }
    repaint();
}

// ---------------------------------------------------------------------------
// Display LCD

void LcdComp::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Pal::lcd);
    g.fillRoundedRectangle (r, 9.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0, 0, juce::Colours::transparentBlack, 0, 14.0f, false));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (juce::Colour (0xff2a2b30));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);

    auto in = r.reduced (18.0f, 14.0f);
    auto top = in.removeFromTop (14.0f);
    g.setFont (Fonts::mono (11.0f));
    g.setColour (Pal::muted);
    g.drawText (topLeft, top, juce::Justification::centredLeft, true);
    g.drawText (topRight, top, juce::Justification::centredRight, true);

    in.removeFromTop (8.0f);
    g.setColour (Pal::accent);
    g.setFont (Fonts::mono (24.0f, 0.02f));
    g.drawFittedText (big, in.removeFromTop (32.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    in.removeFromTop (6.0f);

    if (detail.isNotEmpty())
    {
        g.setColour (Pal::text.withAlpha (0.8f));
        g.setFont (Fonts::regular (12.5f));
        g.drawFittedText (detail, in.withTrimmedRight (60.0f).toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
        return;
    }

    if (! peaks.empty())
    {
        const float mid = in.getCentreY(), amp = in.getHeight() * 0.5f;
        juce::Path p;
        const int n = (int) peaks.size();
        p.startNewSubPath (in.getX(), mid);
        for (int i = 0; i < n; ++i)
            p.lineTo (in.getX() + in.getWidth() * (float) i / (float) (n - 1), mid - peaks[(size_t) i] * amp);
        for (int i = n - 1; i >= 0; --i)
            p.lineTo (in.getX() + in.getWidth() * (float) i / (float) (n - 1), mid + peaks[(size_t) i] * amp);
        p.closeSubPath();
        g.setColour (Pal::accent.withAlpha (0.22f));
        g.fillPath (p);
        g.setColour (Pal::accent.withAlpha (0.9f));
        g.strokePath (p, juce::PathStrokeType (1.0f));
        g.setColour (Pal::accent.withAlpha (0.15f));
        g.drawHorizontalLine ((int) mid, in.getX(), in.getRight());
    }
}

// ---------------------------------------------------------------------------
// Editor

static const char* knobNames[5] = { "VOLUME", "PITCH", "DECAY", "PAN", "TONE" };

M08Editor::M08Editor (M08Processor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (rack);
    rack.addAndMakeVisible (lcd);
    rack.addAndMakeVisible (exitLearn);
    exitLearn.getProperties().set ("style", "outline");
    exitLearn.onClick = [this] { proc.stopScan(); proc.cancelLearn(); };

    const auto& kits = M08::getKits();
    for (int i = 0; i < M08::numKits; ++i)
    {
        auto& b = kitButtons[(size_t) i];
        b.setButtonText (kits[(size_t) i].name);
        b.onClick = [this, i] { proc.selectKit (i); };
        rack.addAndMakeVisible (b);
    }

    scanButton.getProperties().set ("style", "outline");
    scanButton.setTooltip (U ("Clique: SCAN guiado da controladora. Botão direito: mais opções."));
    scanButton.onClick = [this]
    {
        if (juce::ModifierKeys::getCurrentModifiers().isPopupMenu()) { showScanMenu(); return; }
        if (proc.isScanning()) proc.skipScanSection();
        else proc.startScan();
    };
    rack.addAndMakeVisible (scanButton);

    for (int i = 0; i < 5; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        k.setRange (M08Processor::padParamRange (i).start, M08Processor::padParamRange (i).end);
        k.setDoubleClickReturnValue (true, M08Processor::padParamDefault (i));
        k.setMouseDragSensitivity (220);
        k.onValueChange = [this, i]
        {
            if (updatingKnobs) return;
            proc.setPadParam (proc.selectedPad.load(), i, (float) knobs[(size_t) i].getValue());
            shownParams = -1;
        };
        k.onLearn = [this, i] { proc.learnCtrl (M08Processor::CKnob0 + i); };
        k.mapping = [this, i] { return proc.getCtrlDescription (M08Processor::CKnob0 + i); };
        rack.addAndMakeVisible (k);
    }

    static const char* ids[8] = { "g0", "g1", "g2", "g3", "g4", "g5", "g6", "master" };
    for (int i = 0; i < 8; ++i)
    {
        auto& f = faders[(size_t) i];
        f.setSliderStyle (juce::Slider::LinearVertical);
        f.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        f.onLearn = [this, i] { proc.learnCtrl (M08Processor::CFader0 + i); };
        f.mapping = [this, i] { return proc.getCtrlDescription (M08Processor::CFader0 + i); };
        rack.addAndMakeVisible (f);
        faderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], f));
        f.setDoubleClickReturnValue (true, i == 7 ? 0.9 : 1.0);
    }

    for (auto* b : { &bankA, &bankB, &velButton })
    {
        b->getProperties().set ("style", "ghost");
        rack.addAndMakeVisible (*b);
    }
    bankA.onClick = [this] { proc.viewBank.store (0); };
    bankB.onClick = [this] { proc.viewBank.store (1); };
    velButton.setTooltip ("Sensibilidade ao toque (velocity)");
    velButton.onClick = [this] { proc.velocitySensitive.store (! proc.velocitySensitive.load()); };

    loadButton.onClick = [this] { openSampleChooser (proc.selectedPad.load()); };
    restoreButton.onClick = [this] { proc.restoreFactorySound (proc.selectedPad.load()); };
    rack.addAndMakeVisible (loadButton);
    rack.addAndMakeVisible (restoreButton);

    for (int i = 0; i < 16; ++i)
    {
        pads.push_back (std::make_unique<PadComp> (*this, i));
        rack.addAndMakeVisible (*pads.back());
    }

    layout();

    setResizable (true, true);
    setResizeLimits (700, 448, 1600, 1024);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio (1000.0 / 640.0);
    setSize (1000, 640);

    timerCallback();
    startTimerHz (30);
}

M08Editor::~M08Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void M08Editor::paint (juce::Graphics& g) { g.fillAll (Pal::bgBottom); }

void M08Editor::resized()
{
    rack.setBounds (0, 0, 1000, 640);
    rack.setTransform (juce::AffineTransform::scale ((float) getWidth() / 1000.0f));
}

// Coordenadas base 1000 x 640
namespace L
{
    constexpr int lx = 28, lw = 476, rx = 532, rw = 440;
}

void M08Editor::layout()
{
    using namespace L;
    velButton.setBounds (lx + lw - 172, 33, 44, 22);
    lcd.setBounds (lx, 78, lw, 170);
    exitLearn.setBounds (lx + lw - 70, 78 + 170 - 38, 56, 26);

    const int kw = (lw - 4 * 8) / 5;
    for (int i = 0; i < 10; ++i)
    {
        juce::Rectangle<int> b (lx + (i % 5) * (kw + 8), 264 + (i / 5) * 44, kw, 36);
        if (i < M08::numKits) kitButtons[(size_t) i].setBounds (b);
        else scanButton.setBounds (b);
    }

    const int colW = lw / 5;
    for (int i = 0; i < 5; ++i)
        knobs[(size_t) i].setBounds (lx + i * colW + (colW - 62) / 2, 360, 62, 62);

    const int fw = lw / 8;
    for (int i = 0; i < 8; ++i)
        faders[(size_t) i].setBounds (lx + i * fw + (fw - 34) / 2, 474, 34, 106);

    bankA.setBounds (rx + rw - 64, 30, 28, 22);
    bankB.setBounds (rx + rw - 30, 30, 28, 22);

    const float cell = (float) (rw - 30) / 4.0f;
    for (int i = 0; i < 16; ++i)
    {
        const int row = 3 - i / 4, col = i % 4; // pad 1 no canto inferior esquerdo
        pads[(size_t) i]->setBounds ((int) ((float) rx + (float) col * (cell + 10.0f)), (int) (62.0f + (float) row * (cell + 10.0f)),
                                     (int) cell, (int) cell);
    }

    loadButton.setBounds (rx + rw - 196, 522, 94, 30);
    restoreButton.setBounds (rx + rw - 96, 522, 96, 30);
}

void M08Editor::Rack::paint (juce::Graphics& g)
{
    using namespace L;
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (Pal::bgTop, 0, 0, Pal::bgBottom, 0, r.getHeight(), false));
    g.fillRect (r);
    // textura sutil escovada
    for (int y = 0; y < getHeight(); y += 3)
    {
        g.setColour (juce::Colours::white.withAlpha ((y % 9 == 0) ? 0.012f : 0.006f));
        g.drawHorizontalLine (y, 0.0f, r.getWidth());
    }

    // logo
    g.setFont (Fonts::bold (32.0f, 0.04f));
    g.setColour (Pal::text);
    g.drawText ("M", lx, 22, 30, 40, juce::Justification::centredLeft);
    g.setColour (Pal::accent);
    g.drawText ("08", lx + 29, 22, 60, 40, juce::Justification::centredLeft);

    // MIDI LED + nome do dispositivo
    const float ledX = (float) (lx + lw - 116), ledY = 40.0f;
    g.setColour (Pal::accent.withAlpha (0.15f + 0.85f * ed.led));
    g.fillEllipse (ledX, ledY, 8.0f, 8.0f);
    if (ed.led > 0.05f)
    {
        g.setColour (Pal::accent.withAlpha (0.25f * ed.led));
        g.fillEllipse (ledX - 4.0f, ledY - 4.0f, 16.0f, 16.0f);
    }
    g.setColour (Pal::muted);
    g.setFont (Fonts::semi (9.5f, 0.16f));
    g.drawText (ed.deviceName.isNotEmpty() ? ed.deviceName : juce::String ("MIDI IN"), (int) ledX + 14, 34, 104, 20,
                juce::Justification::centredLeft, true);

    // knobs
    const int colW = lw / 5;
    for (int i = 0; i < 5; ++i)
    {
        const int x = lx + i * colW;
        g.setColour (Pal::muted);
        g.setFont (Fonts::semi (9.5f, 0.14f));
        g.drawText (knobNames[i], x, 424, colW, 14, juce::Justification::centred);
        g.setColour (Pal::text.withAlpha (0.85f));
        g.setFont (Fonts::mono (10.0f));
        g.drawText (ed.knobText[(size_t) i], x, 439, colW, 14, juce::Justification::centred);
    }

    // mixer
    g.setColour (Pal::border);
    g.drawHorizontalLine (462, (float) lx, (float) (lx + lw));
    const int fw = lw / 8;
    for (int i = 0; i < 8; ++i)
    {
        g.setColour (i == 7 ? Pal::text.withAlpha (0.8f) : Pal::muted);
        g.setFont (Fonts::semi (9.0f, 0.12f));
        g.drawText (M08Processor::groupNames[i], lx + i * fw, 584, fw, 14, juce::Justification::centred);
    }

    // cabecalho dos pads
    g.setColour (Pal::muted);
    g.setFont (Fonts::semi (9.5f, 0.18f));
    g.drawText ("PADS", rx, 30, 100, 22, juce::Justification::centredLeft);
    g.drawText ("BANCO", rx + rw - 140, 30, 70, 22, juce::Justification::centredRight);

    // info do pad selecionado
    g.setColour (Pal::text.withAlpha (0.8f));
    g.setFont (Fonts::semi (10.5f, 0.06f));
    g.drawFittedText (ed.infoText, rx, 522, rw - 206, 30, juce::Justification::centredLeft, 1, 0.8f);

    // assinatura
    g.setColour (Pal::muted.withAlpha (0.75f));
    g.setFont (Fonts::light (9.0f, 0.42f));
    g.drawText (U ("808 DJ CAFÉ"), rx, 604, rw, 16, juce::Justification::centredRight);
    g.setColour (Pal::dim.withAlpha (0.6f));
    g.drawHorizontalLine (612, (float) (rx + rw - 118), (float) (rx + rw - 96));
}

void M08Editor::timerCallback()
{
    const int kit = proc.getKitIndex(), kc = proc.kitChanged.load();
    const int sel = proc.selectedPad.load(), bank = proc.viewBank.load(), pc = proc.paramsChanged.load();

    if (kit != shownKit || kc != shownKitChange) { shownKit = kit; shownKitChange = kc; refreshKitButtons(); shownSel = -1; shownBank = -1; }
    if (bank != shownBank || sel != shownSel) { shownBank = bank; refreshPads(); }
    if (sel != shownSel || pc != shownParams) { shownSel = sel; shownParams = pc; refreshKnobs(); computePeaks(); }

    for (auto& pc2 : pads)
    {
        const int hits = proc.hitCount[(size_t) pc2->padIndex()].load();
        if (hits != pc2->lastHit) { pc2->lastHit = hits; pc2->flash = 1.0f; pc2->repaint(); }
        else if (pc2->flash > 0.01f) { pc2->flash *= 0.82f; if (pc2->flash < 0.01f) pc2->flash = 0.0f; pc2->repaint(); }
        else if (pc2->scanTarget || pc2->learning) pc2->repaint();
    }

    const int m = proc.midiActivity.load();
    if (m != lastMidi) { lastMidi = m; led = 1.0f; rack.repaint (L::lx + L::lw - 130, 28, 130, 34); }
    else if (led > 0.02f) { led *= 0.8f; rack.repaint (L::lx + L::lw - 130, 28, 130, 34); }

    static int slow = 0;
    if (++slow >= 15)
    {
        slow = 0;
        const auto dn = proc.getConnectedDeviceName();
        if (dn != deviceName) { deviceName = dn; rack.repaint(); }
    }

    velButton.setToggleState (proc.velocitySensitive.load(), juce::dontSendNotification);
    bankA.setToggleState (bank == 0, juce::dontSendNotification);
    bankB.setToggleState (bank == 1, juce::dontSendNotification);
    scanButton.setButtonText (proc.isScanning() ? "PULAR" : "SCAN");
    scanButton.setToggleState (proc.isScanning(), juce::dontSendNotification);
    exitLearn.setVisible (proc.isScanning() || proc.getLearnPad() >= 0 || proc.getLearnCtrl() >= 0);

    // marca pad alvo do scan / learn
    const int st = proc.getScanStep(), lp = proc.getLearnPad();
    for (auto& pc2 : pads)
    {
        const int idx = pc2->padIndex();
        const bool t = (st >= 0 && st < 32 && st == idx), l = (lp == idx);
        if (t != pc2->scanTarget || l != pc2->learning) { pc2->scanTarget = t; pc2->learning = l; pc2->repaint(); }
    }
    if (st >= 0 && st < 32 && st / 16 != bank) proc.viewBank.store (st / 16);

    refreshLcd();
}

void M08Editor::refreshKitButtons()
{
    for (int i = 0; i < M08::numKits; ++i)
        kitButtons[(size_t) i].setToggleState (i == shownKit, juce::dontSendNotification);
    refreshPads();
    computePeaks();
}

void M08Editor::refreshPads()
{
    auto kit = proc.getKitSnapshot();
    const int sel = proc.selectedPad.load();
    for (auto& pc : pads)
    {
        const int idx = pc->padIndex();
        const auto& s = kit->sounds[(size_t) idx];
        pc->name = s.name;
        pc->custom = s.custom;
        const int note = proc.getPadNote (idx);
        pc->noteText = note >= 0 ? juce::String (note) : juce::String ("--");
        pc->selected = idx == sel;
        pc->repaint();
    }
    const auto& s = kit->sounds[(size_t) sel];
    infoText = (sel < 16 ? "A" : "B") + juce::String::formatted ("%02d", sel % 16 + 1) + U ("  ·  ") + s.name
             + U ("  ·  ") + (s.custom ? juce::String ("SAMPLE") : U ("FÁBRICA"));
    restoreButton.setEnabled (s.custom);
    rack.repaint (L::rx, 516, L::rw - 200, 40);
}

void M08Editor::refreshKnobs()
{
    const int sel = proc.selectedPad.load();
    updatingKnobs = true;
    for (int i = 0; i < 5; ++i)
    {
        const float v = proc.getPadParam (sel, i);
        knobs[(size_t) i].setValue (v, juce::dontSendNotification);
        juce::String t;
        switch (i)
        {
            case M08Processor::PVol:   t = juce::String (v, 1) + " dB"; break;
            case M08Processor::PPitch: t = (v > 0.005f ? "+" : "") + juce::String (v, 1) + " st"; break;
            case M08Processor::PDecay: t = juce::String (juce::roundToInt (v * 100.0f)) + "%"; break;
            case M08Processor::PPan:   t = std::abs (v) < 0.02f ? juce::String ("C") : (v < 0 ? "L" : "R") + juce::String (juce::roundToInt (std::abs (v) * 100.0f)); break;
            default:                   t = std::abs (v) < 0.02f ? juce::String ("FLAT") : (v < 0 ? "LP " : "HP ") + juce::String (juce::roundToInt (std::abs (v) * 100.0f)); break;
        }
        knobText[(size_t) i] = t;
    }
    updatingKnobs = false;
    rack.repaint (L::lx, 420, L::lw, 36);
}

void M08Editor::computePeaks()
{
    auto kit = proc.getKitSnapshot();
    const int sel = proc.selectedPad.load();
    const auto& s = kit->sounds[(size_t) sel];
    std::vector<float> pk;
    if (s.buf != nullptr && s.buf->getNumSamples() > 0)
    {
        const float decay = proc.getPadParam (sel, M08Processor::PDecay);
        const int len = juce::jmax (2, (int) ((float) s.buf->getNumSamples() * decay));
        const int n = 160;
        pk.resize ((size_t) n);
        const float* d = s.buf->getReadPointer (0);
        float mx = 0.0001f;
        for (int i = 0; i < n; ++i)
        {
            const int a = i * len / n, b = juce::jmax (a + 1, (i + 1) * len / n);
            float m = 0;
            for (int j = a; j < b; ++j) m = juce::jmax (m, std::abs (d[j]));
            pk[(size_t) i] = m;
            mx = juce::jmax (mx, m);
        }
        for (auto& v : pk) v /= mx;
    }
    lcd.peaks = std::move (pk);
    lcd.repaint();
}

void M08Editor::refreshLcd()
{
    juce::String tl, tr, big, detail;
    const int st = proc.getScanStep(), lp = proc.getLearnPad(), lc = proc.getLearnCtrl();
    static const char* ctrlNames[M08Processor::NumCtrls] = {
        "KNOB 1 (VOLUME)", "KNOB 2 (PITCH)", "KNOB 3 (DECAY)", "KNOB 4 (PAN)", "KNOB 5 (TONE)",
        "FADER 1 (KICK)", "FADER 2 (CAIXA)", "FADER 3 (HATS)", "FADER 4 (808)", "FADER 5 (PERC)",
        "FADER 6 (TONS)", "FADER 7 (PRATOS)", "FADER 8 (MASTER)",
        "KIT ANTERIOR", "PRÓXIMO KIT", "BANCO A", "BANCO B" };

    if (st >= 0)
    {
        const char* sections[5] = { "PADS · BANCO A", "PADS · BANCO B", "KNOBS", "FADERS", "BOTÕES" };
        int sec = 0;
        while (sec < 4 && st >= M08Processor::scanSectionStart[sec + 1]) ++sec;
        const int first = M08Processor::scanSectionStart[sec], count = M08Processor::scanSectionStart[sec + 1] - first;
        tl = "SCAN  " + U (sections[sec]);
        tr = juce::String::formatted ("%02d / %02d", st - first + 1, count);
        detail = U ("PULAR = pula esta etapa   ·   SAIR = concluir\n");
        if (sec == 0)
        {
            big = "BATA NO PAD " + juce::String::formatted ("%02d", st + 1);
            detail = U ("Bata nos pads da sua controladora em ordem: do pad 1 (canto inferior esquerdo) até o 16.\n") + detail;
        }
        else if (sec == 1)
        {
            big = "BANCO B · PAD " + juce::String::formatted ("%02d", st - 15);
            detail = U ("Mude a Nitrogen para o banco 2 de pads e bata no pad indicado. O banco B toca o 808 cromático.\n") + detail;
        }
        else if (sec == 2 || sec == 3)
        {
            big = (sec == 2 ? "GIRE O " : "MOVA O ") + U (ctrlNames[st - 32]);
            detail = U ("Mexa o controle por um instante e solte. Ele fica salvo para todos os projetos.\n") + detail;
        }
        else
        {
            big = "APERTE: " + U (ctrlNames[M08Processor::CKitPrev + st - 45]);
            detail = U ("Escolha um botão da controladora para esta função.\n") + detail;
        }
    }
    else if (lp >= 0)
    {
        tl = "APRENDER MIDI";
        big = "PAD " + juce::String (lp < 16 ? "A" : "B") + juce::String::formatted ("%02d", lp % 16 + 1);
        detail = U ("Bata no pad da controladora que vai tocar este som.");
    }
    else if (lc >= 0)
    {
        tl = "APRENDER MIDI";
        big = U (ctrlNames[lc]);
        detail = U ("Mexa ou aperte o controle da controladora que vai comandar esta função.");
    }
    else
    {
        auto kit = proc.getKitSnapshot();
        const int sel = proc.selectedPad.load();
        const int note = proc.getPadNote (sel);
        tl = juce::String::formatted ("KIT %02d / %02d", shownKit + 1, M08::numKits) + U ("  ·  ") + M08::getKits()[(size_t) shownKit].subtitle;
        tr = juce::String ("BANCO ") + (sel < 16 ? "A" : "B") + U (" · PAD ") + juce::String::formatted ("%02d", sel % 16 + 1)
           + U (" · NOTA ") + (note >= 0 ? juce::String (note) : juce::String ("--"));
        big = juce::String (M08::getKits()[(size_t) shownKit].name) + U (" — ") + kit->sounds[(size_t) sel].name;
    }

    if (tl != lcd.topLeft || tr != lcd.topRight || big != lcd.big || detail != lcd.detail)
    {
        lcd.topLeft = tl; lcd.topRight = tr; lcd.big = big; lcd.detail = detail;
        lcd.repaint();
    }
}

void M08Editor::showPadMenu (int pad)
{
    auto kit = proc.getKitSnapshot();
    const bool custom = kit->sounds[(size_t) pad].custom;
    juce::PopupMenu m;
    m.addSectionHeader ("PAD " + juce::String (pad < 16 ? "A" : "B") + juce::String::formatted ("%02d", pad % 16 + 1));
    m.addItem (1, U ("Carregar sample…"));
    m.addItem (2, U ("Restaurar som de fábrica"), custom);
    m.addSeparator();
    const int note = proc.getPadNote (pad);
    m.addItem (3, U ("Aprender nota MIDI  (atual: ") + (note >= 0 ? juce::String (note) : juce::String ("--")) + ")");
    m.showMenuAsync (juce::PopupMenu::Options(), [this, pad] (int r)
    {
        if (r == 1) openSampleChooser (pad);
        if (r == 2) proc.restoreFactorySound (pad);
        if (r == 3) proc.learnPad (pad);
    });
}

void M08Editor::showScanMenu()
{
    juce::PopupMenu m;
    m.addItem (1, U ("Scan completo (pads, knobs, faders e botões)"));
    m.addSeparator();
    m.addItem (2, "Aprender: KIT ANTERIOR  (" + proc.getCtrlDescription (M08Processor::CKitPrev) + ")");
    m.addItem (3, U ("Aprender: PRÓXIMO KIT  (") + proc.getCtrlDescription (M08Processor::CKitNext) + ")");
    m.addItem (4, "Aprender: BANCO A  (" + proc.getCtrlDescription (M08Processor::CBankA) + ")");
    m.addItem (5, "Aprender: BANCO B  (" + proc.getCtrlDescription (M08Processor::CBankB) + ")");
    m.addSeparator();
    m.addItem (6, U ("Restaurar mapa padrão (notas 36–67)"));
    m.showMenuAsync (juce::PopupMenu::Options(), [this] (int r)
    {
        if (r == 1) proc.startScan();
        if (r >= 2 && r <= 5) proc.learnCtrl (M08Processor::CKitPrev + (r - 2));
        if (r == 6) { proc.resetMap(); shownBank = -1; }
    });
}

void M08Editor::openSampleChooser (int pad)
{
    chooser = std::make_unique<juce::FileChooser> ("Escolha um sample para o pad", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, pad] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile()) { proc.loadCustomSample (pad, f); proc.selectedPad.store (pad); }
                          });
}
