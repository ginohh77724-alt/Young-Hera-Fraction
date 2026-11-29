#pragma once

#include "DeepHouseNeverRepeatEngine.h"
#include "SamplerCore.h"

namespace yh
{
struct BankPtrs
{
    const SoundBank* drums = nullptr;
    const SoundBank* bass = nullptr;
    const SoundBank* melody = nullptr;
};

enum class NoteKind { Drum, Bass, Melody };

// Used by the real-time sequencer AND by the offline stem renderer, so what you
// see in the waveform / export is exactly what the plugin plays.
// Any player pointer may be null (offline rendering of a single stem).
template <typename Callback>
inline void triggerStep(const Snapshot& snap, int step, const BankPtrs& banks,
                        SamplePlayer* drums, SamplePlayer* bass, SamplePlayer* melody,
                        double samplesPerStep, float swing01, int baseDelay, Callback&& onNote)
{
    const int swingDelay = (step & 1) ? (int) (swing01 * 0.40 * samplesPerStep) : 0;

    if (drums != nullptr && banks.drums != nullptr)
    {
        for (int lane = 0; lane < kDrumLanes; ++lane)
        {
            const int v = snap.drumVel[lane][step];
            if (v == 0) continue;
            const Sample* smp = banks.drums->get(lane, snap.drumSample[lane]);
            if (smp == nullptr) continue;
            const int micro = (int) (snap.drumMicro[lane][step] / 255.0 * 0.12 * samplesPerStep);
            const int delay = baseDelay + swingDelay + micro;
            drums->trigger(smp, 1.0, velocityToGain(v), delay, -1, (lane == 2 || lane == 3) ? 1 : -1);
            onNote(NoteKind::Drum, lane, v, delay, 0);
        }
    }

    if (bass != nullptr && banks.bass != nullptr)
    {
        if (const Sample* smp = banks.bass->get(0, snap.bassSample))
            for (int i = 0; i < snap.numBass; ++i)
            {
                const auto& n = snap.bass[i];
                if (n.step != step) continue;
                const int len = (int) (n.length * samplesPerStep * 0.98);
                const int delay = baseDelay + swingDelay;
                bass->trigger(smp, std::pow(2.0, (n.note - smp->rootNote) / 12.0), velocityToGain(n.velocity),
                              delay, len, 100);
                onNote(NoteKind::Bass, n.note, n.velocity, delay, len);
            }
    }

    if (melody != nullptr && banks.melody != nullptr)
    {
        if (const Sample* smp = banks.melody->get(0, snap.melodySample))
            for (int i = 0; i < snap.numMelody; ++i)
            {
                const auto& n = snap.melody[i];
                if (n.step != step) continue;
                const int len = (int) (n.length * samplesPerStep * 0.98);
                const int delay = baseDelay + swingDelay;
                melody->trigger(smp, std::pow(2.0, (n.note - smp->rootNote) / 12.0), velocityToGain(n.velocity) * 0.7f,
                                delay, len, -1);
                onNote(NoteKind::Melody, n.note, n.velocity, delay, len);
            }
    }
}
} // namespace yh
