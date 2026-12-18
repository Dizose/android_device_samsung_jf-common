/*
 * Galaxy S4 (jflte), mainline kernel: an AIDL effects factory without
 * effects. See EffectFactoryJf.h.
 */

#define LOG_TAG "AHAL_EffectFactoryJf"

#include "EffectFactoryJf.h"

#include <android-base/logging.h>

using aidl::android::media::audio::common::AudioUuid;

namespace aidl::android::hardware::audio::effect {

ndk::ScopedAStatus EffectFactoryJf::queryEffects(const std::optional<AudioUuid>& /*in_type*/,
                                                 const std::optional<AudioUuid>& /*in_instance*/,
                                                 const std::optional<AudioUuid>& /*in_proxy*/,
                                                 std::vector<Descriptor>* _aidl_return) {
    _aidl_return->clear();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus EffectFactoryJf::queryProcessing(const std::optional<Processing::Type>& /*in_type*/,
                                                    std::vector<Processing>* _aidl_return) {
    _aidl_return->clear();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus EffectFactoryJf::createEffect(const AudioUuid& in_impl_uuid,
                                                 std::shared_ptr<IEffect>* _aidl_return) {
    LOG(WARNING) << __func__ << ": no effect " << in_impl_uuid.toString();
    *_aidl_return = nullptr;
    return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
}

ndk::ScopedAStatus EffectFactoryJf::destroyEffect(const std::shared_ptr<IEffect>& /*in_handle*/) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
}

}  // namespace aidl::android::hardware::audio::effect
