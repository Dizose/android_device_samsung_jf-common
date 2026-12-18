/*
 * Galaxy S4 (jflte), mainline kernel: the primary AIDL audio module.
 * See ModuleJf.h.
 */

#define LOG_TAG "AHAL_ModuleJf"

#include "ModuleJf.h"

#include <Utils.h>
#include <android-base/logging.h>

#include "StreamJf.h"

using aidl::android::hardware::audio::common::getChannelCount;
using aidl::android::hardware::audio::common::SinkMetadata;
using aidl::android::hardware::audio::common::SourceMetadata;
using aidl::android::media::audio::common::AudioDeviceDescription;
using aidl::android::media::audio::common::AudioFormatType;
using aidl::android::media::audio::common::AudioOffloadInfo;
using aidl::android::media::audio::common::AudioPort;
using aidl::android::media::audio::common::AudioPortConfig;
using aidl::android::media::audio::common::AudioPortExt;
using aidl::android::media::audio::common::MicrophoneInfo;
using aidl::android::media::audio::common::PcmType;

namespace aidl::android::hardware::audio::core {

namespace {

// The card plays and records S16_LE at 48 kHz only; StreamJf converts
// between mono and stereo. audio_policy_configuration.xml offers no more.
bool isSupported(const StreamContext& context) {
    const auto format = context.getFormat();
    const size_t channels = getChannelCount(context.getChannelLayout());
    if (context.isMmap() || format.type != AudioFormatType::PCM ||
        format.pcm != PcmType::INT_16_BIT || context.getSampleRate() != 48000 || channels < 1 ||
        channels > 2) {
        LOG(ERROR) << "unsupported stream: " << format.toString() << ", "
                   << context.getSampleRate() << " Hz, " << channels << " ch"
                   << (context.isMmap() ? ", mmap" : "");
        return false;
    }
    return true;
}

}  // namespace

ndk::ScopedAStatus ModuleJf::createInputStream(StreamContext&& context,
                                               const SinkMetadata& sinkMetadata,
                                               const std::vector<MicrophoneInfo>& microphones,
                                               std::shared_ptr<StreamIn>* result) {
    if (!isSupported(context)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    return createStreamInstance<StreamInJf>(result, std::move(context), sinkMetadata,
                                            microphones);
}

ndk::ScopedAStatus ModuleJf::createOutputStream(StreamContext&& context,
                                                const SourceMetadata& sourceMetadata,
                                                const std::optional<AudioOffloadInfo>& offloadInfo,
                                                std::shared_ptr<StreamOut>* result) {
    if (!isSupported(context)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    return createStreamInstance<StreamOutJf>(result, std::move(context), sourceMetadata,
                                             offloadInfo);
}

int32_t ModuleJf::getNominalLatencyMs(const AudioPortConfig& /*portConfig*/) {
    // Sets the size of the stream data queue: 85 ms is 4096 frames at
    // 48 kHz, half of an ALSA period (TablaOutput::kPeriodFrames).
    return 85;
}

ndk::ScopedAStatus ModuleJf::populateConnectedDevicePort(AudioPort* audioPort,
                                                         int32_t nextPortId) {
    // The 3.5 mm jack (the framework reports it from the "Headphone Jack"
    // input device of the machine driver): it plays what the mix ports
    // offer, like the speaker, so the port keeps no profiles of its own.
    if (audioPort->ext.getTag() == AudioPortExt::device &&
        audioPort->ext.get<AudioPortExt::device>().device.type.connection ==
                AudioDeviceDescription::CONNECTION_ANALOG) {
        return ndk::ScopedAStatus::ok();
    }
    return Module::populateConnectedDevicePort(audioPort, nextPortId);
}

}  // namespace aidl::android::hardware::audio::core
