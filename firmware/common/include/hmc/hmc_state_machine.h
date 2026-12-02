#ifndef HMC_STATE_MACHINE_H
#define HMC_STATE_MACHINE_H

#include <stdbool.h>

#include "hmc/hmc_status.h"

typedef enum
{
    HMC_DRIVE_STATE_BOOT = 0,
    HMC_DRIVE_STATE_SELF_TEST,
    HMC_DRIVE_STATE_READY,
    HMC_DRIVE_STATE_ARMED,
    HMC_DRIVE_STATE_RUNNING,
    HMC_DRIVE_STATE_FAULT_LATCHED
} hmc_drive_state_t;

typedef struct
{
    bool board_identity_valid;
    bool parameters_valid;
    bool bus_voltage_in_range;
    bool current_calibration_valid;
    bool temperature_valid;
    bool hardware_fault_inactive;
    bool command_is_safe;
    bool explicit_enable;
    bool output_control_available;
} hmc_enable_prechecks_t;

typedef struct
{
    hmc_drive_state_t state;
} hmc_state_machine_t;

void hmc_state_machine_init(hmc_state_machine_t *machine);
hmc_result_t hmc_state_machine_begin_self_test(hmc_state_machine_t *machine);
hmc_result_t hmc_state_machine_complete_self_test(
    hmc_state_machine_t *machine,
    bool passed);
hmc_result_t hmc_state_machine_request_arm(
    hmc_state_machine_t *machine,
    const hmc_enable_prechecks_t *prechecks);
hmc_result_t hmc_state_machine_request_start(
    hmc_state_machine_t *machine,
    const hmc_enable_prechecks_t *prechecks);
hmc_result_t hmc_state_machine_request_stop(hmc_state_machine_t *machine);
void hmc_state_machine_latch_fault(hmc_state_machine_t *machine);
hmc_result_t hmc_state_machine_clear_fault(
    hmc_state_machine_t *machine,
    bool hardware_fault_inactive,
    bool clear_conditions_met);
bool hmc_state_machine_pwm_permitted(const hmc_state_machine_t *machine);

#endif
