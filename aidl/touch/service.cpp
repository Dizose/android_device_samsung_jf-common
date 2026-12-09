#include "KeyDisabler.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::vendor::lineage::touch::IKeyDisabler;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(1);
    auto service = ndk::SharedRefBase::make<TouchKeyDisabler>();
    const std::string instance = std::string(IKeyDisabler::descriptor) + "/default";
    const binder_status_t status = AServiceManager_addService(service->asBinder().get(), instance.c_str());
    if (status != STATUS_OK) {
        LOG(ERROR) << "Failed to register touch key disabler: " << status;
        return 1;
    }
    ABinderProcess_joinThreadPool();
    return 1;
}
