// Teste offline: renderiza todos os pads de todos os kits e um print da interface.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../src/PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::File out (argc > 1 ? argv[1] : "/tmp/m08test");
    out.createDirectory();
    M08Processor proc;
    proc.prepareToPlay (48000.0, 512);
    int bad = 0;
    for (int k = 0; k < M08::numKits; ++k)
    {
        proc.selectKit (k);
        juce::AudioBuffer<float> all (2, 48000 * 32 * 1);
        all.clear();
        for (int pad = 0; pad < 32; ++pad)
        {
            juce::AudioBuffer<float> buf (2, 512);
            for (int blk = 0; blk < 48000 / 512; ++blk)
            {
                juce::MidiBuffer midi;
                if (blk == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 36 + pad, (juce::uint8) 110), 0);
                proc.processBlock (buf, midi);
                for (int ch = 0; ch < 2; ++ch)
                    all.copyFrom (ch, pad * 48000 + blk * 512, buf, ch, 0, 512);
            }
        }
        float peak = all.getMagnitude (0, all.getNumSamples());
        bool nan = false;
        for (int i = 0; i < all.getNumSamples(); ++i) if (! std::isfinite (all.getSample (0, i))) nan = true;
        for (int pad = 0; pad < 32; ++pad)
        {
            float pk = all.getMagnitude (pad * 48000, 48000);
            if (pk < 0.01f || pk > 4.0f) { std::printf ("  kit %d pad %d peak %.3f\n", k, pad, pk); ++bad; }
        }
        std::printf ("kit %d %s peak %.2f nan %d\n", k, M08::getKits()[(size_t) k].name, peak, (int) nan);
        all.applyGain (0.5f / juce::jmax (0.5f, peak));
        juce::WavAudioFormat wav;
        auto f = out.getChildFile (juce::String (M08::getKits()[(size_t) k].name) + ".wav");
        f.deleteFile();
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), 48000, 2, 16, {}, 0));
        w->writeFromAudioSampleBuffer (all, 0, all.getNumSamples());
    }
    M08Processor ui;
    ui.prepareToPlay (48000.0, 512);
    ui.selectKit (6);
    ui.selectedPad.store (4);
    ui.viewBank.store (0);
    std::unique_ptr<juce::AudioProcessorEditor> ed (ui.createEditor());
    ed->setSize (1000, 640);
    ed->resized();
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::PNGImageFormat png;
    juce::FileOutputStream os (out.getChildFile ("ui.png"));
    os.setPosition (0); os.truncate();
    png.writeImageToStream (img, os);
    std::printf ("bad=%d\n", bad);
    return bad == 0 ? 0 : 1;
}
