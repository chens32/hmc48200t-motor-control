#ifndef HMC_FAULT_H
#define HMC_FAULT_H

#include <stdbool.h>
#include <stdint.h>

#include "hmc/hmc_status.h"

typedef enum
{
    HMC_FAULT_NONE = 0,
    HMC_FAULT_PARAMETER_INVALID,
    HMC_FAULT_CONFIGURATION_INVALID,
    HMC_FAULT_HARDWARE_ACTIVE,
    HMC_FAULT_BUS_VOLTAGE_INVALID,
    HMC_FAULT_CURRENT_SENSE_INVALID,
    HMC_FAULT_TEMPERATURE_INVALID,
    HMC_FAULT_WATCHDOG,
    HMC_FAULT_CONTROL_TIMING,
    HMC_FAULT_COMMAND_INVALID
} hmc_fault_code_t;

typedef struct
{
    hmc_fault_code_t code;
    uint32_t timestamp_us;
} hmc_fault_record_t;

typedef struct
{
    bool latched;
    uint32_t latch_count;
    hmc_fault_record_t first_fault;
    hmc_fault_record_t last_fault;
} hmc_fault_manager_t;

const char *hmc_fault_code_to_string(hmc_fault_code_t code);
void hmc_fault_manager_init(hmc_fault_manager_t *manager);
bool hmc_fault_is_latched(const hmc_fault_manager_t *manager);
hmc_result_t hmc_fault_latch(
    hmc_fault_manager_t *manager,
    hmc_fault_code_t code,
    uint32_t timestamp_us);
hmc_result_t hmc_fault_clear(
    hmc_fault_manager_t *manager,
    bool hardware_fault_inactive,
    bool clear_conditions_met);

#endif
