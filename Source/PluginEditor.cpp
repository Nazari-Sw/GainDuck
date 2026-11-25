#include "PluginEditor.h"
#include "Curves.h"
#include "BinaryData.h"

using namespace juce;

namespace gd
{
static Font makeFont (float size, bool bold = false)
{
   #if JUCE_MAJOR_VERSION >= 8
    return Font (FontOptions (size, bold ? Font::bold : Font::plain));
   #else
    return Font (size, bold ? Font::bold : Font::plain);
   #endif
}

static ColourGradient brandGradient (Rectangle<float> r, float alpha = 1.0f)
{
    ColourGradient g (colours::teal.withAlpha (alpha), r.getX(), r.getY(),
                      colours::purple.withAlpha (alpha), r.getRight(), r.getBottom(), false);
    g.addColour (0.5, colours::blue.withAlpha (alpha));
    return g;
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setColour (ComboBox::backgroundColourId, colours::panelLight);
    setColour (ComboBox::textColourId, colours::text);
    setColour (ComboBox::outlineColourId, colours::outline);
    setColour (ComboBox::arrowColourId, colours::teal);
    setColour (PopupMenu::backgroundColourId, colours::panel);
    setColour (PopupMenu::textColourId, colours::text);
    setColour (PopupMenu::highlightedBackgroundColourId, colours::blue);
    setColour (PopupMenu::highlightedTextColourId, colours::text);
    setColour (Slider::textBoxTextColourId, colours::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Slider::textBoxHighlightColourId, colours::blue);
    setColour (Label::textWhenEditingColourId, colours::text);
    setColour (TextEditor::backgroundColourId, colours::panelLight);
    setColour (TextEditor::textColourId, colours::text);
    setColour (TextEditor::focusedOutlineColourId, colours::teal);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, Slider& s)
{
    const auto bounds = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float alpha = s.isEnabled() ? 1.0f : 0.3f;
    const float trackW = 4.5f;
    const float arcR = radius - trackW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::outline.withMultipliedAlpha (alpha));
    g.strokePath (track, PathStrokeType (trackW, PathStrokeType::curved, PathStrokeType::rounded));

    // Para parámetros bipolares el arco parte del centro
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && std::abs (s.getMinimum() + s.getMaximum()) < 1.0e-6;
    const float fromAngle = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

    Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, jmin (fromAngle, angle), jmax (fromAngle, angle), true);
    g.setGradientFill (brandGradient (bounds, alpha));
    g.strokePath (value, PathStrokeType (trackW, PathStrokeType::curved, PathStrokeType::rounded));

    const float bodyR = radius - trackW - 5.0f;
    g.setColour (Colours::black.withAlpha (0.35f * alpha));
    g.fillEllipse (Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (centre.translated (0, 2)));
    g.setGradientFill (ColourGradient (colours::panelLight.brighter (0.15f).withAlpha (alpha), centre.x, centre.y - bodyR,
                                       colours::panel.withAlpha (alpha), centre.x, centre.y + bodyR, false));
    g.fillEllipse (Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (centre));
    g.setColour (colours::outline.withAlpha (alpha));
    g.drawEllipse (Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (centre), 1.0f);

    const auto tip = centre.getPointOnCircumference (bodyR - 4.0f, angle);
    const auto base = centre.getPointOnCircumference (bodyR * 0.35f, angle);
    g.setColour (colours::text.withAlpha (alpha));
    g.drawLine ({ base, tip }, 2.5f);
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<int> (w, h).toFloat().reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.hasKeyboardFocus (false) ? colours::teal : colours::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);

    Path arrow;
    const float ax = (float) w - 20.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
    arrow.lineTo (ax, ay + 2.5f);
    arrow.lineTo (ax + 4.0f, ay - 2.0f);
    g.setColour (colours::teal);
    g.strokePath (arrow, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
}

Font LookAndFeel::getComboBoxFont (ComboBox&) { return makeFont (14.0f); }

void LookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (10, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

Label* LookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (makeFont (13.0f));
    l->setJustificationType (Justification::centred);
    return l;
}

//==============================================================================
static float gainAt (float x, int curve, float depth, float length)
{
    return 1.0f - depth * (1.0f - curveGain (curve, x / jmax (0.01f, length)));
}

void CurveDisplay::refresh()
{
    phase = proc.uiPhase.load();
    gain = proc.uiGain.load();
    repaint();
}

void CurveDisplay::paint (Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (colours::outline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    auto& st = proc.apvts;
    const int curve    = (int) st.getRawParameterValue ("curve")->load();
    const float depth  = st.getRawParameterValue ("depth")->load() * 0.01f;
    const float length = st.getRawParameterValue ("length")->load() * 0.01f;
    const int rate     = (int) st.getRawParameterValue ("rate")->load();

    // Encabezado
    g.setFont (makeFont (13.0f, true));
    g.setColour (colours::text);
    g.drawText (curveNames()[curve], bounds.reduced (14, 8).removeFromTop (18), Justification::topLeft);
    g.setColour (colours::textDim);
    g.setFont (makeFont (12.0f));
    g.drawText ("Rate " + rateNames()[rate], bounds.reduced (14, 8).removeFromTop (18).translated (0, 17), Justification::topLeft);

    const float grDb = Decibels::gainToDecibels (jmax (gain, 1.0e-4f));
    g.setFont (makeFont (13.0f, true));
    g.setColour (gain < 0.999f ? colours::teal : colours::textDim);
    g.drawText (gain < 0.999f ? String (grDb, 1) + " dB" : "0.0 dB",
                bounds.reduced (14, 8).removeFromTop (18), Justification::topRight);
    g.setColour (colours::textDim);
    g.setFont (makeFont (12.0f));
    g.drawText ("Gain reduction", bounds.reduced (14, 8).removeFromTop (18).translated (0, 17), Justification::topRight);

    auto plot = bounds.reduced (16.0f, 0.0f).withTrimmedTop (52.0f).withTrimmedBottom (16.0f);

    // Rejilla
    g.setColour (colours::outline.withAlpha (0.6f));
    for (int i = 0; i <= 4; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 4.0f;
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    }
    for (int i = 0; i <= 2; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 2.0f;
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
    }

    // Curva
    Path line, fill;
    const int steps = jmax (64, (int) plot.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const float x = (float) i / (float) steps;
        const float v = gainAt (x, curve, depth, length);
        const float px = plot.getX() + x * plot.getWidth();
        const float py = plot.getBottom() - v * plot.getHeight();
        if (i == 0) { line.startNewSubPath (px, py); fill.startNewSubPath (px, plot.getBottom()); }
        else          line.lineTo (px, py);
        fill.lineTo (px, py);
    }
    fill.lineTo (plot.getRight(), plot.getBottom());
    fill.closeSubPath();

    g.setGradientFill (ColourGradient (colours::teal.withAlpha (0.35f), plot.getX(), plot.getY(),
                                       colours::purple.withAlpha (0.05f), plot.getX(), plot.getBottom(), false));
    g.fillPath (fill);
    g.setGradientFill (brandGradient (plot));
    g.strokePath (line, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));

    // Cabezal de reproducción
    if (phase >= 0.0f)
    {
        const float px = plot.getX() + phase * plot.getWidth();
        const float py = plot.getBottom() - gainAt (phase, curve, depth, length) * plot.getHeight();
        g.setColour (colours::text.withAlpha (0.35f));
        g.drawVerticalLine ((int) px, plot.getY(), plot.getBottom());
        g.setColour (colours::text);
        g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre ({ px, py }));
        g.setColour (colours::teal);
        g.drawEllipse (Rectangle<float> (13.0f, 13.0f).withCentre ({ px, py }), 1.5f);
    }
}

//==============================================================================
CurveSelector::CurveSelector (GainDuckAudioProcessor& p)
    : proc (p), param (p.apvts.getParameter ("curve"))
{
    selected = (int) p.apvts.getRawParameterValue ("curve")->load();
}

Rectangle<float> CurveSelector::cellBounds (int index) const
{
    const int cols = 2, rows = 4;
    const float gap = 8.0f;
    const auto b = getLocalBounds().toFloat();
    const float cw = (b.getWidth() - gap * (cols - 1)) / cols;
    const float ch = (b.getHeight() - gap * (rows - 1)) / rows;
    const int c = index % cols, r = index / cols;
    return { b.getX() + c * (cw + gap), b.getY() + r * (ch + gap), cw, ch };
}

int CurveSelector::indexAt (Point<float> p) const
{
    for (int i = 0; i < curveNames().size(); ++i)
        if (cellBounds (i).contains (p)) return i;
    return -1;
}

void CurveSelector::paint (Graphics& g)
{
    for (int i = 0; i < curveNames().size(); ++i)
    {
        const auto r = cellBounds (i);
        const bool isSel = i == selected;

        g.setColour (isSel ? colours::panelLight : (i == hovered ? colours::panelLight.withAlpha (0.7f) : colours::panel));
        g.fillRoundedRectangle (r, 7.0f);
        if (isSel)
        {
            g.setGradientFill (brandGradient (r));
            g.drawRoundedRectangle (r.reduced (0.75f), 7.0f, 1.5f);
        }
        else
        {
            g.setColour (colours::outline);
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        }

        auto inner = r.reduced (10.0f, 6.0f);
        auto label = inner.removeFromBottom (15.0f);
        auto thumb = inner.reduced (inner.getWidth() * 0.12f, 2.0f);
        Path p;
        for (int s = 0; s <= 48; ++s)
        {
            const float x = (float) s / 48.0f;
            const float y = thumb.getBottom() - curveGain (i, x) * thumb.getHeight();
            const float px = thumb.getX() + x * thumb.getWidth();
            if (s == 0) p.startNewSubPath (px, y); else p.lineTo (px, y);
        }
        if (isSel) g.setGradientFill (brandGradient (thumb));
        else       g.setColour (colours::textDim);
        g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));

        g.setColour (isSel ? colours::text : colours::textDim);
        g.setFont (makeFont (11.5f, isSel));
        g.drawText (curveNames()[i], label, Justification::centred);
    }
}

void CurveSelector::mouseDown (const MouseEvent& e)
{
    const int idx = indexAt (e.position);
    if (idx < 0 || param == nullptr) return;
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 ((float) idx));
    param->endChangeGesture();
    selected = idx;
    repaint();
}

void CurveSelector::mouseMove (const MouseEvent& e)
{
    const int idx = indexAt (e.position);
    if (idx != hovered) { hovered = idx; repaint(); }
}

void CurveSelector::mouseExit (const MouseEvent&) { hovered = -1; repaint(); }

void CurveSelector::refresh()
{
    const int s = (int) proc.apvts.getRawParameterValue ("curve")->load();
    if (s != selected) { selected = s; repaint(); }
}

//==============================================================================
Knob::Knob (AudioProcessorValueTreeState& st, const String& paramId, const String& t) : title (t)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 20);
    slider.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    slider.setColour (Slider::textBoxTextColourId, colours::text);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setDoubleClickReturnValue (true, st.getParameter (paramId)->convertFrom0to1 (st.getParameter (paramId)->getDefaultValue()));
    addAndMakeVisible (slider);
    attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (st, paramId, slider);
}

void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (18)); }

void Knob::paint (Graphics& g)
{
    g.setColour (isEnabled() ? colours::textDim : colours::textDim.withAlpha (0.35f));
    g.setFont (makeFont (11.5f, true));
    g.drawText (title.toUpperCase(), getLocalBounds().removeFromTop (16), Justification::centred);
}

Selector::Selector (AudioProcessorValueTreeState& st, const String& paramId, const String& t) : title (t)
{
    if (auto* choice = dynamic_cast<AudioParameterChoice*> (st.getParameter (paramId)))
        box.addItemList (choice->choices, 1);
    addAndMakeVisible (box);
    attachment = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (st, paramId, box);
}

void Selector::resized() { box.setBounds (getLocalBounds().withTrimmedTop (18)); }

void Selector::paint (Graphics& g)
{
    g.setColour (colours::textDim);
    g.setFont (makeFont (11.5f, true));
    g.drawText (title.toUpperCase(), getLocalBounds().removeFromTop (16), Justification::centredLeft);
}
} // namespace gd

//==============================================================================
GainDuckAudioProcessorEditor::GainDuckAudioProcessorEditor (GainDuckAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      display (p), selector (p),
      triggerSel (p.apvts, "trigger", "Trigger"),
      rateSel    (p.apvts, "rate", "Rate"),
      bandSel    (p.apvts, "band", "Band"),
      depthKnob     (p.apvts, "depth", "Depth"),
      lengthKnob    (p.apvts, "length", "Length"),
      smoothKnob    (p.apvts, "smooth", "Smooth"),
      offsetKnob    (p.apvts, "offset", "Offset"),
      thresholdKnob (p.apvts, "threshold", "Threshold"),
      crossoverKnob (p.apvts, "crossover", "Crossover"),
      outputKnob    (p.apvts, "output", "Output")
{
    setLookAndFeel (&lnf);
    logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    titleImage   = ImageCache::getFromMemory (BinaryData::title_gainduck_png, BinaryData::title_gainduck_pngSize);
    companyImage = ImageCache::getFromMemory (BinaryData::title_nazari_png, BinaryData::title_nazari_pngSize);

    for (auto* c : std::initializer_list<Component*> { &display, &selector, &triggerSel, &rateSel, &bandSel,
                                                       &depthKnob, &lengthKnob, &smoothKnob, &offsetKnob, &thresholdKnob,
                                                       &crossoverKnob, &outputKnob })
        addAndMakeVisible (c);

    setSize (820, 545);
    startTimerHz (40);
}

GainDuckAudioProcessorEditor::~GainDuckAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GainDuckAudioProcessorEditor::paint (Graphics& g)
{
    using namespace gd;
    g.fillAll (colours::background);

    // Cabecera
    auto header = getLocalBounds().removeFromTop (72).toFloat();
    g.setGradientFill (ColourGradient (colours::panel, 0, 0, colours::background, 0, header.getBottom(), false));
    g.fillRect (header);
    g.setGradientFill (brandGradient (header.withHeight (2.0f).withY (header.getBottom() - 2.0f)));
    g.fillRect (header.withHeight (2.0f).withY (header.getBottom() - 2.0f));

    // Dibuja una imagen de texto pre-renderizada (Dekatron Italic) a una altura dada
    const auto drawTitle = [&g] (const Image& img, float x, float y, float h, bool alignRight)
    {
        if (! img.isValid()) return;
        const float w = h * (float) img.getWidth() / (float) img.getHeight();
        g.drawImage (img, Rectangle<float> (alignRight ? x - w : x, y, w, h), RectanglePlacement::stretchToFit);
    };

    // Izquierda: nombre del plugin
    drawTitle (titleImage, 22.0f, 13.0f, 30.0f, false);
    g.setColour (colours::textDim);
    g.setFont (makeFont (11.5f, true));
    g.drawText ("SIDECHAIN  DUCKER", Rectangle<int> (23, 48, 300, 16), Justification::centredLeft);

    // Derecha: logo + formato + empresa
    const float logoSize = 52.0f;
    const float logoX = (float) getWidth() - 20.0f - logoSize;
    if (logo.isValid())
        g.drawImage (logo, Rectangle<float> (logoX, 10.0f, logoSize, logoSize), RectanglePlacement::centred);

    const float textRight = logoX - 14.0f;
    auto pill = Rectangle<float> (textRight - 52.0f, 13.0f, 52.0f, 20.0f);
    g.setGradientFill (brandGradient (pill));
    g.fillRoundedRectangle (pill, 10.0f);
    g.setColour (colours::text);
    g.setFont (makeFont (11.5f, true));
    g.drawText ("VST3", pill, Justification::centred);

    drawTitle (companyImage, textRight, 41.0f, 15.0f, true);

    // Pie
    auto footer = getLocalBounds().removeFromBottom (28).reduced (20, 0);
    g.setColour (colours::outline);
    g.drawHorizontalLine (getHeight() - 28, 20.0f, (float) getWidth() - 20.0f);
    g.setColour (colours::textDim);
    g.setFont (makeFont (11.5f));
    g.drawText (String::fromUTF8 ("GainDuck VST3 v" JucePlugin_VersionString "  \xc2\xb7  \xc2\xa9 2026 Nazari Software"),
                footer, Justification::centredLeft);
    if (statusText.isNotEmpty())
    {
        g.setColour (colours::purple.brighter (0.4f));
        g.drawText (statusText, footer, Justification::centredRight);
    }
}

void GainDuckAudioProcessorEditor::resized()
{
    display.setBounds (20, 86, 530, 232);
    selector.setBounds (565, 86, 235, 232);

    const int selW = (780 - 2 * 16) / 3;
    triggerSel.setBounds (20, 332, selW, 52);
    rateSel.setBounds    (20 + selW + 16, 332, selW, 52);
    bandSel.setBounds    (20 + 2 * (selW + 16), 332, selW, 52);

    const int knobW = 780 / 7;
    int x = 20 + (780 - knobW * 7) / 2;
    for (auto* k : { &depthKnob, &lengthKnob, &smoothKnob, &offsetKnob, &thresholdKnob, &crossoverKnob, &outputKnob })
    {
        k->setBounds (x, 398, knobW, 112);
        x += knobW;
    }
}

void GainDuckAudioProcessorEditor::timerCallback()
{
    display.refresh();
    selector.refresh();

    const int trigger = (int) proc.apvts.getRawParameterValue ("trigger")->load();
    const int band    = (int) proc.apvts.getRawParameterValue ("band")->load();

    offsetKnob.setEnabled (trigger == GainDuckAudioProcessor::triggerSync);
    thresholdKnob.setEnabled (trigger == GainDuckAudioProcessor::triggerAudio);
    crossoverKnob.setEnabled (band != GainDuckAudioProcessor::bandFull);

    String status;
    if (trigger == GainDuckAudioProcessor::triggerAudio && ! proc.uiSidechainConnected.load())
        status = "Connect a sidechain input in your DAW";
    else if (trigger == GainDuckAudioProcessor::triggerMidi)
        status = "Send MIDI notes to GainDuck to trigger";
    else if (trigger == GainDuckAudioProcessor::triggerSync && proc.uiPhase.load() < 0.0f)
        status = "Press play in your DAW";

    if (status != statusText)
    {
        statusText = status;
        repaint (getLocalBounds().removeFromBottom (28));
    }
}
