#pragma once
#include "PluginProcessor.h"

class NeonLook : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

// Ficha de la coleccion: se arrastra al rack (o doble clic para agregarla al final).
class LibraryTile : public juce::Component
{
public:
    LibraryTile (Rack44Processor& p, int t) : processor (p), type (t) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    Rack44Processor& processor;
    int type;
};

// Un modulo cargado en el rack.
class ModuleRow : public juce::Component
{
public:
    ModuleRow (Rack44Processor&, int slot, std::function<void (int, int)> onKnobTouched);
    ~ModuleRow() override;
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    Rack44Processor& processor;
    int slot, type = -1;
    float shownGr = 0.0f;
    std::array<juce::Slider, r44::kNumKnobs> knobs;
    std::array<std::unique_ptr<juce::SliderParameterAttachment>, r44::kNumKnobs> attachments;
    juce::ToggleButton power;
    juce::TextButton remove { "X" };
    std::unique_ptr<juce::ButtonParameterAttachment> powerAttachment;
};

class RackView : public juce::Component, public juce::DragAndDropTarget
{
public:
    static constexpr int rowHeight = 78;
    RackView (Rack44Processor&, std::function<void (int, int)> onKnobTouched);
    void refresh();
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInDragSource (const SourceDetails&) override { return true; }
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
private:
    int indexAt (int y) const;
    Rack44Processor& processor;
    juce::OwnedArray<ModuleRow> rows;
    int insertLine = -1;
};

// Todo el contenido. Soltar un modulo fuera del rack lo elimina.
class Content : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    explicit Content (Rack44Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInDragSource (const SourceDetails& d) override { return d.description.toString().startsWith ("slot:"); }
    void itemDropped (const SourceDetails&) override;
private:
    void timerCallback() override;
    Rack44Processor& processor;
    RackView rack;
    juce::OwnedArray<LibraryTile> tiles;
    int touchedSlot = -1, touchedKnob = 0;
    float level = 0.0f;
};

class Rack44Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer
{
public:
    static constexpr int baseWidth = 1100, baseHeight = 730;
    explicit Rack44Editor (Rack44Processor&);
    ~Rack44Editor() override;
    void resized() override;
private:
    NeonLook look;
    Content content;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Rack44Editor)
};
