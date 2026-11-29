#pragma once

#include "SamplerCore.h"
#include <juce_core/juce_core.h>
#include <array>
#include <vector>

namespace yh
{
enum class Genre { Electronic = 0, UrbanDrill = 1, AmbientChill = 2 };
constexpr int kNumGenres = 3;
constexpr int kNumSubgenres = 9;
constexpr int kNumScales = 4;

enum class ScaleType { Minor = 0, Dorian = 1, HarmonicMinor = 2, Phrygian = 3 };
enum class ChordStyle { None, Stabs, Syncopated, Sustained, Pad };
enum class MelodyMode { Motif, Arp };
enum class BassStyle { Offbeat, Rolling, Syncopated, Afro, Garage, Sub808, LoFi, Long };
enum class DrumSpecial { None, TechnoFill, TechHouseShift, Afro332, UkgBroken, DrillRolls, TrapRolls, Sparse };

inline constexpr const char* kKeyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

// A chord token in a progression: diatonic (stacked thirds in the scale) or a borrowed major chord (e.g. bII)
struct ChordToken { int degree; int semi; int tones; };
inline ChordToken deg(int degree, int tones) { return { degree, 0, tones }; }
inline ChordToken borrowed(int semi, int tones) { return { -1, semi, tones }; }

struct Chord
{
    int rootSemi = 0;        // semitones above the key root
    int tones[6] {};         // semitones above the key root (may exceed 12)
    int numTones = 0;
};

struct DrumLaneSpec
{
    float w[16] {};          // probability of a hit on each 16th of the bar (1 = always)
    int velBase = 90, velSpread = 8, microMax = 0, offbeatAccent = 0;
    float ghostScale = 1.0f; // velocity factor for non-guaranteed hits
};

struct DrumSpec
{
    DrumLaneSpec lane[kDrumLanes];
    DrumSpecial special = DrumSpecial::None;
};

struct StyleProfile
{
    const char* id = "";
    const char* name = "";
    Genre genre = Genre::Electronic;
    float defaultBpm = 122.0f, defaultSwing = 25.0f;

    std::vector<std::pair<ScaleType, float>> scales;
    std::vector<std::array<ChordToken, 4>> progressions;

    // harmony layer
    ChordStyle chordStyle = ChordStyle::None;
    int chordTonesMin = 3, chordTonesMax = 4, chordVel = 58;
    std::vector<int> chordSteps;
    float chordHitProb = 0.8f;
    int chordLenMin = 2, chordLenMax = 4;

    // melody
    MelodyMode mode = MelodyMode::Motif;
    int motifOctave = 1;                      // 0: tonic near MIDI 60, 1: near MIDI 72
    int lowDeg = -2, highDeg = 9;             // allowed range in scale degrees from the tonic
    int minNotes = 2, maxNotes = 4;           // notes per bar
    float onsetW[16] {};                      // preferred 16th positions
    float intervalW[15] {};                   // index = interval in scale degrees + 7
    float strongChordTone = 0.8f;
    float tensionProb = 0.0f;
    int tensionIdx[2] { 1, 5 };
    bool flatTwo = false, flatSix = false;
    float chromatic = 0.0f;
    bool pentatonic = false;
    int arpGrid = 1;
    float arpOctave = 0.1f;
    int lenMin = 1, lenMax = 3;
    int melVel = 74, melVelSpread = 12;

    BassStyle bass = BassStyle::Offbeat;
    DrumSpec drums;
};

const StyleProfile& getProfile(int subgenre);
const char* genreName(int genre);
int genreOf(int subgenre);
std::vector<int> subgenresOf(int genre);
const char* scaleName(ScaleType s);

const int* scaleIntervals(ScaleType s);
int floorDiv(int a, int b);
int floorMod(int a, int b);
int degToSemi(int absDegree, ScaleType s);
Chord buildChord(const ChordToken& t, ScaleType s);
bool chordHasPc(const Chord& c, int pitchClass);
int nearestChordDegree(int degree, const Chord& c, ScaleType s, int radius = 4);

// Weighted draw; returns -1 when every weight is zero.
inline int pickWeighted(const float* w, int n, juce::Random& rng)
{
    float total = 0.0f;
    for (int i = 0; i < n; ++i) total += juce::jmax(0.0f, w[i]);
    if (total <= 0.0f) return -1;
    float r = rng.nextFloat() * total;
    for (int i = 0; i < n; ++i)
    {
        r -= juce::jmax(0.0f, w[i]);
        if (r <= 0.0f) return i;
    }
    return n - 1;
}
} // namespace yh
