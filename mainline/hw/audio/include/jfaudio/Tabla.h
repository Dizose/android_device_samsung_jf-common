/*
 * Galaxy S4 (jflte) on the mainline kernel: the apq8064-tabla sound card.
 *
 * Hardware layer only: ALSA through tinyalsa and audio_route, no binder and
 * no Android HAL interfaces. The AIDL audio HAL (mainline/hal/audio) calls it.
 *
 * Kernel side (Dizose/linux, jflte/android):
 *   sound/soc/qcom/apq8064-tabla.c  machine driver, card "apq8064-tabla"
 *   sound/soc/qcom/apq8064-slim.c   SLIMbus PCM without the DSP
 *   sound/soc/codecs/wcd9310.c      WCD9310 codec
 *
 * PCM device 0 plays S16_LE 48 kHz; the SLIMbus transport always carries two
 * slots (left feeds the speaker, earpiece and HPHL, right feeds HPHR) and the
 * DMA works on two fixed periods of 32 KiB. PCM device 1 records mono S16_LE
 * 48 kHz from the main microphone (AMIC3).
 *
 * The codec driver routes the codec muxes at probe; userspace only switches
 * the board outputs with the "Speaker", "Earpiece" and "Headphone" DAPM pin
 * switches. The machine driver notes that a pin must not be switched off
 * while a PCM streams into it, so routes change only with the PCM closed.
 */

#pragma once

#include <sys/types.h>

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

struct audio_route;
struct pcm;

namespace jf::audio {

// kSpeakerAndHeadphones: ringtones and alarms with headphones plugged in.
enum class OutPath { kNone, kSpeaker, kEarpiece, kHeadphones, kSpeakerAndHeadphones };
enum class InPath { kNone, kMainMic };

const char* toString(OutPath path);
const char* toString(InPath path);

// The card and its mixer. Thread-safe.
class TablaCard {
  public:
    static constexpr const char* kCardId = "apq8064tabla";
    static constexpr const char* kCardName = "apq8064-tabla";
    static constexpr const char* kMixerPaths = "/vendor/etc/mixer_paths_tabla.xml";
    static constexpr unsigned kPlaybackDevice = 0;
    static constexpr unsigned kCaptureDevice = 1;

    static TablaCard& get();

    // ALSA card number, -1 while the card is not registered. Does not touch
    // the mixer.
    int card();

    // Set the output path and bring the whole mixer to the state of the
    // current paths, whatever other programs changed in it. Only call with
    // the playback PCM closed: it may switch board output pins.
    bool setOutPath(OutPath path);
    // Switch the input path. Only call with the capture PCM closed.
    bool setInPath(InPath path);

  private:
    TablaCard() = default;
    int findCardLocked();
    bool initLocked();
    bool applyLocked(const char* from, const char* to);

    std::mutex mLock;
    int mCard = -1;
    audio_route* mRoute = nullptr;
    OutPath mOutPath = OutPath::kNone;
    InPath mInPath = InPath::kNone;
};

// Playback on PCM device 0.
class TablaOutput {
  public:
    static constexpr unsigned kRate = 48000;
    static constexpr unsigned kWireChannels = 2;
    // apq8064_slim_playback_hardware: period 32768 bytes, exactly 2 periods.
    static constexpr unsigned kPeriodFrames = 8192;
    static constexpr unsigned kPeriodCount = 2;

    // channels: channel count of the data passed to write(), 1 or 2.
    explicit TablaOutput(unsigned channels);
    ~TablaOutput();
    TablaOutput(const TablaOutput&) = delete;
    TablaOutput& operator=(const TablaOutput&) = delete;

    bool open();
    void close();
    bool isOpen() const { return mPcm != nullptr; }

    // The speaker and the earpiece take the left slot only: mix both
    // channels into it.
    void setMonoMix(bool monoMix) { mMonoMix = monoMix; }

    // Blocks until the data is queued. Returns the frames written or a
    // negative errno.
    ssize_t write(const void* data, size_t frames);

    // Frames queued in the ALSA buffer and not played yet, and the time the
    // count was taken (CLOCK_MONOTONIC ns). False when unknown.
    bool queued(unsigned* frames, int64_t* timeNs);

    static unsigned bufferMs() { return kPeriodFrames * kPeriodCount * 1000 / kRate; }

  private:
    const unsigned mChannels;
    bool mMonoMix = false;
    pcm* mPcm = nullptr;
    std::vector<int16_t> mWire;
};

// Capture on PCM device 1.
class TablaInput {
  public:
    static constexpr unsigned kRate = 48000;
    static constexpr unsigned kWireChannels = 1;
    // apq8064_slim_capture_hardware: periods of 4096..16384 bytes, 4..16
    // of them. 2048 frames (43 ms) x 4.
    static constexpr unsigned kPeriodFrames = 2048;
    static constexpr unsigned kPeriodCount = 4;

    // channels: channel count read() must deliver, 1 or 2 (mono copied).
    explicit TablaInput(unsigned channels);
    ~TablaInput();
    TablaInput(const TablaInput&) = delete;
    TablaInput& operator=(const TablaInput&) = delete;

    bool open();
    void close();
    bool isOpen() const { return mPcm != nullptr; }

    // Blocks until the frames are captured. Returns the frames read or a
    // negative errno.
    ssize_t read(void* data, size_t frames);

  private:
    const unsigned mChannels;
    pcm* mPcm = nullptr;
    std::vector<int16_t> mWire;
};

}  // namespace jf::audio
