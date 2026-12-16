/*
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 *
 * jf (Galaxy S4) legacy RIL compatibility.
 *
 * The Samsung QC RIL blob (libril-qc-qmi-1.so) reports RIL_VERSION 11 and
 * answers in the pre-12 formats: RIL_CardStatus_v6, string-array registration
 * states, RIL_SignalStrength_v10 and RIL_CellInfo (v6). This libril (from the
 * cuttlefish reference-libril) only accepts the newest structures, so legacy
 * responses are converted here before they reach ril_service.cpp.
 */
#pragma once

#include <stddef.h>
#include "ril.h"

namespace jf_compat {

/* Returns true if the response was replaced. *out/*outLen point to a
 * heap buffer that must be released with release() after dispatch. */
bool convertSolicited(int rilVersion, int request, RIL_Errno* e,
                      void* in, size_t inLen, void** out, size_t* outLen, void** owned);

/* Returns false if the indication must be dropped. */
bool convertUnsolicited(int rilVersion, int unsol, const void* in, size_t inLen,
                        const void** out, size_t* outLen, void** owned);

void release(void* owned);

}  // namespace jf_compat
