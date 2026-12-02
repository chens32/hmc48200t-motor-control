#include "hmc/hmc_state_machine.h"

static bool hmc_prechecks_for_arm(const hmc_enable_prechecks_t *prechecks)
{
    return (prechecks != 0) && prechecks->board_identity_valid &&
           prechecks->parameters_valid && prechecks->bus_voltage_in_range &&
           prechecks->current_calibration_valid && prechecks->temperature_valid &&
           prechecks->hardware_fault_inactive && prechecks->command_is_safe &&
           prechecks->output_control_available;
}

void hmc_state_machine_init(hmc_state_machine_t *machine)
{
    if (machine != 0)
    {
        machine->state = HMC_DRIVE_STATE_BOOT;
    }
}

hmc_result_t hmc_state_machine_begin_self_test(hmc_state_machine_t *machine)
{
    if (machine == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (machine->state != HMC_DRIVE_STATE_BOOT)
    {
        return HMC_E_INVALID_STATE;
    }

    machine->state = HMC_DRIVE_STATE_SELF_TEST;
    return HMC_OK;
}

hmc_result_t hmc_state_machine_complete_self_test(
    hmc_state_machine_t *machine,
    bool passed)
{
    if (machine == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (machine->state != HMC_DRIVE_STATE_SELF_TEST)
    {
        return HMC_E_INVALID_STATE;
    }

    if (!passed)
    {
        machine->state = HMC_DRIVE_STATE_FAULT_LATCHED;
        return HMC_E_DENIED;
    }

    machine->state = HMC_DRIVE_STATE_READY;
    return HMC_OK;
}

hmc_result_t hmc_state_machine_request_arm(
    hmc_state_machine_t *machine,
    const hmc_enable_prechecks_t *prechecks)
{
    if ((machine == 0) || (prechecks == 0))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (machine->state == HMC_DRIVE_STATE_FAULT_LATCHED)
    {
        return HMC_E_FAULT_ACTIVE;
    }

    if (machine->state != HMC_DRIVE_STATE_READY)
    {
        return HMC_E_INVALID_STATE;
    }

    if (!hmc_prechecks_for_arm(prechecks))
    {
        return HMC_E_NOT_READY;
    }

    machine->state = HMC_DRIVE_STATE_ARMED;
    return HMC_OK;
}

hmc_result_t hmc_state_machine_request_start(
    hmc_state_machine_t *machine,
    const hmc_enable_prechecks_t *prechecks)
{
    if ((machine == 0) || (prechecks == 0))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (machine->state == HMC_DRIVE_STATE_FAULT_LATCHED)
    {
        return HMC_E_FAULT_ACTIVE;
    }

    if (machine->state != HMC_DRIVE_STATE_ARMED)
    {
        return HMC_E_INVALID_STATE;
    }

    if (!hmc_prechecks_for_arm(prechecks) || !prechecks->explicit_enable)
    {
        return HMC_E_NOT_READY;
    }

    machine->state = HMC_DRIVE_STATE_RUNNING;
    return HMC_OK;
}

hmc_result_t hmc_state_machine_request_stop(hmc_state_machine_t *machine)
{
    if (machine == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if ((machine->state != HMC_DRIVE_STATE_ARMED) &&
        (machine->state != HMC_DRIVE_STATE_RUNNING))
    {
        return HMC_E_INVALID_STATE;
    }

    machine->state = HMC_DRIVE_STATE_READY;
    return HMC_OK;
}

void hmc_state_machine_latch_fault(hmc_state_machine_t *machine)
{
    if (machine != 0)
    {
        machine->state = HMC_DRIVE_STATE_FAULT_LATCHED;
    }
}

hmc_result_t hmc_state_machine_clear_fault(
    hmc_state_machine_t *machine,
    bool hardware_fault_inactive,
    bool clear_conditions_met)
{
    if (machine == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (machine->state != HMC_DRIVE_STATE_FAULT_LATCHED)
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

    machine->state = HMC_DRIVE_STATE_BOOT;
    return HMC_OK;
}

bool hmc_state_machine_pwm_permitted(const hmc_state_machine_t *machine)
{
    return (machine != 0) && (machine->state == HMC_DRIVE_STATE_RUNNING);
}
