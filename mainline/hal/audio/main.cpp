/*
 * Galaxy S4 (jflte), mainline kernel: AIDL audio HAL service.
 *
 * Follows hardware/interfaces/audio/aidl/default/main.cpp: IConfig/default
 * and one IModule per module of audio_policy_configuration.xml. The primary
 * module ("default") is ModuleJf; r_submix and usb are the AOSP ones. The
 * same process serves the effects IFactory/default.
 */

#define LOG_TAG "AHAL_MainJf"

#include <cstdlib>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include <android-base/logging.h>
#include <android-base/properties.h>
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <core-impl/AudioPolicyConfigXmlConverter.h>
#include <core-impl/ChildInterface.h>
#include <core-impl/Config.h>
#include <core-impl/Module.h>
#include <system/audio_config.h>

#include "EffectFactoryJf.h"
#include "ModuleJf.h"

using aidl::android::hardware::audio::core::ChildInterface;
using aidl::android::hardware::audio::core::Config;
using aidl::android::hardware::audio::core::Module;
using aidl::android::hardware::audio::core::ModuleJf;
using aidl::android::hardware::audio::core::internal::AudioPolicyConfigXmlConverter;
using aidl::android::hardware::audio::effect::EffectFactoryJf;

namespace {

ChildInterface<Module> createModule(const std::string& name,
                                    std::unique_ptr<Module::Configuration>&& config) {
    ChildInterface<Module> result;
    std::shared_ptr<Module> module;
    if (name == "default") {
        module = ndk::SharedRefBase::make<ModuleJf>(std::move(config));
    } else if (auto type = Module::typeFromString(name); type.has_value()) {
        module = Module::createInstance(*type, std::move(config));
    } else {
        LOG(ERROR) << __func__ << ": module type \"" << name << "\" is not supported";
        return result;
    }
    if (module == nullptr) return result;
    result = std::move(module);
    const std::string fqn = std::string().append(Module::descriptor).append("/").append(name);
    if (AServiceManager_addService(result.getBinder(), fqn.c_str()) != STATUS_OK) {
        LOG(ERROR) << __func__ << ": failed to register \"" << fqn << "\"";
        return ChildInterface<Module>();
    }
    LOG(INFO) << __func__ << ": registered \"" << fqn << "\"";
    return result;
}

}  // namespace

int main() {
    // Random values are used in the AOSP implementation.
    std::srand(std::time(nullptr));
    if (android::base::GetBoolProperty("persist.vendor.audio.hal.debug", false)) {
        android::base::SetMinimumLogSeverity(android::base::DEBUG);
    }
    ABinderProcess_setThreadPoolMaxThreadCount(16);
    ABinderProcess_startThreadPool();

    // Same text as the AOSP service (b/210919187, logd_integration_test).
    LOG(INFO) << "Init for Audio AIDL HAL";

    AudioPolicyConfigXmlConverter audioPolicyConverter{
            ::android::audio_get_audio_policy_config_file()};

    auto config = ndk::SharedRefBase::make<Config>(audioPolicyConverter);
    const std::string configFqn = std::string().append(Config::descriptor).append("/default");
    if (AServiceManager_addService(config->asBinder().get(), configFqn.c_str()) != STATUS_OK) {
        LOG(ERROR) << "failed to register \"" << configFqn << "\"";
    }

    std::vector<ChildInterface<Module>> modules;
    auto moduleConfigs(audioPolicyConverter.releaseModuleConfigs());
    for (auto& [name, moduleConfig] : *moduleConfigs) {
        if (auto module = createModule(name, std::move(moduleConfig)); module) {
            modules.push_back(std::move(module));
        }
    }

    auto effectFactory = ndk::SharedRefBase::make<EffectFactoryJf>();
    const std::string effectsFqn =
            std::string().append(EffectFactoryJf::descriptor).append("/default");
    if (AServiceManager_addService(effectFactory->asBinder().get(), effectsFqn.c_str()) !=
        STATUS_OK) {
        LOG(ERROR) << "failed to register \"" << effectsFqn << "\"";
    }

    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;  // should not reach
}
