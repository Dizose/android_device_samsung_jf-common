#include "KeyDisabler.h"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>

#include <cstdlib>
#include <string>
#include <unistd.h>

namespace {
constexpr char kControlPath[] = "/sys/class/sec/sec_touchkey/keypad_enable";
}

TouchKeyDisabler::TouchKeyDisabler() : mHasKeyDisabler(access(kControlPath, F_OK) == 0) {}

ndk::ScopedAStatus TouchKeyDisabler::getEnabled(bool* enabled) {
    if (enabled == nullptr) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    *enabled = false;
    if (!mHasKeyDisabler) return ndk::ScopedAStatus::ok();

    std::string contents;
    if (!android::base::ReadFileToString(kControlPath, &contents)) {
        LOG(ERROR) << "Failed to read " << kControlPath;
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    *enabled = std::strtol(android::base::Trim(contents).c_str(), nullptr, 10) == 0;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus TouchKeyDisabler::setEnabled(bool enabled) {
    if (!mHasKeyDisabler) return ndk::ScopedAStatus::ok();
    if (!android::base::WriteStringToFile(enabled ? "0" : "1", kControlPath)) {
        LOG(ERROR) << "Failed to write " << kControlPath;
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    return ndk::ScopedAStatus::ok();
}
