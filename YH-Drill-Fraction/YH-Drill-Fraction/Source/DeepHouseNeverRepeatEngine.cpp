#include "DeepHouseNeverRepeatEngine.h"
#include "DrumGenerator.h"
#include "MelodyGenerator.h"
#include <cstring>

namespace yh
{
namespace
{
    uint64_t fnv(const void* data, size_t bytes, uint64_t h = 1469598103934665603ull)
    {
        auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < bytes; ++i) { h ^= p[i]; h *= 1099511628211ull; }
        return h;
    }

    // "Structural" hashes: where things happen, not how loud, so the same rhythm / notes = a repeat.
    uint64_t hashDrums(const Snapshot& s)
    {
        uint64_t h = fnv(&s.subgenre, sizeof(int));
        for (int l = 0; l < kDrumLanes; ++l)
            for (int st = 0; st < kSteps; ++st)
            {
                const uint8_t hit = s.drumVel[l][st] > 0 ? 1 : 0;
                h = fnv(&hit, 1, h);
            }
        return h;
    }

    uint64_t hashNotes(const NoteEvent* ev, int n, const Snapshot& s)
    {
        uint64_t h = fnv(&s.keyPitchClass, sizeof(int));
        h = fnv(&s.scaleType, sizeof(int), h);
        h = fnv(&s.subgenre, sizeof(int), h);
        for (int i = 0; i < n; ++i)
        {
            const uint16_t v = (uint16_t) ((ev[i].step << 8) | ev[i].note);
            h = fnv(&v, sizeof(v), h);
        }
        return h;
    }
}

DeepHouseNeverRepeatEngine::DeepHouseNeverRepeatEngine()
{
    rng.setSeed(juce::Time::currentTimeMillis() ^ juce::Time::getHighResolutionTicks());
    drumHistory.reserve(4096);
    bassHistory.reserve(4096);
    melodyHistory.reserve(4096);
}

Snapshot DeepHouseNeverRepeatEngine::generate(const SoundCounts& counts, const GenerateRequest& req)
{
    const auto& profile = getProfile(req.subgenre);

    Snapshot s;
    s.valid = true;
    s.serial = ++serialCounter;
    s.subgenre = juce::jlimit(0, kNumSubgenres - 1, req.subgenre);

    // Key and scale: chosen by the user or picked by the style
    s.keyPitchClass = req.keyChoice > 0 ? juce::jlimit(0, 11, req.keyChoice - 1) : rng.nextInt(12);
    if (req.scaleChoice > 0)
        s.scaleType = juce::jlimit(0, kNumScales - 1, req.scaleChoice - 1);
    else
    {
        std::vector<float> w;
        for (auto& sc : profile.scales) w.push_back(sc.second);
        const int k = pickWeighted(w.data(), (int) w.size(), rng);
        s.scaleType = (int) profile.scales[(size_t) juce::jmax(0, k)].first;
    }
    const auto scale = (ScaleType) s.scaleType;

    // 4-bar chord progression of the style
    const auto& prog = profile.progressions[(size_t) rng.nextInt((int) profile.progressions.size())];
    std::array<Chord, 4> chords;
    for (size_t i = 0; i < 4; ++i) chords[i] = buildChord(prog[i], scale);

    const float mix = juce::jlimit(0.0f, 1.0f, req.trainedMix);
    const DrumModel* dm = req.drumModel.get();
    const MelodyModel* mm = req.melodyModel.get();

    // Drums first: bass and melody follow their energy
    float energy = 1.0f;
    for (int attempt = 0;; ++attempt)
    {
        DrumGenerator::generate(s, profile, dm, mix, rng);
        if (attempt > 2000) s.drumVel[4][attempt % kSteps] ^= 40;   // last-resort escape hatch
        if (drumHistory.insert(hashDrums(s)).second) break;
    }
    {
        int hits = 0;
        for (int l = 0; l < kDrumLanes; ++l) for (int st = 0; st < kSteps; ++st) if (s.drumVel[l][st] > 0) ++hits;
        energy = juce::jlimit(0.75f, 1.2f, ((float) hits / (float) kBars) / 30.0f);
    }

    for (int attempt = 0;; ++attempt)
    {
        MelodyGenerator::generateBass(s, profile, chords, rng);
        if (attempt > 2000 && s.numBass > 0) s.bass[0].note = (uint8_t) juce::jlimit(24, 47, s.bass[0].note + 1);
        if (bassHistory.insert(hashNotes(s.bass, s.numBass, s)).second) break;
    }

    for (int attempt = 0;; ++attempt)
    {
        MelodyGenerator::generateMelody(s, profile, chords, mm, mix, energy, rng);
        if (attempt > 2000 && s.numMelody > 0) s.melody[0].note = (uint8_t) juce::jlimit(60, 95, s.melody[0].note + 1);
        if (melodyHistory.insert(hashNotes(s.melody, s.numMelody, s)).second) break;
    }

    // Sounds: rotate through the whole folder, never the same sample twice in a row
    for (int l = 0; l < kDrumLanes; ++l) s.drumSample[l] = drumBags[l].next(counts.drum[l], rng);
    s.bassSample = bassBag.next(counts.bass, rng);
    s.melodySample = melodyBag.next(counts.melody, rng);
    return s;
}

void DeepHouseNeverRepeatEngine::publish(const Snapshot& s)
{
    {
        juce::SpinLock::ScopedLockType sl(lock);
        pending = s;
    }
    version.fetch_add(1, std::memory_order_release);
}

bool DeepHouseNeverRepeatEngine::fetchIfNew(uint32_t& localVersion, Snapshot& out)
{
    if (version.load(std::memory_order_acquire) == localVersion) return false;
    juce::SpinLock::ScopedTryLockType sl(lock);
    if (!sl.isLocked()) return false;
    out = pending;
    localVersion = version.load(std::memory_order_acquire);
    return true;
}

Snapshot DeepHouseNeverRepeatEngine::current() const
{
    juce::SpinLock::ScopedLockType sl(lock);
    return pending;
}
} // namespace yh
