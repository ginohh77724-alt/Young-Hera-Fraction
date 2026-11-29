#include "MidiStyleTrainer.h"
#include <algorithm>
#include <cmath>
#include <set>

namespace yh
{
namespace
{
    struct ParsedNote { double step; double lenSteps; int note; int velocity; int channel; int track; };

    bool parseMidi(const juce::File& f, std::vector<ParsedNote>& out)
    {
        juce::FileInputStream in(f);
        if (!in.openedOk()) return false;
        juce::MidiFile mf;
        if (!mf.readFrom(in)) return false;
        const int tpq = mf.getTimeFormat();
        if (tpq <= 0) return false;                       // SMPTE time base is not supported
        const double ticksPerStep = tpq / 4.0;

        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            juce::MidiMessageSequence seq(*mf.getTrack(t));
            seq.updateMatchedPairs();
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                auto* ev = seq.getEventPointer(i);
                if (!ev->message.isNoteOn()) continue;
                const double start = ev->message.getTimeStamp();
                const double end = ev->noteOffObject != nullptr ? ev->noteOffObject->message.getTimeStamp() : start + tpq * 0.5;
                out.push_back({ start / ticksPerStep, juce::jmax(0.25, (end - start) / ticksPerStep),
                                ev->message.getNoteNumber(), ev->message.getVelocity(), ev->message.getChannel(), t });
            }
        }
        return !out.empty();
    }

    int stepInBar(double step) { return floorMod((int) std::llround(step), 16); }

    // Krumhansl-Schmuckler key finding. Returns the tonic of the natural-minor scale
    // (for major keys: the relative minor), so degrees are always counted from a minor tonic.
    int detectMinorTonic(const std::array<double, 12>& hist)
    {
        static const double major[12] = { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double minor[12] = { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        double mh = 0.0, mp[2] = { 0.0, 0.0 };
        for (int i = 0; i < 12; ++i) { mh += hist[(size_t) i]; mp[0] += major[i]; mp[1] += minor[i]; }
        mh /= 12.0; mp[0] /= 12.0; mp[1] /= 12.0;

        double best = -1.0e9;
        int tonic = 9;
        for (int k = 0; k < 12; ++k)
            for (int mode = 0; mode < 2; ++mode)
            {
                const double* prof = mode ? minor : major;
                double num = 0.0, dx = 0.0, dy = 0.0;
                for (int i = 0; i < 12; ++i)
                {
                    const double x = hist[(size_t) ((i + k) % 12)] - mh, y = prof[i] - mp[mode];
                    num += x * y; dx += x * x; dy += y * y;
                }
                const double corr = (dx > 0.0 && dy > 0.0) ? num / std::sqrt(dx * dy) : -1.0;
                if (corr > best) { best = corr; tonic = mode ? k : (k + 9) % 12; }
            }
        return tonic;
    }

    int pitchToDegree(int midi, int tonicPc)
    {
        static const int minorScale[7] = { 0, 2, 3, 5, 7, 8, 10 };
        const int rel = midi - tonicPc;
        int oct = floorDiv(rel, 12);
        const int r = floorMod(rel, 12);
        int bestIdx = 0, bestDist = 99;
        for (int i = 0; i < 7; ++i)
        {
            const int dist = std::abs(r - minorScale[i]);
            if (dist < bestDist) { bestDist = dist; bestIdx = i; }
        }
        if (12 - r < bestDist) { bestIdx = 0; ++oct; }    // closer to the next tonic
        return oct * 7 + bestIdx;
    }

    int laneForGm(int note)
    {
        if (note == 35 || note == 36) return 0;
        if (note >= 37 && note <= 40) return 1;
        if (note == 42 || note == 44) return 2;
        if (note == 46) return 3;
        return 4;
    }

    //==========================================================================
    std::shared_ptr<MelodyModel> trainMelody(const juce::Array<juce::File>& files)
    {
        auto m = std::make_shared<MelodyModel>();
        std::vector<int> relDegs;
        double totalBars = 0.0;
        float onsetCount[16] {};
        int transitions = 0;

        for (auto& f : files)
        {
            std::vector<ParsedNote> notes;
            if (!parseMidi(f, notes)) continue;

            std::map<int, std::vector<ParsedNote>> tracks;
            for (auto& n : notes) if (n.channel != 10) tracks[n.track].push_back(n);

            // the melody = the pitched track with the highest average pitch (with enough notes)
            int bestTrack = -1; double bestMean = -1.0;
            for (auto& kv : tracks)
            {
                if (kv.second.size() < 6) continue;
                double mean = 0.0;
                for (auto& n : kv.second) mean += n.note;
                mean /= (double) kv.second.size();
                if (mean > bestMean) { bestMean = mean; bestTrack = kv.first; }
            }
            if (bestTrack < 0) continue;

            auto src = tracks[bestTrack];
            std::sort(src.begin(), src.end(), [](const ParsedNote& a, const ParsedNote& b) { return a.step < b.step; });

            // monophonic line: highest note of every onset group
            std::vector<ParsedNote> line;
            for (auto& n : src)
            {
                if (!line.empty() && n.step - line.back().step < 0.5)
                {
                    if (n.note > line.back().note) line.back() = n;
                }
                else
                    line.push_back(n);
            }
            if (line.size() < 6) continue;

            std::array<double, 12> hist {};
            for (auto& n : line) hist[(size_t) (n.note % 12)] += juce::jmin(4.0, n.lenSteps);
            const int tonic = detectMinorTonic(hist);

            std::vector<int> degs;
            for (auto& n : line) degs.push_back(pitchToDegree(n.note, tonic));

            std::vector<int> sorted = degs;
            std::sort(sorted.begin(), sorted.end());
            const int base = floorDiv(sorted[sorted.size() / 2], 7) * 7;
            for (int d : degs) relDegs.push_back(d - base);

            int prev1 = -1, prev2 = -1;
            for (size_t i = 0; i < line.size(); ++i)
            {
                onsetCount[stepInBar(line[i].step)] += 1.0f;
                if (i == 0) continue;
                if (line[i].step - line[i - 1].step > 16.0) { prev1 = prev2 = -1; continue; }   // phrase break
                const int sym = juce::jlimit(-7, 7, degs[i] - degs[i - 1]) + 7;
                if (prev1 < 0) m->t0[sym] += 1.0f;
                else
                {
                    m->m1[prev1][sym] += 1.0f;
                    if (prev2 >= 0)
                    {
                        auto& row = m->m2[prev2 * 15 + prev1];
                        row[(size_t) sym] += 1.0f;
                    }
                }
                prev2 = prev1;
                prev1 = sym;
                ++transitions;
            }

            totalBars += juce::jmax(1.0, std::ceil((line.back().step + 1.0) / 16.0));
            m->notes += (int) line.size();
            ++m->files;
        }

        if (m->files == 0 || transitions < 20 || relDegs.empty()) return m;   // invalid

        std::sort(relDegs.begin(), relDegs.end());
        auto pct = [&](double p) { return relDegs[(size_t) juce::jlimit(0, (int) relDegs.size() - 1, (int) (p * (double) (relDegs.size() - 1)))]; };
        m->lowDeg = juce::jlimit(-7, 2, pct(0.05));
        m->highDeg = juce::jlimit(4, 14, pct(0.95));
        if (m->highDeg < m->lowDeg + 5) m->highDeg = m->lowDeg + 5;
        m->medianDeg = pct(0.5);
        m->density = (float) ((double) m->notes / totalBars);

        float mx = 0.0f;
        for (float v : onsetCount) mx = juce::jmax(mx, v);
        for (int i = 0; i < 16; ++i) m->onset[i] = mx > 0.0f ? onsetCount[i] / mx : 0.0f;

        m->valid = true;
        return m;
    }

    std::shared_ptr<DrumModel> trainDrums(const juce::Array<juce::File>& files)
    {
        auto m = std::make_shared<DrumModel>();
        double totalBars = 0.0;
        float count[kDrumLanes][16] {};
        float velSum[kDrumLanes] {};
        int laneHits[kDrumLanes] {};

        for (auto& f : files)
        {
            std::vector<ParsedNote> notes;
            if (!parseMidi(f, notes)) continue;

            std::vector<ParsedNote> drums;
            for (auto& n : notes) if (n.channel == 10) drums.push_back(n);
            if (drums.empty()) drums = notes;          // drum loops exported on channel 1

            double lastStep = 0.0;
            for (auto& n : drums)
            {
                const int lane = laneForGm(n.note);
                count[lane][stepInBar(n.step)] += 1.0f;
                velSum[lane] += (float) n.velocity;
                ++laneHits[lane];
                ++m->noteHistogram[n.note];
                ++m->hits;
                lastStep = juce::jmax(lastStep, n.step);
            }
            totalBars += juce::jmax(1.0, std::ceil((lastStep + 1.0) / 16.0));
            ++m->files;
        }

        if (m->hits < 16 || totalBars <= 0.0) return m;   // invalid

        for (int l = 0; l < kDrumLanes; ++l)
        {
            for (int s = 0; s < 16; ++s) m->lane[l][s] = juce::jlimit(0.0f, 1.0f, count[l][s] / (float) totalBars);
            m->vel[l] = laneHits[l] > 0 ? velSum[l] / (float) laneHits[l] : 0.0f;
            m->density[l] = (float) ((double) laneHits[l] / totalBars);
        }
        m->valid = true;
        return m;
    }

    //==========================================================================
    juce::var arrayOf(const float* v, int n)
    {
        juce::Array<juce::var> a;
        for (int i = 0; i < n; ++i) a.add((double) v[i]);
        return a;
    }

    void readArray(const juce::var& v, float* dst, int n)
    {
        if (auto* a = v.getArray())
            for (int i = 0; i < n && i < a->size(); ++i) dst[i] = (float) (double) (*a)[i];
    }

    juce::var melodyToVar(const MelodyModel& m)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("type", "melody");
        o->setProperty("version", 1);
        o->setProperty("files", m.files);
        o->setProperty("notes", m.notes);
        o->setProperty("density", (double) m.density);
        o->setProperty("lowDeg", m.lowDeg);
        o->setProperty("highDeg", m.highDeg);
        o->setProperty("medianDeg", m.medianDeg);
        o->setProperty("onset", arrayOf(m.onset, 16));
        o->setProperty("t0", arrayOf(m.t0, 15));
        juce::Array<juce::var> rows;
        for (int i = 0; i < 15; ++i) rows.add(arrayOf(m.m1[i], 15));
        o->setProperty("m1", rows);
        juce::Array<juce::var> sparse;
        for (auto& kv : m.m2)
            for (int c = 0; c < 15; ++c)
                if (kv.second[(size_t) c] > 0.0f)
                {
                    juce::Array<juce::var> e;
                    e.add(kv.first / 15); e.add(kv.first % 15); e.add(c); e.add((double) kv.second[(size_t) c]);
                    sparse.add(e);
                }
        o->setProperty("m2", sparse);
        return juce::var(o);
    }

    std::shared_ptr<MelodyModel> varToMelody(const juce::var& v)
    {
        if (!v.isObject() || v["type"].toString() != "melody") return nullptr;
        auto m = std::make_shared<MelodyModel>();
        m->files = (int) v["files"];
        m->notes = (int) v["notes"];
        m->density = (float) (double) v["density"];
        m->lowDeg = (int) v["lowDeg"];
        m->highDeg = (int) v["highDeg"];
        m->medianDeg = (int) v["medianDeg"];
        readArray(v["onset"], m->onset, 16);
        readArray(v["t0"], m->t0, 15);
        if (auto* rows = v["m1"].getArray())
            for (int i = 0; i < 15 && i < rows->size(); ++i) readArray((*rows)[i], m->m1[i], 15);
        if (auto* sp = v["m2"].getArray())
            for (auto& e : *sp)
                if (auto* a = e.getArray(); a != nullptr && a->size() == 4)
                {
                    const int key = (int) (*a)[0] * 15 + (int) (*a)[1];
                    const int c = (int) (*a)[2];
                    if (c >= 0 && c < 15) m->m2[key][(size_t) c] = (float) (double) (*a)[3];
                }
        m->valid = m->files > 0 && m->highDeg > m->lowDeg;
        return m;
    }

    juce::var drumsToVar(const DrumModel& m)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty("type", "drums");
        o->setProperty("version", 1);
        o->setProperty("files", m.files);
        o->setProperty("hits", m.hits);
        juce::Array<juce::var> lanes;
        for (int l = 0; l < kDrumLanes; ++l) lanes.add(arrayOf(m.lane[l], 16));
        o->setProperty("lanes", lanes);
        o->setProperty("vel", arrayOf(m.vel, kDrumLanes));
        o->setProperty("density", arrayOf(m.density, kDrumLanes));
        auto* hist = new juce::DynamicObject();
        for (auto& kv : m.noteHistogram) hist->setProperty(juce::String(kv.first), kv.second);
        o->setProperty("notes", juce::var(hist));
        return juce::var(o);
    }

    std::shared_ptr<DrumModel> varToDrums(const juce::var& v)
    {
        if (!v.isObject() || v["type"].toString() != "drums") return nullptr;
        auto m = std::make_shared<DrumModel>();
        m->files = (int) v["files"];
        m->hits = (int) v["hits"];
        if (auto* lanes = v["lanes"].getArray())
            for (int l = 0; l < kDrumLanes && l < lanes->size(); ++l) readArray((*lanes)[l], m->lane[l], 16);
        readArray(v["vel"], m->vel, kDrumLanes);
        readArray(v["density"], m->density, kDrumLanes);
        if (auto* hist = v["notes"].getDynamicObject())
            for (auto& p : hist->getProperties()) m->noteHistogram[p.name.toString().getIntValue()] = (int) p.value;
        m->valid = m->hits >= 16;
        return m;
    }

    juce::Array<juce::File> findMidis(const juce::File& folder)
    {
        auto files = folder.findChildFiles(juce::File::findFiles, true, "*.mid;*.midi");
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
                  { return a.getFullPathName().compareNatural(b.getFullPathName()) < 0; });
        while (files.size() > 400) files.removeLast();
        return files;
    }
}

//==============================================================================
MidiStyleTrainer::MidiStyleTrainer() : alive(std::make_shared<std::atomic<bool>>(true)) {}
MidiStyleTrainer::~MidiStyleTrainer() { alive->store(false); }

juce::File MidiStyleTrainer::modelFile(int subgenre, bool melody)
{
    auto dir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("YH - Drill Fraction").getChildFile("models");
    dir.createDirectory();
    return dir.getChildFile(juce::String(getProfile(subgenre).id) + (melody ? "_melody.json" : "_drums.json"));
}

void MidiStyleTrainer::trainMelodyAsync(int sub, const juce::File& folder, Done done)
{
    auto flag = alive;
    juce::Thread::launch([this, sub, folder, done, flag]
    {
        const auto files = findMidis(folder);
        std::shared_ptr<MelodyModel> model = trainMelody(files);
        bool ok = model != nullptr && model->valid;
        juce::String msg;
        if (ok)
        {
            ok = modelFile(sub, true).replaceWithText(juce::JSON::toString(melodyToVar(*model)));
            msg = ok ? "Melody model saved: " + juce::String(model->files) + " files, " + juce::String(model->notes) + " notes"
                     : "Could not write the model file in AppData";
        }
        else
            msg = "Not enough melodic data in " + juce::String(files.size()) + " .mid files (need pitched tracks with 6+ notes)";

        juce::MessageManager::callAsync([this, sub, model, ok, msg, done, flag]
        {
            if (!flag->load()) return;
            if (ok) { melodyModels[(size_t) sub] = model; melodyTried[(size_t) sub] = true; }
            if (done) done(ok, msg);
        });
    });
}

void MidiStyleTrainer::trainDrumsAsync(int sub, const juce::File& folder, Done done)
{
    auto flag = alive;
    juce::Thread::launch([this, sub, folder, done, flag]
    {
        const auto files = findMidis(folder);
        std::shared_ptr<DrumModel> model = trainDrums(files);
        bool ok = model != nullptr && model->valid;
        juce::String msg;
        if (ok)
        {
            ok = modelFile(sub, false).replaceWithText(juce::JSON::toString(drumsToVar(*model)));
            msg = ok ? "Drum model saved: " + juce::String(model->files) + " files, " + juce::String(model->hits) + " hits"
                     : "Could not write the model file in AppData";
        }
        else
            msg = "Not enough drum notes in " + juce::String(files.size()) + " .mid files";

        juce::MessageManager::callAsync([this, sub, model, ok, msg, done, flag]
        {
            if (!flag->load()) return;
            if (ok) { drumModels[(size_t) sub] = model; drumsTried[(size_t) sub] = true; }
            if (done) done(ok, msg);
        });
    });
}

std::shared_ptr<const MelodyModel> MidiStyleTrainer::melody(int sub) const
{
    const auto i = (size_t) juce::jlimit(0, kNumSubgenres - 1, sub);
    if (melodyModels[i] == nullptr && !melodyTried[i])
    {
        melodyTried[i] = true;
        const auto f = modelFile(sub, true);
        if (f.existsAsFile())
            if (auto m = varToMelody(juce::JSON::parse(f)); m != nullptr && m->valid)
                melodyModels[i] = m;
    }
    return melodyModels[i];
}

std::shared_ptr<const DrumModel> MidiStyleTrainer::drums(int sub) const
{
    const auto i = (size_t) juce::jlimit(0, kNumSubgenres - 1, sub);
    if (drumModels[i] == nullptr && !drumsTried[i])
    {
        drumsTried[i] = true;
        const auto f = modelFile(sub, false);
        if (f.existsAsFile())
            if (auto m = varToDrums(juce::JSON::parse(f)); m != nullptr && m->valid)
                drumModels[i] = m;
    }
    return drumModels[i];
}

juce::String MidiStyleTrainer::status(int sub) const
{
    auto m = melody(sub);
    auto d = drums(sub);
    return juce::String(getProfile(sub).name) + "  |  Melody: "
           + (m ? juce::String(m->files) + " files / " + juce::String(m->notes) + " notes" : juce::String("not trained"))
           + "  |  Drums: " + (d ? juce::String(d->files) + " files / " + juce::String(d->hits) + " hits" : juce::String("not trained"));
}
} // namespace yh
