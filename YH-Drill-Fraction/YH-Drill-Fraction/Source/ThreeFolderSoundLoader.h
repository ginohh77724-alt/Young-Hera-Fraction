#pragma once

#include "DeepHouseNeverRepeatEngine.h"
#include "SamplerCore.h"
#include <array>
#include <atomic>
#include <functional>

namespace yh
{
// One folder slot per section: LOAD DRUM KIT, BASS KIT, LOAD SOUNDS.
// Folders are read on a background thread; the audio thread only swaps a shared_ptr.
class ThreeFolderSoundLoader
{
public:
    ThreeFolderSoundLoader();
    ~ThreeFolderSoundLoader();

    void loadFolderAsync(Stem slot, const juce::File& folder, std::function<void(int)> onFinished);

    uint32_t version(Stem s) const noexcept { return versions[(size_t) s].load(std::memory_order_acquire); }
    std::shared_ptr<const SoundBank> tryFetch(Stem s, uint32_t& versionOut) const;   // audio thread
    std::shared_ptr<const SoundBank> get(Stem s) const;                               // message thread
    SoundCounts counts() const;

private:
    static std::shared_ptr<SoundBank> buildBank(Stem slot, const juce::File& folder);
    void install(Stem slot, std::shared_ptr<const SoundBank> bank);

    mutable juce::SpinLock lock;
    std::array<std::shared_ptr<const SoundBank>, 3> banks;
    std::array<std::atomic<uint32_t>, 3> versions;
    std::vector<std::shared_ptr<const SoundBank>> retired;   // freed on the message thread only
    std::shared_ptr<std::atomic<bool>> alive;
};
} // namespace yh
