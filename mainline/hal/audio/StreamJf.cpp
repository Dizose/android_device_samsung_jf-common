/*
 * Galaxy S4 (jflte), mainline kernel: AIDL audio streams of the primary
 * module. See StreamJf.h.
 */

#define LOG_TAG "AHAL_StreamJf"

#include "StreamJf.h"

#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>

#include <Utils.h>
#include <android-base/logging.h>

using aidl::android::hardware::audio::common::getChannelCount;
using aidl::android::hardware::audio::common::SinkMetadata;
using aidl::android::hardware::audio::common::SourceMetadata;
using aidl::android::media::audio::common::AudioDevice;
using aidl::android::media::audio::common::AudioDeviceType;
using aidl::android::media::audio::common::AudioOffloadInfo;
using aidl::android::media::audio::common::MicrophoneInfo;
using jf::audio::InPath;
using jf::audio::OutPath;
using jf::audio::TablaCard;
using jf::audio::TablaInput;
using jf::audio::TablaOutput;

namespace aidl::android::hardware::audio::core {

namespace {

constexpr int64_t kNanosPerSecond = 1000000000LL;
// How long to keep the simulated pace before trying the PCM again.
constexpr int64_t kReopenDelayNs = kNanosPerSecond;

int64_t nowNs() {
    struct timespec ts = {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<int64_t>(ts.tv_sec) * kNanosPerSecond + ts.tv_nsec;
}

OutPath outPathFor(const std::vector<AudioDevice>& devices) {
    bool speaker = false, earpiece = false, headphones = false;
    for (const auto& device : devices) {
        switch (device.type.type) {
            case AudioDeviceType::OUT_SPEAKER_EARPIECE:
                earpiece = true;
                break;
            case AudioDeviceType::OUT_HEADPHONE:
            case AudioDeviceType::OUT_HEADSET:
                headphones = true;
                break;
            default:
                speaker = true;
                break;
        }
    }
    if (headphones) return speaker ? OutPath::kSpeakerAndHeadphones : OutPath::kHeadphones;
    if (earpiece && !speaker) return OutPath::kEarpiece;
    return OutPath::kSpeaker;
}

}  // namespace

StreamJf::StreamJf(StreamContext* context, const Metadata& metadata)
    : StreamCommonImpl(context, metadata),
      mIsInput(isInput(metadata)),
      mFrameSizeBytes(getContext().getFrameSize()),
      mSampleRate(getContext().getSampleRate()),
      mChannelCount(getChannelCount(getContext().getChannelLayout())) {
    // Sound dose (MEL) is computed on the data the stream worker passes on.
    context->startStreamDataProcessor();
}

StreamJf::~StreamJf() {
    cleanupWorker();
}

::android::status_t StreamJf::init(DriverCallbackInterface* /*callback*/) {
    LOG(INFO) << __func__ << ": " << (mIsInput ? "input" : "output") << ", " << mSampleRate
              << " Hz, " << mChannelCount << " ch, frame " << mFrameSizeBytes << " bytes";
    return ::android::OK;
}

::android::status_t StreamJf::drain(StreamDescriptor::DrainMode /*mode*/) {
    // Writes block until the data is queued in ALSA, which plays it out.
    return ::android::OK;
}

::android::status_t StreamJf::flush() {
    closePcm();
    return ::android::OK;
}

::android::status_t StreamJf::pause() {
    // The PCM underruns while paused; the next write prepares it again.
    return ::android::OK;
}

::android::status_t StreamJf::standby() {
    closePcm();
    mSimulatedStartNs = 0;
    return ::android::OK;
}

::android::status_t StreamJf::start() {
    applyPendingRoute();
    openPcm();
    return ::android::OK;
}

::android::status_t StreamJf::transfer(void* buffer, size_t frameCount, size_t* actualFrameCount,
                                       int32_t* latencyMs) {
    applyPendingRoute();
    *latencyMs = getContext().getNominalLatencyMs();
    if (!openPcm()) {
        simulateTransfer(buffer, frameCount);
        *actualFrameCount = frameCount;
        return ::android::OK;
    }
    const ssize_t ret =
            mIsInput ? mInput->read(buffer, frameCount) : mOutput->write(buffer, frameCount);
    if (ret < 0) {
        LOG(ERROR) << __func__ << ": " << (mIsInput ? "read" : "write") << " of " << frameCount
                   << " frames failed (" << ret << "), reopening the PCM later";
        closePcm();
        mNextOpenAttemptNs = nowNs() + kReopenDelayNs;
        simulateTransfer(buffer, frameCount);
        *actualFrameCount = frameCount;
        return ::android::OK;
    }
    *actualFrameCount = static_cast<size_t>(ret);
    if (!mIsInput) {
        unsigned queued = 0;
        int64_t timeNs = 0;
        *latencyMs = mOutput->queued(&queued, &timeNs)
                             ? static_cast<int32_t>(queued * 1000LL / mSampleRate)
                             : static_cast<int32_t>(TablaOutput::bufferMs());
    }
    return ::android::OK;
}

::android::status_t StreamJf::refinePosition(StreamDescriptor::Position* position) {
    // The worker counts the frames passed to the PCM; the ones still queued
    // in the ALSA buffer have not been played yet.
    if (mIsInput || mOutput == nullptr || !mOutput->isOpen()) return ::android::OK;
    unsigned queued = 0;
    int64_t timeNs = 0;
    if (!mOutput->queued(&queued, &timeNs)) return ::android::OK;
    position->frames = std::max<int64_t>(0, position->frames - queued);
    position->timeNs = timeNs;
    return ::android::OK;
}

void StreamJf::shutdown() {
    closePcm();
    mOutput.reset();
    mInput.reset();
}

ndk::ScopedAStatus StreamJf::setConnectedDevices(const ConnectedDevices& devices) {
    LOG(INFO) << __func__ << ": " << ::android::internal::ToString(devices);
    if (!devices.empty()) {
        {
            std::lock_guard l(mLock);
            if (mIsInput) {
                mPendingInPath = InPath::kMainMic;
            } else {
                mPendingOutPath = outPathFor(devices);
            }
        }
        auto streamDataProcessor = getContext().getStreamDataProcessor().lock();
        if (streamDataProcessor != nullptr) {
            streamDataProcessor->setAudioDevice(devices[0]);
        }
    }
    return StreamCommonImpl::setConnectedDevices(devices);
}

void StreamJf::applyPendingRoute() {
    std::optional<OutPath> outPath;
    std::optional<InPath> inPath;
    {
        std::lock_guard l(mLock);
        outPath.swap(mPendingOutPath);
        inPath.swap(mPendingInPath);
    }
    if (outPath.has_value() && *outPath != mOutPath) {
        // The board output pins must not switch while the SLIMbus RX
        // transport streams (see the apq8064-tabla machine driver).
        closePcm();
        mOutPath = *outPath;
        mNextOpenAttemptNs = 0;
    }
    if (inPath.has_value() && *inPath != mInPath) {
        closePcm();
        mInPath = *inPath;
        mNextOpenAttemptNs = 0;
    }
}

bool StreamJf::openPcm() {
    if (mIsInput ? (mInput != nullptr && mInput->isOpen())
                 : (mOutput != nullptr && mOutput->isOpen())) {
        return true;
    }
    const int64_t now = nowNs();
    if (now < mNextOpenAttemptNs) return false;
    bool opened = false;
    if (mIsInput) {
        if (mInput == nullptr) mInput = std::make_unique<TablaInput>(mChannelCount);
        if (mInPath == InPath::kNone) mInPath = InPath::kMainMic;
        opened = TablaCard::get().setInPath(mInPath) && mInput->open();
    } else {
        if (mOutput == nullptr) mOutput = std::make_unique<TablaOutput>(mChannelCount);
        if (mOutPath == OutPath::kNone) mOutPath = OutPath::kSpeaker;
        // The speaker and the earpiece are fed from the left slot only.
        mOutput->setMonoMix(mOutPath != OutPath::kHeadphones);
        opened = TablaCard::get().setOutPath(mOutPath) && mOutput->open();
    }
    if (!opened) {
        LOG(ERROR) << __func__ << ": no " << (mIsInput ? "capture" : "playback")
                   << " PCM, keeping time without sound for now";
        mNextOpenAttemptNs = now + kReopenDelayNs;
        return false;
    }
    mSimulatedStartNs = 0;
    return true;
}

void StreamJf::closePcm() {
    if (mOutput != nullptr) mOutput->close();
    if (mInput != nullptr) mInput->close();
}

void StreamJf::simulateTransfer(void* buffer, size_t frameCount) {
    if (mIsInput) memset(buffer, 0, frameCount * mFrameSizeBytes);
    const int64_t now = nowNs();
    if (mSimulatedStartNs == 0 ||
        now - mSimulatedStartNs > mSimulatedFrames * kNanosPerSecond / mSampleRate +
                                          kNanosPerSecond) {
        mSimulatedStartNs = now;
        mSimulatedFrames = 0;
    }
    mSimulatedFrames += frameCount;
    const int64_t dueNs = mSimulatedStartNs + mSimulatedFrames * kNanosPerSecond / mSampleRate;
    if (dueNs > now) usleep(static_cast<useconds_t>((dueNs - now) / 1000));
}

StreamInJf::StreamInJf(StreamContext&& context, const SinkMetadata& sinkMetadata,
                       const std::vector<MicrophoneInfo>& microphones)
    : StreamIn(std::move(context), microphones), StreamJf(&mContextInstance, sinkMetadata) {}

StreamOutJf::StreamOutJf(StreamContext&& context, const SourceMetadata& sourceMetadata,
                         const std::optional<AudioOffloadInfo>& offloadInfo)
    : StreamOut(std::move(context), offloadInfo), StreamJf(&mContextInstance, sourceMetadata) {}

}  // namespace aidl::android::hardware::audio::core
