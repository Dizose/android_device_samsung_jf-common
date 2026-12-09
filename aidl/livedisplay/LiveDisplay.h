#pragma once

#include <aidl/vendor/lineage/livedisplay/BnDisplayColorCalibration.h>
#include <aidl/vendor/lineage/livedisplay/BnDisplayModes.h>
#include <aidl/vendor/lineage/livedisplay/BnSunlightEnhancement.h>

#include <map>
#include <string>

class JfDisplayModes final : public aidl::vendor::lineage::livedisplay::BnDisplayModes {
public:
    JfDisplayModes();
    ndk::ScopedAStatus getDisplayModes(std::vector<aidl::vendor::lineage::livedisplay::DisplayMode>* modes) override;
    ndk::ScopedAStatus getCurrentDisplayMode(aidl::vendor::lineage::livedisplay::DisplayMode* mode) override;
    ndk::ScopedAStatus getDefaultDisplayMode(aidl::vendor::lineage::livedisplay::DisplayMode* mode) override;
    ndk::ScopedAStatus setDisplayMode(int32_t modeID, bool makeDefault) override;
private:
    aidl::vendor::lineage::livedisplay::DisplayMode makeMode(int32_t id) const;
    static const std::map<int32_t, std::string> kModeMap;
    int32_t mDefaultModeId = 0;
};

class JfDisplayColorCalibration final : public aidl::vendor::lineage::livedisplay::BnDisplayColorCalibration {
public:
    ndk::ScopedAStatus getMaxValue(int32_t* value) override;
    ndk::ScopedAStatus getMinValue(int32_t* value) override;
    ndk::ScopedAStatus getCalibration(std::vector<int32_t>* rgb) override;
    ndk::ScopedAStatus setCalibration(const std::vector<int32_t>& rgb) override;
};

class JfSunlightEnhancement final : public aidl::vendor::lineage::livedisplay::BnSunlightEnhancement {
public:
    JfSunlightEnhancement();
    ndk::ScopedAStatus getEnabled(bool* enabled) override;
    ndk::ScopedAStatus setEnabled(bool enabled) override;
private:
    bool mHasHBM = false;
};
