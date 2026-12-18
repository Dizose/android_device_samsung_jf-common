/*
 * Bring-up check of the vibration motor without the framework:
 *   jfvibrator_tool [ms] [amplitude 0..1]
 */

#include <jfvibrator/FfVibrator.h>

#include <unistd.h>

#include <cstdio>
#include <cstdlib>

int main(int argc, char** argv) {
    const unsigned ms = argc > 1 ? strtoul(argv[1], nullptr, 0) : 500;
    const float amp = argc > 2 ? strtof(argv[2], nullptr) : 1.0f;

    auto vib = jf::vibrator::FfVibrator::open();
    if (!vib) {
        fprintf(stderr, "no FF_RUMBLE input device\n");
        return 1;
    }
    printf("%s (%s): %u ms at %.2f\n", vib->path().c_str(), vib->name().c_str(), ms, amp);
    if (!vib->setAmplitude(amp) || !vib->play(ms)) return 1;
    usleep((ms + 50) * 1000);
    return vib->stop() ? 0 : 1;
}
