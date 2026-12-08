#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "DrumSynth.h"
#include <array>
#include <atomic>
#include <memory>
#include <map>

class M08Processor : public juce::AudioProcessor,
                     private juce::Timer,
                     private juce::MidiInputCallback
{
public:
    static constexpr int numPads = 32;   // banco A (16) + banco B (16)
    static constexpr int maxVoices = 32;

    enum PadParam { PVol = 0, PPitch, PDecay, PPan, PTone, NumPadParams };

    // Controles que podem ser mapeados da controladora
    enum Ctrl
    {
        CKnob0 = 0, CKnob1, CKnob2, CKnob3, CKnob4,
        CFader0, CFader1, CFader2, CFader3, CFader4, CFader5, CFader6, CFader7,
        CKitPrev, CKitNext, CBankA, CBankB,
        NumCtrls
    };

    // Etapas do SCAN guiado
    static constexpr int scanSectionStart[6] = { 0, 16, 32, 37, 45, 49 };
    static constexpr int scanTotal = 49;

    struct Sound
    {
        std::shared_ptr<juce::AudioBuffer<float>> buf;
        double ratio = 1.0;       // sampleRate do som / sampleRate do host
        float baseSemis = 0.0f;   // banco B: transposicao cromatica
        juce::String name;
        int choke = 0;
        int group = 0;
        bool custom = false;
        juce::String path;
    };

    struct Kit
    {
        int index = 0;
        int gen = 0;
        std::array<Sound, numPads> sounds;
    };

    M08Processor();
    ~M08Processor() override;

    // AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "M08"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return M08::numKits; }
    int getCurrentProgram() override { return currentKitIndex.load(); }
    void setCurrentProgram (int index) override { selectKit (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // API para a interface
    void selectKit (int index);
    int getKitIndex() const { return currentKitIndex.load(); }
    std::shared_ptr<const Kit> getKitSnapshot();
    void triggerFromUI (int pad);
    bool loadCustomSample (int pad, const juce::File& file);
    void restoreFactorySound (int pad);

    float getPadParam (int pad, int p) const;
    void setPadParam (int pad, int p, float v);
    static juce::NormalisableRange<float> padParamRange (int p);
    static float padParamDefault (int p);

    int getPadNote (int pad) const { return padNote[(size_t) pad].load(); }
    juce::String getCtrlDescription (int ctrl) const;

    void resetMap();
    void startScan();
    void skipScanSection();
    void stopScan();
    bool isScanning() const { return scanStep.load() >= 0; }
    int getScanStep() const { return scanStep.load(); }

    void learnPad (int pad)  { learnCtrlTarget.store (-1); learnPadTarget.store (pad); }
    void learnCtrl (int c)   { learnPadTarget.store (-1); learnCtrlTarget.store (c); }
    void cancelLearn()       { learnPadTarget.store (-1); learnCtrlTarget.store (-1); }
    int getLearnPad() const  { return learnPadTarget.load(); }
    int getLearnCtrl() const { return learnCtrlTarget.load(); }

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<int> selectedPad { 0 };
    std::atomic<int> viewBank { 0 };
    std::atomic<bool> velocitySensitive { true };
    std::array<std::atomic<int>, numPads> hitCount {};
    std::atomic<int> midiActivity { 0 };
    std::atomic<int> paramsChanged { 0 };   // incrementa quando a controladora mexe num knob
    std::atomic<int> kitChanged { 0 };

    juce::String getConnectedDeviceName() const;

    static const char* groupNames[8];
    static juce::String noteName (int note);

private:
    struct CtrlMap { std::atomic<int> type { 0 }; std::atomic<int> num { -1 }; std::atomic<int> mode { 0 }; };

    struct Voice
    {
        bool active = false;
        const Sound* s = nullptr;
        int pad = -1, choke = 0, group = 0;
        double pos = 0, inc = 1;
        double end = 0, fadeStart = 0;
        float gainL = 0, gainR = 0;
        int killRemaining = -1; // fade rapido (choke)
        int age = 0;
        // filtro de tom (SVF TPT)
        int filterMode = 0; float a1 = 0, a2 = 0, a3 = 0, k = 1.2f; float ic1[2] {}, ic2[2] {};
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    std::shared_ptr<Kit> buildKit (int index);
    void installKit (std::shared_ptr<Kit> kit);
    void handleMidi (const juce::MidiMessage& m);
    void trigger (int pad, float velocity);
    void renderVoices (juce::AudioBuffer<float>& buffer, int start, int num);
    void ctrlAction (int ctrl, int value, bool isNote);
    void assignNoteToPad (int pad, int note);
    void assignCtrl (int ctrl, int type, int num, int mode);
    void finishCtrlLearn();
    void advanceScan();
    juce::File mapFile() const;
    void loadMap();
    void saveMap();
    void timerCallback() override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void refreshMidiInputs();

    std::shared_ptr<Kit> currentKit;
    Kit* audioKit = nullptr;
    void captureCand (int cc, int val);
    std::vector<std::pair<juce::uint32, std::shared_ptr<Kit>>> retiredKits;
    juce::SpinLock kitLock;
    std::atomic<int> currentKitIndex { 1 };
    std::atomic<int> pendingKit { -1 };
    int kitGenCounter = 0;
    int lastGenInAudio = -1;
    juce::CriticalSection customLock;
    std::map<int, juce::String> customPaths; // chave: kit * 100 + pad

    std::array<std::array<std::array<std::atomic<float>, NumPadParams>, numPads>, M08::numKits> padParams;

    std::array<Voice, maxVoices> voices;
    int voiceAge = 0;
    double hostRate = 44100.0;
    std::array<std::atomic<int>, numPads> uiTriggers {};

    // mapeamento MIDI (global, salvo em arquivo)
    std::array<std::atomic<int>, numPads> padNote {};
    std::array<CtrlMap, NumCtrls> ctrlMap;
    std::atomic<int> mapDirty { 0 };

    std::atomic<int> scanStep { -1 };
    std::atomic<int> learnPadTarget { -1 };
    std::atomic<int> learnCtrlTarget { -1 };
    int lastScanNote = -1;
    // captura de knob/fader durante o learn
    int candCC = -1, candCount = 0, candSilence = 0;
    int candValues[24] {};

    juce::AudioFormatManager formatManager;
    juce::MidiMessageCollector standaloneMidi;
    std::vector<std::unique_ptr<juce::MidiInput>> openInputs;
    juce::String connectedName;
    juce::CriticalSection deviceLock;
    int rescanCounter = 0;

    std::array<std::atomic<float>*, 8> groupParams {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (M08Processor)
};
