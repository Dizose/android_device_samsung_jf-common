/*
 * Galaxy S4 (jflte), mainline kernel: AIDL IVibrator (V3) adapter.
 */

#define LOG_TAG "android.hardware.vibrator-service.jf-mainline"

#include "Vibrator.h"

#include <android-base/logging.h>

#include <chrono>
#include <thread>

namespace aidl::android::hardware::vibrator {

namespace {

// An eccentric-mass motor: effects are short pulses at a fixed strength.
// The durations are long enough for the motor to spin up.
struct Pulse {
    Effect effect;
    uint32_t ms;
};
constexpr Pulse kPulses[] = {
        {Effect::TICK, 15},  {Effect::TEXTURE_TICK, 12}, {Effect::CLICK, 25},
        {Effect::POP, 20},   {Effect::HEAVY_CLICK, 40},  {Effect::THUD, 60},
};
constexpr uint32_t kDoubleClickPulseMs = 25;
constexpr uint32_t kDoubleClickGapMs = 100;

float strengthToAmplitude(EffectStrength s) {
    switch (s) {
        case EffectStrength::LIGHT:
            return 0.5f;
        case EffectStrength::MEDIUM:
            return 0.75f;
        case EffectStrength::STRONG:
            return 1.0f;
    }
    return 1.0f;
}

ndk::ScopedAStatus unsupported() {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus failed() {
    return ndk::ScopedAStatus::fromExceptionCode(EX_SERVICE_SPECIFIC);
}

}  // namespace

Vibrator::Vibrator(std::unique_ptr<jf::vibrator::FfVibrator> hw) : mHw(std::move(hw)) {}

ndk::ScopedAStatus Vibrator::getCapabilities(int32_t* _aidl_return) {
    *_aidl_return = IVibrator::CAP_ON_CALLBACK | IVibrator::CAP_PERFORM_CALLBACK |
                    IVibrator::CAP_AMPLITUDE_CONTROL;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::vibrate(uint32_t durationMs,
                                     const std::shared_ptr<IVibratorCallback>& callback) {
    const uint64_t generation = ++mGeneration;
    if (!mHw->play(durationMs)) return failed();
    if (callback) {
        std::thread([this, generation, durationMs, callback] {
            std::this_thread::sleep_for(std::chrono::milliseconds(durationMs));
            if (mGeneration == generation) {
                auto ret = callback->onComplete();
                if (!ret.isOk()) LOG(ERROR) << "onComplete: " << ret.getDescription();
            }
        }).detach();
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::off() {
    ++mGeneration;
    return mHw->stop() ? ndk::ScopedAStatus::ok() : failed();
}

ndk::ScopedAStatus Vibrator::on(int32_t timeoutMs,
                                const std::shared_ptr<IVibratorCallback>& callback) {
    if (timeoutMs <= 0) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    return vibrate(static_cast<uint32_t>(timeoutMs), callback);
}

ndk::ScopedAStatus Vibrator::perform(Effect effect, EffectStrength strength,
                                     const std::shared_ptr<IVibratorCallback>& callback,
                                     int32_t* _aidl_return) {
    const float savedAmplitude = mHw->amplitude();
    mHw->setAmplitude(strengthToAmplitude(strength));

    ndk::ScopedAStatus status = unsupported();
    if (effect == Effect::DOUBLE_CLICK) {
        const uint64_t generation = ++mGeneration;
        if (!mHw->play(kDoubleClickPulseMs)) {
            status = failed();
        } else {
            // Second pulse, then the callback, unless replaced meanwhile.
            const float amplitude = strengthToAmplitude(strength);
            std::thread([this, generation, amplitude, callback] {
                std::this_thread::sleep_for(
                        std::chrono::milliseconds(kDoubleClickPulseMs + kDoubleClickGapMs));
                if (mGeneration != generation) return;
                const float saved = mHw->amplitude();
                mHw->setAmplitude(amplitude);
                mHw->play(kDoubleClickPulseMs);
                mHw->setAmplitude(saved);
                std::this_thread::sleep_for(std::chrono::milliseconds(kDoubleClickPulseMs));
                if (callback && mGeneration == generation) callback->onComplete();
            }).detach();
            *_aidl_return = 2 * kDoubleClickPulseMs + kDoubleClickGapMs;
            status = ndk::ScopedAStatus::ok();
        }
    } else {
        for (const auto& p : kPulses) {
            if (p.effect != effect) continue;
            status = vibrate(p.ms, callback);
            if (status.isOk()) *_aidl_return = static_cast<int32_t>(p.ms);
            break;
        }
    }

    mHw->setAmplitude(savedAmplitude);
    return status;
}

ndk::ScopedAStatus Vibrator::getSupportedEffects(std::vector<Effect>* _aidl_return) {
    _aidl_return->clear();
    for (const auto& p : kPulses) _aidl_return->push_back(p.effect);
    _aidl_return->push_back(Effect::DOUBLE_CLICK);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::setAmplitude(float amplitude) {
    if (!(amplitude > 0.0f && amplitude <= 1.0f)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    return mHw->setAmplitude(amplitude) ? ndk::ScopedAStatus::ok() : failed();
}

// No external control, composition, always-on, frequency or PWLE support:
// the motor is a plain on/off eccentric mass.
ndk::ScopedAStatus Vibrator::setExternalControl(bool) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getCompositionDelayMax(int32_t*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getCompositionSizeMax(int32_t*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getSupportedPrimitives(std::vector<CompositePrimitive>* r) {
    r->clear();
    return ndk::ScopedAStatus::ok();
}
ndk::ScopedAStatus Vibrator::getPrimitiveDuration(CompositePrimitive, int32_t*) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::compose(const std::vector<CompositeEffect>&,
                                     const std::shared_ptr<IVibratorCallback>&) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::getSupportedAlwaysOnEffects(std::vector<Effect>* r) {
    r->clear();
    return ndk::ScopedAStatus::ok();
}
ndk::ScopedAStatus Vibrator::alwaysOnEnable(int32_t, Effect, EffectStrength) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::alwaysOnDisable(int32_t) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getResonantFrequency(float*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getQFactor(float*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getFrequencyResolution(float*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getFrequencyMinimum(float*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getBandwidthAmplitudeMap(std::vector<float>*) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::getPwlePrimitiveDurationMax(int32_t*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getPwleCompositionSizeMax(int32_t*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getSupportedBraking(std::vector<Braking>*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::composePwle(const std::vector<PrimitivePwle>&,
                                         const std::shared_ptr<IVibratorCallback>&) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::performVendorEffect(const VendorEffect&,
                                                 const std::shared_ptr<IVibratorCallback>&) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::getFrequencyToOutputAccelerationMap(
        std::vector<FrequencyAccelerationMapEntry>*) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::getPwleV2PrimitiveDurationMaxMillis(int32_t*) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::getPwleV2CompositionSizeMax(int32_t*) { return unsupported(); }
ndk::ScopedAStatus Vibrator::getPwleV2PrimitiveDurationMinMillis(int32_t*) {
    return unsupported();
}
ndk::ScopedAStatus Vibrator::composePwleV2(const CompositePwleV2&,
                                           const std::shared_ptr<IVibratorCallback>&) {
    return unsupported();
}

}  // namespace aidl::android::hardware::vibrator
