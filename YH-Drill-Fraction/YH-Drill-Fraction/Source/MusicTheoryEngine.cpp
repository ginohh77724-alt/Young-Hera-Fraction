#include "MusicTheoryEngine.h"

namespace yh
{
namespace
{
    const int kScaleTable[kNumScales][7] = {
        { 0, 2, 3, 5, 7, 8, 10 },   // natural minor
        { 0, 2, 3, 5, 7, 9, 10 },   // dorian
        { 0, 2, 3, 5, 7, 8, 11 },   // harmonic minor
        { 0, 1, 3, 5, 7, 8, 10 }    // phrygian
    };

    void onsets(StyleProfile& p, float base, std::initializer_list<std::pair<int, float>> items)
    {
        for (auto& w : p.onsetW) w = base;
        for (auto& it : items) p.onsetW[it.first] = it.second;
    }

    // weights by |interval| in scale degrees: {repeat, 2nd, 3rd, 4th, 5th, 6th, 7th, octave}
    void intervals(StyleProfile& p, std::initializer_list<float> byAbs, float upBias = 1.0f)
    {
        float a[8] {};
        int i = 0;
        for (float v : byAbs) if (i < 8) a[i++] = v;
        for (int k = -7; k <= 7; ++k) p.intervalW[k + 7] = a[std::abs(k)] * (k > 0 ? upBias : 1.0f);
    }

    void on(DrumLaneSpec& l, std::initializer_list<int> steps, float prob) { for (int s : steps) l.w[s] = prob; }

    void setLane(DrumLaneSpec& l, int vel, int spread, int micro, float ghost = 1.0f, int accent = 0)
    {
        l.velBase = vel; l.velSpread = spread; l.microMax = micro; l.ghostScale = ghost; l.offbeatAccent = accent;
    }

    std::vector<StyleProfile> buildProfiles()
    {
        std::vector<StyleProfile> v;

        // ---------------------------------------------------------------- 0 Deep House
        {
            StyleProfile p; p.id = "deep_house"; p.name = "Deep House"; p.genre = Genre::Electronic;
            p.defaultBpm = 122; p.defaultSwing = 35;
            p.scales = { { ScaleType::Minor, 0.5f }, { ScaleType::Dorian, 0.5f } };
            p.progressions = { { deg(0, 4), deg(3, 4), deg(6, 4), deg(2, 4) },
                               { deg(0, 5), deg(5, 4), deg(2, 4), deg(6, 4) },
                               { deg(0, 4), deg(3, 4), deg(4, 4), deg(0, 4) },
                               { deg(0, 5), deg(0, 5), deg(5, 4), deg(6, 4) } };
            p.chordStyle = ChordStyle::Stabs; p.chordTonesMin = 4; p.chordTonesMax = 5; p.chordVel = 58;
            p.chordSteps = { 2, 6, 10, 14 }; p.chordHitProb = 0.55f; p.chordLenMin = 2; p.chordLenMax = 4;
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 9; p.minNotes = 1; p.maxNotes = 3;
            onsets(p, 0.08f, { { 2, 0.9f }, { 6, 0.9f }, { 10, 0.9f }, { 14, 0.7f }, { 3, 0.35f }, { 7, 0.3f }, { 11, 0.35f }, { 15, 0.25f }, { 0, 0.2f }, { 8, 0.15f } });
            intervals(p, { 0.08f, 0.45f, 0.28f, 0.1f, 0.06f, 0.02f, 0.01f, 0.03f });
            p.strongChordTone = 0.85f; p.lenMin = 2; p.lenMax = 8; p.melVel = 70; p.melVelSpread = 12;
            p.bass = BassStyle::Offbeat;
            auto& d = p.drums;
            on(d.lane[0], { 0, 4, 8, 12 }, 1.0f);                                setLane(d.lane[0], 108, 5, 0);
            on(d.lane[1], { 4, 12 }, 1.0f); on(d.lane[1], { 7, 10, 15 }, 0.12f); setLane(d.lane[1], 96, 8, 30, 0.5f);
            on(d.lane[2], { 1, 3, 5, 7, 9, 11, 13, 15 }, 0.7f); on(d.lane[2], { 2, 6, 10, 14 }, 0.35f); on(d.lane[2], { 0, 4, 8, 12 }, 0.08f);
            setLane(d.lane[2], 60, 10, 55, 1.0f, 8);
            on(d.lane[3], { 2, 6, 10, 14 }, 0.9f);                               setLane(d.lane[3], 82, 8, 15);
            on(d.lane[4], { 3, 5, 11, 13 }, 0.15f); on(d.lane[4], { 7, 9, 15 }, 0.2f); setLane(d.lane[4], 50, 12, 80);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 1 Melodic Techno
        {
            StyleProfile p; p.id = "melodic_techno"; p.name = "Melodic Techno"; p.genre = Genre::Electronic;
            p.defaultBpm = 126; p.defaultSwing = 8;
            p.scales = { { ScaleType::Minor, 0.5f }, { ScaleType::HarmonicMinor, 0.5f } };
            p.progressions = { { deg(0, 3), deg(5, 3), deg(2, 3), deg(6, 3) },
                               { deg(0, 3), deg(6, 3), deg(5, 3), deg(4, 3) },
                               { deg(0, 3), deg(3, 3), deg(5, 3), deg(4, 3) },
                               { deg(0, 4), deg(0, 4), deg(5, 4), deg(6, 4) },
                               { deg(0, 3), borrowed(1, 3), deg(0, 3), deg(4, 3) } };
            p.chordStyle = ChordStyle::Sustained; p.chordTonesMin = 3; p.chordTonesMax = 4; p.chordVel = 44;
            p.mode = MelodyMode::Arp; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 9; p.minNotes = 10; p.maxNotes = 14;
            onsets(p, 0.85f, { { 0, 0.95f }, { 4, 0.9f }, { 8, 0.95f }, { 12, 0.9f }, { 5, 0.7f }, { 13, 0.7f } });
            intervals(p, { 0.05f, 0.5f, 0.25f, 0.08f, 0.06f, 0.02f, 0.01f, 0.08f });
            p.strongChordTone = 0.9f; p.arpGrid = 1; p.arpOctave = 0.2f; p.lenMin = 1; p.lenMax = 2; p.melVel = 72; p.melVelSpread = 10;
            p.bass = BassStyle::Rolling;
            auto& d = p.drums; d.special = DrumSpecial::TechnoFill;
            on(d.lane[0], { 0, 4, 8, 12 }, 1.0f);                                setLane(d.lane[0], 118, 4, 0);
            on(d.lane[1], { 4, 12 }, 0.5f);                                      setLane(d.lane[1], 82, 8, 10);
            on(d.lane[2], { 1, 3, 5, 7, 9, 11, 13, 15 }, 0.9f); on(d.lane[2], { 2, 6, 10, 14 }, 0.6f); on(d.lane[2], { 0, 4, 8, 12 }, 0.25f);
            setLane(d.lane[2], 66, 8, 10, 1.0f, 10);
            on(d.lane[3], { 2, 6, 10, 14 }, 0.6f);                               setLane(d.lane[3], 80, 8, 8);
            on(d.lane[4], { 1, 3, 5, 7, 9, 11, 13, 15 }, 0.3f);                  setLane(d.lane[4], 56, 10, 10);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 2 Tech House
        {
            StyleProfile p; p.id = "tech_house"; p.name = "Tech House"; p.genre = Genre::Electronic;
            p.defaultBpm = 126; p.defaultSwing = 20;
            p.scales = { { ScaleType::Minor, 0.4f }, { ScaleType::Dorian, 0.6f } };
            p.progressions = { { deg(0, 3), deg(0, 3), deg(6, 3), deg(0, 3) },
                               { deg(0, 4), deg(3, 4), deg(0, 4), deg(3, 4) },
                               { deg(0, 3), deg(6, 3), deg(0, 3), deg(6, 3) },
                               { deg(0, 4), deg(0, 4), deg(0, 4), deg(4, 3) } };
            p.chordStyle = ChordStyle::Stabs; p.chordTonesMin = 3; p.chordTonesMax = 4; p.chordVel = 60;
            p.chordSteps = { 3, 7, 10, 14 }; p.chordHitProb = 0.6f; p.chordLenMin = 1; p.chordLenMax = 2;
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 7; p.minNotes = 3; p.maxNotes = 5;
            onsets(p, 0.12f, { { 0, 0.5f }, { 3, 0.7f }, { 6, 0.6f }, { 7, 0.5f }, { 10, 0.7f }, { 11, 0.5f }, { 14, 0.45f }, { 2, 0.35f }, { 8, 0.3f } });
            intervals(p, { 0.38f, 0.28f, 0.1f, 0.2f, 0.02f, 0.01f, 0.0f, 0.01f });
            p.strongChordTone = 0.75f; p.lenMin = 1; p.lenMax = 2; p.melVel = 78; p.melVelSpread = 14;
            p.bass = BassStyle::Syncopated;
            auto& d = p.drums; d.special = DrumSpecial::TechHouseShift;
            on(d.lane[0], { 0, 4, 8, 12 }, 1.0f);                                setLane(d.lane[0], 110, 4, 0);
            on(d.lane[1], { 4, 12 }, 1.0f); on(d.lane[1], { 7, 10, 15 }, 0.25f); setLane(d.lane[1], 100, 8, 20, 0.6f);
            for (int s = 0; s < 16; ++s) d.lane[2].w[s] = 0.55f;
            on(d.lane[2], { 2, 6, 10, 14 }, 0.75f);                              setLane(d.lane[2], 58, 10, 25, 1.0f, 10);
            on(d.lane[3], { 2, 10 }, 0.6f); on(d.lane[3], { 6, 14 }, 0.4f);      setLane(d.lane[3], 80, 8, 10);
            on(d.lane[4], { 1, 3, 5, 7, 9, 11, 13, 15 }, 0.65f); on(d.lane[4], { 2, 6, 10, 14 }, 0.5f); setLane(d.lane[4], 60, 14, 25);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 3 Afro House
        {
            StyleProfile p; p.id = "afro_house"; p.name = "Afro House"; p.genre = Genre::Electronic;
            p.defaultBpm = 122; p.defaultSwing = 28;
            p.scales = { { ScaleType::Dorian, 0.6f }, { ScaleType::Minor, 0.4f } };
            p.progressions = { { deg(0, 4), deg(3, 4), deg(0, 4), deg(6, 4) },
                               { deg(0, 3), deg(6, 3), deg(3, 3), deg(0, 3) },
                               { deg(0, 4), deg(5, 4), deg(6, 4), deg(0, 4) } };
            p.chordStyle = ChordStyle::Syncopated; p.chordTonesMin = 3; p.chordTonesMax = 4; p.chordVel = 58;
            p.chordSteps = { 0, 6, 12 }; p.chordHitProb = 0.85f; p.chordLenMin = 2; p.chordLenMax = 4;   // 3-3-2
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -1; p.highDeg = 8; p.minNotes = 3; p.maxNotes = 5;
            onsets(p, 0.1f, { { 0, 0.9f }, { 6, 0.9f }, { 12, 0.9f }, { 14, 0.6f }, { 3, 0.4f }, { 9, 0.4f }, { 4, 0.3f }, { 8, 0.3f } });
            intervals(p, { 0.12f, 0.4f, 0.3f, 0.1f, 0.06f, 0.01f, 0.0f, 0.02f });
            p.strongChordTone = 0.7f; p.pentatonic = true; p.lenMin = 1; p.lenMax = 4; p.melVel = 72; p.melVelSpread = 16;
            p.bass = BassStyle::Afro;
            auto& d = p.drums; d.special = DrumSpecial::Afro332;
            on(d.lane[0], { 0, 4, 8, 12 }, 1.0f);                                setLane(d.lane[0], 100, 5, 0);
            on(d.lane[1], { 4, 12 }, 0.6f);                                      setLane(d.lane[1], 78, 10, 25);
            for (int s = 0; s < 16; ++s) d.lane[2].w[s] = 0.9f;
            setLane(d.lane[2], 52, 14, 30);
            on(d.lane[3], { 2, 10 }, 0.5f);                                      setLane(d.lane[3], 76, 8, 15);
            on(d.lane[4], { 0, 6, 12 }, 0.8f); on(d.lane[4], { 3, 9, 15 }, 0.5f); setLane(d.lane[4], 70, 16, 30);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 4 UK Garage
        {
            StyleProfile p; p.id = "uk_garage"; p.name = "UK Garage / Future Garage"; p.genre = Genre::Electronic;
            p.defaultBpm = 132; p.defaultSwing = 55;
            p.scales = { { ScaleType::Minor, 0.5f }, { ScaleType::Dorian, 0.5f } };
            p.progressions = { { deg(0, 5), deg(5, 5), deg(3, 5), deg(6, 5) },
                               { deg(3, 5), deg(6, 5), deg(2, 5), deg(5, 5) },
                               { deg(0, 5), deg(2, 5), deg(5, 4), deg(6, 4) },
                               { deg(5, 4), deg(6, 4), deg(0, 5), deg(0, 5) } };
            p.chordStyle = ChordStyle::Syncopated; p.chordTonesMin = 4; p.chordTonesMax = 5; p.chordVel = 56;
            p.chordSteps = { 3, 6, 10, 13 }; p.chordHitProb = 0.7f; p.chordLenMin = 1; p.chordLenMax = 3;
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 9; p.minNotes = 2; p.maxNotes = 5;
            onsets(p, 0.1f, { { 0, 0.3f }, { 3, 0.5f }, { 6, 0.45f }, { 7, 0.4f }, { 10, 0.5f }, { 11, 0.4f }, { 13, 0.4f }, { 14, 0.35f } });
            intervals(p, { 0.1f, 0.5f, 0.2f, 0.08f, 0.05f, 0.02f, 0.01f, 0.04f });
            p.strongChordTone = 0.7f; p.chromatic = 0.08f; p.lenMin = 1; p.lenMax = 4; p.melVel = 70; p.melVelSpread = 14;
            p.bass = BassStyle::Garage;
            auto& d = p.drums; d.special = DrumSpecial::UkgBroken;
            on(d.lane[0], { 0 }, 1.0f); on(d.lane[0], { 10 }, 0.85f); on(d.lane[0], { 7 }, 0.25f); on(d.lane[0], { 3 }, 0.2f); setLane(d.lane[0], 104, 5, 0);
            on(d.lane[1], { 4 }, 1.0f); on(d.lane[1], { 12 }, 0.5f); on(d.lane[1], { 11 }, 0.25f); on(d.lane[1], { 13 }, 0.3f);
            on(d.lane[1], { 7, 15 }, 0.2f);                                      setLane(d.lane[1], 96, 8, 20, 0.5f);
            for (int s = 0; s < 16; ++s) d.lane[2].w[s] = 0.55f;
            on(d.lane[2], { 2, 6, 10, 14 }, 0.8f);                               setLane(d.lane[2], 58, 10, 25, 1.0f, 8);
            on(d.lane[3], { 6, 14 }, 0.3f);                                      setLane(d.lane[3], 74, 8, 10);
            on(d.lane[4], { 1, 7, 9, 15 }, 0.2f);                                setLane(d.lane[4], 52, 12, 30);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 5 UK Drill
        {
            StyleProfile p; p.id = "uk_drill"; p.name = "UK Drill"; p.genre = Genre::UrbanDrill;
            p.defaultBpm = 142; p.defaultSwing = 5;
            p.scales = { { ScaleType::Phrygian, 0.5f }, { ScaleType::HarmonicMinor, 0.3f }, { ScaleType::Minor, 0.2f } };
            p.progressions = { { deg(0, 3), borrowed(1, 3), deg(0, 3), deg(4, 3) },
                               { deg(0, 3), deg(0, 3), borrowed(1, 3), deg(0, 3) },
                               { deg(0, 3), deg(5, 3), borrowed(1, 3), deg(0, 3) },
                               { deg(0, 4), borrowed(1, 3), deg(0, 4), deg(3, 3) } };
            p.chordStyle = ChordStyle::None;
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 7; p.minNotes = 2; p.maxNotes = 4;
            onsets(p, 0.05f, { { 0, 0.8f }, { 3, 0.5f }, { 6, 0.5f }, { 8, 0.6f }, { 10, 0.5f }, { 12, 0.4f }, { 14, 0.4f } });
            intervals(p, { 0.3f, 0.35f, 0.15f, 0.08f, 0.05f, 0.03f, 0.01f, 0.03f });
            p.strongChordTone = 0.8f; p.tensionProb = 0.35f; p.tensionIdx[0] = 1; p.tensionIdx[1] = 5; p.flatTwo = true;
            p.lenMin = 1; p.lenMax = 4; p.melVel = 82; p.melVelSpread = 10;
            p.bass = BassStyle::Sub808;
            auto& d = p.drums; d.special = DrumSpecial::DrillRolls;
            on(d.lane[0], { 0 }, 1.0f); on(d.lane[0], { 7 }, 0.55f); on(d.lane[0], { 10 }, 0.75f); on(d.lane[0], { 13 }, 0.35f); on(d.lane[0], { 3 }, 0.2f);
            setLane(d.lane[0], 112, 5, 0);
            on(d.lane[1], { 8 }, 1.0f);                                          setLane(d.lane[1], 104, 6, 5);
            on(d.lane[2], { 0, 2, 4, 6, 8, 10, 12, 14 }, 0.9f); on(d.lane[2], { 1, 3, 5, 7, 9, 11, 13, 15 }, 0.25f);
            setLane(d.lane[2], 70, 10, 0);
            on(d.lane[3], { 15 }, 0.2f);                                         setLane(d.lane[3], 70, 8, 0);
            on(d.lane[4], { 5, 13 }, 0.05f);                                     setLane(d.lane[4], 60, 10, 0);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 6 Dark Trap
        {
            StyleProfile p; p.id = "dark_trap"; p.name = "Dark Trap"; p.genre = Genre::UrbanDrill;
            p.defaultBpm = 140; p.defaultSwing = 0;
            p.scales = { { ScaleType::Minor, 0.6f }, { ScaleType::Phrygian, 0.2f }, { ScaleType::HarmonicMinor, 0.2f } };
            p.progressions = { { deg(0, 3), deg(5, 3), deg(0, 3), deg(4, 3) },
                               { deg(0, 3), deg(0, 3), deg(3, 3), deg(4, 3) },
                               { deg(0, 3), borrowed(1, 3), deg(0, 3), deg(0, 3) } };
            p.chordStyle = ChordStyle::None;
            p.mode = MelodyMode::Arp; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 9; p.minNotes = 4; p.maxNotes = 7;
            onsets(p, 0.0f, { { 0, 0.95f }, { 2, 0.7f }, { 4, 0.85f }, { 6, 0.7f }, { 8, 0.9f }, { 10, 0.7f }, { 12, 0.85f }, { 14, 0.6f } });
            intervals(p, { 0.1f, 0.4f, 0.3f, 0.1f, 0.05f, 0.02f, 0.01f, 0.12f });
            p.strongChordTone = 0.9f; p.arpGrid = 2; p.arpOctave = 0.25f; p.lenMin = 2; p.lenMax = 3; p.melVel = 76; p.melVelSpread = 8;
            p.bass = BassStyle::Sub808;
            auto& d = p.drums; d.special = DrumSpecial::TrapRolls;
            on(d.lane[0], { 0 }, 1.0f); on(d.lane[0], { 6 }, 0.5f); on(d.lane[0], { 10 }, 0.6f); on(d.lane[0], { 14 }, 0.3f);
            setLane(d.lane[0], 114, 5, 0);
            on(d.lane[1], { 8 }, 1.0f);                                          setLane(d.lane[1], 108, 5, 0);
            on(d.lane[2], { 0, 2, 4, 6, 8, 10, 12, 14 }, 0.95f);                 setLane(d.lane[2], 62, 10, 0);
            on(d.lane[3], { 14 }, 0.25f);                                        setLane(d.lane[3], 72, 8, 0);
            setLane(d.lane[4], 60, 10, 0);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 7 Lo-Fi / Chillhop
        {
            StyleProfile p; p.id = "lofi_chillhop"; p.name = "Lo-Fi / Chillhop"; p.genre = Genre::AmbientChill;
            p.defaultBpm = 80; p.defaultSwing = 55;
            p.scales = { { ScaleType::Minor, 0.4f }, { ScaleType::Dorian, 0.6f } };
            p.progressions = { { deg(0, 5), deg(3, 5), deg(6, 5), deg(2, 5) },
                               { deg(3, 5), deg(6, 5), deg(0, 5), deg(0, 5) },
                               { deg(0, 5), deg(5, 5), deg(3, 5), deg(6, 5) },
                               { deg(0, 6), deg(3, 5), deg(6, 5), deg(2, 6) } };
            p.chordStyle = ChordStyle::Sustained; p.chordTonesMin = 4; p.chordTonesMax = 6; p.chordVel = 52;
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -2; p.highDeg = 9; p.minNotes = 2; p.maxNotes = 4;
            onsets(p, 0.15f, { { 0, 0.5f }, { 2, 0.4f }, { 3, 0.3f }, { 4, 0.45f }, { 6, 0.4f }, { 8, 0.45f }, { 10, 0.4f }, { 12, 0.4f }, { 14, 0.3f } });
            intervals(p, { 0.1f, 0.45f, 0.28f, 0.08f, 0.05f, 0.02f, 0.01f, 0.01f });
            p.strongChordTone = 0.75f; p.chromatic = 0.15f; p.lenMin = 2; p.lenMax = 6; p.melVel = 62; p.melVelSpread = 16;
            p.bass = BassStyle::LoFi;
            auto& d = p.drums;
            on(d.lane[0], { 0 }, 1.0f); on(d.lane[0], { 10 }, 0.8f); on(d.lane[0], { 7 }, 0.35f); setLane(d.lane[0], 100, 6, 60);
            on(d.lane[1], { 4, 12 }, 1.0f); on(d.lane[1], { 7, 9, 15 }, 0.2f);   setLane(d.lane[1], 88, 8, 110, 0.45f);
            on(d.lane[2], { 0, 2, 4, 6, 8, 10, 12, 14 }, 0.8f);                  setLane(d.lane[2], 48, 12, 90, 1.0f, 6);
            on(d.lane[3], { 14 }, 0.15f);                                        setLane(d.lane[3], 60, 8, 60);
            on(d.lane[4], { 5, 13 }, 0.12f);                                     setLane(d.lane[4], 44, 10, 90);
            v.push_back(p);
        }
        // ---------------------------------------------------------------- 8 Organic Downtempo
        {
            StyleProfile p; p.id = "organic_downtempo"; p.name = "Organic Downtempo"; p.genre = Genre::AmbientChill;
            p.defaultBpm = 90; p.defaultSwing = 30;
            p.scales = { { ScaleType::Dorian, 0.5f }, { ScaleType::Minor, 0.5f } };
            p.progressions = { { deg(0, 4), deg(5, 4), deg(3, 4), deg(6, 4) },
                               { deg(0, 5), deg(6, 4), deg(5, 4), deg(6, 4) },
                               { deg(0, 4), deg(3, 4), deg(6, 4), deg(0, 4) } };
            p.chordStyle = ChordStyle::Pad; p.chordTonesMin = 4; p.chordTonesMax = 5; p.chordVel = 48;
            p.mode = MelodyMode::Motif; p.motifOctave = 1; p.lowDeg = -3; p.highDeg = 10; p.minNotes = 1; p.maxNotes = 2;
            onsets(p, 0.1f, { { 0, 0.6f }, { 4, 0.4f }, { 8, 0.5f }, { 12, 0.4f }, { 6, 0.25f }, { 10, 0.25f } });
            intervals(p, { 0.05f, 0.25f, 0.25f, 0.18f, 0.15f, 0.06f, 0.03f, 0.08f });
            p.strongChordTone = 0.8f; p.lenMin = 4; p.lenMax = 12; p.melVel = 64; p.melVelSpread = 10;
            p.bass = BassStyle::Long;
            auto& d = p.drums; d.special = DrumSpecial::Sparse;
            on(d.lane[0], { 0 }, 1.0f); on(d.lane[0], { 10 }, 0.5f);             setLane(d.lane[0], 92, 6, 40);
            on(d.lane[1], { 12 }, 0.8f); on(d.lane[1], { 4 }, 0.3f);             setLane(d.lane[1], 70, 8, 60, 0.7f);
            on(d.lane[2], { 2, 6, 10, 14 }, 0.5f);                               setLane(d.lane[2], 40, 10, 80);
            on(d.lane[4], { 3, 5, 7, 11, 13 }, 0.3f);                            setLane(d.lane[4], 44, 12, 100);
            v.push_back(p);
        }
        return v;
    }
}

const StyleProfile& getProfile(int subgenre)
{
    static const std::vector<StyleProfile> profiles = buildProfiles();
    return profiles[(size_t) juce::jlimit(0, kNumSubgenres - 1, subgenre)];
}

const char* genreName(int g)
{
    static const char* names[kNumGenres] = { "ELECTRONIC", "URBAN / DRILL", "AMBIENT / CHILL" };
    return names[juce::jlimit(0, kNumGenres - 1, g)];
}

int genreOf(int subgenre) { return (int) getProfile(subgenre).genre; }

std::vector<int> subgenresOf(int genre)
{
    std::vector<int> r;
    for (int i = 0; i < kNumSubgenres; ++i) if (genreOf(i) == genre) r.push_back(i);
    return r;
}

const char* scaleName(ScaleType s)
{
    static const char* n[kNumScales] = { "Minor", "Dorian", "Harmonic Minor", "Phrygian" };
    return n[(int) s];
}

const int* scaleIntervals(ScaleType s) { return kScaleTable[juce::jlimit(0, kNumScales - 1, (int) s)]; }

int floorDiv(int a, int b) { int q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) --q; return q; }
int floorMod(int a, int b) { return a - floorDiv(a, b) * b; }

int degToSemi(int d, ScaleType s) { return floorDiv(d, 7) * 12 + scaleIntervals(s)[floorMod(d, 7)]; }

Chord buildChord(const ChordToken& t, ScaleType s)
{
    Chord c;
    const int* sc = scaleIntervals(s);
    if (t.degree >= 0)
    {
        c.rootSemi = sc[t.degree % 7];
        c.numTones = juce::jlimit(3, 6, t.tones);
        for (int k = 0; k < c.numTones; ++k)
        {
            const int idx = t.degree + 2 * k;
            c.tones[k] = sc[idx % 7] + 12 * (idx / 7);
        }
    }
    else
    {
        static const int major[4] = { 0, 4, 7, 11 };
        c.rootSemi = t.semi;
        c.numTones = juce::jlimit(3, 4, t.tones);
        for (int k = 0; k < c.numTones; ++k) c.tones[k] = t.semi + major[k];
    }
    return c;
}

bool chordHasPc(const Chord& c, int pc)
{
    for (int k = 0; k < c.numTones; ++k) if (floorMod(c.tones[k], 12) == pc) return true;
    return false;
}

int nearestChordDegree(int degree, const Chord& c, ScaleType s, int radius)
{
    for (int d = 0; d <= radius; ++d)
        for (int sgn : { 1, -1 })
        {
            const int cand = degree + sgn * d;
            if (chordHasPc(c, floorMod(degToSemi(cand, s), 12))) return cand;
        }
    return degree;
}
} // namespace yh
