#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace yh
{
namespace
{
    constexpr int kDrumMidiNotes[kDrumLanes] = { 48, 50, 52, 53, 55 };   // C4 D4 E4 F4 G4 in FL naming

    int drumLaneForNote(int note)
    {
        for (int i = 0; i < kDrumLanes; ++i) if (kDrumMidiNotes[i] == note) return i;
        return -1;
    }

    juce::String folderKey(int slot) { return "folder" + juce::String(slot); }

    float levelToGain(float db) { return db <= -35.9f ? 0.0f : juce::Decibels::decibelsToGain(db); }
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout YHProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using B = juce::AudioParameterBool;
    using C = juce::AudioParameterChoice;

    auto pid = [](const char* id) { return juce::ParameterID { id, 1 }; };

    auto fl = [&](const char* id, const juce::String& name, float lo, float hi, float step, float def,
                  const juce::String& unit, int decimals, bool logSkew = false)
    {
        juce::NormalisableRange<float> range(lo, hi, step);
        if (logSkew) range.setSkewForCentre(std::sqrt(lo * hi));
        return std::make_unique<F>(pid(id), name, range, def,
                                   juce::AudioParameterFloatAttributes()
                                       .withLabel(unit)
                                       .withStringFromValueFunction([unit, decimals](float v, int) { return juce::String(v, decimals) + unit; }));
    };

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    {
        juce::StringArray subs;
        for (int i = 0; i < kNumSubgenres; ++i) subs.add(getProfile(i).name);
        layout.add(std::make_unique<C>(pid(ids::subgenre), "Subgenre", subs, 0));
    }
    layout.add(std::make_unique<C>(pid(ids::key), "Key", juce::StringArray { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    layout.add(std::make_unique<C>(pid(ids::scale), "Scale", juce::StringArray { "Auto", "Minor", "Dorian", "Harmonic Minor", "Phrygian" }, 0));
    layout.add(fl(ids::trainedMix, "Style AI / Trained %", 0.0f, 100.0f, 1.0f, 50.0f, " %", 0));

    layout.add(fl(ids::bpm, "Internal BPM", 60.0f, 160.0f, 0.1f, 122.0f, "", 1));
    layout.add(fl(ids::swing, "Swing", 0.0f, 100.0f, 1.0f, 25.0f, " %", 0));
    layout.add(std::make_unique<C>(pid(ids::evolve), "Auto Generate", juce::StringArray { "Off", "1 loop", "2 loops", "4 loops", "8 loops" }, 0));
    layout.add(std::make_unique<B>(pid(ids::midiToPianoRoll), "MIDI To Piano Roll", false));

    layout.add(fl(ids::drumsLevel, "Drums Level", -36.0f, 6.0f, 0.1f, 0.0f, " dB", 1));
    layout.add(fl(ids::bassLevel, "Bass Level", -36.0f, 6.0f, 0.1f, 0.0f, " dB", 1));
    layout.add(fl(ids::melodyLevel, "Melody Level", -36.0f, 6.0f, 0.1f, -3.0f, " dB", 1));
    layout.add(fl(ids::master, "Master", -24.0f, 6.0f, 0.1f, 0.0f, " dB", 1));

    layout.add(std::make_unique<B>(pid(ids::fusionOn), "Fusion On", true));
    layout.add(std::make_unique<C>(pid(ids::fusionMode), "Fusion Mode", juce::StringArray { "Limpio", "Vintage", "Punch" }, 1));
    layout.add(fl(ids::fusionMix, "Fusion Mix", 1.0f, 100.0f, 1.0f, 35.0f, "", 0));
    layout.add(fl(ids::fusionDrive, "Fusion Drive", 0.0f, 100.0f, 1.0f, 30.0f, "", 0));
    layout.add(fl(ids::fusionDensity, "Fusion Density", 0.0f, 100.0f, 1.0f, 40.0f, "", 0));

    layout.add(std::make_unique<B>(pid(ids::eqOn), "SSL EQ On", true));
    layout.add(fl(ids::eqLfGain, "EQ LF Gain", -15.0f, 15.0f, 0.1f, 0.0f, " dB", 1));
    layout.add(fl(ids::eqLfFreq, "EQ LF Freq", 30.0f, 450.0f, 1.0f, 80.0f, " Hz", 0, true));
    layout.add(fl(ids::eqLmGain, "EQ LMF Gain", -15.0f, 15.0f, 0.1f, 0.0f, " dB", 1));
    layout.add(fl(ids::eqLmFreq, "EQ LMF Freq", 200.0f, 2500.0f, 1.0f, 600.0f, " Hz", 0, true));
    layout.add(fl(ids::eqHmGain, "EQ HMF Gain", -15.0f, 15.0f, 0.1f, 0.0f, " dB", 1));
    layout.add(fl(ids::eqHmFreq, "EQ HMF Freq", 600.0f, 7000.0f, 1.0f, 3000.0f, " Hz", 0, true));
    layout.add(fl(ids::eqHfGain, "EQ HF Gain", -15.0f, 15.0f, 0.1f, 0.0f, " dB", 1));
    layout.add(fl(ids::eqHfFreq, "EQ HF Freq", 1500.0f, 16000.0f, 1.0f, 10000.0f, " Hz", 0, true));

    layout.add(std::make_unique<B>(pid(ids::compOn), "SSL Comp On", true));
    layout.add(fl(ids::compThresh, "Comp Threshold", -30.0f, 0.0f, 0.1f, -12.0f, " dB", 1));
    layout.add(std::make_unique<C>(pid(ids::compRatio), "Comp Ratio", juce::StringArray { "2:1", "4:1", "10:1" }, 1));
    layout.add(std::make_unique<C>(pid(ids::compAttack), "Comp Attack (ms)", juce::StringArray { "0.1", "0.3", "1", "3", "10", "30" }, 3));
    layout.add(std::make_unique<C>(pid(ids::compRelease), "Comp Release (s)", juce::StringArray { "0.1", "0.3", "0.6", "1.2", "Auto" }, 4));
    layout.add(fl(ids::compMakeup, "Comp Makeup", 0.0f, 15.0f, 0.1f, 0.0f, " dB", 1));

    return layout;
}

//==============================================================================
YHProcessor::YHProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "STATE", createLayout())
{
    auto g = [this](const char* id) { return apvts.getRawParameterValue(id); };
    pp.subgenre = g(ids::subgenre); pp.key = g(ids::key); pp.scale = g(ids::scale); pp.trainedMix = g(ids::trainedMix);
    pp.bpm = g(ids::bpm); pp.swing = g(ids::swing); pp.evolve = g(ids::evolve);
    pp.midiToPianoRoll = g(ids::midiToPianoRoll);
    pp.drumsLevel = g(ids::drumsLevel); pp.bassLevel = g(ids::bassLevel); pp.melodyLevel = g(ids::melodyLevel);
    pp.master = g(ids::master);
    pp.fusionOn = g(ids::fusionOn); pp.fusionMode = g(ids::fusionMode); pp.fusionMix = g(ids::fusionMix);
    pp.fusionDrive = g(ids::fusionDrive); pp.fusionDensity = g(ids::fusionDensity);
    pp.eqOn = g(ids::eqOn);
    pp.eqLfGain = g(ids::eqLfGain); pp.eqLfFreq = g(ids::eqLfFreq);
    pp.eqLmGain = g(ids::eqLmGain); pp.eqLmFreq = g(ids::eqLmFreq);
    pp.eqHmGain = g(ids::eqHmGain); pp.eqHmFreq = g(ids::eqHmFreq);
    pp.eqHfGain = g(ids::eqHfGain); pp.eqHfFreq = g(ids::eqHfFreq);
    pp.compOn = g(ids::compOn); pp.compThresh = g(ids::compThresh); pp.compRatio = g(ids::compRatio);
    pp.compAttack = g(ids::compAttack); pp.compRelease = g(ids::compRelease); pp.compMakeup = g(ids::compMakeup);

    chain.setOrder({ 0, 1, 2 });
    generatePattern();
    startTimerHz(30);
}

YHProcessor::~YHProcessor() { stopTimer(); }

void YHProcessor::timerCallback()
{
    const int sub = currentSubgenre();
    if (sub != lastSubgenre)
    {
        const bool firstTime = lastSubgenre < 0;
        lastSubgenre = sub;
        if (!firstTime)
        {
            // a new style brings its own typical tempo (standalone) and swing
            const auto& prof = getProfile(sub);
            if (auto* sw = apvts.getParameter(ids::swing)) sw->setValueNotifyingHost(sw->convertTo0to1(prof.defaultSwing));
            if (auto* bp = apvts.getParameter(ids::bpm)) bp->setValueNotifyingHost(bp->convertTo0to1(prof.defaultBpm));
            generatePattern();
        }
    }
    if (needsEvolve.exchange(false)) generatePattern();
}

bool YHProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void YHProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate;
    drums.prepare(sampleRate);
    bass.prepare(sampleRate);
    melody.prepare(sampleRate);
    chain.prepare(sampleRate);
    internalPpq = 0.0;
    loopCounter = 0;
    for (auto& p : pendingMidi) p.used = false;
}

//==============================================================================
void YHProcessor::refreshShared()
{
    SamplePlayer* players[3] = { &drums, &bass, &melody };
    for (int i = 0; i < 3; ++i)
    {
        if (loader.version((Stem) i) == localBankVersion[(size_t) i]) continue;
        uint32_t v = 0;
        if (auto b = loader.tryFetch((Stem) i, v))
        {
            players[i]->reset();                         // voices point into the old bank
            localBanks[(size_t) i] = std::move(b);       // old bank stays alive in loader.retired
            localBankVersion[(size_t) i] = v;
        }
    }

    Snapshot s;
    uint32_t ver = localSnapVersion;
    if (engine.fetchIfNew(ver, s))
    {
        incomingSnap = s;
        hasIncoming = true;
        localSnapVersion = ver;
    }
}

void YHProcessor::queueMidi(bool on, int note, int vel, int time)
{
    for (auto& p : pendingMidi)
        if (!p.used) { p = { juce::jmax(0, time), note, vel, on, true }; return; }
}

void YHProcessor::flushMidiOut(juce::MidiBuffer& midi, int n)
{
    for (auto& p : pendingMidi)
    {
        if (!p.used) continue;
        if (p.timeLeft < n)
        {
            midi.addEvent(p.on ? juce::MidiMessage::noteOn(1, p.note, (juce::uint8) p.vel)
                               : juce::MidiMessage::noteOff(1, p.note),
                          p.timeLeft);
            p.used = false;
        }
        else
            p.timeLeft -= n;
    }
}

void YHProcessor::runInternalGenerator(const BankPtrs& banks, int n, bool haveHost, bool hostPlaying,
                                       double hostPpq, double bpm)
{
    const bool running = haveHost ? hostPlaying : true;
    if (!running) return;

    const double spp = currentSampleRate * 60.0 / bpm;     // samples per quarter note
    const double ppqStart = haveHost ? hostPpq : internalPpq;
    const double ppqEnd = ppqStart + (double) n / spp;
    const double stepPpq = 0.25;
    const double sps = spp * stepPpq;
    const float swing = pp.swing->load() / 100.0f;

    static const int evolveEvery[] = { 0, 1, 2, 4, 8 };

    auto onNote = [this](NoteKind kind, int note, int vel, int delay, int len)
    {
        const int midiNote = kind == NoteKind::Drum ? kDrumMidiNotes[note] : note;
        queueMidi(true, midiNote, vel, delay);
        queueMidi(false, midiNote, 0, delay + (kind == NoteKind::Drum ? 2000 : len));
    };

    double next = std::ceil(ppqStart / stepPpq - 1.0e-9) * stepPpq;
    while (next < ppqEnd - 1.0e-9)
    {
        const long long idx = (long long) std::llround(next / stepPpq);
        const int step = (int) (((idx % kSteps) + kSteps) % kSteps);
        const int offset = juce::jmax(0, (int) std::floor((next - ppqStart) * spp));

        if (step == 0 || !localSnap.valid)
        {
            if (hasIncoming) { localSnap = incomingSnap; hasIncoming = false; }
            if (step == 0)
            {
                ++loopCounter;
                const int every = evolveEvery[juce::jlimit(0, 4, (int) pp.evolve->load())];
                if (every > 0 && loopCounter % every == 0) needsEvolve.store(true);
            }
        }

        if (localSnap.valid)
            triggerStep(localSnap, step, banks, &drums, &bass, &melody, sps, swing, offset, onNote);

        next += stepPpq;
    }

    if (!haveHost) internalPpq = ppqEnd;
}

void YHProcessor::handleIncomingMidi(juce::MidiBuffer& midi, const BankPtrs& banks)
{
    // Piano roll map: C2-B3 (24-47) bass | C4 kick, D4 clap, E4 closed hat, F4 open hat, G4 perc | C5 and up melody
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        const int pos = meta.samplePosition;

        if (msg.isNoteOn())
        {
            const int note = msg.getNoteNumber();
            const int vel = msg.getVelocity();
            const float gain = velocityToGain(vel);

            if (note >= 24 && note <= 47 && banks.bass != nullptr)
            {
                if (const Sample* s = banks.bass->get(0, localSnap.bassSample))
                    bass.trigger(s, std::pow(2.0, (note - s->rootNote) / 12.0), gain, pos, -1, 100, note);
            }
            else if (note >= 60 && note <= 95 && banks.melody != nullptr)
            {
                if (const Sample* s = banks.melody->get(0, localSnap.melodySample))
                    melody.trigger(s, std::pow(2.0, (note - s->rootNote) / 12.0), gain * 0.7f, pos, -1, -1, note);
            }
            else if (banks.drums != nullptr)
            {
                const int lane = drumLaneForNote(note);
                if (lane >= 0)
                    if (const Sample* s = banks.drums->get(lane, localSnap.drumSample[lane]))
                        drums.trigger(s, 1.0, gain, pos, -1, (lane == 2 || lane == 3) ? 1 : -1);
            }
        }
        else if (msg.isNoteOff())
        {
            bass.noteOff(msg.getNoteNumber(), pos);
            melody.noteOff(msg.getNoteNumber(), pos);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            bass.reset();
            melody.reset();
        }
    }
}

void YHProcessor::updateChainParams()
{
    chain.fusion.enabled.store(pp.fusionOn->load() > 0.5f);
    chain.fusion.setParams((int) pp.fusionMode->load(), pp.fusionMix->load() / 100.0f,
                           pp.fusionDrive->load() / 100.0f, pp.fusionDensity->load() / 100.0f);

    chain.eq.enabled.store(pp.eqOn->load() > 0.5f);
    chain.eq.setParams(pp.eqLfGain->load(), pp.eqLfFreq->load(), pp.eqLmGain->load(), pp.eqLmFreq->load(),
                       pp.eqHmGain->load(), pp.eqHmFreq->load(), pp.eqHfGain->load(), pp.eqHfFreq->load());

    static const float ratios[] = { 2.0f, 4.0f, 10.0f };
    static const float attacks[] = { 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f };
    static const float releases[] = { 100.0f, 300.0f, 600.0f, 1200.0f, 450.0f };   // "Auto" = simplified fixed 450 ms
    chain.comp.enabled.store(pp.compOn->load() > 0.5f);
    chain.comp.setParams(pp.compThresh->load(),
                         ratios[juce::jlimit(0, 2, (int) pp.compRatio->load())],
                         attacks[juce::jlimit(0, 5, (int) pp.compAttack->load())],
                         releases[juce::jlimit(0, 4, (int) pp.compRelease->load())],
                         pp.compMakeup->load());
}

void YHProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (buffer.getNumChannels() < 2 || n == 0) { midi.clear(); return; }

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getWritePointer(1);

    refreshShared();

    const bool pianoRoll = pp.midiToPianoRoll->load() > 0.5f;
    if (pianoRoll != lastPianoRollMode)
    {
        lastPianoRollMode = pianoRoll;
        drums.reset(); bass.reset(); melody.reset();
        for (auto& p : pendingMidi) p.used = false;
    }

    const BankPtrs banks { localBanks[0].get(), localBanks[1].get(), localBanks[2].get() };

    double bpm = pp.bpm->load();
    bool haveHost = false, hostPlaying = false;
    double hostPpq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (pos->getPpqPosition().hasValue())
            {
                haveHost = true;
                hostPlaying = pos->getIsPlaying();
                hostPpq = *pos->getPpqPosition();
                if (pos->getBpm().hasValue()) bpm = *pos->getBpm();
            }
    bpm = juce::jlimit(20.0, 300.0, bpm);
    effectiveBpm.store((float) bpm);

    // Mutual exclusion: the internal generator and the piano roll never sound together.
    if (pianoRoll)
    {
        if (hasIncoming) { localSnap = incomingSnap; hasIncoming = false; }
        handleIncomingMidi(midi, banks);
        midi.clear();
    }
    else
    {
        midi.clear();
        runInternalGenerator(banks, n, haveHost, hostPlaying, hostPpq, bpm);
        flushMidiOut(midi, n);
    }

    drums.render(L, R, n, levelToGain(pp.drumsLevel->load()));
    bass.render(L, R, n, levelToGain(pp.bassLevel->load()));
    melody.render(L, R, n, levelToGain(pp.melodyLevel->load()));

    updateChainParams();
    chain.process(L, R, n);

    buffer.applyGain(juce::Decibels::decibelsToGain(pp.master->load()));
}

//==============================================================================
void YHProcessor::generatePattern()
{
    GenerateRequest req;
    req.subgenre = currentSubgenre();
    req.keyChoice = (int) pp.key->load();
    req.scaleChoice = (int) pp.scale->load();
    req.trainedMix = pp.trainedMix->load() / 100.0f;
    req.melodyModel = trainer.melody(req.subgenre);
    req.drumModel = trainer.drums(req.subgenre);
    engine.publish(engine.generate(loader.counts(), req));
    sendChangeMessage();
}

juce::String YHProcessor::styleTag() const
{
    return juce::String(getProfile(currentSubgenre()).id);
}

void YHProcessor::trainMelody(const juce::File& folder, MidiStyleTrainer::Done done)
{
    trainer.trainMelodyAsync(currentSubgenre(), folder, [this, done](bool ok, const juce::String& msg)
    {
        if (ok) generatePattern();
        if (done) done(ok, msg);
    });
}

void YHProcessor::trainDrums(const juce::File& folder, MidiStyleTrainer::Done done)
{
    trainer.trainDrumsAsync(currentSubgenre(), folder, [this, done](bool ok, const juce::String& msg)
    {
        if (ok) generatePattern();
        if (done) done(ok, msg);
    });
}

juce::File YHProcessor::exportMidiToTemp(Stem stem)
{
    return IndependentStemExporter::exportMidiToTemp(stem, engine.current(), effectiveBpm.load(),
                                                     pp.swing->load() / 100.0f, styleTag());
}

bool YHProcessor::saveMidiTo(Stem stem, const juce::File& file)
{
    return IndependentStemExporter::writeMidi(stem, engine.current(), effectiveBpm.load(),
                                              pp.swing->load() / 100.0f, file);
}

void YHProcessor::loadFolder(Stem slot, const juce::File& folder)
{
    apvts.state.setProperty(folderKey((int) slot), folder.getFullPathName(), nullptr);
    loader.loadFolderAsync(slot, folder, [this](int) { generatePattern(); });
}

juce::String YHProcessor::describeBank(Stem slot) const
{
    auto bank = loader.get(slot);
    if (bank == nullptr) return "No folder loaded";
    return bank->folderName + "  -  " + juce::String(bank->totalCount()) + " sounds";
}

juce::AudioBuffer<float> YHProcessor::renderStem(Stem stem) const
{
    const auto snap = engine.current();
    auto bank = loader.get(stem);
    return IndependentStemExporter::render(stem, snap, bank.get(), effectiveBpm.load(),
                                           pp.swing->load() / 100.0f, renderSampleRate());
}

juce::File YHProcessor::exportStemToTemp(Stem stem)
{
    const auto buf = renderStem(stem);
    if (buf.getNumSamples() == 0) return {};
    return IndependentStemExporter::exportToTemp(buf, renderSampleRate(), stem,
                                                 (int) std::lround(effectiveBpm.load()), engine.current().serial, styleTag());
}

bool YHProcessor::saveStemTo(Stem stem, const juce::File& file)
{
    return IndependentStemExporter::writeWav(renderStem(stem), renderSampleRate(), file);
}

void YHProcessor::setChainOrder(const std::array<int, 3>& order)
{
    chain.setOrder(order);
    apvts.state.setProperty("chainOrder", juce::String(order[0]) + "," + juce::String(order[1]) + "," + juce::String(order[2]), nullptr);
}

//==============================================================================
void YHProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void YHProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
        {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            lastSubgenre = currentSubgenre();     // keep the restored swing / tempo
            restoreExtrasFromState();
        }
}

void YHProcessor::restoreExtrasFromState()
{
    const auto tokens = juce::StringArray::fromTokens(apvts.state.getProperty("chainOrder").toString(), ",", "");
    if (tokens.size() == 3)
        chain.setOrder({ tokens[0].getIntValue(), tokens[1].getIntValue(), tokens[2].getIntValue() });

    for (int i = 0; i < 3; ++i)
    {
        const auto path = apvts.state.getProperty(folderKey(i)).toString();
        const juce::File f(path);
        if (path.isNotEmpty() && f.isDirectory())
            loader.loadFolderAsync((Stem) i, f, [this](int) { generatePattern(); });
    }
    sendChangeMessage();
}

juce::AudioProcessorEditor* YHProcessor::createEditor() { return new YHEditor(*this); }
} // namespace yh

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new yh::YHProcessor(); }
