#pragma once

#include "DeepHouseNeverRepeatEngine.h"

namespace yh
{
// Style-aware drum pattern generator (4 bars). Mixes the theoretical groove of the
// subgenre with the probabilities learned from the user's MIDI files (STYLE AI %).
class DrumGenerator
{
public:
    static void generate(Snapshot& s, const StyleProfile& profile, const DrumModel* model,
                         float trainedMix, juce::Random& rng);
};
} // namespace yh
