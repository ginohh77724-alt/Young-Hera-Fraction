#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace yh
{
class BusModule
{
public:
    virtual ~BusModule() = default;
    virtual void prepare(double sampleRate) = 0;
    virtual void process(float* l, float* r, int numSamples) = 0;
    std::atomic<bool> enabled { true };
};

//==============================================================================
// FUSION: harmonic saturation in three flavours + MIX (1-100), DRIVE, DENSITY
class FusionModule : public BusModule
{
public:
    enum Mode { Limpio = 0, Vintage = 1, Punch = 2 };

    void prepare(double sr) override
    {
        sampleRate = sr;
        mixSm.reset(sr, 0.03);
        driveSm.reset(sr, 0.03);
        mixSm.setCurrentAndTargetValue(0.35f);
        driveSm.setCurrentAndTargetValue(0.3f);
        fastA = 1.0f - std::exp(-1.0f / (0.001f * (float) sr));
        fastR = 1.0f - std::exp(-1.0f / (0.020f * (float) sr));
        slowA = 1.0f - std::exp(-1.0f / (0.020f * (float) sr));
        slowR = 1.0f - std::exp(-1.0f / (0.120f * (float) sr));
        lpCoef = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 12000.0f / (float) sr);
        for (int c = 0; c < 2; ++c) lp[c] = fast[c] = slow[c] = dcX[c] = dcY[c] = 0.0f;
    }

    void setParams(int newMode, float mix01, float drive01, float density01)
    {
        mode = newMode;
        mixSm.setTargetValue(mix01);
        driveSm.setTargetValue(drive01);
        density = density01;
    }

    void process(float* l, float* r, int n) override
    {
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float mix = mixSm.getNextValue();
            const float pre = 1.0f + driveSm.getNextValue() * 5.0f;
            const float norm = 1.0f / (1.0f + 0.35f * (pre - 1.0f));

            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i];
                float wet = 0.0f;

                switch (mode)
                {
                    case Limpio:
                    {
                        const float y = std::tanh(x * pre);
                        wet = (y + density * 0.2f * y * y) * norm;          // a touch of 2nd harmonic
                        break;
                    }
                    case Vintage:
                    {
                        const float bias = 0.12f * density;                  // asymmetry = even harmonics
                        const float y = std::tanh(x * pre + bias) - std::tanh(bias);
                        lp[c] += lpCoef * (y - lp[c]);                       // gentle top-end roll-off
                        wet = lp[c] * norm;
                        break;
                    }
                    default:
                    {
                        const float a = std::fabs(x);
                        fast[c] += (a > fast[c] ? fastA : fastR) * (a - fast[c]);
                        slow[c] += (a > slow[c] ? slowA : slowR) * (a - slow[c]);
                        const float boost = 1.0f + density * juce::jlimit(0.0f, 1.5f, (fast[c] - slow[c]) * 6.0f);
                        wet = std::tanh(x * boost * pre) * norm;
                        break;
                    }
                }

                const float dc = wet - dcX[c] + 0.995f * dcY[c];             // DC blocker
                dcX[c] = wet;
                dcY[c] = dc;
                ch[c][i] = x + mix * (dc - x);
            }
        }
    }

private:
    double sampleRate = 44100.0;
    int mode = 0;
    float density = 0.4f;
    float fastA = 0.1f, fastR = 0.01f, slowA = 0.01f, slowR = 0.001f, lpCoef = 0.5f;
    float lp[2] {}, fast[2] {}, slow[2] {}, dcX[2] {}, dcY[2] {};
    juce::SmoothedValue<float> mixSm, driveSm;
};

//==============================================================================
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] {}, z2[2] {};

    float process(int ch, float x)
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

    void set(double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = (float) (nb0 / na0); b1 = (float) (nb1 / na0); b2 = (float) (nb2 / na0);
        a1 = (float) (na1 / na0); a2 = (float) (na2 / na0);
    }

    static void trig(double sr, double f, double& cosw, double& sinw)
    {
        const double w0 = juce::MathConstants<double>::twoPi * juce::jlimit(10.0, sr * 0.45, f) / sr;
        cosw = std::cos(w0);
        sinw = std::sin(w0);
    }

    void setPeak(double sr, double f, double q, double gainDb)
    {
        double c, s; trig(sr, f, c, s);
        const double A = std::pow(10.0, gainDb / 40.0), alpha = s / (2.0 * q);
        set(1 + alpha * A, -2 * c, 1 - alpha * A, 1 + alpha / A, -2 * c, 1 - alpha / A);
    }

    void setLowShelf(double sr, double f, double gainDb)
    {
        double c, s; trig(sr, f, c, s);
        const double A = std::pow(10.0, gainDb / 40.0), alpha = s / 2.0 * std::sqrt(2.0), t = 2.0 * std::sqrt(A) * alpha;
        set(A * ((A + 1) - (A - 1) * c + t), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - t),
            (A + 1) + (A - 1) * c + t, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - t);
    }

    void setHighShelf(double sr, double f, double gainDb)
    {
        double c, s; trig(sr, f, c, s);
        const double A = std::pow(10.0, gainDb / 40.0), alpha = s / 2.0 * std::sqrt(2.0), t = 2.0 * std::sqrt(A) * alpha;
        set(A * ((A + 1) + (A - 1) * c + t), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - t),
            (A + 1) - (A - 1) * c + t, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - t);
    }
};

// SSL-style 4-band EQ: LF shelf, LMF bell, HMF bell, HF shelf
class SslEqModule : public BusModule
{
public:
    void prepare(double sr) override
    {
        sampleRate = sr;
        cache[0] = -1.0e9f;   // force coefficient refresh
        lf = lmf = hmf = hf = Biquad();
    }

    void setParams(float lfG, float lfF, float lmG, float lmF, float hmG, float hmF, float hfG, float hfF)
    {
        const float v[8] = { lfG, lfF, lmG, lmF, hmG, hmF, hfG, hfF };
        if (std::equal(v, v + 8, cache)) return;
        std::copy(v, v + 8, cache);
        lf.setLowShelf(sampleRate, lfF, lfG);
        lmf.setPeak(sampleRate, lmF, 0.9, lmG);
        hmf.setPeak(sampleRate, hmF, 0.9, hmG);
        hf.setHighShelf(sampleRate, hfF, hfG);
    }

    void process(float* l, float* r, int n) override
    {
        float* ch[2] = { l, r };
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 2; ++c)
            {
                float y = ch[c][i];
                y = lf.process(c, y);
                y = lmf.process(c, y);
                y = hmf.process(c, y);
                ch[c][i] = hf.process(c, y);
            }
    }

private:
    double sampleRate = 44100.0;
    float cache[8] { -1.0e9f };
    Biquad lf, lmf, hmf, hf;
};

//==============================================================================
// SSL-style stereo-linked bus compressor with a soft knee and a gain-reduction meter
class SslBusCompressorModule : public BusModule
{
public:
    std::atomic<float> grDb { 0.0f };

    void prepare(double sr) override
    {
        sampleRate = sr;
        hpCoef = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 60.0f / (float) sr);
        hpL = hpR = 0.0f;
        gr = 0.0f;
        setParams(-12.0f, 4.0f, 3.0f, 300.0f, 0.0f);
    }

    void setParams(float thresholdDb, float ratio, float attackMs, float releaseMs, float makeupDb)
    {
        threshold = thresholdDb;
        slope = 1.0f - 1.0f / juce::jmax(1.0f, ratio);
        attackCoef = std::exp(-1.0f / (0.001f * attackMs * (float) sampleRate));
        releaseCoef = std::exp(-1.0f / (0.001f * releaseMs * (float) sampleRate));
        makeup = juce::Decibels::decibelsToGain(makeupDb);
    }

    void process(float* l, float* r, int n) override
    {
        constexpr float knee = 6.0f;
        for (int i = 0; i < n; ++i)
        {
            hpL += hpCoef * (l[i] - hpL);
            hpR += hpCoef * (r[i] - hpR);
            const float det = juce::jmax(std::fabs(l[i] - hpL), std::fabs(r[i] - hpR));
            const float levelDb = 20.0f * std::log10(juce::jmax(det, 1.0e-6f));

            const float over = levelDb - threshold;
            float target = 0.0f;
            if (over > knee * 0.5f) target = slope * over;
            else if (over > -knee * 0.5f) target = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

            const float coef = target > gr ? attackCoef : releaseCoef;
            gr = coef * gr + (1.0f - coef) * target;

            const float g = juce::Decibels::decibelsToGain(-gr) * makeup;
            l[i] *= g;
            r[i] *= g;
        }
        grDb.store(gr);
    }

private:
    double sampleRate = 44100.0;
    float threshold = -12.0f, slope = 0.75f, attackCoef = 0.99f, releaseCoef = 0.999f, makeup = 1.0f;
    float hpCoef = 0.01f, hpL = 0.0f, hpR = 0.0f, gr = 0.0f;
};

//==============================================================================
// The three modules can be dragged into any order; the order is read lock-free.
class DraggableBusChain
{
public:
    enum { Fusion = 0, Eq = 1, Comp = 2 };

    FusionModule fusion;
    SslEqModule eq;
    SslBusCompressorModule comp;

    void prepare(double sr) { fusion.prepare(sr); eq.prepare(sr); comp.prepare(sr); }

    void setOrder(const std::array<int, 3>& o)
    {
        const bool valid = (o[0] != o[1] && o[1] != o[2] && o[0] != o[2])
                           && std::all_of(o.begin(), o.end(), [](int v) { return v >= 0 && v <= 2; });
        const std::array<int, 3> use = valid ? o : std::array<int, 3> { 0, 1, 2 };
        packed.store((uint32_t) (use[0] | (use[1] << 4) | (use[2] << 8)));
    }

    std::array<int, 3> getOrder() const
    {
        const uint32_t p = packed.load();
        return { (int) (p & 0xF), (int) ((p >> 4) & 0xF), (int) ((p >> 8) & 0xF) };
    }

    void process(float* l, float* r, int n)
    {
        BusModule* mods[3] = { &fusion, &eq, &comp };
        const auto order = getOrder();
        for (int slot = 0; slot < 3; ++slot)
        {
            auto* m = mods[order[(size_t) slot]];
            if (m->enabled.load()) m->process(l, r, n);
            else if (m == &comp) comp.grDb.store(0.0f);
        }
    }

private:
    std::atomic<uint32_t> packed { 0u | (1u << 4) | (2u << 8) };
};
} // namespace yh
