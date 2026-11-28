#pragma once

#include "SamplerCore.h"
#include <atomic>
#include <unordered_set>
#include <vector>

namespace yh
{
constexpr int kSteps = 32;               // 2 bars of 16th notes
constexpr int kMaxBassNotes = 32;
constexpr int kMaxMelodyNotes = 96;

struct NoteEvent
{
    uint8_t step = 0, length = 1, note = 36, velocity = 100;
};

// Plain data (no heap): copied to the audio thread under a try-lock.
struct Snapshot
{
    uint8_t drumVel[kDrumLanes][kSteps] {};     // 0 = no hit
    uint8_t drumMicro[kDrumLanes][kSteps] {};   // laid-back timing, 0..255
    NoteEvent bass[kMaxBassNotes] {};
    NoteEvent melody[kMaxMelodyNotes] {};
    int numBass = 0, numMelody = 0;
    int drumSample[kDrumLanes] {};
    int bassSample = 0, melodySample = 0;
    int keyPitchClass = 9;                      // 0 = C ... 11 = B
    bool dorian = false;
    uint32_t serial = 0;
    bool valid = false;
};

struct SoundCounts
{
    int drum[kDrumLanes] {};
    int bass = 0, melody = 0;
};

// Draws every sound once before repeating, and never starts a new cycle with the last one.
class ShuffleBag
{
public:
    int next(int count, juce::Random& rng)
    {
        if (count <= 1) return 0;
        if (count != lastCount) { lastCount = count; bag.clear(); }
        if (bag.empty())
        {
            for (int i = 0; i < count; ++i) bag.push_back(i);
            for (int i = count - 1; i > 0; --i) std::swap(bag[(size_t) i], bag[(size_t) rng.nextInt(i + 1)]);
            if (bag.back() == last) std::swap(bag.back(), bag.front());
        }
        last = bag.back();
        bag.pop_back();
        return last;
    }

private:
    std::vector<int> bag;
    int lastCount = -1, last = -1;
};

class DeepHouseNeverRepeatEngine
{
public:
    DeepHouseNeverRepeatEngine();

    // Message thread. Builds a brand-new, never-seen drum / bass / melody set.
    Snapshot generate(const SoundCounts& counts);

    // Message thread -> audio thread hand-over.
    void publish(const Snapshot& s);
    bool fetchIfNew(uint32_t& localVersion, Snapshot& out);   // audio thread, never blocks
    Snapshot current() const;                                   // message thread

    size_t patternsGenerated() const { return drumHistory.size(); }

private:
    void buildDrums(Snapshot& s);
    void buildBass(Snapshot& s, const int* degrees);
    void buildMelody(Snapshot& s, const int* degrees);

    juce::Random rng;
    std::unordered_set<uint64_t> drumHistory, bassHistory, melodyHistory;
    ShuffleBag drumBags[kDrumLanes], bassBag, melodyBag;
    uint32_t serialCounter = 0;

    mutable juce::SpinLock lock;
    Snapshot pending;
    std::atomic<uint32_t> version { 0 };
};
} // namespace yh
