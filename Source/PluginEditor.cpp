#include "PluginEditor.h"

namespace
{
    const juce::Colour kBack   { 0xff0d0b16 };
    const juce::Colour kPanel  { 0xff171327 };
    const juce::Colour kLine   { 0xff2b2545 };
    const juce::Colour kText   { 0xffeae6ff };
    const juce::Colour kDim    { 0xff8d86ad };

    juce::Font font (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    }

    juce::String valueText (int type, int k, float norm)
    {
        const auto& knob = r44::info (type).knobs[k];
        const float v = r44::toReal (knob, norm);
        if (type == r44::Microfono && k == 0) return r44::micName (juce::roundToInt (v));
        if (type == r44::DeEsser && k == 3)   return norm > 0.5f ? "Si" : "No";
        const int decimals = std::abs (v) >= 100.0f ? 0 : 1;
        return juce::String (v, decimals) + " " + knob.unit;
    }
}

void NeonLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                 float startAngle, float endAngle, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float radius = juce::jmin (area.getWidth(), area.getHeight()) / 2.0f;
    const auto centre = area.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

    juce::Path back, value;
    back.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);
    g.setColour (kLine);
    g.strokePath (back, juce::PathStrokeType (3.5f));
    g.setColour (accent);
    g.strokePath (value, juce::PathStrokeType (3.5f));

    g.setColour (juce::Colour (0xff231d3b));
    g.fillEllipse (centre.x - radius + 5.0f, centre.y - radius + 5.0f, (radius - 5.0f) * 2.0f, (radius - 5.0f) * 2.0f);
    g.setColour (accent);
    g.drawLine ({ centre.getPointOnCircumference (radius * 0.25f, angle),
                  centre.getPointOnCircumference (radius - 6.0f, angle) }, 2.5f);
}

//==============================================================================
void LibraryTile::paint (juce::Graphics& g)
{
    const auto& m = r44::info (type);
    const auto area = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff201a37));
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (juce::Colour (m.colour));
    g.fillRoundedRectangle (area.withWidth (6.0f), 3.0f);
    g.setColour (kText);
    g.setFont (font (16.0f, true));
    g.drawText (m.name, 18, 8, getWidth() - 22, 20, juce::Justification::left);
    g.setColour (kDim);
    g.setFont (font (11.0f));
    g.drawText (m.category, 18, 29, getWidth() - 22, 14, juce::Justification::left);
}

void LibraryTile::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 6) return;
    if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! dnd->isDragAndDropActive())
            dnd->startDragging ("new:" + juce::String (type), this);
}

void LibraryTile::mouseDoubleClick (const juce::MouseEvent&) { processor.insertModule (type, kNumSlots); }

//==============================================================================
ModuleRow::ModuleRow (Rack44Processor& p, int s, std::function<void (int, int)> onKnobTouched)
    : processor (p), slot (s)
{
    for (int k = 0; k < r44::kNumKnobs; ++k)
    {
        auto& knob = knobs[(size_t) k];
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        addAndMakeVisible (knob);
        attachments[(size_t) k] = std::make_unique<juce::SliderParameterAttachment> (*p.apvts.getParameter (knobId (s, k)), knob);
        knob.onDragStart = [onKnobTouched, s, k] { onKnobTouched (s, k); };
        knob.onValueChange = [this, onKnobTouched, s, k]
        {
            if (knobs[(size_t) k].isMouseOverOrDragging()) onKnobTouched (s, k);
        };
    }
    addAndMakeVisible (power);
    addAndMakeVisible (remove);
    power.setTooltip ("Activar o desactivar");
    powerAttachment = std::make_unique<juce::ButtonParameterAttachment> (*p.apvts.getParameter (onId (s)), power);
    remove.onClick = [this] { processor.removeModule (slot); };
}

ModuleRow::~ModuleRow() = default;

void ModuleRow::refresh()
{
    const auto rack = processor.readRack();
    const int now = slot < (int) rack.size() ? rack[(size_t) slot].type : (int) r44::Empty;
    if (now != type)
    {
        type = now;
        setVisible (type != r44::Empty);
        for (int k = 0; k < r44::kNumKnobs; ++k)
        {
            const auto& spec = r44::info (type).knobs[k];
            auto& knob = knobs[(size_t) k];
            const bool used = juce::String (spec.name).isNotEmpty();
            knob.setVisible (used);
            if (used) knob.setDoubleClickReturnValue (true, r44::toNorm (spec, spec.def));
            knob.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (r44::info (type).colour));
        }
    }
    const float gr = processor.gainReduction[(size_t) slot].load();
    shownGr = juce::jmax (gr, shownGr * 0.8f);
    repaint();
}

void ModuleRow::paint (juce::Graphics& g)
{
    if (type <= r44::Empty) return;
    const auto& m = r44::info (type);
    const auto area = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    g.setColour (kPanel);
    g.fillRoundedRectangle (area, 9.0f);
    g.setColour (juce::Colour (m.colour).withAlpha (0.55f));
    g.drawRoundedRectangle (area, 9.0f, 1.2f);

    // asa para arrastrar
    g.setColour (kDim);
    for (int i = 0; i < 6; ++i)
        g.fillEllipse (12.0f + (float) (i % 2) * 6.0f, 28.0f + (float) (i / 2) * 7.0f, 3.0f, 3.0f);

    g.setColour (juce::Colour (m.colour));
    g.setFont (font (17.0f, true));
    g.drawText (m.name, 30, 16, 108, 22, juce::Justification::left);
    g.setColour (kDim);
    g.setFont (font (11.0f));
    g.drawText (m.category, 30, 40, 108, 16, juce::Justification::left);

    for (int k = 0; k < r44::kNumKnobs; ++k)
        g.drawText (m.knobs[k].name, 185 + k * 98, getHeight() - 20, 98, 14, juce::Justification::centred);

    // medidor de reduccion de ganancia (compresores y de-esser)
    if (type == r44::CompRayo || type == r44::CompLuz || type == r44::DeEsser)
    {
        const juce::Rectangle<float> meter ((float) getWidth() - 56.0f, 10.0f, 8.0f, (float) getHeight() - 30.0f);
        g.setColour (kLine);
        g.fillRect (meter);
        g.setColour (juce::Colour (m.colour));
        g.fillRect (meter.withHeight (meter.getHeight() * juce::jlimit (0.0f, 1.0f, shownGr / 20.0f)));
        g.setColour (kDim);
        g.drawText ("GR", getWidth() - 66, getHeight() - 18, 28, 12, juce::Justification::centred);
    }
}

void ModuleRow::resized()
{
    power.setBounds (148, 24, 30, 30);
    for (int k = 0; k < r44::kNumKnobs; ++k)
        knobs[(size_t) k].setBounds (185 + k * 98 + 22, 5, 54, 52);
    remove.setBounds (getWidth() - 34, 8, 24, 22);
}

void ModuleRow::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() < 6) return;
    if (auto* dnd = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! dnd->isDragAndDropActive())
            dnd->startDragging ("slot:" + juce::String (slot), this);
}

//==============================================================================
RackView::RackView (Rack44Processor& p, std::function<void (int, int)> onKnobTouched) : processor (p)
{
    for (int s = 0; s < kNumSlots; ++s)
        addChildComponent (rows.add (new ModuleRow (p, s, onKnobTouched)));
}

void RackView::refresh()
{
    for (auto* r : rows) r->refresh();
    repaint();
}

void RackView::resized()
{
    for (int s = 0; s < rows.size(); ++s)
        rows[s]->setBounds (0, s * rowHeight, getWidth(), rowHeight);
}

void RackView::paint (juce::Graphics& g)
{
    const int used = (int) processor.readRack().size();
    for (int s = used; s < kNumSlots; ++s)
    {
        const auto area = juce::Rectangle<int> (0, s * rowHeight, getWidth(), rowHeight).toFloat().reduced (2.0f, 3.0f);
        g.setColour (kLine);
        g.drawRoundedRectangle (area, 9.0f, 1.0f);
        g.setColour (kDim.withAlpha (0.6f));
        g.setFont (font (13.0f));
        g.drawText (s == used ? "Arrastra un modulo aqui" : juce::String (s + 1), area, juce::Justification::centred);
    }
}

void RackView::paintOverChildren (juce::Graphics& g)
{
    if (insertLine < 0) return;
    g.setColour (juce::Colours::white);
    g.fillRoundedRectangle (4.0f, (float) juce::jlimit (0, getHeight() - 4, insertLine * rowHeight - 2),
                            (float) getWidth() - 8.0f, 4.0f, 2.0f);
}

int RackView::indexAt (int y) const
{
    return juce::jlimit (0, (int) processor.readRack().size(), (y + rowHeight / 2) / rowHeight);
}

void RackView::itemDragMove (const SourceDetails& d) { insertLine = indexAt (d.localPosition.y); repaint(); }
void RackView::itemDragExit (const SourceDetails&)   { insertLine = -1; repaint(); }

void RackView::itemDropped (const SourceDetails& d)
{
    const auto what = d.description.toString();
    const int value = what.fromFirstOccurrenceOf (":", false, false).getIntValue();
    const int index = indexAt (d.localPosition.y);
    insertLine = -1;
    if (what.startsWith ("new:")) processor.insertModule (value, index);
    else                          processor.moveModule (value, index);
    refresh();
}

//==============================================================================
Content::Content (Rack44Processor& p)
    : processor (p), rack (p, [this] (int s, int k) { touchedSlot = s; touchedKnob = k; })
{
    for (int t = 1; t < r44::NumTypes; ++t)
        addAndMakeVisible (tiles.add (new LibraryTile (p, t)));
    addAndMakeVisible (rack);
    startTimerHz (30);
}

void Content::resized()
{
    for (int i = 0; i < tiles.size(); ++i)
        tiles[i]->setBounds (14, 80 + i * 56, 202, 52);
    rack.setBounds (240, 92, 846, RackView::rowHeight * kNumSlots);
}

void Content::paint (juce::Graphics& g)
{
    g.fillAll (kBack);
    g.setColour (kPanel);
    g.fillRoundedRectangle (6.0f, 6.0f, 218.0f, (float) getHeight() - 12.0f, 12.0f);

    g.setColour (kText);
    g.setFont (font (30.0f, true));
    g.drawText ("RACK 44", 14, 14, 202, 34, juce::Justification::centred);
    g.setColour (kDim);
    g.setFont (font (11.0f));
    g.drawText ("COLECCION  -  arrastra al rack", 14, 52, 202, 16, juce::Justification::centred);
    g.drawText ("Para eliminar: arrastra el", 14, getHeight() - 56, 202, 16, juce::Justification::centred);
    g.drawText ("modulo fuera del rack o usa la X", 14, getHeight() - 40, 202, 16, juce::Justification::centred);

    // pantalla: perilla tocada y nivel de salida
    const juce::Rectangle<float> screen (240.0f, 12.0f, 846.0f, 70.0f);
    g.setColour (juce::Colour (0xff07060d));
    g.fillRoundedRectangle (screen, 10.0f);
    g.setColour (kLine);
    g.drawRoundedRectangle (screen, 10.0f, 1.0f);

    juce::String title = "Toca una perilla", value;
    juce::Colour colour = kDim;
    const auto state = processor.readRack();
    if (touchedSlot >= 0 && touchedSlot < (int) state.size())
    {
        const auto& st = state[(size_t) touchedSlot];
        const auto& m = r44::info (st.type);
        if (juce::String (m.knobs[touchedKnob].name).isNotEmpty())
        {
            title = juce::String (m.name) + "  /  " + m.knobs[touchedKnob].name;
            value = valueText (st.type, touchedKnob, st.knobs[(size_t) touchedKnob]);
            colour = juce::Colour (m.colour);
        }
    }
    g.setColour (kDim);
    g.setFont (font (13.0f));
    g.drawText (title, 260, 20, 500, 18, juce::Justification::left);
    g.setColour (colour);
    g.setFont (font (26.0f, true));
    g.drawText (value, 260, 42, 500, 30, juce::Justification::left);

    const float db = r44::gainToDb (level);
    const float fill = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    g.setColour (kLine);
    g.fillRoundedRectangle (800.0f, 44.0f, 266.0f, 12.0f, 4.0f);
    g.setColour (db > -0.1f ? juce::Colours::red : juce::Colour (0xff2ee6a6));
    g.fillRoundedRectangle (800.0f, 44.0f, 266.0f * fill, 12.0f, 4.0f);
    g.setColour (kDim);
    g.setFont (font (11.0f));
    g.drawText ("SALIDA  " + juce::String (db, 1) + " dB", 800, 24, 266, 14, juce::Justification::right);
}

void Content::itemDropped (const SourceDetails& d)
{
    processor.removeModule (d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue());
    rack.refresh();
}

void Content::timerCallback()
{
    level = juce::jmax (processor.outputPeak.load(), level * 0.85f);
    rack.refresh();
    repaint (240, 12, 846, 70);
}

//==============================================================================
Rack44Editor::Rack44Editor (Rack44Processor& p) : AudioProcessorEditor (p), content (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseWidth, baseHeight);
    setResizable (true, true);
    setResizeLimits (baseWidth * 6 / 10, baseHeight * 6 / 10, baseWidth * 3 / 2, baseHeight * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) baseWidth / baseHeight);
    setSize (baseWidth, baseHeight);
}

Rack44Editor::~Rack44Editor() { setLookAndFeel (nullptr); }

void Rack44Editor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}
