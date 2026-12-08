#include "DrumSynth.h"
#include <cmath>
#include <vector>
#include <algorithm>

namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;
constexpr double SR = M08::renderRate;

struct Biquad
{
    enum Type { LP, HP, BP };
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void set (Type type, float f, float q = 0.707f)
    {
        f = juce::jlimit (10.0f, (float) (SR * 0.45), f);
        const double w = juce::MathConstants<double>::twoPi * f / SR;
        const double cs = std::cos (w), sn = std::sin (w), al = sn / (2.0 * q);
        double B0, B1, B2;
        if (type == LP)      { B0 = (1 - cs) / 2; B1 = 1 - cs;    B2 = (1 - cs) / 2; }
        else if (type == HP) { B0 = (1 + cs) / 2; B1 = -(1 + cs); B2 = (1 + cs) / 2; }
        else                 { B0 = al;           B1 = 0;         B2 = -al; }
        const double A0 = 1 + al, A1 = -2 * cs, A2 = 1 - al;
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }

    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

struct Noise
{
    juce::Random r;
    explicit Noise (int64_t seed) : r (seed) {}
    float next() { return r.nextFloat() * 2.0f - 1.0f; }
};

// Banco de osciladores quadrados com as razoes classicas de pratos/hats analogicos
struct Metal
{
    float phase[6] {};
    float freqs[6] { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    float scale = 1.0f;
    float next()
    {
        float s = 0;
        for (int i = 0; i < 6; ++i)
        {
            phase[i] += freqs[i] * scale * 1.7f / (float) SR;
            if (phase[i] >= 1.0f) phase[i] -= 1.0f;
            s += phase[i] < 0.5f ? 1.0f : -1.0f;
        }
        return s / 6.0f;
    }
};

inline float sat (float x, float drive)
{
    if (drive <= 0.001f) return x;
    const float k = 1.0f + drive * 9.0f;
    return std::tanh (x * k) / std::tanh (k);
}

inline float expEnv (float t, float tau) { return std::exp (-t / juce::jmax (0.0005f, tau)); }

inline float sweep (float t, float len, float f0, float f1) // exponencial
{
    const float x = juce::jlimit (0.0f, 1.0f, t / len);
    return f0 * std::pow (f1 / f0, x);
}

int64_t seedFor (const SoundDef& d)
{
    return (int64_t) juce::String (d.name).hashCode64() ^ (int64_t) ((int) d.type * 7919);
}

float glideOr (const SoundDef& d, float def)     { return d.glide < 0 ? def : d.glide; }
float decayOr (const SoundDef& d, float def)     { return d.decay <= 0 ? def : d.decay; }
float glideTimeOr (const SoundDef& d, float def) { return d.glideTime <= 0 ? def : d.glideTime; }

using Buf = std::vector<float>;

Buf make (float seconds) { return Buf ((size_t) juce::jmax (64, (int) (seconds * SR)), 0.0f); }

// --- Instrumentos ----------------------------------------------------------

Buf kick (const SoundDef& d, Noise& n)
{
    const float f0 = M08::defaultFreq (d);
    const float dec = decayOr (d, 0.28f), gl = glideOr (d, 30.0f), gt = glideTimeOr (d, 0.035f);
    Buf b = make (juce::jmin (3.0f, dec * 6.0f + 0.05f));
    float ph = 0;
    Biquad hp; hp.set (Biquad::HP, 1200);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float f = f0 * std::pow (2.0f, gl / 12.0f * std::exp (-t / gt));
        ph += f / (float) SR;
        float body = std::sin (twoPi * ph) * expEnv (t, dec);
        body = sat (body, d.drive);
        const float click = hp.process (n.next()) * expEnv (t, 0.0018f) * d.punch * 0.32f
                          + std::sin (twoPi * 1800.0f * t) * expEnv (t, 0.003f) * d.punch * 0.22f;
        b[i] = body + click;
    }
    return b;
}

Buf bass808 (const SoundDef& d, Noise& n)
{
    const float f0 = M08::defaultFreq (d);
    const float dec = decayOr (d, 1.6f), gl = glideOr (d, 6.0f), gt = glideTimeOr (d, 0.06f);
    Buf b = make (juce::jmin (6.0f, dec * 2.6f + 0.1f));
    float ph = 0;
    Biquad lp; lp.set (Biquad::LP, 180.0f + d.tone * 4500.0f, 0.6f);
    Biquad hp; hp.set (Biquad::HP, 22.0f);
    juce::ignoreUnused (n);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float f = f0 * std::pow (2.0f, gl / 12.0f * std::exp (-t / gt));
        ph += f / (float) SR;
        // envelope: sustentacao longa e redonda
        const float env = std::exp (-t / dec) * (1.0f - std::exp (-t / 0.0015f));
        float s = std::sin (twoPi * ph) + 0.12f * std::sin (2.0f * twoPi * ph) * d.drive;
        s *= env;
        s = sat (s * (1.0f + d.drive), d.drive);
        const float click = std::sin (twoPi * f * 3.0f * t) * expEnv (t, 0.006f) * d.punch * 0.25f;
        b[i] = hp.process (lp.process (s + click));
    }
    return b;
}

Buf snare (const SoundDef& d, Noise& n)
{
    const float f0 = M08::defaultFreq (d);
    const float dec = decayOr (d, 0.18f);
    Buf b = make (dec * 5.0f + 0.05f);
    Biquad hp; hp.set (Biquad::HP, 1400.0f);
    Biquad lp; lp.set (Biquad::LP, 3500.0f + d.tone * 9000.0f);
    float p1 = 0, p2 = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float pd = std::pow (2.0f, 4.0f / 12.0f * std::exp (-t / 0.02f));
        p1 += f0 * pd / (float) SR; p2 += f0 * 1.72f * pd / (float) SR;
        const float body = (std::sin (twoPi * p1) * 0.7f + std::sin (twoPi * p2) * 0.3f) * expEnv (t, dec * 0.45f);
        const float nz = lp.process (hp.process (n.next())) * expEnv (t, dec);
        const float click = n.next() * expEnv (t, 0.0015f) * d.punch * 0.5f;
        b[i] = sat (body * (1.0f - d.noise * 0.6f) + nz * d.noise * 1.6f + click, d.drive);
    }
    return b;
}

Buf clap (const SoundDef& d, Noise& n)
{
    const float dec = decayOr (d, 0.18f);
    Buf b = make (dec * 5.0f + 0.06f);
    Biquad bp; bp.set (Biquad::BP, 1000.0f + d.tone * 900.0f, 1.1f);
    Biquad hp; hp.set (Biquad::HP, 600.0f);
    const float hits[4] { 0.0f, 0.011f, 0.022f, 0.034f };
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        float env = 0;
        for (int h = 0; h < 3; ++h)
            if (t >= hits[h]) env = juce::jmax (env, expEnv (t - hits[h], 0.0055f));
        if (t >= hits[3]) env = juce::jmax (env, expEnv (t - hits[3], dec));
        b[i] = sat (hp.process (bp.process (n.next())) * env * 2.2f, d.drive);
    }
    return b;
}

Buf hat (const SoundDef& d, Noise& n, bool open)
{
    const float dec = decayOr (d, open ? 0.32f : 0.045f);
    Buf b = make (dec * 6.0f + 0.03f);
    Metal m; m.scale = d.freq > 0 ? d.freq : 1.0f;
    Biquad bp; bp.set (Biquad::BP, 10000.0f, 0.9f);
    Biquad hp; hp.set (Biquad::HP, 5500.0f + d.tone * 3500.0f);
    Biquad nhp; nhp.set (Biquad::HP, 8000.0f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float s = bp.process (m.next()) * (1.0f - d.noise) + nhp.process (n.next()) * d.noise * 0.6f;
        b[i] = hp.process (s) * expEnv (t, dec) * (1.0f - std::exp (-t / 0.0004f));
    }
    return b;
}

Buf rim (const SoundDef& d, Noise& n)
{
    const float f0 = M08::defaultFreq (d);
    Buf b = make (0.15f);
    Biquad bp; bp.set (Biquad::BP, 3200.0f, 1.5f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        b[i] = (std::sin (twoPi * f0 * t) * 0.6f + std::sin (twoPi * f0 * 2.02f * t) * 0.4f) * expEnv (t, decayOr (d, 0.022f))
             + bp.process (n.next()) * expEnv (t, 0.008f) * 1.2f;
    }
    return b;
}

Buf shaker (const SoundDef& d, Noise& n)
{
    const float dec = decayOr (d, 0.06f);
    Buf b = make (dec * 5.0f + 0.03f);
    Biquad hp; hp.set (Biquad::HP, 5000.0f + d.tone * 3000.0f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float env = t < 0.012f ? t / 0.012f : expEnv (t - 0.012f, dec);
        b[i] = hp.process (n.next()) * env;
    }
    return b;
}

Buf tom (const SoundDef& d, Noise& n)
{
    const float f0 = M08::defaultFreq (d);
    const float dec = decayOr (d, 0.38f), gl = glideOr (d, 5.0f), gt = glideTimeOr (d, 0.08f);
    Buf b = make (dec * 5.0f);
    Biquad lp; lp.set (Biquad::LP, 2500.0f);
    float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        ph += f0 * std::pow (2.0f, gl / 12.0f * std::exp (-t / gt)) / (float) SR;
        b[i] = sat (std::sin (twoPi * ph) * expEnv (t, dec) + lp.process (n.next()) * expEnv (t, 0.03f) * 0.25f * d.punch, d.drive);
    }
    return b;
}

Buf cymbal (const SoundDef& d, Noise& n, bool ride)
{
    const float dec = decayOr (d, ride ? 1.1f : 1.4f);
    Buf b = make (juce::jmin (5.0f, dec * 3.6f));
    Metal m; m.scale = ride ? 1.45f : 1.05f;
    Metal m2; m2.scale = ride ? 2.1f : 1.6f;
    Biquad hp; hp.set (Biquad::HP, ride ? 3200.0f : 4200.0f);
    Biquad lp; lp.set (Biquad::LP, 9000.0f + d.tone * 7000.0f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        float s = (m.next() + m2.next() * 0.7f) * (ride ? 0.8f : 0.6f) + n.next() * (ride ? 0.25f : 0.6f);
        s = lp.process (hp.process (s)) * expEnv (t, dec);
        if (ride)
            s += (std::sin (twoPi * 2830.0f * t) + std::sin (twoPi * 4150.0f * t) * 0.6f) * expEnv (t, 0.7f) * 0.18f;
        s += n.next() * expEnv (t, 0.01f) * 0.3f;
        b[i] = s;
    }
    return b;
}

Buf cowbell (const SoundDef& d, Noise&)
{
    Buf b = make (0.5f);
    const float f = d.freq > 0 ? d.freq : 540.0f;
    Biquad bp; bp.set (Biquad::BP, 2600.0f, 0.8f);
    float p1 = 0, p2 = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        p1 += f / (float) SR; p2 += f * 1.48f / (float) SR;
        const float sq = ((std::fmod (p1, 1.0f) < 0.5f) ? 1.0f : -1.0f) + ((std::fmod (p2, 1.0f) < 0.5f) ? 1.0f : -1.0f);
        const float env = t < 0.04f ? expEnv (t, 0.03f) * 0.6f + 0.4f : 0.4f * expEnv (t - 0.04f, decayOr (d, 0.14f));
        b[i] = bp.process (sq) * env;
    }
    return b;
}

Buf conga (const SoundDef& d, Noise& n)
{
    const float f0 = M08::defaultFreq (d);
    Buf b = make (0.5f);
    float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        ph += f0 * std::pow (2.0f, 3.0f / 12.0f * std::exp (-t / 0.015f)) / (float) SR;
        b[i] = std::sin (twoPi * ph) * expEnv (t, decayOr (d, 0.17f)) + n.next() * expEnv (t, 0.002f) * 0.3f;
    }
    return b;
}

Buf snap (const SoundDef& d, Noise& n)
{
    Buf b = make (0.3f);
    Biquad bp; bp.set (Biquad::BP, 2300.0f + d.tone * 1200.0f, 1.4f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        float env = expEnv (t, 0.004f);
        if (t > 0.007f) env = juce::jmax (env, expEnv (t - 0.007f, decayOr (d, 0.05f)));
        b[i] = bp.process (n.next()) * env * 2.0f + std::sin (twoPi * 1150.0f * t) * expEnv (t, 0.006f) * 0.3f;
    }
    return b;
}

Buf clave (const SoundDef& d, Noise&)
{
    Buf b = make (0.25f);
    const float f = d.freq > 0 ? d.freq : 2450.0f;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        b[i] = (std::sin (twoPi * f * t) + 0.2f * std::sin (twoPi * f * 2.0f * t)) * expEnv (t, decayOr (d, 0.03f));
    }
    return b;
}

Buf tambourine (const SoundDef& d, Noise& n)
{
    const float dec = decayOr (d, 0.16f);
    Buf b = make (dec * 5.0f + 0.05f);
    Metal m; m.scale = 1.9f;
    Biquad hp; hp.set (Biquad::HP, 6500.0f);
    const float hits[3] { 0.0f, 0.016f, 0.033f };
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        float env = 0;
        for (int h = 0; h < 3; ++h)
            if (t >= hits[h]) env = juce::jmax (env, expEnv (t - hits[h], h == 2 ? dec : 0.012f) * (h == 2 ? 1.0f : 0.7f));
        b[i] = hp.process (m.next() * 0.7f + n.next() * 0.5f) * env;
    }
    return b;
}

Buf synthBass (const SoundDef& d, Noise&)
{
    const float f0 = M08::defaultFreq (d);
    const float dec = decayOr (d, 0.7f);
    Buf b = make (juce::jmin (4.0f, dec * 3.0f + 0.1f));
    float p1 = 0, p2 = 0;
    Biquad lp;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        p1 += f0 / (float) SR; p2 += f0 * 1.006f / (float) SR;
        const float saw = (std::fmod (p1, 1.0f) * 2.0f - 1.0f) + (std::fmod (p2, 1.0f) * 2.0f - 1.0f) * 0.8f
                        + std::sin (twoPi * p1 * 0.5f) * 0.6f;
        if ((i & 31) == 0) lp.set (Biquad::LP, 120.0f + (300.0f + d.tone * 2200.0f) * expEnv (t, 0.12f) + d.tone * 300.0f, 1.4f);
        const float env = (1.0f - std::exp (-t / 0.003f)) * expEnv (t, dec);
        b[i] = sat (lp.process (saw) * env, 0.25f + d.drive);
    }
    return b;
}

// --- Efeitos ---------------------------------------------------------------

Buf riser (const SoundDef&, Noise& n)
{
    const float len = 3.0f;
    Buf b = make (len);
    Biquad bp; float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        if ((i & 31) == 0) bp.set (Biquad::BP, sweep (t, len, 300.0f, 9000.0f), 2.0f);
        ph += sweep (t, len, 90.0f, 1500.0f) / (float) SR;
        const float x = t / len;
        b[i] = (bp.process (n.next()) * 1.8f + (std::fmod (ph, 1.0f) * 2.0f - 1.0f) * 0.25f) * x * x * (1.0f - std::pow (x, 40.0f));
    }
    return b;
}

Buf impact (const SoundDef&, Noise& n)
{
    Buf b = make (3.0f);
    Biquad lp; float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        if ((i & 31) == 0) lp.set (Biquad::LP, sweep (t, 0.9f, 9000.0f, 150.0f));
        ph += sweep (t, 1.2f, 70.0f, 32.0f) / (float) SR;
        b[i] = sat (std::sin (twoPi * ph) * expEnv (t, 1.1f) * 1.1f + lp.process (n.next()) * expEnv (t, 0.5f), 0.4f);
    }
    return b;
}

Buf laser (const SoundDef&, Noise&)
{
    Buf b = make (0.6f); float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        ph += sweep (t, 0.28f, 3200.0f, 140.0f) / (float) SR;
        b[i] = std::sin (twoPi * ph + 1.5f * std::sin (twoPi * ph * 2.0f)) * expEnv (t, 0.16f);
    }
    return b;
}

Buf downlifter (const SoundDef&, Noise& n)
{
    const float len = 2.5f;
    Buf b = make (len); Biquad bp;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        if ((i & 31) == 0) bp.set (Biquad::BP, sweep (t, len, 9000.0f, 180.0f), 1.6f);
        b[i] = bp.process (n.next()) * 1.8f * std::pow (1.0f - t / len, 1.5f) * (1.0f - std::exp (-t / 0.01f));
    }
    return b;
}

Buf subDrop (const SoundDef&, Noise&)
{
    Buf b = make (2.6f); float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        ph += sweep (t, 2.0f, 95.0f, 27.0f) / (float) SR;
        b[i] = sat (std::sin (twoPi * ph) * expEnv (t, 1.1f) * (1.0f - std::exp (-t / 0.004f)), 0.2f);
    }
    return b;
}

Buf zap (const SoundDef&, Noise&)
{
    Buf b = make (0.3f); float ph = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        ph += sweep (t, 0.09f, 1600.0f, 55.0f) / (float) SR;
        b[i] = (std::fmod (ph, 1.0f) < 0.5f ? 0.6f : -0.6f) * expEnv (t, 0.08f);
    }
    return b;
}

Buf siren (const SoundDef&, Noise&)
{
    const float len = 2.4f;
    Buf b = make (len); float ph = 0, lfo = 0;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        lfo += (3.0f + t * 2.5f) / (float) SR;
        ph += (650.0f + 320.0f * std::sin (twoPi * lfo)) / (float) SR;
        const float env = juce::jmin (1.0f, t / 0.03f) * juce::jmin (1.0f, (len - t) / 0.3f);
        b[i] = (std::sin (twoPi * ph) * 0.7f + (std::fmod (ph, 1.0f) < 0.5f ? 0.15f : -0.15f)) * env;
    }
    // eco simples
    const size_t d = (size_t) (0.18 * SR);
    for (size_t i = d; i < b.size(); ++i) b[i] += b[i - d] * 0.35f;
    return b;
}

Buf tapeStop (const SoundDef&, Noise&)
{
    const float len = 1.3f;
    Buf b = make (len); float p1 = 0, p2 = 0, p3 = 0;
    Biquad lp; lp.set (Biquad::LP, 2500.0f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float k = std::pow (juce::jmax (0.0f, 1.0f - t / len), 2.0f);
        p1 += 220.0f * k / (float) SR; p2 += 277.2f * k / (float) SR; p3 += 329.6f * k / (float) SR;
        const float s = (std::fmod (p1, 1.0f) + std::fmod (p2, 1.0f) + std::fmod (p3, 1.0f)) / 1.5f - 1.0f;
        b[i] = lp.process (s) * juce::jmin (1.0f, t / 0.005f) * (0.3f + 0.7f * k);
    }
    return b;
}

Buf whoosh (const SoundDef&, Noise& n)
{
    const float len = 1.5f;
    Buf b = make (len); Biquad bp;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float x = std::sin (juce::MathConstants<float>::pi * t / len);
        if ((i & 31) == 0) bp.set (Biquad::BP, 350.0f + 5200.0f * x * x, 1.3f);
        b[i] = bp.process (n.next()) * 2.0f * x * x;
    }
    return b;
}

Buf glitch (const SoundDef&, Noise& n)
{
    Buf b = make (0.8f);
    const int seg = (int) (0.03 * SR);
    float f = 800.0f, ph = 0; bool noiseSeg = false, on = true;
    for (size_t i = 0; i < b.size(); ++i)
    {
        if ((int) i % seg == 0)
        {
            f = 200.0f + n.r.nextFloat() * 3000.0f;
            noiseSeg = n.r.nextFloat() < 0.35f;
            on = n.r.nextFloat() < 0.75f;
        }
        ph += f / (float) SR;
        const float s = noiseSeg ? n.next() * 0.6f : (std::fmod (ph, 1.0f) < 0.5f ? 0.5f : -0.5f);
        b[i] = on ? s : 0.0f;
    }
    return b;
}

Buf horn (const SoundDef&, Noise&)
{
    Buf b = make (1.6f);
    const float notes[3] { 466.2f, 587.3f, 698.5f };
    float ph[3] {};
    const float segs[4][2] { { 0.0f, 0.34f }, { 0.40f, 0.50f }, { 0.55f, 0.65f }, { 0.70f, 1.45f } };
    Biquad lp; lp.set (Biquad::LP, 3200.0f, 1.2f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float vib = 1.0f + 0.006f * std::sin (twoPi * 6.0f * t);
        float s = 0;
        for (int k = 0; k < 3; ++k)
        {
            ph[k] += notes[k] * vib / (float) SR;
            s += std::fmod (ph[k], 1.0f) * 2.0f - 1.0f;
        }
        float env = 0;
        for (auto& sg : segs)
            if (t >= sg[0] && t < sg[1])
                env = juce::jmin (1.0f, (t - sg[0]) / 0.012f) * juce::jmin (1.0f, (sg[1] - t) / 0.02f);
        b[i] = sat (lp.process (s / 3.0f) * env, 0.3f);
    }
    return b;
}

Buf bell (const SoundDef&, Noise&)
{
    Buf b = make (2.5f);
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float mod = std::sin (twoPi * 880.0f * 3.5f * t) * 4.0f * expEnv (t, 0.35f);
        b[i] = std::sin (twoPi * 880.0f * t + mod) * expEnv (t, 0.9f);
    }
    return b;
}

Buf noiseHit (const SoundDef&, Noise& n)
{
    Buf b = make (1.0f); Biquad lp;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        if ((i & 31) == 0) lp.set (Biquad::LP, sweep (t, 0.5f, 14000.0f, 900.0f));
        b[i] = lp.process (n.next()) * expEnv (t, 0.22f);
    }
    return b;
}

Buf scratch (const SoundDef&, Noise& n)
{
    // fonte "vocal" + leitura com velocidade variando (movimento do disco)
    Buf src = make (1.0f);
    Biquad f1, f2; f1.set (Biquad::BP, 700.0f, 3.0f); f2.set (Biquad::BP, 1200.0f, 3.0f);
    float ph = 0;
    for (size_t i = 0; i < src.size(); ++i)
    {
        ph += 140.0f / (float) SR;
        const float exc = (std::fmod (ph, 1.0f) * 2.0f - 1.0f) + n.next() * 0.3f;
        src[i] = f1.process (exc) + f2.process (exc) * 0.7f;
    }
    Buf b = make (0.9f);
    double pos = 0.1 * SR;
    for (size_t i = 0; i < b.size(); ++i)
    {
        const float t = (float) i / (float) SR;
        const float speed = 2.2f * std::sin (twoPi * 2.3f * t);
        pos = juce::jlimit (0.0, (double) src.size() - 2, pos + speed);
        const size_t p = (size_t) pos;
        b[i] = src[p] * std::abs (speed) * 0.8f;
    }
    return b;
}

Buf reverseCrash (const SoundDef& d, Noise& n)
{
    SoundDef c = d; c.decay = 0.9f;
    Buf b = cymbal (c, n, false);
    b.resize ((size_t) (2.2 * SR), 0.0f);
    std::reverse (b.begin(), b.end());
    return b;
}

Buf boom (const SoundDef& d, Noise& n)
{
    SoundDef k = d; k.freq = 42.0f; k.decay = 0.9f; k.glide = 24.0f; k.glideTime = 0.08f; k.drive = 0.45f; k.punch = 0.8f;
    return kick (k, n);
}

// --- Processamento do kit (lo-fi / vinil) ----------------------------------

void applyKitColour (Buf& b, const KitDef& kit, Noise& n)
{
    if (kit.holdRate > 0)
    {
        const double step = SR / kit.holdRate;
        double acc = 0; float held = 0;
        for (auto& s : b)
        {
            if (acc <= 0) { held = s; acc += step; }
            acc -= 1.0; s = held;
        }
    }
    if (kit.crushBits > 0)
    {
        const float q = std::pow (2.0f, (float) kit.crushBits - 1);
        for (auto& s : b) s = std::round (s * q) / q;
    }
    if (kit.lowpass > 0)
    {
        Biquad lp; lp.set (Biquad::LP, kit.lowpass, 0.6f);
        for (auto& s : b) s = lp.process (s);
    }
    if (kit.vinyl > 0)
    {
        Biquad hp; hp.set (Biquad::HP, 2000.0f);
        for (size_t i = 0; i < b.size(); ++i)
        {
            float v = hp.process (n.next()) * 0.012f * kit.vinyl;
            if (n.r.nextFloat() < 0.00025f * kit.vinyl) v += n.next() * 0.25f * kit.vinyl;
            b[i] += v;
        }
    }
}

} // namespace

namespace M08
{

float defaultFreq (const SoundDef& d)
{
    if (d.freq > 0) return d.freq;
    switch (d.type)
    {
        case SType::Kick:      return 54.0f;
        case SType::Bass808:   return 49.0f;
        case SType::Snare:     return 190.0f;
        case SType::Rim:       return 820.0f;
        case SType::Tom:       return 110.0f;
        case SType::Conga:     return 230.0f;
        case SType::SynthBass: return 55.0f;
        default:               return 0.0f;
    }
}

int groupFor (SType t)
{
    switch (t)
    {
        case SType::Kick: case SType::Boom:                                        return GKick;
        case SType::Snare: case SType::Clap: case SType::Rim: case SType::Snap:     return GSnare;
        case SType::HatClosed: case SType::HatOpen: case SType::Shaker:
        case SType::Tambourine:                                                    return GHats;
        case SType::Bass808: case SType::SynthBass: case SType::SubDrop:           return GBass;
        case SType::Tom:                                                           return GToms;
        case SType::Crash: case SType::Ride: case SType::ReverseCrash:             return GCymbals;
        default:                                                                   return GPerc;
    }
}

int chokeFor (SType t)
{
    if (t == SType::HatClosed || t == SType::HatOpen) return 1;
    if (t == SType::Bass808 || t == SType::SynthBass) return 2;
    return 0;
}

juce::AudioBuffer<float> renderSound (const SoundDef& d, const KitDef& kit)
{
    Noise n (seedFor (d));
    Buf b;
    switch (d.type)
    {
        case SType::Kick:         b = kick (d, n); break;
        case SType::Bass808:      b = bass808 (d, n); break;
        case SType::Snare:        b = snare (d, n); break;
        case SType::Clap:         b = clap (d, n); break;
        case SType::HatClosed:    b = hat (d, n, false); break;
        case SType::HatOpen:      b = hat (d, n, true); break;
        case SType::Rim:          b = rim (d, n); break;
        case SType::Shaker:       b = shaker (d, n); break;
        case SType::Tom:          b = tom (d, n); break;
        case SType::Crash:        b = cymbal (d, n, false); break;
        case SType::Ride:         b = cymbal (d, n, true); break;
        case SType::Cowbell:      b = cowbell (d, n); break;
        case SType::Conga:        b = conga (d, n); break;
        case SType::Snap:         b = snap (d, n); break;
        case SType::Clave:        b = clave (d, n); break;
        case SType::Tambourine:   b = tambourine (d, n); break;
        case SType::SynthBass:    b = synthBass (d, n); break;
        case SType::Riser:        b = riser (d, n); break;
        case SType::Impact:       b = impact (d, n); break;
        case SType::Laser:        b = laser (d, n); break;
        case SType::Downlifter:   b = downlifter (d, n); break;
        case SType::SubDrop:      b = subDrop (d, n); break;
        case SType::Zap:          b = zap (d, n); break;
        case SType::ReverseCrash: b = reverseCrash (d, n); break;
        case SType::Siren:        b = siren (d, n); break;
        case SType::TapeStop:     b = tapeStop (d, n); break;
        case SType::Whoosh:       b = whoosh (d, n); break;
        case SType::Glitch:       b = glitch (d, n); break;
        case SType::Horn:         b = horn (d, n); break;
        case SType::Bell:         b = bell (d, n); break;
        case SType::NoiseHit:     b = noiseHit (d, n); break;
        case SType::Scratch:      b = scratch (d, n); break;
        case SType::Boom:         b = boom (d, n); break;
    }

    applyKitColour (b, kit, n);

    // normaliza e aplica fade final
    float peak = 0;
    for (auto s : b) peak = juce::jmax (peak, std::abs (s));
    const float g = peak > 0 ? 0.89f * d.gain / peak : 0.0f;
    const size_t fade = juce::jmin (b.size(), (size_t) (0.006 * SR));
    for (size_t i = 0; i < b.size(); ++i)
    {
        b[i] *= g;
        const size_t fromEnd = b.size() - 1 - i;
        if (fromEnd < fade) b[i] *= (float) fromEnd / (float) fade;
    }

    juce::AudioBuffer<float> out (1, (int) b.size());
    out.copyFrom (0, 0, b.data(), (int) b.size());
    return out;
}

// --- Os 9 kits -------------------------------------------------------------

static SoundDef S (SType t, const char* name, float freq = 0, float decay = 0, float tone = 0.5f, float punch = 0.5f,
                   float drive = 0, float glide = -1, float glideTime = 0, float noise = 0.5f, float gain = 1.0f)
{
    SoundDef d; d.type = t; d.name = name; d.freq = freq; d.decay = decay; d.tone = tone; d.punch = punch;
    d.drive = drive; d.glide = glide; d.glideTime = glideTime; d.noise = noise; d.gain = gain;
    return d;
}

const std::array<KitDef, numKits>& getKits()
{
    using T = SType;
    static const std::array<KitDef, numKits> kits = []
    {
        std::array<KitDef, numKits> k;

        // pad 1 = canto inferior esquerdo (padrao MPC)
        k[0].name = "RAP"; k[0].subtitle = "CLASSIC";
        k[0].pads = { S (T::Kick, "KICK", 55, 0.28f, 0.5f, 0.65f, 0.2f), S (T::Snare, "SNARE", 190, 0.17f, 0.6f, 0.5f, 0.1f),
                      S (T::Clap, "CLAP", 0, 0.16f), S (T::HatClosed, "HAT CL", 1, 0.04f, 0.6f, 0.5f, 0, -1, 0, 0.3f),
                      S (T::Bass808, "808", 49, 1.4f, 0.5f, 0.5f, 0.15f, 5), S (T::Kick, "KICK 2", 50, 0.42f, 0.4f, 0.3f, 0.3f),
                      S (T::Snare, "SNARE 2", 220, 0.12f, 0.8f, 0.6f, 0, -1, 0, 0.7f), S (T::HatOpen, "HAT OP", 1, 0.3f),
                      S (T::Rim, "RIM"), S (T::Snap, "SNAP"), S (T::Shaker, "SHAKER"), S (T::Conga, "PERC", 300),
                      S (T::Tom, "TOM LO", 90), S (T::Tom, "TOM HI", 140), S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[0].bass = S (T::Bass808, "808", 49, 1.6f, 0.5f, 0.5f, 0.15f, 5);

        k[1].name = "TRAP"; k[1].subtitle = "ATLANTA";
        k[1].pads = { S (T::Kick, "KICK", 52, 0.22f, 0.5f, 0.85f, 0.35f, 32, 0.03f), S (T::Snare, "SNARE", 230, 0.14f, 0.85f, 0.6f, 0.15f, -1, 0, 0.75f),
                      S (T::Clap, "CLAP", 0, 0.2f, 0.7f), S (T::HatClosed, "HAT CL", 1.05f, 0.03f, 0.9f, 0.5f, 0, -1, 0, 0.35f),
                      S (T::Bass808, "808 LONG", 46, 2.4f, 0.55f, 0.5f, 0.45f, 4), S (T::Bass808, "808 PUNCH", 49, 1.1f, 0.7f, 0.9f, 0.7f, 9, 0.04f),
                      S (T::Rim, "RIM", 900), S (T::HatOpen, "HAT OP", 1.05f, 0.25f, 0.8f),
                      S (T::Snap, "SNAP"), S (T::HatClosed, "HAT 2", 0.9f, 0.055f, 0.6f, 0.5f, 0, -1, 0, 0.2f),
                      S (T::Clave, "PERC", 2200), S (T::Shaker, "SHAKER", 0, 0.05f, 0.8f),
                      S (T::Tom, "TOM LO", 80, 0.5f, 0.5f, 0.5f, 0.2f, 8), S (T::Tom, "TOM HI", 120, 0.4f, 0.5f, 0.5f, 0.2f, 8),
                      S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[1].bass = S (T::Bass808, "808", 46, 2.4f, 0.55f, 0.5f, 0.45f, 4);

        k[2].name = "G-FUNK"; k[2].subtitle = "WEST COAST";
        k[2].pads = { S (T::Kick, "KICK", 58, 0.32f, 0.5f, 0.4f, 0.1f), S (T::Snare, "SNARE", 200, 0.22f, 0.55f, 0.5f, 0, -1, 0, 0.55f),
                      S (T::Clap, "CLAP", 0, 0.24f, 0.45f), S (T::HatClosed, "HAT CL", 1, 0.05f, 0.55f),
                      S (T::SynthBass, "BASS G", 55, 0.7f, 0.5f), S (T::Bass808, "808", 49, 1.8f, 0.4f, 0.5f, 0.05f, 3),
                      S (T::Snap, "SNAP", 0, 0.06f), S (T::HatOpen, "HAT OP", 1, 0.34f, 0.5f),
                      S (T::Shaker, "SHAKER"), S (T::Tambourine, "TAMB"), S (T::Cowbell, "COWBELL"), S (T::Rim, "RIM"),
                      S (T::Tom, "TOM LO", 95), S (T::Tom, "TOM HI", 145), S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[2].bass = S (T::SynthBass, "BASS", 55, 0.9f, 0.5f);

        k[3].name = "BOOMBAP"; k[3].subtitle = "DUSTY 90S";
        k[3].crushBits = 12; k[3].holdRate = 26040.0f; k[3].lowpass = 12000.0f; k[3].vinyl = 0.2f;
        k[3].pads = { S (T::Kick, "KICK", 57, 0.3f, 0.5f, 0.7f, 0.4f), S (T::Snare, "SNARE", 185, 0.24f, 0.45f, 0.6f, 0.3f, -1, 0, 0.7f),
                      S (T::Clap, "CLAP", 0, 0.2f, 0.4f), S (T::HatClosed, "HAT CL", 0.95f, 0.05f, 0.5f),
                      S (T::Bass808, "SUB", 49, 1.2f, 0.4f, 0.5f, 0.2f, 3), S (T::Kick, "KICK 2", 50, 0.45f, 0.5f, 0.5f, 0.3f),
                      S (T::Snare, "SNARE 2", 210, 0.2f, 0.5f, 0.5f, 0.2f, -1, 0, 0.8f), S (T::HatOpen, "HAT OP", 0.95f, 0.3f, 0.5f),
                      S (T::Rim, "RIM"), S (T::Shaker, "SHAKER"), S (T::Tambourine, "TAMB"), S (T::Conga, "CONGA"),
                      S (T::Tom, "TOM LO", 92), S (T::Tom, "TOM HI", 138), S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[3].bass = S (T::Bass808, "SUB", 49, 1.3f, 0.4f, 0.5f, 0.2f, 3);

        k[4].name = "FUNK"; k[4].subtitle = "BREAKS";
        k[4].pads = { S (T::Kick, "KICK", 62, 0.22f, 0.5f, 0.6f, 0.15f), S (T::Snare, "SNARE", 200, 0.16f, 0.7f, 0.6f, 0.1f, -1, 0, 0.5f),
                      S (T::Snare, "GHOST", 205, 0.09f, 0.6f, 0.3f, 0, -1, 0, 0.6f, 0.45f), S (T::HatClosed, "HAT CL", 1, 0.045f, 0.6f),
                      S (T::SynthBass, "BASS", 41, 0.5f, 0.7f), S (T::Kick, "KICK 2", 56, 0.3f, 0.5f, 0.4f),
                      S (T::Rim, "RIM"), S (T::HatOpen, "HAT OP", 1, 0.28f, 0.6f),
                      S (T::Conga, "CONGA HI", 310), S (T::Conga, "CONGA LO", 205, 0.22f), S (T::Cowbell, "COWBELL", 560), S (T::Tambourine, "TAMB"),
                      S (T::Tom, "TOM LO", 100), S (T::Tom, "TOM HI", 155), S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[4].bass = S (T::SynthBass, "BASS", 41, 0.5f, 0.7f);

        k[5].name = "RNB"; k[5].subtitle = "SMOOTH";
        k[5].pads = { S (T::Kick, "KICK", 50, 0.35f, 0.5f, 0.3f, 0.05f), S (T::Snare, "SNARE", 210, 0.15f, 0.5f, 0.4f, 0, -1, 0, 0.5f, 0.9f),
                      S (T::Clap, "CLAP", 0, 0.25f, 0.4f), S (T::HatClosed, "HAT CL", 1, 0.04f, 0.55f),
                      S (T::Bass808, "808", 43, 2.0f, 0.3f, 0.3f, 0.0f, 3), S (T::Rim, "RIM", 760),
                      S (T::Snap, "SNAP", 0, 0.05f, 0.4f), S (T::HatOpen, "HAT OP", 1, 0.3f, 0.5f),
                      S (T::Shaker, "SHAKER", 0, 0.07f, 0.4f), S (T::Clave, "CLAVE", 2100), S (T::Conga, "CONGA", 260), S (T::Tambourine, "TAMB"),
                      S (T::Tom, "TOM LO", 88), S (T::Tom, "TOM HI", 132), S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[5].bass = S (T::Bass808, "808", 43, 2.0f, 0.3f, 0.3f, 0.0f, 3);

        k[6].name = "DRILL"; k[6].subtitle = "UK / NY";
        k[6].pads = { S (T::Kick, "KICK", 55, 0.2f, 0.5f, 0.85f, 0.3f), S (T::Snare, "SNARE", 240, 0.13f, 0.9f, 0.6f, 0.2f, -1, 0, 0.8f),
                      S (T::Clap, "CLAP", 0, 0.17f, 0.7f), S (T::HatClosed, "HAT CL", 1.1f, 0.028f, 0.95f),
                      S (T::Bass808, "808 SLIDE", 41, 2.0f, 0.6f, 0.5f, 0.5f, 12, 0.25f), S (T::Bass808, "808", 41, 2.2f, 0.6f, 0.6f, 0.5f, 4),
                      S (T::Rim, "RIM", 950), S (T::HatOpen, "HAT OP", 1.1f, 0.22f, 0.85f),
                      S (T::Snap, "SNAP", 0, 0.05f, 0.7f), S (T::HatClosed, "HAT 2", 0.92f, 0.04f, 0.7f),
                      S (T::Clave, "PERC", 1900), S (T::Shaker, "SHAKER", 0, 0.05f, 0.8f),
                      S (T::Tom, "TOM LO", 78, 0.5f, 0.5f, 0.5f, 0.3f, 10), S (T::Tom, "TOM HI", 118, 0.4f, 0.5f, 0.5f, 0.3f, 10),
                      S (T::Crash, "CRASH"), S (T::Ride, "RIDE") };
        k[6].bass = S (T::Bass808, "808", 41, 2.2f, 0.6f, 0.6f, 0.5f, 4);

        k[7].name = "LO-FI"; k[7].subtitle = "TAPE";
        k[7].crushBits = 10; k[7].holdRate = 22050.0f; k[7].lowpass = 6500.0f; k[7].vinyl = 0.7f;
        k[7].pads = { S (T::Kick, "KICK", 52, 0.3f, 0.5f, 0.3f, 0.2f), S (T::Snare, "SNARE", 190, 0.2f, 0.35f, 0.4f, 0.2f, -1, 0, 0.6f),
                      S (T::Rim, "RIM", 780), S (T::HatClosed, "HAT CL", 0.9f, 0.05f, 0.3f),
                      S (T::Bass808, "808", 46, 1.4f, 0.2f, 0.3f, 0.1f, 3), S (T::Kick, "KICK 2", 48, 0.4f, 0.5f, 0.2f, 0.3f),
                      S (T::Snap, "SNAP", 0, 0.06f, 0.3f), S (T::HatOpen, "HAT OP", 0.9f, 0.3f, 0.3f),
                      S (T::Shaker, "SHAKER", 0, 0.07f, 0.3f), S (T::Clap, "CLAP", 0, 0.22f, 0.3f), S (T::Tambourine, "TAMB"), S (T::Conga, "CONGA", 240),
                      S (T::Tom, "TOM LO", 90), S (T::Tom, "TOM HI", 135), S (T::Crash, "CRASH", 0, 1.2f, 0.2f), S (T::Ride, "RIDE", 0, 1.0f, 0.2f) };
        k[7].bass = S (T::Bass808, "808", 46, 1.4f, 0.2f, 0.3f, 0.1f, 3);

        k[8].name = "EFEITOS"; k[8].subtitle = "FX";
        k[8].pads = { S (T::Impact, "IMPACT"), S (T::SubDrop, "SUB DROP"), S (T::Riser, "RISER"), S (T::Downlifter, "DOWNLIFT"),
                      S (T::Laser, "LASER"), S (T::Zap, "ZAP"), S (T::Siren, "SIRENE"), S (T::Horn, "AIR HORN"),
                      S (T::Whoosh, "WHOOSH"), S (T::ReverseCrash, "REV CRASH"), S (T::TapeStop, "TAPE STOP"), S (T::Glitch, "GLITCH"),
                      S (T::Scratch, "SCRATCH"), S (T::Bell, "BELL"), S (T::NoiseHit, "NOISE HIT"), S (T::Boom, "BOOM") };
        k[8].bass = S (T::Bass808, "808", 49, 1.8f, 0.5f, 0.5f, 0.3f, 5);

        return k;
    }();
    return kits;
}

} // namespace M08
