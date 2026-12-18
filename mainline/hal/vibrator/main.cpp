/*
 * Galaxy S4 (jflte), mainline kernel: vibrator HAL service.
 */

#define LOG_TAG "android.hardware.vibrator-service.jf-mainline"

#include "Vibrator.h"

#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::android::hardware::vibrator::Vibrator;

int main() {
    // Which input device is the motor is configuration, not code.
    const std::string name = android::base::GetProperty("ro.vendor.vibrator.ff_device", "");
    auto hw = jf::vibrator::FfVibrator::open(name);
    if (!hw) return EXIT_FAILURE;

    ABinderProcess_setThreadPoolMaxThreadCount(0);
    auto vibrator = ndk::SharedRefBase::make<Vibrator>(std::move(hw));
    const std::string instance = std::string(Vibrator::descriptor) + "/default";
    if (AServiceManager_addService(vibrator->asBinder().get(), instance.c_str()) != STATUS_OK) {
        LOG(ERROR) << "could not register " << instance;
        return EXIT_FAILURE;
    }
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // should not reach
}
