#pragma once

#include "BusChain.h"
#include "DeepHouseNeverRepeatEngine.h"
#include "IndependentStemExporter.h"
#include "MidiStyleTrainer.h"
#include "MusicTheoryEngine.h"
#include "PatternPlayback.h"
#include "SamplerCore.h"
#include "ThreeFolderSoundLoader.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace yh
{
namespace ids
{
    inline constexpr const char* bpm = "bpm";
    inline constexpr const char* swing = "swing";
    inline constexpr const char* subgenre = "subgenre";
    inline constexpr const char* key = "key";
    inline constexpr const char* scale = "scale";
    inline constexpr const char* trainedMix = "trainedMix";
    inline constexpr const char* evolve = "evolve";
    inline constexpr const char* midiToPianoRoll = "midiToPianoRoll";
    inline constexpr const char* drumsLevel = "drumsLevel";
    inline constexpr const char* bassLevel = "bassLevel";
    inline constexpr const char* melodyLevel = "melodyLevel";
    inline constexpr const char* master = "master";
    inline constexpr const char* fusionOn = "fusionOn";
    inline constexpr const char* fusionMode = "fusionMode";
    inline constexpr const char* fusionMix = "fusionMix";
    inline constexpr const char* fusionDrive = "fusionDrive";
    inline constexpr const char* fusionDensity = "fusionDensity";
    inline constexpr const char* eqOn = "eqOn";
    inline constexpr const char* eqLfGain = "eqLfGain";
    inline constexpr const char* eqLfFreq = "eqLfFreq";
    inline constexpr const char* eqLmGain = "eqLmGain";
    inline constexpr const char* eqLmFreq = "eqLmFreq";
    inline constexpr const char* eqHmGain = "eqHmGain";
    inline constexpr const char* eqHmFreq = "eqHmFreq";
    inline constexpr const char* eqHfGain = "eqHfGain";
    inline constexpr const char* eqHfFreq = "eqHfFreq";
    inline constexpr const char* compOn = "compOn";
    inline constexpr const char* compThresh = "compThresh";
    inline constexpr const char* compRatio = "compRatio";
    inline constexpr const char* compAttack = "compAttack";
    inline constexpr const char* compRelease = "compRelease";
    inline constexpr const char* compMakeup = "compMakeup";
}

struct ParamPtrs
{
    std::atomic<float> *bpm, *swing, *subgenre, *key, *scale, *trainedMix, *evolve, *midiToPianoRoll, *drumsLevel, *bassLevel, *melodyLevel, *master,
        *fusionOn, *fusionMode, *fusionMix, *fusionDrive, *fusionDensity,
        *eqOn, *eqLfGain, *eqLfFreq, *eqLmGain, *eqLmFreq, *eqHmGain, *eqHmFreq, *eqHfGain, *eqHfFreq,
        *compOn, *compThresh, *compRatio, *compAttack, *compRelease, *compMakeup;
};

class YHProcessor : public juce::AudioProcessor,
                    public juce::ChangeBroadcaster,
                    private juce::Timer
{
public:
    YHProcessor();
    ~YHProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "YH - Drill Fraction"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    //== message-thread API used by the editor ==
    void generatePattern();                                   // GENERATE button
    void loadFolder(Stem slot, const juce::File& folder);     // LOAD DRUM KIT / BASS KIT / LOAD SOUNDS
    juce::String describeBank(Stem slot) const;
    juce::AudioBuffer<float> renderStem(Stem stem) const;
    juce::File exportStemToTemp(Stem stem);                   // for drag-to-pattern
    bool saveStemTo(Stem stem, const juce::File& file);
    juce::File exportMidiToTemp(Stem stem);
    bool saveMidiTo(Stem stem, const juce::File& file);
    int currentSubgenre() const { return juce::jlimit(0, kNumSubgenres - 1, (int) pp.subgenre->load()); }
    juce::String styleTag() const;
    void trainMelody(const juce::File& folder, MidiStyleTrainer::Done done);
    void trainDrums(const juce::File& folder, MidiStyleTrainer::Done done);
    juce::String trainerStatus() const { return trainer.status(currentSubgenre()); }
    double renderSampleRate() const { return currentSampleRate > 0.0 ? currentSampleRate : 44100.0; }

    void setChainOrder(const std::array<int, 3>& order);
    std::array<int, 3> getChainOrder() const { return chain.getOrder(); }

    juce::AudioProcessorValueTreeState apvts;
    DraggableBusChain chain;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void restoreExtrasFromState();

    // audio thread helpers
    void refreshShared();
    void runInternalGenerator(const BankPtrs& banks, int n, bool haveHost, bool hostPlaying,
                              double hostPpq, double bpm);
    void handleIncomingMidi(juce::MidiBuffer& midi, const BankPtrs& banks);
    void queueMidi(bool on, int note, int vel, int time);
    void flushMidiOut(juce::MidiBuffer& midi, int n);
    void updateChainParams();

    ParamPtrs pp {};
    DeepHouseNeverRepeatEngine engine;
    ThreeFolderSoundLoader loader;
    MidiStyleTrainer trainer;
    int lastSubgenre = -1;
    SamplePlayer drums, bass, melody;

    std::array<std::shared_ptr<const SoundBank>, 3> localBanks;
    std::array<uint32_t, 3> localBankVersion { 0, 0, 0 };
    Snapshot localSnap, incomingSnap;
    bool hasIncoming = false;
    uint32_t localSnapVersion = 0;

    double currentSampleRate = 44100.0;
    double internalPpq = 0.0;
    int loopCounter = 0;
    bool lastPianoRollMode = false;
    std::atomic<bool> needsEvolve { false };
    std::atomic<float> effectiveBpm { 122.0f };

    struct PendingMidi { int timeLeft = 0; int note = 0; int vel = 0; bool on = false; bool used = false; };
    std::array<PendingMidi, 128> pendingMidi;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(YHProcessor)
};
} // namespace yh
