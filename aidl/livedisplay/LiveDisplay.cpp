#include "LiveDisplay.h"

#include <android-base/file.h>
#include <android-base/logging.h>
#include <android-base/strings.h>

#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unistd.h>

using aidl::vendor::lineage::livedisplay::DisplayMode;

namespace {
constexpr char kModePath[] = "/sys/class/mdnie/mdnie/mode";
constexpr char kModeMaxPath[] = "/sys/class/mdnie/mdnie/mode_max";
constexpr char kDefaultPath[] = "/data/vendor/display/.displaymodedefault";
constexpr char kRgbPath[] = "/sys/class/graphics/fb0/rgb";
constexpr char kHBMPath[] = "/sys/class/lcd/panel/panel/auto_brightness";
constexpr char kSREPath[] = "/sys/class/mdnie/mdnie/outdoor";
}

const std::map<int32_t, std::string> JfDisplayModes::kModeMap = {
    {0, "Dynamic"}, {1, "Standard"}, {2, "Natural"}, {3, "Cinema"}, {4, "Adaptive"},
};

JfDisplayModes::JfDisplayModes() {
    std::ifstream defaultFile(kDefaultPath);
    int value = 0;
    if (defaultFile >> value && kModeMap.count(value)) mDefaultModeId = value;
    setDisplayMode(mDefaultModeId, false);
}

DisplayMode JfDisplayModes::makeMode(int32_t id) const {
    DisplayMode mode;
    mode.id = id;
    mode.name = kModeMap.at(id);
    return mode;
}

ndk::ScopedAStatus JfDisplayModes::getDisplayModes(std::vector<DisplayMode>* modes) {
    if (modes == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    int maxMode = static_cast<int>(kModeMap.size());
    std::ifstream maxFile(kModeMaxPath);
    maxFile >> maxMode;
    modes->clear();
    for (const auto& entry : kModeMap) {
        if (entry.first < maxMode) modes->push_back(makeMode(entry.first));
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayModes::getCurrentDisplayMode(DisplayMode* mode) {
    if (mode == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    int value = mDefaultModeId;
    std::ifstream modeFile(kModePath);
    if (modeFile >> value && !kModeMap.count(value)) value = mDefaultModeId;
    *mode = makeMode(value);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayModes::getDefaultDisplayMode(DisplayMode* mode) {
    if (mode == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    *mode = makeMode(mDefaultModeId);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayModes::setDisplayMode(int32_t modeID, bool makeDefault) {
    const auto iter = kModeMap.find(modeID);
    if (iter == kModeMap.end()) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    if (!android::base::WriteStringToFile(std::to_string(modeID), kModePath, true)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    if (makeDefault) {
        if (!android::base::WriteStringToFile(std::to_string(modeID), kDefaultPath, true)) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
        }
        mDefaultModeId = modeID;
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayColorCalibration::getMaxValue(int32_t* value) {
    if (value == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    *value = 32768;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayColorCalibration::getMinValue(int32_t* value) {
    if (value == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    *value = 255;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayColorCalibration::getCalibration(std::vector<int32_t>* rgb) {
    if (rgb == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    std::string contents;
    if (!android::base::ReadFileToString(kRgbPath, &contents)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    std::istringstream input(android::base::Trim(contents));
    rgb->clear();
    int32_t value;
    while (input >> value) rgb->push_back(value);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfDisplayColorCalibration::setCalibration(const std::vector<int32_t>& rgb) {
    if (rgb.empty()) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    std::string contents;
    for (const int32_t value : rgb) {
        if (!contents.empty()) contents += " ";
        contents += std::to_string(value);
    }
    if (!android::base::WriteStringToFile(contents, kRgbPath, true)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    return ndk::ScopedAStatus::ok();
}

JfSunlightEnhancement::JfSunlightEnhancement() : mHasHBM(access(kHBMPath, F_OK) == 0) {}

ndk::ScopedAStatus JfSunlightEnhancement::getEnabled(bool* enabled) {
    if (enabled == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    *enabled = false;
    std::string contents;
    if (!android::base::ReadFileToString(kSREPath, &contents)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    const int sre = std::strtol(android::base::Trim(contents).c_str(), nullptr, 10);
    if (sre != 1) return ndk::ScopedAStatus::ok();
    if (!mHasHBM || !android::base::ReadFileToString(kHBMPath, &contents)) {
        *enabled = true;
        return ndk::ScopedAStatus::ok();
    }
    *enabled = std::strtol(android::base::Trim(contents).c_str(), nullptr, 10) == 6;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus JfSunlightEnhancement::setEnabled(bool enabled) {
    if (mHasHBM && !android::base::WriteStringToFile(enabled ? "6" : "0", kHBMPath, true)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    if (!android::base::WriteStringToFile(enabled ? "1" : "0", kSREPath, true)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_TRANSACTION_FAILED);
    }
    return ndk::ScopedAStatus::ok();
}
