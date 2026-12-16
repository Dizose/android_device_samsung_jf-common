/*
 * Copyright (C) 2026 The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */
#define LOG_TAG "RILC-jf"

#include "jf_legacy_compat.h"

#include <climits>
#include <cstdlib>
#include <cstring>
#include <log/log.h>

namespace jf_compat {

namespace {

void* convertSignal(const void* in, size_t inLen, size_t* outLen) {
    if (in == nullptr || inLen > sizeof(RIL_SignalStrength_v12)) return nullptr;
    RIL_SignalStrength_v12* ss = (RIL_SignalStrength_v12*)calloc(1, sizeof(*ss));
    if (!ss) return nullptr;
    /* Older layouts are prefixes of v12 (v6 < v8 < v10 < v12). */
    memcpy(ss, in, inLen);
    if (inLen < offsetof(RIL_SignalStrength_v12, TD_SCDMA_SignalStrength) +
                        sizeof(ss->TD_SCDMA_SignalStrength))
        ss->TD_SCDMA_SignalStrength.rscp = INT_MAX;
    ss->WCDMA_SignalStrength.signalStrength = 99;
    ss->WCDMA_SignalStrength.bitErrorRate = 99;
    ss->NR_SignalStrength.ssRsrp = INT_MAX;
    ss->NR_SignalStrength.ssRsrq = INT_MAX;
    ss->NR_SignalStrength.ssSinr = INT_MAX;
    ss->NR_SignalStrength.csiRsrp = INT_MAX;
    ss->NR_SignalStrength.csiRsrq = INT_MAX;
    ss->NR_SignalStrength.csiSinr = INT_MAX;
    *outLen = sizeof(*ss);
    return ss;
}

}  // namespace

bool convertSolicited(int rilVersion, int request, RIL_Errno* e,
                      void* in, size_t inLen, void** out, size_t* outLen, void** owned) {
    *owned = nullptr;
    if (rilVersion >= 12) return false;

    switch (request) {
        case RIL_REQUEST_GET_SIM_STATUS: {
            if (in == nullptr || inLen != sizeof(RIL_CardStatus_v6)) return false;
            const RIL_CardStatus_v6* old = (const RIL_CardStatus_v6*)in;
            RIL_CardStatus_v1_5* cs = (RIL_CardStatus_v1_5*)calloc(1, sizeof(*cs));
            if (!cs) return false;
            cs->base.base.base = *old;
            cs->base.base.physicalSlotId = 0;
            cs->base.base.atr = nullptr;
            cs->base.base.iccid = nullptr;
            cs->base.eid = nullptr;
            int n = old->num_applications;
            if (n < 0) n = 0;
            if (n > RIL_CARD_MAX_APPS) n = RIL_CARD_MAX_APPS;
            for (int i = 0; i < n; i++) {
                cs->applications[i].base = old->applications[i];
                cs->applications[i].persoSubstate =
                        (RIL_PersoSubstateV1_5)old->applications[i].perso_substate;
            }
            *out = cs; *outLen = sizeof(*cs); *owned = cs;
            return true;
        }
        case RIL_REQUEST_VOICE_REGISTRATION_STATE: {
            /* ril_service.cpp parses the legacy string array itself, but only
             * accepts exactly 18 strings; the blob sends 15. Pad with NULLs. */
            const int kVoiceStrings = 18;
            if (in == nullptr || inLen % sizeof(char*) != 0) return false;
            int num = inLen / sizeof(char*);
            if (num >= kVoiceStrings) return false;
            char** padded = (char**)calloc(kVoiceStrings, sizeof(char*));
            if (!padded) return false;
            memcpy(padded, in, inLen);
            ALOGD("voice reg: padded %d -> %d strings", num, kVoiceStrings);
            *out = padded; *outLen = kVoiceStrings * sizeof(char*); *owned = padded;
            return true;
        }
        /* RIL_REQUEST_DATA_REGISTRATION_STATE: 6/11/14 strings are parsed
         * natively by ril_service.cpp, no conversion needed. */
        case RIL_REQUEST_SIGNAL_STRENGTH: {
            if (in == nullptr || inLen == sizeof(RIL_SignalStrength_v12)) return false;
            size_t len = 0;
            void* ss = convertSignal(in, inLen, &len);
            if (!ss) return false;
            *out = ss; *outLen = len; *owned = ss;
            return true;
        }
        case RIL_REQUEST_GET_CELL_INFO_LIST: {
            if (inLen != 0 && inLen % sizeof(RIL_CellInfo_v16) == 0) return false;
            /* RIL_CellInfo (v6) lists are not converted: report unsupported. */
            if (*e == RIL_E_SUCCESS) *e = RIL_E_REQUEST_NOT_SUPPORTED;
            *out = nullptr; *outLen = 0;
            return true;
        }
        default:
            return false;
    }
}

bool convertUnsolicited(int rilVersion, int unsol, const void* in, size_t inLen,
                        const void** out, size_t* outLen, void** owned) {
    *owned = nullptr;
    *out = in;
    *outLen = inLen;
    if (rilVersion >= 12) return true;

    switch (unsol) {
        case RIL_UNSOL_SIGNAL_STRENGTH: {
            if (in == nullptr || inLen == sizeof(RIL_SignalStrength_v12)) return true;
            size_t len = 0;
            void* ss = convertSignal(in, inLen, &len);
            if (!ss) return false;
            *out = ss; *outLen = len; *owned = ss;
            return true;
        }
        case RIL_UNSOL_CELL_INFO_LIST:
            /* Legacy RIL_CellInfo list: not converted, drop it. */
            return inLen != 0 && inLen % sizeof(RIL_CellInfo_v12) == 0;
        default:
            return true;
    }
}

void release(void* owned) {
    free(owned);
}

}  // namespace jf_compat
