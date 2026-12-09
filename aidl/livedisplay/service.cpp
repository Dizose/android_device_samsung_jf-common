#include "LiveDisplay.h"

#include <android-base/logging.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>

using aidl::vendor::lineage::livedisplay::IDisplayColorCalibration;
using aidl::vendor::lineage::livedisplay::IDisplayModes;
using aidl::vendor::lineage::livedisplay::ISunlightEnhancement;

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    auto calibration = ndk::SharedRefBase::make<JfDisplayColorCalibration>();
    auto modes = ndk::SharedRefBase::make<JfDisplayModes>();
    auto sunlight = ndk::SharedRefBase::make<JfSunlightEnhancement>();

    const std::string calibrationInstance = std::string(IDisplayColorCalibration::descriptor) + "/default";
    binder_status_t status = AServiceManager_addService(calibration->asBinder().get(), calibrationInstance.c_str());
    CHECK_EQ(status, STATUS_OK);
    const std::string modesInstance = std::string(IDisplayModes::descriptor) + "/default";
    status = AServiceManager_addService(modes->asBinder().get(), modesInstance.c_str());
    CHECK_EQ(status, STATUS_OK);
    const std::string sunlightInstance = std::string(ISunlightEnhancement::descriptor) + "/default";
    status = AServiceManager_addService(sunlight->asBinder().get(), sunlightInstance.c_str());
    CHECK_EQ(status, STATUS_OK);

    ABinderProcess_joinThreadPool();
    return 1;
}
