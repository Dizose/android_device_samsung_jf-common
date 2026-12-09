#pragma once

#include <aidl/vendor/lineage/touch/BnKeyDisabler.h>

class TouchKeyDisabler final : public aidl::vendor::lineage::touch::BnKeyDisabler {
public:
    TouchKeyDisabler();
    ndk::ScopedAStatus getEnabled(bool* enabled) override;
    ndk::ScopedAStatus setEnabled(bool enabled) override;

private:
    bool mHasKeyDisabler = false;
};
