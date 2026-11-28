#include "DeepHouseNeverRepeatEngine.h"
#include <cstring>
#include <iterator>

namespace yh
{
namespace
{
    constexpr int kMinor[7]  = { 0, 2, 3, 5, 7, 8, 10 };
    constexpr int kDorian[7] = { 0, 2, 3, 5, 7, 9, 10 };

    uint64_t fnv(const void* data, size_t bytes, uint64_t h = 1469598103934665603ull)
    {
        auto* p = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < bytes; ++i) { h ^= p[i]; h *= 1099511628211ull; }
        return h;
    }

    // Hashes are "structural": only WHERE things happen (not velocity or micro-timing),
    // so two patterns with the same rhythm/notes count as a repeat.
    uint64_t hashDrums(const Snapshot& s)
    {
        uint64_t h = 1469598103934665603ull;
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

Snapshot DeepHouseNeverRepeatEngine::generate(const SoundCounts& counts)
{
    Snapshot s;
    s.valid = true;
    s.serial = ++serialCounter;

    // Shared tonal centre: A, C, D, F, G, E minor / dorian
    static const int keys[] = { 9, 0, 2, 5, 7, 4 };
    s.keyPitchClass = keys[rng.nextInt((int) std::size(keys))];
    s.dorian = rng.nextFloat() < 0.4f;

    // One chord (scale degree) per bar
    static const int progressions[][2] = { { 0, 0 }, { 0, 5 }, { 0, 3 }, { 0, 6 }, { 5, 6 }, { 3, 5 }, { 0, 2 }, { 2, 5 } };
    const int* prog = progressions[rng.nextInt((int) std::size(progressions))];
    const int degrees[2] = { prog[0], prog[1] };

    for (int attempt = 0;; ++attempt)
    {
        buildDrums(s);
        if (attempt > 2000) s.drumVel[4][attempt % kSteps] ^= 40;   // last-resort escape hatch
        if (drumHistory.insert(hashDrums(s)).second) break;
    }
    for (int attempt = 0;; ++attempt)
    {
        buildBass(s, degrees);
        if (attempt > 2000 && s.numBass > 0) s.bass[0].note = (uint8_t) juce::jlimit(0, 127, s.bass[0].note + 1);
        if (bassHistory.insert(hashNotes(s.bass, s.numBass, s)).second) break;
    }
    for (int attempt = 0;; ++attempt)
    {
        buildMelody(s, degrees);
        if (attempt > 2000 && s.numMelody > 0) s.melody[0].note = (uint8_t) juce::jlimit(0, 127, s.melody[0].note + 1);
        if (melodyHistory.insert(hashNotes(s.melody, s.numMelody, s)).second) break;
    }

    // Sounds: rotate through the whole folder, never the same sample twice in a row
    for (int l = 0; l < kDrumLanes; ++l) s.drumSample[l] = drumBags[l].next(counts.drum[l], rng);
    s.bassSample = bassBag.next(counts.bass, rng);
    s.melodySample = melodyBag.next(counts.melody, rng);
    return s;
}

void DeepHouseNeverRepeatEngine::buildDrums(Snapshot& s)
{
    std::memset(s.drumVel, 0, sizeof(s.drumVel));
    std::memset(s.drumMicro, 0, sizeof(s.drumMicro));

    auto chance = [this](float p) { return rng.nextFloat() < p; };
    auto vel = [this](int base, int spread) { return (uint8_t) juce::jlimit(1, 127, base + rng.nextInt(spread * 2 + 1) - spread); };
    auto micro = [this](int maxv) { return (uint8_t) rng.nextInt(maxv + 1); };

    const float hatDensity = 0.45f + rng.nextFloat() * 0.45f;
    const float percDensity = 0.10f + rng.nextFloat() * 0.30f;
    const bool offbeatOpen = chance(0.9f);

    for (int st = 0; st < kSteps; ++st)
    {
        const int b = st % 16;

        if (b % 4 == 0) s.drumVel[0][st] = vel(b == 0 ? 118 : 110, 5);                      // four on the floor

        if (b == 4 || b == 12) { s.drumVel[1][st] = vel(100, 8); s.drumMicro[1][st] = micro(30); }   // clap 2 & 4

        if (b % 4 == 2 && offbeatOpen && !chance(0.08f))                                     // open hat off-beat
        {
            s.drumVel[3][st] = vel(88, 10);
            s.drumMicro[3][st] = micro(20);
        }

        if (b % 2 == 1)
        {
            if (chance(hatDensity)) { s.drumVel[2][st] = vel(b % 4 == 3 ? 72 : 54, 9); s.drumMicro[2][st] = micro(60); }
        }
        else if (b % 4 == 2)
        {
            if (s.drumVel[3][st] == 0 && chance(0.6f)) { s.drumVel[2][st] = vel(64, 8); s.drumMicro[2][st] = micro(40); }
        }
        else if (chance(0.12f))
        {
            s.drumVel[2][st] = vel(40, 6);
        }

        if (b % 4 != 0 && chance(percDensity)) { s.drumVel[4][st] = vel(52, 14); s.drumMicro[4][st] = micro(90); }
    }

    if (chance(0.30f)) s.drumVel[0][chance(0.5f) ? 15 : 31] = vel(58, 8);               // ghost kick pick-up

    if (chance(0.30f))                                                                   // ghost clap
    {
        static const int ghost[] = { 7, 10, 23, 26 };
        const int g = ghost[rng.nextInt(4)];
        s.drumVel[1][g] = vel(46, 6);
        s.drumMicro[1][g] = micro(40);
    }

    if (chance(0.30f)) { s.drumVel[1][29] = vel(66, 8); s.drumVel[1][31] = vel(84, 8); } // small fill at the end
}

void DeepHouseNeverRepeatEngine::buildBass(Snapshot& s, const int* degrees)
{
    const int* scale = s.dorian ? kDorian : kMinor;
    int root = s.keyPitchClass + 24;
    while (root < 28) root += 12;
    while (root > 39) root -= 12;

    auto chance = [this](float p) { return rng.nextFloat() < p; };
    s.numBass = 0;
    std::memset(s.bass, 0, sizeof(s.bass));

    static const int offbeat[]  = { 2, 6, 10, 14 };
    static const int syncop[]   = { 2, 3, 6, 7, 10, 11, 14, 15 };
    static const int rolling[]  = { 2, 3, 5, 6, 9, 10, 11, 13, 14 };
    static const int passing[]  = { 0, 0, 0, 0, 7, 12, 10, 0 };

    const int style = rng.nextInt(3);

    for (int bar = 0; bar < 2; ++bar)
    {
        const int chordRoot = root + scale[degrees[bar] % 7];
        const int* cand = style == 0 ? offbeat : (style == 1 ? syncop : rolling);
        const int nCand = style == 0 ? 4 : (style == 1 ? 8 : 9);
        const float p = style == 0 ? 0.95f : (style == 1 ? 0.55f : 0.60f);

        int added = 0;
        for (int i = 0; i < nCand; ++i)
        {
            if (!chance(p)) continue;
            int note = chordRoot + (chance(0.25f) ? passing[rng.nextInt(8)] : 0);
            while (note > 46) note -= 12;
            if (s.numBass < kMaxBassNotes)
            {
                s.bass[s.numBass++] = NoteEvent { (uint8_t) (bar * 16 + cand[i]), (uint8_t) (1 + rng.nextInt(3)),
                                                  (uint8_t) note, (uint8_t) (90 + rng.nextInt(25)) };
                ++added;
            }
        }
        if (added == 0 && s.numBass + 2 <= kMaxBassNotes)
        {
            s.bass[s.numBass++] = NoteEvent { (uint8_t) (bar * 16 + 2), 2, (uint8_t) chordRoot, 100 };
            s.bass[s.numBass++] = NoteEvent { (uint8_t) (bar * 16 + 10), 2, (uint8_t) chordRoot, 100 };
        }
    }
}

void DeepHouseNeverRepeatEngine::buildMelody(Snapshot& s, const int* degrees)
{
    const int* scale = s.dorian ? kDorian : kMinor;
    const int root = 60 + s.keyPitchClass;

    auto chance = [this](float p) { return rng.nextFloat() < p; };
    auto add = [&s](int step, int len, int note, int vel)
    {
        if (s.numMelody < kMaxMelodyNotes && step >= 0 && step < kSteps && note >= 0 && note <= 127)
            s.melody[s.numMelody++] = NoteEvent { (uint8_t) step, (uint8_t) len, (uint8_t) note, (uint8_t) vel };
    };

    s.numMelody = 0;
    std::memset(s.melody, 0, sizeof(s.melody));

    static const int stabSteps[] = { 0, 3, 6, 8, 10, 11, 14 };
    static const int motifPick[] = { 0, 2, 4, 2, 4, 6, 1 };
    const bool seventh = chance(0.6f);

    for (int bar = 0; bar < 2; ++bar)
    {
        const int d = degrees[bar] % 7;
        auto chordTone = [&](int k)
        {
            const int idx = d + k;
            int n = root + scale[idx % 7] + 12 * (idx / 7);
            while (n > 82) n -= 12;
            return n;
        };
        const int tones[4] = { chordTone(0), chordTone(2), chordTone(4), chordTone(6) };
        const int nTones = seventh ? 4 : 3;

        bool used[7] = {};
        const int nStabs = 2 + rng.nextInt(3);
        for (int k = 0; k < nStabs; ++k)
        {
            int idx = rng.nextInt(7);
            for (int tries = 0; used[idx] && tries < 7; ++tries) idx = (idx + 1) % 7;
            used[idx] = true;
            const int step = bar * 16 + stabSteps[idx];
            const int len = 2 + rng.nextInt(5);
            for (int t = 0; t < nTones; ++t) add(step, len, tones[t], 62 + rng.nextInt(24));
        }

        const int nMotif = 2 + rng.nextInt(4);
        for (int k = 0; k < nMotif; ++k)
        {
            const int idx = (d + motifPick[rng.nextInt(7)]) % 7;
            add(bar * 16 + rng.nextInt(16), 1 + rng.nextInt(3), root + 12 + scale[idx], 60 + rng.nextInt(26));
        }
    }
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
