/*
 * Galaxy S4 (jflte), mainline kernel: AIDL audio streams of the primary
 * module. They adapt IStreamIn/IStreamOut of the AOSP default implementation
 * to the hardware layer in mainline/hw/audio (libjfaudiohw).
 */

#pragma once

#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include <android-base/thread_annotations.h>
#include <core-impl/Stream.h>
#include <jfaudio/Tabla.h>

namespace aidl::android::hardware::audio::core {

class StreamJf : public StreamCommonImpl {
  public:
    StreamJf(StreamContext* context, const Metadata& metadata);
    ~StreamJf();

    // DriverInterface, called on the stream worker thread.
    ::android::status_t init(DriverCallbackInterface* callback) override;
    ::android::status_t drain(StreamDescriptor::DrainMode mode) override;
    ::android::status_t flush() override;
    ::android::status_t pause() override;
    ::android::status_t standby() override;
    ::android::status_t start() override;
    ::android::status_t transfer(void* buffer, size_t frameCount, size_t* actualFrameCount,
                                 int32_t* latencyMs) override;
    ::android::status_t refinePosition(StreamDescriptor::Position* position) override;
    void shutdown() override;

    // StreamCommonImpl, called on a binder thread.
    ndk::ScopedAStatus setConnectedDevices(const ConnectedDevices& devices) override;

  private:
    // Worker thread only.
    void applyPendingRoute();
    bool openPcm();
    void closePcm();
    void simulateTransfer(void* buffer, size_t frameCount);

    const bool mIsInput;
    const size_t mFrameSizeBytes;
    const int mSampleRate;
    const unsigned mChannelCount;

    std::mutex mLock;
    std::optional<jf::audio::OutPath> mPendingOutPath GUARDED_BY(mLock);
    std::optional<jf::audio::InPath> mPendingInPath GUARDED_BY(mLock);

    // Worker thread only.
    std::unique_ptr<jf::audio::TablaOutput> mOutput;
    std::unique_ptr<jf::audio::TablaInput> mInput;
    jf::audio::OutPath mOutPath = jf::audio::OutPath::kNone;
    jf::audio::InPath mInPath = jf::audio::InPath::kNone;
    // Without the PCM the stream keeps the pace of real time, so that the
    // audio server does not spin, and tries the PCM again after a while.
    int64_t mNextOpenAttemptNs = 0;
    int64_t mSimulatedStartNs = 0;
    int64_t mSimulatedFrames = 0;
};

class StreamInJf final : public StreamIn, public StreamJf {
  public:
    friend class ndk::SharedRefBase;
    StreamInJf(StreamContext&& context,
               const ::aidl::android::hardware::audio::common::SinkMetadata& sinkMetadata,
               const std::vector<::aidl::android::media::audio::common::MicrophoneInfo>&
                       microphones);

  private:
    void onClose(StreamDescriptor::State) override { defaultOnClose(); }
};

class StreamOutJf final : public StreamOut, public StreamJf {
  public:
    friend class ndk::SharedRefBase;
    StreamOutJf(StreamContext&& context,
                const ::aidl::android::hardware::audio::common::SourceMetadata& sourceMetadata,
                const std::optional<::aidl::android::media::audio::common::AudioOffloadInfo>&
                        offloadInfo);

  private:
    void onClose(StreamDescriptor::State) override { defaultOnClose(); }
};

}  // namespace aidl::android::hardware::audio::core
