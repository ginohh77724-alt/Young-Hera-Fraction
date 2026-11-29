#include "IndependentStemExporter.h"
#include "PatternPlayback.h"

namespace yh
{
juce::String IndependentStemExporter::stemName(Stem s)
{
    return s == Stem::Drums ? "Drums" : (s == Stem::Bass ? "Bass" : "Melody");
}

juce::AudioBuffer<float> IndependentStemExporter::render(Stem stem, const Snapshot& snap, const SoundBank* bank,
                                                         double bpm, float swing01, double sr)
{
    if (!snap.valid || bank == nullptr || bank->totalCount() == 0 || bpm < 20.0 || sr < 8000.0) return {};

    const double sps = sr * 60.0 / bpm / 4.0;                    // samples per 16th
    const int total = (int) std::llround(sps * kSteps);
    const int tail = (int) (sr * 1.5);

    juce::AudioBuffer<float> out(2, total + tail);
    out.clear();

    SamplePlayer player;
    player.prepare(sr);

    BankPtrs banks;
    SamplePlayer *d = nullptr, *b = nullptr, *m = nullptr;
    if (stem == Stem::Drums)       { banks.drums = bank;  d = &player; }
    else if (stem == Stem::Bass)   { banks.bass = bank;   b = &player; }
    else                           { banks.melody = bank; m = &player; }

    auto noop = [](NoteKind, int, int, int, int) {};

    for (int step = 0; step < kSteps; ++step)
    {
        const int start = (int) std::llround(step * sps);
        const int end = (int) std::llround((step + 1) * sps);
        triggerStep(snap, step, banks, d, b, m, sps, swing01, 0, noop);
        player.render(out.getWritePointer(0) + start, out.getWritePointer(1) + start, end - start, 1.0f);
    }
    player.render(out.getWritePointer(0) + total, out.getWritePointer(1) + total, tail, 1.0f);

    // fold the tail back onto the beginning so the loop is seamless
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* p = out.getWritePointer(ch);
        for (int i = 0; i < tail; ++i) p[i] += p[total + i];
    }
    out.setSize(2, total, true);

    const float peak = out.getMagnitude(0, total);
    if (peak > 0.99f) out.applyGain(0.99f / peak);
    return out;
}

bool IndependentStemExporter::writeWav(const juce::AudioBuffer<float>& buffer, double sampleRate, const juce::File& file)
{
    if (buffer.getNumSamples() == 0) return false;
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr) return false;

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), sampleRate, 2, 24, {}, 0));
    if (writer == nullptr) return false;
    stream.release();   // the writer now owns the stream

    return writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
}

juce::File IndependentStemExporter::exportToTemp(const juce::AudioBuffer<float>& buffer, double sampleRate,
                                                 Stem stem, int bpm, uint32_t serial, const juce::String& tag)
{
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("YH_DrillFraction");
    dir.createDirectory();
    auto file = dir.getChildFile("YH_" + tag + "_" + stemName(stem) + "_" + juce::String(bpm) + "bpm_"
                                 + juce::String(serial).paddedLeft('0', 4) + ".wav");
    return writeWav(buffer, sampleRate, file) ? file : juce::File();
}

bool IndependentStemExporter::writeMidi(Stem stem, const Snapshot& snap, double bpm, float swing01, const juce::File& file)
{
    if (!snap.valid || bpm < 20.0) return false;

    constexpr int tpq = 960;
    constexpr double tps = tpq / 4.0;                     // ticks per 16th
    static const int drumNotes[kDrumLanes] = { 48, 50, 52, 53, 55 };

    juce::MidiMessageSequence seq;
    auto tempo = juce::MidiMessage::tempoMetaEvent((int) std::lround(60000000.0 / bpm));
    tempo.setTimeStamp(0.0);
    seq.addEvent(tempo);

    auto add = [&seq](int channel, int note, int vel, double startTick, double lenTicks)
    {
        auto on = juce::MidiMessage::noteOn(channel, note, (juce::uint8) juce::jlimit(1, 127, vel));
        on.setTimeStamp(startTick);
        seq.addEvent(on);
        auto off = juce::MidiMessage::noteOff(channel, note);
        off.setTimeStamp(startTick + juce::jmax(1.0, lenTicks));
        seq.addEvent(off);
    };

    for (int step = 0; step < kSteps; ++step)
    {
        const double swing = (step & 1) ? swing01 * 0.40 * tps : 0.0;
        if (stem == Stem::Drums)
        {
            for (int lane = 0; lane < kDrumLanes; ++lane)
                if (snap.drumVel[lane][step] > 0)
                    add(10, drumNotes[lane], snap.drumVel[lane][step],
                        step * tps + swing + snap.drumMicro[lane][step] / 255.0 * 0.12 * tps, tps * 0.5);
        }
        else
        {
            const NoteEvent* ev = stem == Stem::Bass ? snap.bass : snap.melody;
            const int n = stem == Stem::Bass ? snap.numBass : snap.numMelody;
            for (int i = 0; i < n; ++i)
                if (ev[i].step == step)
                    add(1, ev[i].note, ev[i].velocity, step * tps + swing, ev[i].length * tps * 0.98);
        }
    }
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(tpq);
    mf.addTrack(seq);

    file.deleteFile();
    juce::FileOutputStream os(file);
    if (!os.openedOk()) return false;
    return mf.writeTo(os);
}

juce::File IndependentStemExporter::exportMidiToTemp(Stem stem, const Snapshot& snap, double bpm,
                                                     float swing01, const juce::String& tag)
{
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("YH_DrillFraction");
    dir.createDirectory();
    auto file = dir.getChildFile("YH_" + tag + "_" + stemName(stem) + "_" + juce::String((int) std::lround(bpm)) + "bpm_"
                                 + juce::String(snap.serial).paddedLeft('0', 4) + ".mid");
    return writeMidi(stem, snap, bpm, swing01, file) ? file : juce::File();
}
} // namespace yh
