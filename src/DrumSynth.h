#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

// Todos os sons do M08 sao sintetizados aqui (nenhum sample de terceiros).

enum class SType
{
    Kick, Bass808, Snare, Clap, HatClosed, HatOpen, Rim, Shaker, Tom, Crash, Ride,
    Cowbell, Conga, Snap, Clave, Tambourine, SynthBass,
    // efeitos
    Riser, Impact, Laser, Downlifter, SubDrop, Zap, ReverseCrash, Siren, TapeStop,
    Whoosh, Glitch, Horn, Bell, NoiseHit, Scratch, Boom
};

struct SoundDef
{
    SType type = SType::Kick;
    const char* name = "";
    float freq = 0.0f;      // Hz (0 = padrao do tipo)
    float decay = 0.0f;     // segundos (0 = padrao do tipo)
    float tone = 0.5f;      // 0..1 brilho
    float punch = 0.5f;     // 0..1 ataque / click
    float drive = 0.0f;     // 0..1 saturacao
    float glide = -1.0f;    // semitons de queda de pitch no inicio (-1 = padrao)
    float glideTime = 0.0f; // segundos (0 = padrao)
    float noise = 0.5f;     // 0..1 mistura de ruido
    float gain = 1.0f;      // volume final
};

struct KitDef
{
    const char* name = "";
    const char* subtitle = "";
    int crushBits = 0;          // 0 = sem bitcrush
    float holdRate = 0.0f;      // reducao de sample rate (Hz), 0 = desligado
    float vinyl = 0.0f;         // 0..1 chiado/estalos de vinil
    float lowpass = 0.0f;       // Hz, 0 = desligado
    std::array<SoundDef, 16> pads;
    SoundDef bass;              // som do banco B (cromatico)
};

namespace M08
{
    constexpr int numKits = 9;
    constexpr double renderRate = 48000.0;

    // grupos do mixer
    enum Group { GKick = 0, GSnare, GHats, GBass, GPerc, GToms, GCymbals, NumGroups };

    const std::array<KitDef, numKits>& getKits();

    juce::AudioBuffer<float> renderSound (const SoundDef& def, const KitDef& kit);

    int groupFor (SType t);
    int chokeFor (SType t);
    float defaultFreq (const SoundDef& d);
}
