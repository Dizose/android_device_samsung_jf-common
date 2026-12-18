/*
 * Galaxy S4 (jflte), mainline kernel: the primary AIDL audio module. The
 * AOSP default implementation (libaudioserviceexampleimpl) does the
 * configuration, ports and patches; the streams go to the apq8064-tabla card
 * through StreamJf.
 */

#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <core-impl/Module.h>

namespace aidl::android::hardware::audio::core {

class ModuleJf final : public Module {
  public:
    explicit ModuleJf(std::unique_ptr<Configuration>&& config)
        : Module(Type::DEFAULT, std::move(config)) {}

  protected:
    ndk::ScopedAStatus createInputStream(
            StreamContext&& context,
            const ::aidl::android::hardware::audio::common::SinkMetadata& sinkMetadata,
            const std::vector<::aidl::android::media::audio::common::MicrophoneInfo>& microphones,
            std::shared_ptr<StreamIn>* result) override;
    ndk::ScopedAStatus createOutputStream(
            StreamContext&& context,
            const ::aidl::android::hardware::audio::common::SourceMetadata& sourceMetadata,
            const std::optional<::aidl::android::media::audio::common::AudioOffloadInfo>&
                    offloadInfo,
            std::shared_ptr<StreamOut>* result) override;
    int32_t getNominalLatencyMs(
            const ::aidl::android::media::audio::common::AudioPortConfig& portConfig) override;
    ndk::ScopedAStatus populateConnectedDevicePort(
            ::aidl::android::media::audio::common::AudioPort* audioPort,
            int32_t nextPortId) override;
};

}  // namespace aidl::android::hardware::audio::core
