#include "Vibrator.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::android::hardware::vibrator::IVibrator;
using aidl::android::hardware::vibrator::JfVibrator;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    auto service = ndk::SharedRefBase::make<JfVibrator>();
    const std::string instance = std::string(IVibrator::descriptor) + "/default";
    const binder_status_t status = AServiceManager_addService(service->asBinder().get(), instance.c_str());
    if (status != STATUS_OK) {
        LOG(ERROR) << "Failed to register vibrator HAL: " << status;
        return 1;
    }
    ABinderProcess_joinThreadPool();
    return 1;
}
