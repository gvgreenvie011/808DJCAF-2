#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace Pal
{
    const juce::Colour bgTop    { 0xff1c1d21 };
    const juce::Colour bgBottom { 0xff111214 };
    const juce::Colour panel    { 0xff25262b };
    const juce::Colour border   { 0xff33343a };
    const juce::Colour pad      { 0xff202125 };
    const juce::Colour text     { 0xffe9e9eb };
    const juce::Colour muted    { 0xff8a8b91 };
    const juce::Colour dim      { 0xff55565c };
    const juce::Colour accent   { 0xffe8442e };
    const juce::Colour lcd      { 0xff0a0b0c };
}

struct Fonts
{
    static juce::Font light (float h, float kern = 0.0f);
    static juce::Font regular (float h, float kern = 0.0f);
    static juce::Font semi (float h, float kern = 0.0f);
    static juce::Font bold (float h, float kern = 0.0f);
    static juce::Font mono (float h, float kern = 0.0f);
};

class RackLnf : public juce::LookAndFeel_V4
{
public:
    RackLnf();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getPopupMenuFont() override { return Fonts::regular (14.0f); }
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
};

class M08Editor;

class LearnSlider : public juce::Slider
{
public:
    std::function<void()> onLearn;
    std::function<juce::String()> mapping;
    void mouseDown (const juce::MouseEvent& e) override;
};

class PadComp : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    PadComp (M08Editor& ed, int indexInBank) : editor (ed), index (indexInBank) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    juce::String name, noteText;
    bool selected = false, custom = false, learning = false, scanTarget = false;
    float flash = 0.0f;
    int lastHit = 0;
    int padIndex() const;

private:
    M08Editor& editor;
    int index;
    bool dragOver = false;
};

class LcdComp : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    juce::String topLeft, topRight, big, detail;
    std::vector<float> peaks;
    bool alert = false;
};

class M08Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit M08Editor (M08Processor&);
    ~M08Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

    M08Processor& proc;
    void openSampleChooser (int pad);
    void showPadMenu (int pad);

private:
    class Rack : public juce::Component
    {
    public:
        explicit Rack (M08Editor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        M08Editor& ed;
    };

    void timerCallback() override;
    void layout();
    void refreshKitButtons();
    void refreshPads();
    void refreshKnobs();
    void refreshLcd();
    void computePeaks();
    void showScanMenu();

    RackLnf lnf;
    Rack rack { *this };
    LcdComp lcd;
    juce::TextButton exitLearn { "SAIR" };
    std::array<juce::TextButton, M08::numKits> kitButtons;
    juce::TextButton scanButton { "SCAN" };
    std::array<LearnSlider, 5> knobs;
    std::array<LearnSlider, 8> faders;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> faderAttachments;
    juce::TextButton bankA { "A" }, bankB { "B" }, velButton { "VEL" };
    juce::TextButton loadButton { "CARREGAR" }, restoreButton { "RESTAURAR" };
    std::vector<std::unique_ptr<PadComp>> pads;
    std::unique_ptr<juce::FileChooser> chooser;

    int shownKit = -1, shownSel = -1, shownBank = -1, shownParams = -1, shownKitChange = -1;
    int lastMidi = 0;
    float led = 0.0f;
    juce::String deviceName;
    bool updatingKnobs = false;
    std::array<juce::String, 5> knobText;
    juce::String infoText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (M08Editor)
};
