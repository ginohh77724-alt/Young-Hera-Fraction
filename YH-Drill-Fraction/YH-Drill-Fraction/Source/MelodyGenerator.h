#pragma once

#include "DeepHouseNeverRepeatEngine.h"

namespace yh
{
// Harmony, melody (call & response) and bass for one 4-bar progression.
class MelodyGenerator
{
public:
    // Chord layer + lead: question in bars 1-2, varied answer in bars 3-4.
    static void generateMelody(Snapshot& s, const StyleProfile& profile, const std::array<Chord, 4>& chords,
                               const MelodyModel* model, float trainedMix, float densityScale, juce::Random& rng);

    // Bass that follows the chord roots and the kick pattern already in the snapshot.
    static void generateBass(Snapshot& s, const StyleProfile& profile, const std::array<Chord, 4>& chords,
                             juce::Random& rng);
};
} // namespace yh
