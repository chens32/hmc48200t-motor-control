#include "hmc/hmc_fault.h"

const char *hmc_fault_code_to_string(hmc_fault_code_t code)
{
    switch (code)
    {
        case HMC_FAULT_NONE:
            return "none";
        case HMC_FAULT_PARAMETER_INVALID:
            return "parameter_invalid";
        case HMC_FAULT_CONFIGURATION_INVALID:
            return "configuration_invalid";
        case HMC_FAULT_HARDWARE_ACTIVE:
            return "hardware_active";
        case HMC_FAULT_BUS_VOLTAGE_INVALID:
            return "bus_voltage_invalid";
        case HMC_FAULT_CURRENT_SENSE_INVALID:
            return "current_sense_invalid";
        case HMC_FAULT_TEMPERATURE_INVALID:
            return "temperature_invalid";
        case HMC_FAULT_WATCHDOG:
            return "watchdog";
        case HMC_FAULT_CONTROL_TIMING:
            return "control_timing";
        case HMC_FAULT_COMMAND_INVALID:
            return "command_invalid";
        default:
            return "unknown";
    }
}

void hmc_fault_manager_init(hmc_fault_manager_t *manager)
{
    if (manager == 0)
    {
        return;
    }

    manager->latched = false;
    manager->latch_count = 0U;
    manager->first_fault.code = HMC_FAULT_NONE;
    manager->first_fault.timestamp_us = 0U;
    manager->last_fault.code = HMC_FAULT_NONE;
    manager->last_fault.timestamp_us = 0U;
}

bool hmc_fault_is_latched(const hmc_fault_manager_t *manager)
{
    return (manager != 0) && manager->latched;
}

hmc_result_t hmc_fault_latch(
    hmc_fault_manager_t *manager,
    hmc_fault_code_t code,
    uint32_t timestamp_us)
{
    if ((manager == 0) || (code == HMC_FAULT_NONE))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (!manager->latched)
    {
        manager->first_fault.code = code;
        manager->first_fault.timestamp_us = timestamp_us;
    }

    manager->latched = true;
    if (manager->latch_count < UINT32_MAX)
    {
        manager->latch_count++;
    }
    manager->last_fault.code = code;
    manager->last_fault.timestamp_us = timestamp_us;

    return HMC_OK;
}

hmc_result_t hmc_fault_clear(
    hmc_fault_manager_t *manager,
    bool hardware_fault_inactive,
    bool clear_conditions_met)
{
    if (manager == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (!manager->latched)
    {
        return HMC_E_INVALID_STATE;
    }

    if (!hardware_fault_inactive)
    {
        return HMC_E_FAULT_ACTIVE;
    }

    if (!clear_conditions_met)
    {
        return HMC_E_DENIED;
    }

    manager->latched = false;
    return HMC_OK;
}
