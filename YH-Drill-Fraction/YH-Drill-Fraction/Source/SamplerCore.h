#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace yh
{
enum class Stem { Drums = 0, Bass = 1, Melody = 2 };

// Drum lanes: 0 kick, 1 clap/snare, 2 closed hat, 3 open hat, 4 perc/shaker
constexpr int kDrumLanes = 5;

struct Sample
{
    juce::String name;
    juce::AudioBuffer<float> data;   // always 2 channels
    double sampleRate = 44100.0;
    int rootNote = 60;               // MIDI note the sample was recorded at (C4 = 60)
};

struct SoundBank
{
    std::vector<std::vector<std::shared_ptr<const Sample>>> groups;
    juce::String folderName;

    int totalCount() const
    {
        int n = 0;
        for (auto& g : groups) n += (int) g.size();
        return n;
    }

    int groupSize(int g) const { return (g >= 0 && g < (int) groups.size()) ? (int) groups[(size_t) g].size() : 0; }

    const Sample* get(int g, int index) const
    {
        if (g < 0 || g >= (int) groups.size()) return nullptr;
        auto& v = groups[(size_t) g];
        if (v.empty()) return nullptr;
        return v[(size_t) (std::abs(index) % (int) v.size())].get();
    }
};

// "Sub_A1.wav" -> MIDI 33 (C4 = 60). Falls back when the name has no note.
inline int parseRootNote(const juce::String& name, int fallback)
{
    static const int pcs[7] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
    const int len = name.length();
    for (int i = 0; i < len; ++i)
    {
        const auto c = name[i];
        if (c < 'A' || c > 'G') continue;
        if (i > 0 && juce::CharacterFunctions::isLetter(name[i - 1])) continue;

        int j = i + 1;
        int pc = pcs[c - 'A'];
        if (j < len && name[j] == '#') { ++pc; ++j; }
        else if (j + 1 < len && name[j] == 'b' && juce::CharacterFunctions::isDigit(name[j + 1])) { --pc; ++j; }

        int sign = 1;
        if (j < len && name[j] == '-') { sign = -1; ++j; }
        if (j < len && juce::CharacterFunctions::isDigit(name[j]))
        {
            const bool moreDigits = (j + 1 < len) && juce::CharacterFunctions::isDigit(name[j + 1]);
            if (!moreDigits) return (sign * (int) (name[j] - '0') + 1) * 12 + pc;
        }
    }
    return fallback;
}

inline int classifyDrum(const juce::String& rawName)
{
    const auto n = rawName.toLowerCase();
    juce::StringArray tokens;
    tokens.addTokens(n, " _-.()[]", "");
    auto has = [&n](std::initializer_list<const char*> words)
    {
        for (auto* w : words) if (n.contains(w)) return true;
        return false;
    };
    auto tok = [&tokens](const char* t) { return tokens.contains(juce::String(t)); };

    if (has({ "kick", "kik", "bassdrum" }) || tok("bd")) return 0;
    if (has({ "open", "ohat" }) || tok("oh")) return 3;
    if (has({ "hat", "hihat", "hh" }) || tok("ch")) return 2;
    if (has({ "clap", "snare", "snr", "rim" }) || tok("sd")) return 1;
    return 4;
}

inline float velocityToGain(int v) { return std::pow((float) v / 127.0f, 1.4f) * 0.9f; }

// Simple polyphonic one-shot sampler. No allocation, no locks: safe for processBlock.
class SamplePlayer
{
public:
    void prepare(double sr)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;
        attackStep = 1.0f / (float) juce::jmax(1.0, 0.002 * sampleRate);
        releaseStep = 1.0f / (float) juce::jmax(1.0, 0.010 * sampleRate);
        reset();
    }

    void reset() { for (auto& v : voices) v = Voice(); }

    // lengthSamples < 0 = play the whole sample. chokeGroup < 0 = none.
    void trigger(const Sample* s, double pitchRatio, float gain, int delaySamples,
                 int lengthSamples, int chokeGroup, int noteId = -1)
    {
        if (s == nullptr || s->data.getNumSamples() < 2 || s->data.getNumChannels() < 2) return;

        Voice* slot = nullptr;
        for (auto& v : voices) if (!v.active) { slot = &v; break; }
        if (slot == nullptr)
        {
            slot = &voices[0];
            for (auto& v : voices) if (v.age > slot->age) slot = &v;
        }

        *slot = Voice();
        slot->s = s;
        slot->rate = pitchRatio * (s->sampleRate / sampleRate);
        slot->gain = gain;
        slot->delay = juce::jmax(0, delaySamples);
        slot->length = lengthSamples;
        slot->choke = chokeGroup;
        slot->noteId = noteId;
        slot->active = true;
    }

    void noteOff(int noteId, int delaySamples)
    {
        for (auto& v : voices)
            if (v.active && v.noteId == noteId && !v.releasing)
                v.length = v.age + juce::jmax(0, delaySamples + v.delay);
    }

    void render(float* outL, float* outR, int numSamples, float level)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float sumL = 0.0f, sumR = 0.0f;

            for (auto& v : voices)
            {
                if (!v.active) continue;
                if (v.delay > 0) { --v.delay; continue; }
                if (!v.started) { v.started = true; if (v.choke >= 0) chokeOthers(v); }

                if (!v.releasing && v.length >= 0 && v.age >= v.length) v.releasing = true;
                if (v.releasing)
                {
                    v.relGain -= releaseStep;
                    if (v.relGain <= 0.0f) { v.active = false; continue; }
                }

                const auto& data = v.s->data;
                const int len = data.getNumSamples();
                const int i0 = (int) v.pos;
                if (i0 >= len - 1) { v.active = false; continue; }

                const float frac = (float) (v.pos - (double) i0);
                const float* dl = data.getReadPointer(0);
                const float* dr = data.getReadPointer(1);
                const float l = dl[i0] + frac * (dl[i0 + 1] - dl[i0]);
                const float r = dr[i0] + frac * (dr[i0 + 1] - dr[i0]);
                const float env = juce::jmin(1.0f, (float) v.age * attackStep) * v.relGain * v.gain;

                sumL += l * env;
                sumR += r * env;
                v.pos += v.rate;
                ++v.age;
            }

            outL[i] += sumL * level;
            outR[i] += sumR * level;
        }
    }

private:
    struct Voice
    {
        const Sample* s = nullptr;
        double pos = 0.0, rate = 1.0;
        float gain = 1.0f, relGain = 1.0f;
        int delay = 0, length = -1, age = 0, choke = -1, noteId = -1;
        bool active = false, started = false, releasing = false;
    };

    void chokeOthers(const Voice& self)
    {
        for (auto& o : voices)
            if (&o != &self && o.active && o.started && o.choke == self.choke)
                o.releasing = true;
    }

    static constexpr int kMaxVoices = 24;
    std::array<Voice, kMaxVoices> voices;
    double sampleRate = 44100.0;
    float attackStep = 0.01f, releaseStep = 0.01f;
};
} // namespace yh
