/*
 * Galaxy S4 (jflte), mainline kernel: an AIDL effects factory without
 * effects.
 *
 * libaudiohal takes the core and the effects HAL from the same family: with
 * the AIDL core HAL it needs an AIDL IFactory, or audioserver finds no audio
 * HAL at all. The AOSP effects service is built only into the
 * com.android.hardware.audio APEX, together with the example core HAL that
 * this device replaces; until its effect libraries are installed here, this
 * factory reports no effects and no pre/post processing.
 */

#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <aidl/android/hardware/audio/effect/BnFactory.h>

namespace aidl::android::hardware::audio::effect {

class EffectFactoryJf : public BnFactory {
  public:
    ndk::ScopedAStatus queryEffects(
            const std::optional<::aidl::android::media::audio::common::AudioUuid>& in_type,
            const std::optional<::aidl::android::media::audio::common::AudioUuid>& in_instance,
            const std::optional<::aidl::android::media::audio::common::AudioUuid>& in_proxy,
            std::vector<Descriptor>* _aidl_return) override;
    ndk::ScopedAStatus queryProcessing(const std::optional<Processing::Type>& in_type,
                                       std::vector<Processing>* _aidl_return) override;
    ndk::ScopedAStatus createEffect(
            const ::aidl::android::media::audio::common::AudioUuid& in_impl_uuid,
            std::shared_ptr<IEffect>* _aidl_return) override;
    ndk::ScopedAStatus destroyEffect(const std::shared_ptr<IEffect>& in_handle) override;
};

}  // namespace aidl::android::hardware::audio::effect
