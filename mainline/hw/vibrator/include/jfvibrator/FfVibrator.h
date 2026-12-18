/*
 * Galaxy S4 (jflte), mainline kernel: vibration motor through the input
 * force-feedback interface (EV_FF). The max77693-haptic driver registers an
 * input device with FF_RUMBLE; any other FF_RUMBLE device works the same.
 *
 * No Android interfaces here: mainline/hal/vibrator adapts this to AIDL.
 */

#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <string>

namespace jf::vibrator {

class FfVibrator {
  public:
    // Opens the first /dev/input/event* that can play FF_RUMBLE. If
    // nameHint is not empty, a device with exactly that name is preferred.
    // Returns nullptr when there is none.
    static std::unique_ptr<FfVibrator> open(const std::string& nameHint = "");

    ~FfVibrator();
    FfVibrator(const FfVibrator&) = delete;
    FfVibrator& operator=(const FfVibrator&) = delete;

    // Vibrates for durationMs at the current amplitude. Replaces a running
    // vibration. Returns false on a kernel error.
    bool play(uint32_t durationMs);
    bool stop();

    // 0.0 (off) .. 1.0 (strongest); used by the next play().
    bool setAmplitude(float amplitude);
    float amplitude() const;

    const std::string& name() const { return mName; }
    const std::string& path() const { return mPath; }

  private:
    FfVibrator(int fd, std::string path, std::string name);
    bool uploadLocked(uint32_t durationMs);

    const int mFd;
    const std::string mPath;
    const std::string mName;
    mutable std::mutex mLock;
    int mEffectId = -1;
    float mAmplitude = 1.0f;
};

}  // namespace jf::vibrator
