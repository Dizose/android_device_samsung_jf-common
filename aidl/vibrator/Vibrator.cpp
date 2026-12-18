/*
 * Copyright (C) 2016 The Android Open Source Project
 * Copyright (C) 2024 The LineageOS Project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <android-base/logging.h>
#include <android-base/file.h>

#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <thread>

#include "Vibrator.h"

namespace aidl {
namespace android {
namespace hardware {
namespace vibrator {

namespace {
constexpr char kEnablePath[] = "/sys/class/timed_output/vibrator/enable";
constexpr char kInputDir[] = "/dev/input";

bool testBit(int bit, const unsigned long* array) {
    constexpr int kBits = 8 * sizeof(unsigned long);
    return (array[bit / kBits] >> (bit % kBits)) & 1;
}

int32_t effectDurationMs(Effect effect) {
    switch (effect) {
        case Effect::TICK:
        case Effect::TEXTURE_TICK:
            return 10;
        case Effect::CLICK:
            return 20;
        case Effect::HEAVY_CLICK:
            return 30;
        case Effect::DOUBLE_CLICK:
            return 60;
        default:
            return -1;
    }
}
}  // namespace

JfVibrator::JfVibrator() {
    if (openFfDevice()) {
        LOG(INFO) << "Using input force feedback";
    } else {
        LOG(INFO) << "No force feedback device, using " << kEnablePath;
    }
}

bool JfVibrator::openFfDevice() {
    std::unique_ptr<DIR, decltype(&closedir)> dir(opendir(kInputDir), closedir);
    if (!dir) return false;

    while (struct dirent* entry = readdir(dir.get())) {
        if (strncmp(entry->d_name, "event", 5) != 0) continue;

        const std::string path = std::string(kInputDir) + "/" + entry->d_name;
        int fd = open(path.c_str(), O_RDWR | O_CLOEXEC);
        if (fd < 0) continue;

        unsigned long ffBits[(FF_MAX + 1) / (8 * sizeof(unsigned long)) + 1] = {};
        if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(ffBits)), ffBits) > 0 &&
            testBit(FF_RUMBLE, ffBits)) {
            char name[64] = {};
            ioctl(fd, EVIOCGNAME(sizeof(name) - 1), name);
            LOG(INFO) << "Force feedback device " << path << " (" << name << ")";
            mFfFd = fd;
            return true;
        }
        close(fd);
    }
    return false;
}

bool JfVibrator::ffPlay(int32_t timeoutMs) {
    struct ff_effect effect = {};
    effect.type = FF_RUMBLE;
    effect.id = mFfEffectId;
    effect.u.rumble.strong_magnitude = mFfMagnitude;
    effect.u.rumble.weak_magnitude = 0;
    effect.replay.length = static_cast<uint16_t>(std::min(timeoutMs, 0xffff));
    effect.replay.delay = 0;

    if (ioctl(mFfFd, EVIOCSFF, &effect) < 0) {
        PLOG(ERROR) << "EVIOCSFF failed";
        return false;
    }
    mFfEffectId = effect.id;

    struct input_event play = {};
    play.type = EV_FF;
    play.code = mFfEffectId;
    play.value = 1;
    return write(mFfFd, &play, sizeof(play)) == sizeof(play);
}

bool JfVibrator::ffStop() {
    if (mFfEffectId < 0) return true;
    struct input_event stop = {};
    stop.type = EV_FF;
    stop.code = mFfEffectId;
    stop.value = 0;
    return write(mFfFd, &stop, sizeof(stop)) == sizeof(stop);
}

void JfVibrator::completeLater(int32_t timeoutMs,
                               const std::shared_ptr<IVibratorCallback>& callback) {
    if (!callback) return;
    std::thread([timeoutMs, callback] {
        std::this_thread::sleep_for(std::chrono::milliseconds(timeoutMs));
        callback->onComplete();
    }).detach();
}

ndk::ScopedAStatus JfVibrator::getCapabilities(int32_t* _aidl_return) {
    *_aidl_return = 0;
    if (mFfFd >= 0) {
        *_aidl_return = IVibrator::CAP_ON_CALLBACK | IVibrator::CAP_PERFORM_CALLBACK |
                        IVibrator::CAP_AMPLITUDE_CONTROL;
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfVibrator::off() {
    bool ok = mFfFd >= 0 ? ffStop() : ::android::base::WriteStringToFile("0", kEnablePath, true);
    if (!ok) {
        LOG(ERROR) << "Failed to turn vibrator off";
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfVibrator::on(int32_t timeoutMs, const std::shared_ptr<IVibratorCallback>& callback) {
    if (timeoutMs < 0) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    bool ok = mFfFd >= 0 ? ffPlay(timeoutMs)
                         : ::android::base::WriteStringToFile(std::to_string(timeoutMs),
                                                              kEnablePath, true);
    if (!ok) {
        LOG(ERROR) << "Failed to turn vibrator on";
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    if (mFfFd >= 0) completeLater(timeoutMs, callback);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfVibrator::perform(Effect effect, EffectStrength strength, const std::shared_ptr<IVibratorCallback>& callback, int32_t* _aidl_return) {
    int32_t durationMs = effectDurationMs(effect);
    if (mFfFd < 0 || durationMs < 0) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    const uint16_t saved = mFfMagnitude;
    switch (strength) {
        case EffectStrength::LIGHT:
            mFfMagnitude = 0x5fff;
            break;
        case EffectStrength::MEDIUM:
            mFfMagnitude = 0xafff;
            break;
        default:
            mFfMagnitude = 0xffff;
            break;
    }
    bool ok = ffPlay(durationMs);
    mFfMagnitude = saved;
    if (!ok) return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);

    completeLater(durationMs, callback);
    *_aidl_return = durationMs;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfVibrator::getSupportedEffects(std::vector<Effect>* _aidl_return) {
    if (mFfFd < 0) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    *_aidl_return = {Effect::TICK, Effect::TEXTURE_TICK, Effect::CLICK, Effect::HEAVY_CLICK,
                     Effect::DOUBLE_CLICK};
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfVibrator::setAmplitude(float amplitude) {
    if (mFfFd < 0) return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    if (amplitude <= 0.0f || amplitude > 1.0f) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    mFfMagnitude = static_cast<uint16_t>(std::lround(amplitude * 0xffff));
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfVibrator::setExternalControl(bool /*enabled*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getCompositionDelayMax(int32_t* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getCompositionSizeMax(int32_t* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getSupportedPrimitives(std::vector<CompositePrimitive>* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getPrimitiveDuration(CompositePrimitive /*primitive*/, int32_t* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::compose(const std::vector<CompositeEffect>& /*composite*/, const std::shared_ptr<IVibratorCallback>& /*callback*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getSupportedAlwaysOnEffects(std::vector<Effect>* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::alwaysOnEnable(int32_t /*id*/, Effect /*effect*/, EffectStrength /*strength*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::alwaysOnDisable(int32_t /*id*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getResonantFrequency(float* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getQFactor(float* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getFrequencyResolution(float* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getFrequencyMinimum(float* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getBandwidthAmplitudeMap(std::vector<float>* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getPwlePrimitiveDurationMax(int32_t* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getPwleCompositionSizeMax(int32_t* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::getSupportedBraking(std::vector<Braking>* /*_aidl_return*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus JfVibrator::composePwle(const std::vector<PrimitivePwle>& /*composite*/, const std::shared_ptr<IVibratorCallback>& /*callback*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

} // namespace vibrator
} // namespace hardware
} // namespace android
} // namespace aidl
