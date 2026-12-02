#include "hmc/hmc_status.h"

const char *hmc_result_to_string(hmc_result_t result)
{
    switch (result)
    {
        case HMC_OK:
            return "ok";
        case HMC_E_INVALID_ARGUMENT:
            return "invalid_argument";
        case HMC_E_INVALID_STATE:
            return "invalid_state";
        case HMC_E_RANGE:
            return "range";
        case HMC_E_CRC:
            return "crc";
        case HMC_E_NOT_READY:
            return "not_ready";
        case HMC_E_FAULT_ACTIVE:
            return "fault_active";
        case HMC_E_DENIED:
            return "denied";
        case HMC_E_UNSUPPORTED:
            return "unsupported";
        default:
            return "unknown";
    }
}
