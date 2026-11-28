#include "ThreeFolderSoundLoader.h"
#include <algorithm>

namespace yh
{
ThreeFolderSoundLoader::ThreeFolderSoundLoader() : alive(std::make_shared<std::atomic<bool>>(true))
{
    for (auto& v : versions) v.store(0);
}

ThreeFolderSoundLoader::~ThreeFolderSoundLoader() { alive->store(false); }

std::shared_ptr<SoundBank> ThreeFolderSoundLoader::buildBank(Stem slot, const juce::File& folder)
{
    auto bank = std::make_shared<SoundBank>();
    bank->folderName = folder.getFileName();
    bank->groups.resize(slot == Stem::Drums ? (size_t) kDrumLanes : 1u);

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();

    auto files = folder.findChildFiles(juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
              { return a.getFileName().compareNatural(b.getFileName()) < 0; });

    int count = 0;
    for (auto& f : files)
    {
        if (++count > 600) break;

        std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(f));
        if (reader == nullptr || reader->lengthInSamples < 16) continue;

        const int maxLen = (int) juce::jmin<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 12.0));
        auto s = std::make_shared<Sample>();
        s->name = f.getFileNameWithoutExtension();
        s->sampleRate = reader->sampleRate;
        s->data.setSize(2, maxLen);
        s->data.clear();
        reader->read(&s->data, 0, maxLen, 0, true, true);
        if (reader->numChannels == 1) s->data.copyFrom(1, 0, s->data, 0, 0, maxLen);
        s->rootNote = parseRootNote(s->name, slot == Stem::Bass ? 36 : 60);

        const size_t group = slot == Stem::Drums ? (size_t) classifyDrum(s->name) : 0u;
        bank->groups[group].push_back(std::move(s));
    }
    return bank;
}

void ThreeFolderSoundLoader::loadFolderAsync(Stem slot, const juce::File& folder, std::function<void(int)> onFinished)
{
    auto flag = alive;
    juce::Thread::launch([this, slot, folder, onFinished, flag]
    {
        std::shared_ptr<const SoundBank> bank = buildBank(slot, folder);
        juce::MessageManager::callAsync([this, slot, bank, onFinished, flag]
        {
            if (!flag->load()) return;
            install(slot, bank);
            if (onFinished) onFinished(bank->totalCount());
        });
    });
}

void ThreeFolderSoundLoader::install(Stem slot, std::shared_ptr<const SoundBank> bank)
{
    {
        juce::SpinLock::ScopedLockType sl(lock);
        if (banks[(size_t) slot] != nullptr) retired.push_back(banks[(size_t) slot]);
        banks[(size_t) slot] = std::move(bank);
    }
    versions[(size_t) slot].fetch_add(1, std::memory_order_release);

    // Free old banks the audio thread no longer holds (this runs on the message thread).
    retired.erase(std::remove_if(retired.begin(), retired.end(),
                                 [](const std::shared_ptr<const SoundBank>& b) { return b.use_count() == 1; }),
                  retired.end());
}

std::shared_ptr<const SoundBank> ThreeFolderSoundLoader::tryFetch(Stem s, uint32_t& versionOut) const
{
    juce::SpinLock::ScopedTryLockType sl(lock);
    if (!sl.isLocked()) return nullptr;
    versionOut = versions[(size_t) s].load(std::memory_order_acquire);
    return banks[(size_t) s];
}

std::shared_ptr<const SoundBank> ThreeFolderSoundLoader::get(Stem s) const
{
    juce::SpinLock::ScopedLockType sl(lock);
    return banks[(size_t) s];
}

SoundCounts ThreeFolderSoundLoader::counts() const
{
    SoundCounts c;
    if (auto d = get(Stem::Drums)) for (int i = 0; i < kDrumLanes; ++i) c.drum[i] = d->groupSize(i);
    if (auto b = get(Stem::Bass)) c.bass = b->groupSize(0);
    if (auto m = get(Stem::Melody)) c.melody = m->groupSize(0);
    return c;
}
} // namespace yh
