#include "DrumGenerator.h"
#include <cstring>

namespace yh
{
namespace
{
    void setHit(Snapshot& s, int lane, int step, int vel, int micro)
    {
        if (step < 0 || step >= kSteps) return;
        s.drumVel[lane][step] = (uint8_t) juce::jlimit(1, 127, vel);
        s.drumMicro[lane][step] = (uint8_t) juce::jlimit(0, 255, micro);
    }

    void clearRange(Snapshot& s, int lane, int from, int to)
    {
        for (int st = from; st < to && st < kSteps; ++st) { s.drumVel[lane][st] = 0; s.drumMicro[lane][st] = 0; }
    }

    // consecutive 16th hats with a crescendo (the grid has no finer subdivision)
    void roll(Snapshot& s, int bar, int start, int len, int velFrom, int velTo, juce::Random& rng)
    {
        for (int i = 0; i < len && start + i < 16; ++i)
        {
            const int v = velFrom + (velTo - velFrom) * i / juce::jmax(1, len - 1) + rng.nextInt(7) - 3;
            setHit(s, 2, bar * 16 + start + i, v, 0);
        }
    }

    void applySpecial(Snapshot& s, const StyleProfile& p, juce::Random& rng)
    {
        auto chance = [&rng](float x) { return rng.nextFloat() < x; };

        switch (p.drums.special)
        {
            case DrumSpecial::TechnoFill:        // tension every 4 bars: snare build in the last bar
            {
                const int from = chance(0.7f) ? 8 : 12;
                for (int st = from; st < 16; ++st)
                {
                    const int v = 56 + (st - from) * (60 / juce::jmax(1, 15 - from)) + rng.nextInt(7);
                    setHit(s, 1, 48 + st, v, 0);
                }
                clearRange(s, 3, 48 + 12, 64);
                break;
            }
            case DrumSpecial::TechHouseShift:    // changing hat/shaker accents and small variations every bar
            {
                static const int accentPool[] = { 1, 2, 3, 5, 6, 7, 9, 10, 11, 13, 14, 15 };
                for (int bar = 0; bar < kBars; ++bar)
                {
                    for (int k = 0; k < 3; ++k)
                    {
                        const int st = bar * 16 + accentPool[rng.nextInt(12)];
                        for (int lane : { 2, 4 })
                            if (s.drumVel[lane][st] > 0) s.drumVel[lane][st] = (uint8_t) juce::jmin(127, s.drumVel[lane][st] + 18);
                    }
                    const int drop = bar * 16 + accentPool[rng.nextInt(12)];
                    s.drumVel[2][drop] = 0;
                    const int add = bar * 16 + accentPool[rng.nextInt(12)];
                    if (s.drumVel[2][add] == 0) setHit(s, 2, add, 54 + rng.nextInt(12), rng.nextInt(30));
                }
                break;
            }
            case DrumSpecial::Afro332:           // 3-3-2 accents plus a polyrhythmic percussion layer
            {
                static const int poly[3][3] = { { 0, 5, 11 }, { 2, 8, 13 }, { 1, 7, 12 } };
                for (int bar = 0; bar < kBars; ++bar)
                {
                    for (int st : { 0, 6, 12 })
                        for (int lane : { 2, 4 })
                        {
                            auto& v = s.drumVel[lane][bar * 16 + st];
                            if (v > 0) v = (uint8_t) juce::jmin(127, v + 20);
                        }
                    const int* set = poly[rng.nextInt(3)];
                    for (int k = 0; k < 3; ++k)
                        if (chance(0.7f)) setHit(s, 4, bar * 16 + set[k], 62 + rng.nextInt(18), rng.nextInt(40));
                }
                break;
            }
            case DrumSpecial::UkgBroken:         // displaced 2-step snare
            {
                static const int pos[3] = { 11, 12, 13 };
                static const float w[3] = { 0.2f, 0.5f, 0.3f };
                for (int bar = 0; bar < kBars; ++bar)
                {
                    clearRange(s, 1, bar * 16 + 11, bar * 16 + 14);
                    const int k = pickWeighted(w, 3, rng);
                    setHit(s, 1, bar * 16 + pos[juce::jmax(0, k)], 92 + rng.nextInt(10), rng.nextInt(20));
                }
                break;
            }
            case DrumSpecial::DrillRolls:        // hat rolls and intentional silences
            {
                for (int bar = 0; bar < kBars; ++bar)
                {
                    if (bar > 0 && chance(0.25f)) clearRange(s, 2, bar * 16 + 8, bar * 16 + 16);   // strong silence
                    else if (chance(0.7f))
                    {
                        static const int starts[3] = { 6, 10, 14 };
                        const int st = starts[rng.nextInt(3)];
                        roll(s, bar, st, juce::jmin(2 + rng.nextInt(3), 16 - st), 56, 92, rng);
                    }
                }
                break;
            }
            case DrumSpecial::TrapRolls:         // controlled rolls, dark dynamics
            {
                for (int bar = 0; bar < kBars; ++bar)
                    if (chance(bar == kBars - 1 ? 0.8f : 0.5f))
                    {
                        const int len = chance(0.5f) ? 4 : 8;
                        const int st = 16 - len;
                        roll(s, bar, st, len, 48, 100, rng);
                    }
                break;
            }
            case DrumSpecial::Sparse:            // downtempo: some bars drop the hats and breathe
            {
                for (int bar = 1; bar < kBars; ++bar)
                    if (chance(0.3f)) clearRange(s, 2, bar * 16, bar * 16 + 16);
                break;
            }
            case DrumSpecial::None: break;
        }
    }
}

void DrumGenerator::generate(Snapshot& s, const StyleProfile& p, const DrumModel* model, float mix, juce::Random& rng)
{
    std::memset(s.drumVel, 0, sizeof(s.drumVel));
    std::memset(s.drumMicro, 0, sizeof(s.drumMicro));

    const bool useModel = model != nullptr && model->valid && mix > 0.001f;
    const float personality = 0.85f + rng.nextFloat() * 0.3f;     // overall "feel" of this pattern

    for (int bar = 0; bar < kBars; ++bar)
        for (int lane = 0; lane < kDrumLanes; ++lane)
        {
            const auto& L = p.drums.lane[lane];
            for (int st = 0; st < 16; ++st)
            {
                const float th = L.w[st];
                const float w = useModel ? th * (1.0f - mix) + model->lane[lane][st] * mix : th;
                if (w <= 0.001f) continue;

                const bool core = w >= 0.99f;
                if (!core && rng.nextFloat() >= w * (th < 0.99f ? personality : 1.0f)) continue;

                float vb = (float) L.velBase;
                if (useModel && model->vel[lane] > 0.0f) vb = vb * (1.0f - mix) + model->vel[lane] * mix;
                if (th < 0.99f) vb *= L.ghostScale;
                if (st % 4 == 2) vb += (float) L.offbeatAccent;

                const int v = (int) vb + rng.nextInt(2 * L.velSpread + 1) - L.velSpread;
                setHit(s, lane, bar * 16 + st, v, rng.nextInt(L.microMax + 1));
            }
        }

    applySpecial(s, p, rng);
}
} // namespace yh
