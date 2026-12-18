/*
 * jfaudio_tool: checks the apq8064-tabla card of the jflte mainline kernel
 * through libjfaudiohw, the code the audio HAL uses, without audioserver.
 *
 *   jfaudio_tool play <speaker|earpiece|headphones|both> [seconds] [hz]
 *       A sine tone; for headphones the left channel first, then the right.
 *   jfaudio_tool record <seconds> <file.wav>
 *       The main microphone, mono 48 kHz 16-bit.
 *
 * The PCMs are exclusive, and the mixer pins must not switch while the HAL
 * plays: the tool first checks that the PCM is free. The audio HAL closes it
 * in standby, about 3 s after the last sound.
 */

#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <android-base/logging.h>
#include <jfaudio/Tabla.h>

using jf::audio::OutPath;
using jf::audio::TablaCard;
using jf::audio::TablaInput;
using jf::audio::TablaOutput;

namespace {

int usage() {
    fprintf(stderr,
            "usage: jfaudio_tool play <speaker|earpiece|headphones|both> [seconds] [hz]\n"
            "       jfaudio_tool record <seconds> <file.wav>\n");
    return 2;
}

bool parseOutPath(const char* name, OutPath* path) {
    if (strcmp(name, "speaker") == 0) {
        *path = OutPath::kSpeaker;
    } else if (strcmp(name, "earpiece") == 0) {
        *path = OutPath::kEarpiece;
    } else if (strcmp(name, "headphones") == 0) {
        *path = OutPath::kHeadphones;
    } else if (strcmp(name, "both") == 0) {
        *path = OutPath::kSpeakerAndHeadphones;
    } else {
        return false;
    }
    return true;
}

int play(OutPath path, int seconds, double hz) {
    TablaCard& card = TablaCard::get();
    if (card.card() < 0) {
        fprintf(stderr, "no %s sound card\n", TablaCard::kCardName);
        return 1;
    }
    TablaOutput out(2);
    // Is the playback PCM free (audio HAL in standby)? Only then the pins
    // may switch.
    if (!out.open()) {
        fprintf(stderr, "playback PCM busy or failing, see logcat -s jfaudio_hw\n");
        return 1;
    }
    out.close();
    if (!card.setOutPath(path)) {
        fprintf(stderr, "cannot set the mixer path %s\n", jf::audio::toString(path));
        return 1;
    }
    out.setMonoMix(path != OutPath::kHeadphones);
    if (!out.open()) {
        fprintf(stderr, "cannot open the playback PCM\n");
        return 1;
    }
    printf("playing %.0f Hz for %d s to %s\n", hz, seconds, jf::audio::toString(path));
    const unsigned chunk = TablaOutput::kPeriodFrames / 2;
    const unsigned total = static_cast<unsigned>(seconds) * TablaOutput::kRate;
    std::vector<int16_t> buffer(chunk * 2);
    const double step = 2.0 * M_PI * hz / TablaOutput::kRate;
    double phase = 0;
    for (unsigned done = 0; done < total; done += chunk) {
        // Headphones: the left channel in the first half, the right one after.
        const bool left = path != OutPath::kHeadphones || done < total / 2;
        const bool right = path != OutPath::kHeadphones || done >= total / 2;
        for (unsigned i = 0; i < chunk; ++i) {
            const auto sample = static_cast<int16_t>(8000.0 * std::sin(phase));
            phase = std::fmod(phase + step, 2.0 * M_PI);
            buffer[2 * i] = left ? sample : 0;
            buffer[2 * i + 1] = right ? sample : 0;
        }
        if (const ssize_t ret = out.write(buffer.data(), chunk); ret < 0) {
            fprintf(stderr, "write failed: %s\n", strerror(static_cast<int>(-ret)));
            return 1;
        }
    }
    // Let the queued periods play out before closing.
    usleep(TablaOutput::bufferMs() * 1000);
    out.close();
    printf("done\n");
    return 0;
}

void putLe32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

void putLe16(uint8_t* p, uint16_t v) {
    p[0] = static_cast<uint8_t>(v);
    p[1] = static_cast<uint8_t>(v >> 8);
}

int record(int seconds, const char* file) {
    if (TablaCard::get().card() < 0) {
        fprintf(stderr, "no %s sound card\n", TablaCard::kCardName);
        return 1;
    }
    // The main microphone route is fixed in the driver: no mixer change, so
    // that the tool can record while the audio HAL plays.
    TablaInput in(1);
    if (!in.open()) {
        fprintf(stderr, "capture PCM busy or failing, see logcat -s jfaudio_hw\n");
        return 1;
    }
    const uint32_t frames = static_cast<uint32_t>(seconds) * TablaInput::kRate;
    std::vector<int16_t> samples(frames);
    printf("recording %d s from the main microphone\n", seconds);
    for (uint32_t done = 0; done < frames;) {
        const uint32_t chunk = std::min<uint32_t>(TablaInput::kPeriodFrames, frames - done);
        const ssize_t ret = in.read(samples.data() + done, chunk);
        if (ret < 0) {
            fprintf(stderr, "read failed: %s\n", strerror(static_cast<int>(-ret)));
            return 1;
        }
        done += static_cast<uint32_t>(ret);
    }
    in.close();

    int peak = 0;
    for (int16_t s : samples) peak = std::max(peak, std::abs(static_cast<int>(s)));
    uint8_t header[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E',
                          'f', 'm', 't', ' ', 0, 0, 0, 0, 0, 0, 0, 0,
                          0,   0,   0,   0,   0, 0, 0, 0, 0, 0, 0, 0,
                          'd', 'a', 't', 'a', 0, 0, 0, 0};
    const uint32_t dataBytes = frames * 2;
    putLe32(header + 4, 36 + dataBytes);
    putLe32(header + 16, 16);                      // fmt chunk size
    putLe16(header + 20, 1);                       // PCM
    putLe16(header + 22, 1);                       // mono
    putLe32(header + 24, TablaInput::kRate);       // sample rate
    putLe32(header + 28, TablaInput::kRate * 2);   // byte rate
    putLe16(header + 32, 2);                       // block align
    putLe16(header + 34, 16);                      // bits per sample
    putLe32(header + 40, dataBytes);
    FILE* f = fopen(file, "we");
    if (f == nullptr) {
        fprintf(stderr, "cannot write %s: %s\n", file, strerror(errno));
        return 1;
    }
    const bool ok = fwrite(header, sizeof(header), 1, f) == 1 &&
                    fwrite(samples.data(), 2, frames, f) == frames;
    fclose(f);
    if (!ok) {
        fprintf(stderr, "write to %s failed\n", file);
        return 1;
    }
    printf("wrote %s, peak %d of 32768\n", file, peak);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    android::base::InitLogging(argv, android::base::StderrLogger);
    if (argc >= 3 && strcmp(argv[1], "play") == 0) {
        OutPath path;
        if (!parseOutPath(argv[2], &path)) return usage();
        const int seconds = argc >= 4 ? atoi(argv[3]) : 3;
        const double hz = argc >= 5 ? atof(argv[4]) : 440.0;
        if (seconds <= 0 || seconds > 60 || hz <= 0 || hz >= 20000) return usage();
        return play(path, seconds, hz);
    }
    if (argc == 4 && strcmp(argv[1], "record") == 0) {
        const int seconds = atoi(argv[2]);
        if (seconds <= 0 || seconds > 60) return usage();
        return record(seconds, argv[3]);
    }
    return usage();
}
