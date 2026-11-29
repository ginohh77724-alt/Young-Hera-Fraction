#include "MelodyGenerator.h"
#include <algorithm>
#include <cstring>

namespace yh
{
namespace
{
    struct MNote { int step; int len; int deg; int vel; int alter; };

    float sumOf(const float* w, int n) { float t = 0.0f; for (int i = 0; i < n; ++i) t += w[i]; return t; }

    // Interval (in scale degrees) from the learned Markov model (order 2 -> order 1 -> first interval)
    // or from the theoretical weights of the style.
    int sampleInterval(const StyleProfile& p, const MelodyModel* model, float mix,
                       int prev1, int prev2, juce::Random& rng)
    {
        if (model != nullptr && model->valid && rng.nextFloat() < mix)
        {
            const float* w = nullptr;
            if (prev1 >= 0 && prev2 >= 0)
            {
                auto it = model->m2.find(prev2 * 15 + prev1);
                if (it != model->m2.end() && sumOf(it->second.data(), 15) > 0.0f) w = it->second.data();
            }
            if (w == nullptr && prev1 >= 0 && sumOf(model->m1[prev1], 15) > 0.0f) w = model->m1[prev1];
            if (w == nullptr && sumOf(model->t0, 15) > 0.0f) w = model->t0;
            if (w != nullptr)
            {
                const int k = pickWeighted(w, 15, rng);
                if (k >= 0) return k - 7;
            }
        }
        const int k = pickWeighted(p.intervalW, 15, rng);
        return (k < 0 ? 7 : k) - 7;
    }

    int nearestIdxDegree(int degree, const int* idxSet, int n, int radius = 4)
    {
        for (int d = 0; d <= radius; ++d)
            for (int sgn : { 1, -1 })
            {
                const int cand = degree + sgn * d;
                const int idx = floorMod(cand, 7);
                for (int i = 0; i < n; ++i) if (idxSet[i] == idx) return cand;
            }
        return degree;
    }
}

//==============================================================================
void MelodyGenerator::generateMelody(Snapshot& s, const StyleProfile& p, const std::array<Chord, 4>& chords,
                                     const MelodyModel* model, float mix, float densityScale, juce::Random& rng)
{
    s.numMelody = 0;
    std::memset(s.melody, 0, sizeof(s.melody));

    const auto sc = (ScaleType) s.scaleType;
    const bool useModel = model != nullptr && model->valid && mix > 0.001f;
    auto chance = [&rng](float x) { return rng.nextFloat() < x; };

    auto addEvent = [&](int step, int len, int midi, int vel)
    {
        while (midi > 95) midi -= 12;
        while (midi < 60) midi += 12;
        if (s.numMelody >= kMaxMelodyNotes || step < 0 || step >= kSteps) return;
        for (int i = 0; i < s.numMelody; ++i)
            if (s.melody[i].step == step && s.melody[i].note == midi) return;
        s.melody[s.numMelody++] = NoteEvent { (uint8_t) step, (uint8_t) juce::jlimit(1, 32, len),
                                              (uint8_t) midi, (uint8_t) juce::jlimit(1, 127, vel) };
    };

    //------------------------------------------------------------ chord layer
    {
        const int chordBase = 60 + s.keyPitchClass;
        for (int bar = 0; bar < 4 && p.chordStyle != ChordStyle::None; ++bar)
        {
            const auto& ch = chords[(size_t) bar];
            const int nt = juce::jmin(ch.numTones, p.chordTonesMin + rng.nextInt(p.chordTonesMax - p.chordTonesMin + 1));
            int voice[6];
            for (int k = 0; k < nt; ++k)
            {
                int m = chordBase + ch.tones[k];
                while (m > 79) m -= 12;
                voice[k] = m;
            }

            if (p.chordStyle == ChordStyle::Sustained || p.chordStyle == ChordStyle::Pad)
            {
                const int len = p.chordStyle == ChordStyle::Pad ? 16 : 14;
                for (int k = 0; k < nt; ++k) addEvent(bar * 16, len, voice[k], p.chordVel + rng.nextInt(9) - 4);
            }
            else
            {
                bool any = false;
                for (size_t i = 0; i < p.chordSteps.size(); ++i)
                    if (chance(p.chordHitProb) || (!any && i + 1 == p.chordSteps.size()))
                    {
                        any = true;
                        const int len = p.chordLenMin + rng.nextInt(p.chordLenMax - p.chordLenMin + 1);
                        for (int k = 0; k < nt; ++k)
                            addEvent(bar * 16 + p.chordSteps[i], len, voice[k], p.chordVel + rng.nextInt(17) - 8);
                    }
            }
        }
    }

    //------------------------------------------------------------ lead
    int low = p.lowDeg, high = p.highDeg;
    if (useModel)
    {
        low = (int) std::lround((float) low * (1.0f - mix) + (float) model->lowDeg * mix);
        high = (int) std::lround((float) high * (1.0f - mix) + (float) model->highDeg * mix);
        high = juce::jmax(high, low + 5);
    }
    const int tonicMidi = 60 + 12 * p.motifOctave + s.keyPitchClass;

    auto toMidi = [&](const MNote& n)
    {
        const int idx = floorMod(n.deg, 7);
        int alter = n.alter;
        if (p.flatTwo && idx == 1 && sc != ScaleType::Phrygian) alter -= 1;
        if (p.flatSix && idx == 5 && sc == ScaleType::Dorian) alter -= 1;
        return tonicMidi + degToSemi(n.deg, sc) + alter;
    };

    auto onsetWeight = [&](int st)
    {
        const float th = p.onsetW[st];
        return useModel ? th * (1.0f - mix) + model->onset[st] * mix : th;
    };

    auto pickOnsets = [&](int count, int grid)
    {
        float w[16];
        for (int st = 0; st < 16; ++st) w[st] = (st % grid == 0) ? onsetWeight(st) : 0.0f;
        std::vector<int> chosen;
        for (int i = 0; i < count; ++i)
        {
            const int k = pickWeighted(w, 16, rng);
            if (k < 0) break;
            chosen.push_back(k);
            w[k] = 0.0f;
        }
        std::sort(chosen.begin(), chosen.end());
        return chosen;
    };

    auto noteCount = [&]()
    {
        float c = (float) (p.minNotes + rng.nextInt(p.maxNotes - p.minNotes + 1)) * densityScale;
        if (useModel) c = c * (1.0f - mix) + model->density * mix;
        return juce::jlimit(1, 16, (int) std::lround(c));
    };

    auto velFor = [&](int step)
    {
        return p.melVel + rng.nextInt(2 * p.melVelSpread + 1) - p.melVelSpread + (step % 4 == 0 ? 8 : 0);
    };

    // Arpeggio of a chord, bars [b0, b1]: hypnotic 16ths (techno) or slow 8ths (trap)
    auto buildArp = [&](int b0, int b1, int transpose)
    {
        std::vector<MNote> out;
        for (int bar = b0; bar <= b1; ++bar)
        {
            const auto& ch = chords[(size_t) bar];
            std::vector<int> pool;
            for (int d = low; d <= high; ++d) if (chordHasPc(ch, floorMod(degToSemi(d, sc), 12))) pool.push_back(d);
            if (pool.size() < 3) pool = { 0, 2, 4 };

            const int type = rng.nextInt(4);
            const int slots = 16 / p.arpGrid;
            const int n = (int) pool.size();
            const int cnt = juce::jlimit(3, slots, (int) std::lround((float) slots * (0.6f + 0.3f * rng.nextFloat()) * densityScale));
            const auto steps = pickOnsets(cnt, p.arpGrid);

            for (size_t i = 0; i < steps.size(); ++i)
            {
                const int slot = steps[i] / p.arpGrid;
                int idx = 0;
                switch (type)
                {
                    case 0:  idx = slot % n; break;
                    case 1:  idx = n - 1 - (slot % n); break;
                    case 2:  { const int period = juce::jmax(1, 2 * n - 2); const int t = slot % period; idx = t < n ? t : period - t; break; }
                    default: idx = (slot * 2) % n; break;
                }
                int d = pool[(size_t) idx] + transpose;
                if (chance(p.arpOctave)) d += 7;
                const int step = bar * 16 + steps[i];
                out.push_back({ step, p.arpGrid, d, velFor(step), 0 });
            }
        }
        std::sort(out.begin(), out.end(), [](const MNote& a, const MNote& b) { return a.step < b.step; });
        return out;
    };

    std::vector<MNote> question, answer;

    if (p.mode == MelodyMode::Arp)
    {
        question = buildArp(0, 1, 0);
        static const int shifts[] = { 1, 2, -1, 0 };
        answer = buildArp(2, 3, shifts[rng.nextInt(4)]);
        if (!answer.empty())                       // closing leap of a 5th or an octave
        {
            auto& last = answer.back();
            const int prevDeg = answer.size() > 1 ? answer[answer.size() - 2].deg : last.deg;
            last.deg = prevDeg + (chance(0.5f) ? 4 : 7);
            last.len = juce::jmin(8, kSteps - last.step);
        }
    }
    else
    {
        // ---- QUESTION (bars 1-2): chord tones on strong beats, tension / passing notes on weak ones
        for (int bar = 0; bar < 2; ++bar)
        {
            auto steps = pickOnsets(noteCount(), 1);
            if (bar == 1 && steps.size() > 1)                               // leave room to breathe before the answer
                steps.erase(std::remove_if(steps.begin(), steps.end(), [](int st) { return st >= 14; }), steps.end());
            for (int st : steps) question.push_back({ bar * 16 + st, 1, 0, 0, 0 });
        }
        if (question.size() < 2) { question = { { 0, 1, 0, 0, 0 }, { 8, 1, 0, 0, 0 } }; }

        int deg = nearestChordDegree(rng.nextInt(5), chords[0], sc);
        int prev1 = -1, prev2 = -1;
        static const int pentaIdx[5] = { 0, 2, 3, 4, 6 };

        for (size_t i = 0; i < question.size(); ++i)
        {
            auto& n = question[i];
            const bool strong = (n.step % 4 == 0);
            const auto& chord = chords[(size_t) (n.step / 16)];

            if (i > 0)
            {
                const int iv = sampleInterval(p, model, mix, prev1, prev2, rng);
                int nd = deg + iv;
                if (nd > high || nd < low) nd = deg - iv;
                deg = juce::jlimit(low, high, nd);
                prev2 = prev1;
                prev1 = juce::jlimit(-7, 7, iv) + 7;
            }

            if (strong && chance(p.strongChordTone))
                deg = nearestChordDegree(deg, chord, sc);
            else if (!strong)
            {
                if (chance(p.tensionProb)) deg = nearestIdxDegree(deg, p.tensionIdx, 2, 3);
                if (p.pentatonic) deg = nearestIdxDegree(deg, pentaIdx, 5, 2);
            }
            deg = juce::jlimit(low, high, deg);

            n.deg = deg;
            n.vel = velFor(n.step);
            if (!strong && chance(p.chromatic)) n.alter = chance(0.5f) ? 1 : -1;
        }

        // note lengths: short rhythmic answers or long held notes depending on the style
        for (size_t i = 0; i < question.size(); ++i)
        {
            const int nextStep = i + 1 < question.size() ? question[i + 1].step : 32;
            const int want = p.lenMin + rng.nextInt(p.lenMax - p.lenMin + 1);
            question[i].len = juce::jmax(1, juce::jmin(want, nextStep - question[i].step));
        }

        // ---- ANSWER (bars 3-4): the motif, musically varied
        answer = question;
        for (auto& n : answer) n.step += 32;

        // rhythmic variation: nudge, drop or add a note
        for (size_t i = 0; i < answer.size(); ++i)
        {
            if (!chance(0.15f)) continue;
            const int ns = answer[i].step + (chance(0.5f) ? 1 : -1);
            bool free = ns / 16 == answer[i].step / 16;
            for (auto& o : answer) if (o.step == ns) free = false;
            if (free) answer[i].step = ns;
        }
        if (answer.size() > 3 && chance(0.12f)) answer.erase(answer.begin() + (long) rng.nextInt((int) answer.size() - 1) + 1);
        if (chance(0.12f))
        {
            const int ns = 32 + rng.nextInt(15);
            bool free = true;
            for (auto& o : answer) if (o.step == ns) free = false;
            if (free) answer.push_back({ ns, 1, answer[(size_t) rng.nextInt((int) answer.size())].deg + (chance(0.5f) ? 1 : -1), velFor(ns), 0 });
        }
        std::sort(answer.begin(), answer.end(), [](const MNote& a, const MNote& b) { return a.step < b.step; });

        // pitch variation: diatonic transposition, partial inversion or plain repetition
        const int mode = rng.nextInt(3);
        if (mode == 0)
        {
            static const int shifts[] = { 1, 2, -1, -2, 3 };
            const int t = shifts[rng.nextInt(5)];
            for (auto& n : answer) n.deg += t;
        }
        else if (mode == 1)
        {
            const size_t half = answer.size() / 2;
            const int pivot = answer[half].deg;
            for (size_t i = half; i < answer.size(); ++i) answer[i].deg = pivot - (answer[i].deg - pivot);
        }

        for (auto& n : answer)
        {
            n.deg = juce::jlimit(low, high, n.deg);
            if (n.step % 4 == 0 && chance(p.strongChordTone))
                n.deg = juce::jlimit(low, high, nearestChordDegree(n.deg, chords[(size_t) (n.step / 16)], sc));
        }

        // resolution: end on the tonic or the fifth, held
        auto& last = answer.back();
        const int want = chance(0.6f) ? 0 : 4;
        for (int r = 0; r <= 6; ++r)
        {
            bool done = false;
            for (int sgn : { 1, -1 })
            {
                const int cand = last.deg + sgn * r;
                if (floorMod(cand, 7) == want && cand >= low && cand <= high) { last.deg = cand; done = true; break; }
            }
            if (done) break;
        }
        last.alter = 0;
        last.len = juce::jmax(1, juce::jmin(juce::jmax(p.lenMax, 4) * 2, kSteps - last.step));
    }

    for (auto& n : question) addEvent(n.step, n.len, toMidi(n), n.vel);
    for (auto& n : answer) addEvent(n.step, n.len, toMidi(n), n.vel);
}

//==============================================================================
void MelodyGenerator::generateBass(Snapshot& s, const StyleProfile& p, const std::array<Chord, 4>& chords,
                                   juce::Random& rng)
{
    s.numBass = 0;
    std::memset(s.bass, 0, sizeof(s.bass));
    auto chance = [&rng](float x) { return rng.nextFloat() < x; };

    auto addB = [&](int step, int len, int note, int vel)
    {
        if (s.numBass >= kMaxBassNotes || step < 0 || step >= kSteps) return;
        s.bass[s.numBass++] = NoteEvent { (uint8_t) step, (uint8_t) juce::jlimit(1, 32, len),
                                          (uint8_t) juce::jlimit(24, 47, note), (uint8_t) juce::jlimit(1, 127, vel) };
    };
    auto kickAt = [&](int step) { return s.drumVel[0][step] > 0; };

    for (int bar = 0; bar < 4; ++bar)
    {
        const auto& ch = chords[(size_t) bar];
        int root = 24 + floorMod(s.keyPitchClass + ch.rootSemi, 12);
        while (root < 28) root += 12;
        while (root > 39) root -= 12;

        auto pickNote = [&](float pFifth, float pOct, float pFlat7)
        {
            const float r = rng.nextFloat();
            if (r < pFifth) return root + 7;
            if (r < pFifth + pOct) return root + 12;
            if (r < pFifth + pOct + pFlat7) return root + 10;
            return root;
        };
        const int vel = 90 + rng.nextInt(25);
        const int before = s.numBass;

        switch (p.bass)
        {
            case BassStyle::Offbeat:
                for (int st : { 2, 6, 10, 14 })
                    if (!kickAt(bar * 16 + st) && chance(0.92f)) addB(bar * 16 + st, 2, pickNote(0.12f, 0.10f, 0.05f), vel);
                break;
            case BassStyle::Rolling:
                for (int st = 1; st < 16; ++st)
                    if (st % 4 != 0 && !kickAt(bar * 16 + st) && chance(0.85f)) addB(bar * 16 + st, 1, pickNote(0.0f, 0.10f, 0.0f), vel - 8);
                break;
            case BassStyle::Syncopated:
                for (int st : { 2, 3, 6, 7, 10, 11, 14, 15 })
                    if (!kickAt(bar * 16 + st) && chance(0.5f)) addB(bar * 16 + st, 1 + rng.nextInt(2), pickNote(0.15f, 0.1f, 0.05f), vel);
                if (s.numBass - before < 3) for (int st : { 2, 10, 14 }) addB(bar * 16 + st, 2, root, vel);
                break;
            case BassStyle::Afro:
                for (int st : { 3, 6, 12, 14 })
                    if (chance(0.8f)) addB(bar * 16 + st, 2 + rng.nextInt(2), pickNote(0.3f, 0.1f, 0.0f), vel);
                break;
            case BassStyle::Garage:
                for (int st : { 0, 3, 6, 10, 13 })
                    if (chance(0.65f)) addB(bar * 16 + st, 2 + rng.nextInt(4), pickNote(0.1f, 0.15f, 0.0f), vel);
                break;
            case BassStyle::Sub808:
            {
                std::vector<int> kicks;
                for (int st = 0; st < 16; ++st) if (kickAt(bar * 16 + st)) kicks.push_back(st);
                if (kicks.empty()) kicks.push_back(0);
                for (size_t j = 0; j < kicks.size(); ++j)
                {
                    const int next = j + 1 < kicks.size() ? kicks[j + 1] : 16;
                    const int note = (j > 0 && chance(0.2f)) ? root + 12 : root;
                    addB(bar * 16 + kicks[j], juce::jlimit(2, 12, next - kicks[j]), note, 105);
                }
                break;
            }
            case BassStyle::LoFi:
                for (int st : { 0, 7, 10 })
                    if (chance(0.7f)) addB(bar * 16 + st, 3 + rng.nextInt(4), pickNote(0.2f, 0.15f, 0.1f), vel - 10);
                break;
            case BassStyle::Long:
                addB(bar * 16, 12 + rng.nextInt(5), root, vel - 10);
                if (chance(0.35f)) addB(bar * 16 + 8, 6, root + 7, vel - 16);
                break;
        }
        if (s.numBass == before) addB(bar * 16, 8, root, vel);   // every bar has at least a root note
    }
}
} // namespace yh
