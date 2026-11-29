#pragma once

#include "MusicTheoryEngine.h"
#include "SamplerCore.h"
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <unordered_map>

namespace yh
{
// Learned melody style: interval transitions (scale degrees, Markov order 1 and 2),
// 16-step onset grid, density and range. Intervals are clamped to -7..+7 (symbol = interval + 7).
struct MelodyModel
{
    bool valid = false;
    int files = 0, notes = 0;
    float onset[16] {};                          // normalised so the busiest step = 1
    float density = 0.0f;                        // notes per bar
    int lowDeg = -2, highDeg = 9, medianDeg = 2; // relative to the tonic octave of each file
    float t0[15] {};                             // first-interval counts
    float m1[15][15] {};                         // order 1 counts
    std::unordered_map<int, std::array<float, 15>> m2;   // order 2 counts, key = prev2 * 15 + prev1
};

// Learned drum style (per lane: kick, clap/snare, closed hat, open hat, perc)
struct DrumModel
{
    bool valid = false;
    int files = 0, hits = 0;
    float lane[kDrumLanes][16] {};               // probability of a hit per 16th
    float vel[kDrumLanes] {};                    // mean velocity (0 = lane unused)
    float density[kDrumLanes] {};                // hits per bar
    std::map<int, int> noteHistogram;            // raw MIDI note -> count
};

// Reads .mid files with juce::MidiFile and stores the learned models as small JSON files
// in %APPDATA%/YH - Drill Fraction/models. All work happens off the audio thread.
class MidiStyleTrainer
{
public:
    using Done = std::function<void(bool ok, const juce::String& message)>;

    MidiStyleTrainer();
    ~MidiStyleTrainer();

    void trainMelodyAsync(int subgenre, const juce::File& folder, Done done);
    void trainDrumsAsync(int subgenre, const juce::File& folder, Done done);

    // Message thread only (lazily loads the JSON from disk)
    std::shared_ptr<const MelodyModel> melody(int subgenre) const;
    std::shared_ptr<const DrumModel> drums(int subgenre) const;
    juce::String status(int subgenre) const;

    static juce::File modelFile(int subgenre, bool melody);

private:
    mutable std::array<std::shared_ptr<const MelodyModel>, kNumSubgenres> melodyModels;
    mutable std::array<std::shared_ptr<const DrumModel>, kNumSubgenres> drumModels;
    mutable std::array<bool, kNumSubgenres> melodyTried {}, drumsTried {};
    std::shared_ptr<std::atomic<bool>> alive;
};
} // namespace yh
