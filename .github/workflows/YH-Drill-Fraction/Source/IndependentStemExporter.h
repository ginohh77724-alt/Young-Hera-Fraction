#pragma once

#include "DeepHouseNeverRepeatEngine.h"
#include "SamplerCore.h"

namespace yh
{
// Renders one stem (Drums, Bass or Melody) of the current 2-bar loop, dry, loop-ready
// (the tail of the last notes wraps onto the start), and writes it as a 24-bit WAV.
class IndependentStemExporter
{
public:
    static juce::AudioBuffer<float> render(Stem stem, const Snapshot& snap, const SoundBank* bank,
                                           double bpm, float swing01, double sampleRate);

    static bool writeWav(const juce::AudioBuffer<float>& buffer, double sampleRate, const juce::File& file);

    // Writes into the temp folder, used for DRAG TO PATTERN.
    static juce::File exportToTemp(const juce::AudioBuffer<float>& buffer, double sampleRate,
                                   Stem stem, int bpm, uint32_t serial);

    static juce::String stemName(Stem s);
};
} // namespace yh
