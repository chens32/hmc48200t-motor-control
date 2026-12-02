#ifndef HMC_STATUS_H
#define HMC_STATUS_H

typedef enum
{
    HMC_OK = 0,
    HMC_E_INVALID_ARGUMENT,
    HMC_E_INVALID_STATE,
    HMC_E_RANGE,
    HMC_E_CRC,
    HMC_E_NOT_READY,
    HMC_E_FAULT_ACTIVE,
    HMC_E_DENIED,
    HMC_E_UNSUPPORTED
} hmc_result_t;

const char *hmc_result_to_string(hmc_result_t result);

#endif
