/*
 * Galaxy S4 (jflte), mainline kernel: vibration motor through EV_FF.
 */

#define LOG_TAG "jfvibrator"

#include <jfvibrator/FfVibrator.h>

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <climits>
#include <cstring>
#include <vector>

#include <android-base/logging.h>
#include <android-base/unique_fd.h>

namespace jf::vibrator {

namespace {

constexpr char kInputDir[] = "/dev/input";
constexpr size_t kBitsPerLong = sizeof(unsigned long) * CHAR_BIT;

bool testBit(const unsigned long* bits, unsigned bit) {
    return bits[bit / kBitsPerLong] & (1UL << (bit % kBitsPerLong));
}

bool canRumble(int fd) {
    unsigned long ff[(FF_CNT + kBitsPerLong - 1) / kBitsPerLong] = {};
    if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(ff)), ff) < 0) return false;
    return testBit(ff, FF_RUMBLE);
}

std::string deviceName(int fd) {
    char name[128] = {};
    if (ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name) < 0) return {};
    return name;
}

}  // namespace

std::unique_ptr<FfVibrator> FfVibrator::open(const std::string& nameHint) {
    std::unique_ptr<DIR, decltype(&closedir)> dir(opendir(kInputDir), closedir);
    if (!dir) {
        PLOG(ERROR) << "opendir " << kInputDir;
        return nullptr;
    }

    std::vector<std::string> paths;
    while (dirent* e = readdir(dir.get())) {
        if (strncmp(e->d_name, "event", 5) == 0) {
            paths.push_back(std::string(kInputDir) + "/" + e->d_name);
        }
    }
    std::sort(paths.begin(), paths.end());

    std::unique_ptr<FfVibrator> fallback;
    for (const auto& path : paths) {
        android::base::unique_fd fd(::open(path.c_str(), O_RDWR | O_CLOEXEC));
        if (fd < 0 || !canRumble(fd.get())) continue;
        std::string name = deviceName(fd.get());
        std::unique_ptr<FfVibrator> v(new FfVibrator(fd.release(), path, name));
        if (nameHint.empty() || name == nameHint) {
            LOG(INFO) << "using " << path << " (" << name << ")";
            return v;
        }
        if (!fallback) fallback = std::move(v);
    }
    if (fallback) {
        LOG(WARNING) << "no FF device named '" << nameHint << "', using " << fallback->path()
                     << " (" << fallback->name() << ")";
    } else {
        LOG(ERROR) << "no input device with FF_RUMBLE in " << kInputDir;
    }
    return fallback;
}

FfVibrator::FfVibrator(int fd, std::string path, std::string name)
    : mFd(fd), mPath(std::move(path)), mName(std::move(name)) {}

FfVibrator::~FfVibrator() {
    stop();
    std::lock_guard<std::mutex> lock(mLock);
    if (mEffectId >= 0) ioctl(mFd, EVIOCRMFF, mEffectId);
    close(mFd);
}

bool FfVibrator::uploadLocked(uint32_t durationMs) {
    ff_effect effect = {};
    effect.type = FF_RUMBLE;
    effect.id = static_cast<int16_t>(mEffectId);  // -1 creates a new effect
    effect.replay.length = static_cast<uint16_t>(std::min<uint32_t>(durationMs, UINT16_MAX));
    effect.u.rumble.strong_magnitude = static_cast<uint16_t>(mAmplitude * UINT16_MAX);
    effect.u.rumble.weak_magnitude = 0;
    if (ioctl(mFd, EVIOCSFF, &effect) < 0) {
        PLOG(ERROR) << "EVIOCSFF on " << mPath;
        return false;
    }
    mEffectId = effect.id;
    return true;
}

bool FfVibrator::play(uint32_t durationMs) {
    std::lock_guard<std::mutex> lock(mLock);
    if (durationMs == 0 || mAmplitude <= 0.0f) {
        if (mEffectId < 0) return true;
        input_event ev = {.type = EV_FF, .code = static_cast<uint16_t>(mEffectId), .value = 0};
        return write(mFd, &ev, sizeof(ev)) == sizeof(ev);
    }
    if (!uploadLocked(durationMs)) return false;
    input_event ev = {.type = EV_FF, .code = static_cast<uint16_t>(mEffectId), .value = 1};
    if (write(mFd, &ev, sizeof(ev)) != sizeof(ev)) {
        PLOG(ERROR) << "start effect on " << mPath;
        return false;
    }
    return true;
}

bool FfVibrator::stop() {
    std::lock_guard<std::mutex> lock(mLock);
    if (mEffectId < 0) return true;
    input_event ev = {.type = EV_FF, .code = static_cast<uint16_t>(mEffectId), .value = 0};
    if (write(mFd, &ev, sizeof(ev)) != sizeof(ev)) {
        PLOG(ERROR) << "stop effect on " << mPath;
        return false;
    }
    return true;
}

bool FfVibrator::setAmplitude(float amplitude) {
    if (!(amplitude >= 0.0f && amplitude <= 1.0f)) return false;
    std::lock_guard<std::mutex> lock(mLock);
    mAmplitude = amplitude;
    return true;
}

float FfVibrator::amplitude() const {
    std::lock_guard<std::mutex> lock(mLock);
    return mAmplitude;
}

}  // namespace jf::vibrator
