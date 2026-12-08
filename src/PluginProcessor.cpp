#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

const char* M08Processor::groupNames[8] = { "KICK", "CAIXA", "HATS", "808", "PERC", "TONS", "PRATOS", "MASTER" };
constexpr int M08Processor::scanSectionStart[6];

static const char* groupIds[8] = { "g0", "g1", "g2", "g3", "g4", "g5", "g6", "master" };

juce::String M08Processor::noteName (int note)
{
    return note < 0 ? juce::String ("--") : juce::MidiMessage::getMidiNoteName (note, true, true, 4);
}

juce::AudioProcessorValueTreeState::ParameterLayout M08Processor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < 8; ++i)
        layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { groupIds[i], 1 }, groupNames[i],
                                                                 juce::NormalisableRange<float> (0.0f, 1.25f), i == 7 ? 0.9f : 1.0f));
    return layout;
}

M08Processor::M08Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < 8; ++i)
        groupParams[(size_t) i] = apvts.getRawParameterValue (groupIds[i]);

    for (auto& kit : padParams)
        for (auto& pad : kit)
            for (int p = 0; p < NumPadParams; ++p)
                pad[(size_t) p].store (padParamDefault (p));

    for (int p = 0; p < numPads; ++p)
        padNote[(size_t) p].store (36 + p); // banco A: 36-51, banco B: 52-67 (padrao MPC)

    formatManager.registerBasicFormats();
    standaloneMidi.reset (44100.0);
    loadMap();
    installKit (buildKit (currentKitIndex.load()));

    if (juce::JUCEApplicationBase::isStandaloneApp())
        refreshMidiInputs();

    startTimerHz (30);
}

M08Processor::~M08Processor()
{
    stopTimer();
    for (auto& in : openInputs) in->stop();
    openInputs.clear();
    if (mapDirty.load()) saveMap();
}

bool M08Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

const juce::String M08Processor::getProgramName (int index)
{
    if (index < 0 || index >= M08::numKits) return {};
    return M08::getKits()[(size_t) index].name;
}

// ---------------------------------------------------------------------------
// Parametros por pad

juce::NormalisableRange<float> M08Processor::padParamRange (int p)
{
    switch (p)
    {
        case PVol:   return { -36.0f, 6.0f };
        case PPitch: return { -12.0f, 12.0f, 0.01f };
        case PDecay: return { 0.05f, 1.0f };
        case PPan:   return { -1.0f, 1.0f };
        default:     return { -1.0f, 1.0f };
    }
}

float M08Processor::padParamDefault (int p) { return p == PDecay ? 1.0f : 0.0f; }

float M08Processor::getPadParam (int pad, int p) const
{
    return padParams[(size_t) currentKitIndex.load()][(size_t) pad][(size_t) p].load();
}

void M08Processor::setPadParam (int pad, int p, float v)
{
    padParams[(size_t) currentKitIndex.load()][(size_t) pad][(size_t) p].store (padParamRange (p).snapToLegalValue (v));
}

// ---------------------------------------------------------------------------
// Kits

std::shared_ptr<M08Processor::Kit> M08Processor::buildKit (int index)
{
    index = juce::jlimit (0, M08::numKits - 1, index);
    const auto& def = M08::getKits()[(size_t) index];
    auto kit = std::make_shared<Kit>();
    kit->index = index;
    const double ratio = M08::renderRate / hostRate;

    for (int i = 0; i < 16; ++i)
    {
        auto& s = kit->sounds[(size_t) i];
        const auto& d = def.pads[(size_t) i];
        s.buf = std::make_shared<juce::AudioBuffer<float>> (M08::renderSound (d, def));
        s.ratio = ratio;
        s.name = d.name;
        s.choke = M08::chokeFor (d.type);
        s.group = M08::groupFor (d.type);
    }

    auto bassBuf = std::make_shared<juce::AudioBuffer<float>> (M08::renderSound (def.bass, def));
    const float bf = M08::defaultFreq (def.bass);
    const int root = (int) std::round (69.0 + 12.0 * std::log2 (juce::jmax (20.0f, bf) / 440.0));
    for (int i = 0; i < 16; ++i)
    {
        auto& s = kit->sounds[(size_t) (16 + i)];
        s.buf = bassBuf;
        s.ratio = ratio;
        s.baseSemis = (float) i;
        s.name = juce::String (def.bass.name) + " " + noteName (root + i);
        s.choke = 2;
        s.group = M08::GBass;
    }

    // samples personalizados do usuario
    std::map<int, juce::String> custom;
    {
        const juce::ScopedLock sl (customLock);
        custom = customPaths;
    }
    for (int p = 0; p < numPads; ++p)
    {
        auto it = custom.find (index * 100 + p);
        if (it == custom.end()) continue;
        juce::File f (it->second);
        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (f));
        if (reader == nullptr) continue;
        const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
        auto buf = std::make_shared<juce::AudioBuffer<float>> ((int) juce::jmin (2u, reader->numChannels), len);
        reader->read (buf.get(), 0, len, 0, true, buf->getNumChannels() > 1);
        auto& s = kit->sounds[(size_t) p];
        s.buf = buf;
        s.ratio = reader->sampleRate / hostRate;
        s.baseSemis = 0.0f;
        s.name = f.getFileNameWithoutExtension().toUpperCase().substring (0, 12);
        s.custom = true;
        s.path = f.getFullPathName();
    }
    return kit;
}

void M08Processor::installKit (std::shared_ptr<Kit> kit)
{
    kit->gen = ++kitGenCounter;
    {
        const juce::SpinLock::ScopedLockType sl (kitLock);
        if (currentKit != nullptr)
            retiredKits.push_back ({ juce::Time::getMillisecondCounter(), currentKit });
        currentKit = std::move (kit);
    }
    kitChanged.fetch_add (1);
}

std::shared_ptr<const M08Processor::Kit> M08Processor::getKitSnapshot()
{
    const juce::SpinLock::ScopedLockType sl (kitLock);
    return currentKit;
}

void M08Processor::selectKit (int index)
{
    index = juce::jlimit (0, M08::numKits - 1, index);
    currentKitIndex.store (index);
    installKit (buildKit (index));
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

bool M08Processor::loadCustomSample (int pad, const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr) return false;
    {
        const juce::ScopedLock sl (customLock);
        customPaths[currentKitIndex.load() * 100 + pad] = file.getFullPathName();
    }
    installKit (buildKit (currentKitIndex.load()));
    return true;
}

void M08Processor::restoreFactorySound (int pad)
{
    {
        const juce::ScopedLock sl (customLock);
        customPaths.erase (currentKitIndex.load() * 100 + pad);
    }
    installKit (buildKit (currentKitIndex.load()));
}

void M08Processor::triggerFromUI (int pad)
{
    if (pad >= 0 && pad < numPads)
        uiTriggers[(size_t) pad].store (1);
}

// ---------------------------------------------------------------------------
// Audio

void M08Processor::prepareToPlay (double sampleRate, int)
{
    const bool changed = std::abs (sampleRate - hostRate) > 1.0;
    hostRate = sampleRate;
    standaloneMidi.reset (sampleRate);
    for (auto& v : voices) v.active = false;
    if (changed)
        installKit (buildKit (currentKitIndex.load()));
}

void M08Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    if (juce::JUCEApplicationBase::isStandaloneApp())
        standaloneMidi.removeNextBlockOfMessages (midi, n);

    Kit* kit = nullptr;
    {
        const juce::SpinLock::ScopedTryLockType sl (kitLock);
        if (sl.isLocked()) kit = currentKit.get();
    }
    if (kit == nullptr) return;
    audioKit = kit;

    if (kit->gen != lastGenInAudio)
    {
        for (auto& v : voices)
            if (v.active && v.killRemaining < 0) v.killRemaining = 256;
        lastGenInAudio = kit->gen;
    }

    for (int p = 0; p < numPads; ++p)
        if (uiTriggers[(size_t) p].exchange (0) != 0)
            trigger (p, 0.85f);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (0, n, meta.samplePosition);
        if (t > pos) { renderVoices (buffer, pos, t - pos); pos = t; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) renderVoices (buffer, pos, n - pos);

    if (candCC >= 0)
    {
        candSilence += n;
        if (candSilence > (int) (0.45 * hostRate))
            finishCtrlLearn();
    }

    buffer.applyGain (groupParams[7]->load());

    // limitador suave na saida (transparente ate -2 dB)
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            const float a = std::abs (d[i]);
            if (a > 0.8f)
                d[i] = std::copysign (0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f), d[i]);
        }
    }
}

void M08Processor::trigger (int pad, float velocity)
{
    if (audioKit == nullptr || pad < 0 || pad >= numPads) return;
    const Sound& s = audioKit->sounds[(size_t) pad];
    if (s.buf == nullptr || s.buf->getNumSamples() < 2) return;

    const auto& pp = padParams[(size_t) audioKit->index][(size_t) pad];
    const float vol = pp[PVol].load(), pitch = pp[PPitch].load(), decay = pp[PDecay].load();
    const float pan = pp[PPan].load(), tone = pp[PTone].load();

    if (s.choke != 0)
        for (auto& v : voices)
            if (v.active && v.choke == s.choke && v.killRemaining < 0)
                v.killRemaining = 220;

    Voice* target = nullptr;
    for (auto& v : voices)
        if (! v.active) { target = &v; break; }
    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices)
            if (v.age < target->age) target = &v;
    }

    Voice& v = *target;
    v = Voice();
    v.active = true;
    v.s = &s;
    v.pad = pad;
    v.choke = s.choke;
    v.group = s.group;
    v.age = ++voiceAge;
    v.inc = s.ratio * std::pow (2.0, (s.baseSemis + pitch) / 12.0);
    const double len = (double) s.buf->getNumSamples() - 1.0;
    v.end = len * decay;
    v.fadeStart = decay < 0.999f ? v.end * 0.55 : v.end;

    const float velGain = velocitySensitive.load() ? 0.18f + 0.82f * std::pow (velocity, 0.8f) : 1.0f;
    const float g = juce::Decibels::decibelsToGain (vol) * velGain;
    const float angle = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    v.gainL = g * std::cos (angle) * juce::MathConstants<float>::sqrt2;
    v.gainR = g * std::sin (angle) * juce::MathConstants<float>::sqrt2;

    if (std::abs (tone) > 0.02f)
    {
        const float fc = tone < 0 ? 20000.0f * std::pow (0.015f, -tone) : 20.0f * std::pow (150.0f, tone);
        const float gg = std::tan (juce::MathConstants<float>::pi * juce::jmin (fc, (float) hostRate * 0.45f) / (float) hostRate);
        v.filterMode = tone < 0 ? 1 : 2;
        v.k = 1.2f;
        v.a1 = 1.0f / (1.0f + gg * (gg + v.k));
        v.a2 = gg * v.a1;
        v.a3 = gg * v.a2;
    }

    hitCount[(size_t) pad].fetch_add (1);
    if (scanStep.load() < 0)
    {
        selectedPad.store (pad);
        viewBank.store (pad / 16);
    }
}

void M08Processor::renderVoices (juce::AudioBuffer<float>& buffer, int start, int num)
{
    float* outL = buffer.getWritePointer (0, start);
    float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1, start) : outL;

    for (auto& v : voices)
    {
        if (! v.active) continue;
        const auto& b = *v.s->buf;
        const int len = b.getNumSamples();
        const float* c0 = b.getReadPointer (0);
        const float* c1 = b.getNumChannels() > 1 ? b.getReadPointer (1) : c0;
        const float groupGain = groupParams[(size_t) v.group]->load();
        const float gL = v.gainL * groupGain, gR = v.gainR * groupGain;

        for (int i = 0; i < num; ++i)
        {
            if (v.pos >= v.end) { v.active = false; break; }
            const int idx = (int) v.pos;
            const float frac = (float) (v.pos - idx);
            const int idx2 = juce::jmin (idx + 1, len - 1);
            float l = c0[idx] + (c0[idx2] - c0[idx]) * frac;
            float r = c1[idx] + (c1[idx2] - c1[idx]) * frac;

            float amp = 1.0f;
            if (v.pos > v.fadeStart)
                amp = (float) (1.0 - (v.pos - v.fadeStart) / juce::jmax (1.0, v.end - v.fadeStart));
            if (v.killRemaining >= 0)
            {
                amp *= (float) v.killRemaining / 256.0f;
                if (--v.killRemaining <= 0) { v.active = false; break; }
            }

            if (v.filterMode != 0)
            {
                float* xs[2] { &l, &r };
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float x = *xs[ch];
                    const float v3 = x - v.ic2[ch];
                    const float v1 = v.a1 * v.ic1[ch] + v.a2 * v3;
                    const float v2 = v.ic2[ch] + v.a2 * v.ic1[ch] + v.a3 * v3;
                    v.ic1[ch] = 2.0f * v1 - v.ic1[ch];
                    v.ic2[ch] = 2.0f * v2 - v.ic2[ch];
                    *xs[ch] = v.filterMode == 1 ? v2 : x - v.k * v1 - v2;
                }
            }

            outL[i] += l * amp * gL;
            if (outR != outL) outR[i] += r * amp * gR;
            v.pos += v.inc;
        }
    }
}

// ---------------------------------------------------------------------------
// MIDI

void M08Processor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
    {
        midiActivity.fetch_add (1);
        const int note = m.getNoteNumber();
        const float vel = m.getFloatVelocity();

        const int lp = learnPadTarget.load();
        if (lp >= 0)
        {
            assignNoteToPad (lp, note);
            learnPadTarget.store (-1);
            trigger (lp, vel);
            return;
        }
        const int lc = learnCtrlTarget.load();
        if (lc >= CKitPrev)
        {
            assignCtrl (lc, 2, note, 0);
            learnCtrlTarget.store (-1);
            return;
        }

        const int st = scanStep.load();
        if (st >= 0 && st < 32)
        {
            const int pad = st;
            if (note == lastScanNote) { trigger (pad > 0 ? pad - 1 : 0, vel); return; } // mesma nota repetida
            assignNoteToPad (pad, note);
            lastScanNote = note;
            trigger (pad, vel);
            advanceScan();
            return;
        }
        if (st >= 45)
        {
            assignCtrl (CKitPrev + (st - 45), 2, note, 0);
            advanceScan();
            return;
        }

        for (int c = CKitPrev; c <= CBankB; ++c)
            if (ctrlMap[(size_t) c].type.load() == 2 && ctrlMap[(size_t) c].num.load() == note)
            {
                ctrlAction (c, 127, true);
                return;
            }

        for (int p = 0; p < numPads; ++p)
            if (padNote[(size_t) p].load() == note)
            {
                trigger (p, vel);
                break;
            }
    }
    else if (m.isController())
    {
        midiActivity.fetch_add (1);
        const int cc = m.getControllerNumber(), val = m.getControllerValue();

        const int lc = learnCtrlTarget.load();
        if (lc >= 0)
        {
            if (lc >= CKitPrev)
            {
                if (val >= 64) { assignCtrl (lc, 1, cc, 0); learnCtrlTarget.store (-1); }
            }
            else
                captureCand (cc, val);
            return;
        }

        const int st = scanStep.load();
        if (st >= 32 && st < 45) { captureCand (cc, val); return; }
        if (st >= 45)
        {
            if (val >= 64) { assignCtrl (CKitPrev + (st - 45), 1, cc, 0); advanceScan(); }
            return;
        }

        for (int c = 0; c < NumCtrls; ++c)
            if (ctrlMap[(size_t) c].type.load() == 1 && ctrlMap[(size_t) c].num.load() == cc)
                ctrlAction (c, val, false);
    }
    else if (m.isProgramChange())
    {
        pendingKit.store (m.getProgramChangeNumber() % M08::numKits);
    }
}

void M08Processor::captureCand (int cc, int val)
{
    if (cc != candCC) { candCC = cc; candCount = 0; }
    if (candCount < 24) candValues[candCount++] = val;
    candSilence = 0;
}

void M08Processor::finishCtrlLearn()
{
    int target = learnCtrlTarget.load();
    const int st = scanStep.load();
    if (target < 0)
    {
        if (st >= 32 && st < 37)      target = CKnob0 + (st - 32);
        else if (st >= 37 && st < 45) target = CFader0 + (st - 37);
    }

    if (target >= 0 && candCC >= 0)
    {
        int repeats = 0; bool all2c = true, allBin = true;
        for (int i = 0; i < candCount; ++i)
        {
            const int v = candValues[i];
            if (! ((v >= 1 && v <= 15) || (v >= 113 && v <= 127))) all2c = false;
            if (! (v >= 52 && v <= 76) || v == 64) allBin = false;
            if (i > 0 && v == candValues[i - 1]) ++repeats;
        }
        int mode = 0;
        if (target <= CKnob4 && candCount >= 3 && repeats * 2 >= candCount - 1)
            mode = all2c ? 1 : (allBin ? 2 : 0);

        assignCtrl (target, 1, candCC, mode);
        if (learnCtrlTarget.load() >= 0) learnCtrlTarget.store (-1);
        else advanceScan();
    }
    candCC = -1; candCount = 0; candSilence = 0;
}

void M08Processor::ctrlAction (int c, int value, bool)
{
    if (c <= CKnob4)
    {
        const int pad = selectedPad.load();
        const int p = c - CKnob0;
        auto range = padParamRange (p);
        const int mode = ctrlMap[(size_t) c].mode.load();
        if (mode == 0)
            setPadParam (pad, p, range.convertFrom0to1 ((float) value / 127.0f));
        else
        {
            const int delta = mode == 1 ? (value < 64 ? value : value - 128) : value - 64;
            const float norm = range.convertTo0to1 (getPadParam (pad, p)) + (float) delta * 0.01f;
            setPadParam (pad, p, range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, norm)));
        }
        paramsChanged.fetch_add (1);
    }
    else if (c <= CFader7)
    {
        if (auto* prm = apvts.getParameter (groupIds[c - CFader0]))
            prm->setValueNotifyingHost ((float) value / 127.0f);
    }
    else if (value >= 64)
    {
        const int cur = currentKitIndex.load();
        if (c == CKitPrev)      pendingKit.store ((cur + M08::numKits - 1) % M08::numKits);
        else if (c == CKitNext) pendingKit.store ((cur + 1) % M08::numKits);
        else if (c == CBankA)   viewBank.store (0);
        else if (c == CBankB)   viewBank.store (1);
    }
}

void M08Processor::assignNoteToPad (int pad, int note)
{
    for (int p = 0; p < numPads; ++p)
        if (p != pad && padNote[(size_t) p].load() == note) padNote[(size_t) p].store (-1);
    for (auto& c : ctrlMap)
        if (c.type.load() == 2 && c.num.load() == note) { c.type.store (0); c.num.store (-1); }
    padNote[(size_t) pad].store (note);
    mapDirty.store (1);
}

void M08Processor::assignCtrl (int ctrl, int type, int num, int mode)
{
    for (int c = 0; c < NumCtrls; ++c)
        if (c != ctrl && ctrlMap[(size_t) c].type.load() == type && ctrlMap[(size_t) c].num.load() == num)
        {
            ctrlMap[(size_t) c].type.store (0);
            ctrlMap[(size_t) c].num.store (-1);
        }
    if (type == 2)
        for (auto& p : padNote)
            if (p.load() == num) p.store (-1);
    ctrlMap[(size_t) ctrl].type.store (type);
    ctrlMap[(size_t) ctrl].num.store (num);
    ctrlMap[(size_t) ctrl].mode.store (mode);
    mapDirty.store (1);
}

juce::String M08Processor::getCtrlDescription (int c) const
{
    const auto& m = ctrlMap[(size_t) c];
    const int t = m.type.load();
    if (t == 1) return "CC " + juce::String (m.num.load()) + (m.mode.load() != 0 ? " REL" : "");
    if (t == 2) return "NOTA " + juce::String (m.num.load());
    return "--";
}

void M08Processor::resetMap()
{
    for (int p = 0; p < numPads; ++p) padNote[(size_t) p].store (36 + p);
    for (auto& c : ctrlMap) { c.type.store (0); c.num.store (-1); c.mode.store (0); }
    mapDirty.store (1);
}

void M08Processor::startScan()
{
    cancelLearn();
    lastScanNote = -1;
    candCC = -1; candCount = 0;
    scanStep.store (0);
}

void M08Processor::skipScanSection()
{
    const int st = scanStep.load();
    if (st < 0) return;
    candCC = -1; candCount = 0;
    for (int s : scanSectionStart)
        if (s > st) { scanStep.store (s >= scanTotal ? -1 : s); return; }
    scanStep.store (-1);
}

void M08Processor::stopScan() { scanStep.store (-1); mapDirty.store (1); }

void M08Processor::advanceScan()
{
    const int next = scanStep.load() + 1;
    scanStep.store (next >= scanTotal ? -1 : next);
    if (next >= scanTotal) mapDirty.store (1);
}

// ---------------------------------------------------------------------------
// Mapa global da controladora (vale para todos os projetos)

juce::File M08Processor::mapFile() const
{
   #if JUCE_MAC
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support/M08");
   #else
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("M08");
   #endif
    return dir.getChildFile ("controladora.xml");
}

void M08Processor::loadMap()
{
    auto xml = juce::XmlDocument::parse (mapFile());
    if (xml == nullptr || ! xml->hasTagName ("M08Map")) return;
    for (auto* e : xml->getChildWithTagNameIterator ("Pad"))
    {
        const int i = e->getIntAttribute ("i", -1);
        if (i >= 0 && i < numPads) padNote[(size_t) i].store (e->getIntAttribute ("note", -1));
    }
    for (auto* e : xml->getChildWithTagNameIterator ("Ctrl"))
    {
        const int i = e->getIntAttribute ("i", -1);
        if (i < 0 || i >= NumCtrls) continue;
        ctrlMap[(size_t) i].type.store (e->getIntAttribute ("type"));
        ctrlMap[(size_t) i].num.store (e->getIntAttribute ("num", -1));
        ctrlMap[(size_t) i].mode.store (e->getIntAttribute ("mode"));
    }
}

void M08Processor::saveMap()
{
    juce::XmlElement xml ("M08Map");
    for (int p = 0; p < numPads; ++p)
    {
        auto* e = xml.createNewChildElement ("Pad");
        e->setAttribute ("i", p);
        e->setAttribute ("note", padNote[(size_t) p].load());
    }
    for (int c = 0; c < NumCtrls; ++c)
    {
        auto* e = xml.createNewChildElement ("Ctrl");
        e->setAttribute ("i", c);
        e->setAttribute ("type", ctrlMap[(size_t) c].type.load());
        e->setAttribute ("num", ctrlMap[(size_t) c].num.load());
        e->setAttribute ("mode", ctrlMap[(size_t) c].mode.load());
    }
    auto f = mapFile();
    f.getParentDirectory().createDirectory();
    xml.writeTo (f);
    mapDirty.store (0);
}

// ---------------------------------------------------------------------------
// Timer (thread de mensagens)

void M08Processor::timerCallback()
{
    const int pk = pendingKit.exchange (-1);
    if (pk >= 0) selectKit (pk);

    const auto now = juce::Time::getMillisecondCounter();
    {
        std::vector<std::shared_ptr<Kit>> toFree;
        {
            const juce::SpinLock::ScopedLockType sl (kitLock);
            for (auto it = retiredKits.begin(); it != retiredKits.end();)
            {
                if (now - it->first > 8000) { toFree.push_back (it->second); it = retiredKits.erase (it); }
                else ++it;
            }
        }
    }

    if (mapDirty.load() != 0 && scanStep.load() < 0)
        saveMap();

    if (juce::JUCEApplicationBase::isStandaloneApp() && ++rescanCounter >= 60)
    {
        rescanCounter = 0;
        refreshMidiInputs();
    }
}

// ---------------------------------------------------------------------------
// Standalone: abre todas as entradas MIDI e reconhece a controladora

void M08Processor::refreshMidiInputs()
{
    const auto devices = juce::MidiInput::getAvailableDevices();

    for (auto it = openInputs.begin(); it != openInputs.end();)
    {
        bool present = false;
        for (auto& d : devices) present |= d.identifier == (*it)->getIdentifier();
        if (! present) { (*it)->stop(); it = openInputs.erase (it); }
        else ++it;
    }

    for (auto& d : devices)
    {
        bool open = false;
        for (auto& in : openInputs) open |= in->getIdentifier() == d.identifier;
        if (open) continue;
        if (auto in = juce::MidiInput::openDevice (d.identifier, this))
        {
            in->start();
            openInputs.push_back (std::move (in));
        }
    }

    juce::String name;
    for (auto& d : devices)
        if (d.name.containsIgnoreCase ("nitrogen")) name = "NITROGEN 16";
    if (name.isEmpty() && ! devices.isEmpty())
        name = devices[0].name.toUpperCase();

    const juce::ScopedLock sl (deviceLock);
    connectedName = name;
}

void M08Processor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    standaloneMidi.addMessageToQueue (m);
}

juce::String M08Processor::getConnectedDeviceName() const
{
    const juce::ScopedLock sl (deviceLock);
    return connectedName;
}

// ---------------------------------------------------------------------------
// Estado (salvo dentro do projeto da DAW)

void M08Processor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("M08");
    xml.setAttribute ("version", 1);
    xml.setAttribute ("kit", currentKitIndex.load());
    xml.setAttribute ("sel", selectedPad.load());
    xml.setAttribute ("vel", velocitySensitive.load() ? 1 : 0);

    if (auto params = apvts.copyState().createXml())
        xml.addChildElement (params.release());

    auto* pads = xml.createNewChildElement ("PadParams");
    for (int k = 0; k < M08::numKits; ++k)
        for (int p = 0; p < numPads; ++p)
            for (int q = 0; q < NumPadParams; ++q)
            {
                const float v = padParams[(size_t) k][(size_t) p][(size_t) q].load();
                if (std::abs (v - padParamDefault (q)) < 1.0e-4f) continue;
                auto* e = pads->createNewChildElement ("P");
                e->setAttribute ("k", k); e->setAttribute ("p", p); e->setAttribute ("q", q);
                e->setAttribute ("v", (double) v);
            }

    auto* custom = xml.createNewChildElement ("Custom");
    {
        const juce::ScopedLock sl (customLock);
        for (auto& [key, path] : customPaths)
        {
            auto* e = custom->createNewChildElement ("S");
            e->setAttribute ("key", key);
            e->setAttribute ("path", path);
        }
    }
    copyXmlToBinary (xml, dest);
}

void M08Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("M08")) return;

    if (auto* params = xml->getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*params));

    for (auto& kit : padParams)
        for (auto& pad : kit)
            for (int q = 0; q < NumPadParams; ++q)
                pad[(size_t) q].store (padParamDefault (q));

    if (auto* pads = xml->getChildByName ("PadParams"))
        for (auto* e : pads->getChildIterator())
        {
            const int k = e->getIntAttribute ("k"), p = e->getIntAttribute ("p"), q = e->getIntAttribute ("q");
            if (k >= 0 && k < M08::numKits && p >= 0 && p < numPads && q >= 0 && q < NumPadParams)
                padParams[(size_t) k][(size_t) p][(size_t) q].store ((float) e->getDoubleAttribute ("v"));
        }

    {
        const juce::ScopedLock sl (customLock);
        customPaths.clear();
        if (auto* custom = xml->getChildByName ("Custom"))
            for (auto* e : custom->getChildIterator())
                customPaths[e->getIntAttribute ("key")] = e->getStringAttribute ("path");
    }

    velocitySensitive.store (xml->getIntAttribute ("vel", 1) != 0);
    selectedPad.store (juce::jlimit (0, numPads - 1, xml->getIntAttribute ("sel")));
    const int kit = juce::jlimit (0, M08::numKits - 1, xml->getIntAttribute ("kit", 1));
    currentKitIndex.store (kit);
    installKit (buildKit (kit));
}

juce::AudioProcessorEditor* M08Processor::createEditor() { return new M08Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new M08Processor(); }
