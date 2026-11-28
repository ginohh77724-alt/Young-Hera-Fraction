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
                                                 Stem stem, int bpm, uint32_t serial)
{
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("YH_DrillFraction");
    dir.createDirectory();
    auto file = dir.getChildFile("YH_DeepHouse_" + stemName(stem) + "_" + juce::String(bpm) + "bpm_"
                                 + juce::String(serial).paddedLeft('0', 4) + ".wav");
    return writeWav(buffer, sampleRate, file) ? file : juce::File();
}
} // namespace yh
