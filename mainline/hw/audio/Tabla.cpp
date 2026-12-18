/*
 * Galaxy S4 (jflte) on the mainline kernel: the apq8064-tabla sound card.
 * See include/jfaudio/Tabla.h.
 */

#define LOG_TAG "jfaudio_hw"

#include "jfaudio/Tabla.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <algorithm>
#include <string>

#include <android-base/logging.h>
#include <audio_route/audio_route.h>
#include <tinyalsa/asoundlib.h>

namespace jf::audio {

namespace {

const char* pathName(OutPath path) {
    switch (path) {
        case OutPath::kSpeaker:
            return "speaker";
        case OutPath::kEarpiece:
            return "earpiece";
        case OutPath::kHeadphones:
            return "headphones";
        case OutPath::kSpeakerAndHeadphones:
            return "speaker-and-headphones";
        case OutPath::kNone:
            break;
    }
    return nullptr;
}

const char* pathName(InPath path) {
    switch (path) {
        case InPath::kMainMic:
            return "main-mic";
        case InPath::kNone:
            break;
    }
    return nullptr;
}

// /proc/asound/cards: " 0 [apq8064tabla   ]: apq8064-tabla - apq8064-tabla"
int findCard() {
    FILE* f = fopen("/proc/asound/cards", "re");
    if (f == nullptr) {
        PLOG(ERROR) << "cannot open /proc/asound/cards";
        return -1;
    }
    int found = -1;
    char line[256];
    while (found < 0 && fgets(line, sizeof(line), f) != nullptr) {
        int number;
        char id[32];
        if (sscanf(line, " %d [%31[^] ]", &number, id) != 2) continue;
        if (strcmp(id, TablaCard::kCardId) == 0 || strstr(line, TablaCard::kCardName) != nullptr) {
            found = number;
        }
    }
    fclose(f);
    return found;
}

}  // namespace

const char* toString(OutPath path) {
    const char* name = pathName(path);
    return name != nullptr ? name : "none";
}

const char* toString(InPath path) {
    const char* name = pathName(path);
    return name != nullptr ? name : "none";
}

TablaCard& TablaCard::get() {
    static TablaCard instance;
    return instance;
}

int TablaCard::card() {
    std::lock_guard l(mLock);
    return findCardLocked();
}

int TablaCard::findCardLocked() {
    if (mCard < 0) {
        mCard = findCard();
        if (mCard < 0) {
            LOG(ERROR) << "sound card " << kCardName << " not found";
        } else {
            LOG(INFO) << "sound card " << kCardName << " is card " << mCard;
        }
    }
    return mCard;
}

bool TablaCard::initLocked() {
    if (mRoute != nullptr) return true;
    if (findCardLocked() < 0) return false;
    // Writes the initial state of the mixer paths file to the mixer.
    mRoute = audio_route_init(mCard, kMixerPaths);
    if (mRoute == nullptr) {
        LOG(ERROR) << "audio_route_init(" << mCard << ", " << kMixerPaths << ") failed";
        return false;
    }
    return true;
}

bool TablaCard::applyLocked(const char* from, const char* to) {
    if (from != nullptr) audio_route_reset_path(mRoute, from);
    if (to != nullptr && audio_route_apply_path(mRoute, to) != 0) {
        LOG(ERROR) << "mixer path " << to << " is not in " << kMixerPaths;
    }
    if (audio_route_update_mixer(mRoute) != 0) {
        LOG(ERROR) << "mixer update failed";
        return false;
    }
    return true;
}

bool TablaCard::setOutPath(OutPath path) {
    std::lock_guard l(mLock);
    if (path != mOutPath) {
        LOG(INFO) << "output path " << toString(mOutPath) << " -> " << toString(path);
        mOutPath = path;
    }
    // audio_route writes only the controls that differ from its own cache.
    // Read the mixer again, so that switches changed by another program
    // (tinymix, jfaudio_tool) are put back too. audio_route_init writes the
    // initial state at once: the playback PCM is closed here, and the input
    // paths only use controls that are not board output pins.
    if (mRoute != nullptr) {
        audio_route_free(mRoute);
        mRoute = nullptr;
    }
    if (!initLocked()) return false;
    if (const char* name = pathName(mInPath); name != nullptr) {
        audio_route_apply_path(mRoute, name);
    }
    return applyLocked(nullptr, pathName(mOutPath));
}

bool TablaCard::setInPath(InPath path) {
    std::lock_guard l(mLock);
    if (!initLocked()) return false;
    if (path == mInPath) return true;
    LOG(INFO) << "input path " << toString(mInPath) << " -> " << toString(path);
    if (!applyLocked(pathName(mInPath), pathName(path))) return false;
    mInPath = path;
    return true;
}

TablaOutput::TablaOutput(unsigned channels) : mChannels(std::clamp(channels, 1u, 2u)) {}

TablaOutput::~TablaOutput() {
    close();
}

bool TablaOutput::open() {
    if (mPcm != nullptr) return true;
    const int card = TablaCard::get().card();
    if (card < 0) return false;
    struct pcm_config config = {};
    config.channels = kWireChannels;
    config.rate = kRate;
    config.period_size = kPeriodFrames;
    config.period_count = kPeriodCount;
    config.format = PCM_FORMAT_S16_LE;
    // Start after one period instead of a full buffer: 171 ms less delay.
    config.start_threshold = kPeriodFrames;
    mPcm = pcm_open(card, TablaCard::kPlaybackDevice, PCM_OUT | PCM_MONOTONIC, &config);
    if (mPcm == nullptr || !pcm_is_ready(mPcm)) {
        LOG(ERROR) << "cannot open playback PCM " << card << "," << TablaCard::kPlaybackDevice
                   << ": " << (mPcm != nullptr ? pcm_get_error(mPcm) : "no memory");
        if (mPcm != nullptr) pcm_close(mPcm);
        mPcm = nullptr;
        return false;
    }
    LOG(INFO) << "playback PCM open, " << kPeriodCount << "x" << kPeriodFrames << " frames";
    return true;
}

void TablaOutput::close() {
    if (mPcm == nullptr) return;
    pcm_close(mPcm);
    mPcm = nullptr;
    LOG(INFO) << "playback PCM closed";
}

ssize_t TablaOutput::write(const void* data, size_t frames) {
    if (mPcm == nullptr) return -ENODEV;
    if (frames == 0) return 0;
    const int16_t* in = static_cast<const int16_t*>(data);
    const void* wire = data;
    if (mChannels == 1 || mMonoMix) {
        mWire.resize(frames * kWireChannels);
        for (size_t i = 0; i < frames; ++i) {
            int16_t s;
            if (mChannels == 1) {
                s = in[i];
            } else {
                s = static_cast<int16_t>((static_cast<int32_t>(in[2 * i]) + in[2 * i + 1]) / 2);
            }
            mWire[2 * i] = s;
            mWire[2 * i + 1] = s;
        }
        wire = mWire.data();
    }
    // tinyalsa restarts the stream itself after an underrun.
    const int ret = pcm_writei(mPcm, wire, frames);
    if (ret < 0) {
        LOG(ERROR) << "pcm_writei: " << pcm_get_error(mPcm);
        return ret == -1 ? -EIO : ret;
    }
    return ret;
}

bool TablaOutput::queued(unsigned* frames, int64_t* timeNs) {
    if (mPcm == nullptr) return false;
    unsigned avail = 0;
    struct timespec ts = {};
    if (pcm_get_htimestamp(mPcm, &avail, &ts) != 0) return false;
    const unsigned size = pcm_get_buffer_size(mPcm);
    *frames = avail < size ? size - avail : 0;
    *timeNs = static_cast<int64_t>(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
    return true;
}

TablaInput::TablaInput(unsigned channels) : mChannels(std::clamp(channels, 1u, 2u)) {}

TablaInput::~TablaInput() {
    close();
}

bool TablaInput::open() {
    if (mPcm != nullptr) return true;
    const int card = TablaCard::get().card();
    if (card < 0) return false;
    struct pcm_config config = {};
    config.channels = kWireChannels;
    config.rate = kRate;
    config.period_size = kPeriodFrames;
    config.period_count = kPeriodCount;
    config.format = PCM_FORMAT_S16_LE;
    mPcm = pcm_open(card, TablaCard::kCaptureDevice, PCM_IN | PCM_MONOTONIC, &config);
    if (mPcm == nullptr || !pcm_is_ready(mPcm)) {
        LOG(ERROR) << "cannot open capture PCM " << card << "," << TablaCard::kCaptureDevice
                   << ": " << (mPcm != nullptr ? pcm_get_error(mPcm) : "no memory");
        if (mPcm != nullptr) pcm_close(mPcm);
        mPcm = nullptr;
        return false;
    }
    LOG(INFO) << "capture PCM open, " << kPeriodCount << "x" << kPeriodFrames << " frames";
    return true;
}

void TablaInput::close() {
    if (mPcm == nullptr) return;
    pcm_close(mPcm);
    mPcm = nullptr;
    LOG(INFO) << "capture PCM closed";
}

ssize_t TablaInput::read(void* data, size_t frames) {
    if (mPcm == nullptr) return -ENODEV;
    if (frames == 0) return 0;
    void* wire = data;
    if (mChannels != kWireChannels) {
        mWire.resize(frames);
        wire = mWire.data();
    }
    // tinyalsa restarts the stream itself after an overrun.
    const int ret = pcm_readi(mPcm, wire, frames);
    if (ret < 0) {
        LOG(ERROR) << "pcm_readi: " << pcm_get_error(mPcm);
        return ret == -1 ? -EIO : ret;
    }
    if (wire != data) {
        int16_t* out = static_cast<int16_t*>(data);
        for (int i = 0; i < ret; ++i) {
            out[2 * i] = mWire[i];
            out[2 * i + 1] = mWire[i];
        }
    }
    return ret;
}

}  // namespace jf::audio
