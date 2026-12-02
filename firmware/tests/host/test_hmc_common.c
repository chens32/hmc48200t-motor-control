#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hmc/hmc_fault.h"
#include "hmc/hmc_parameters.h"
#include "hmc/hmc_platform.h"
#include "hmc/hmc_state_machine.h"

typedef bool (*hmc_test_function_t)(void);

typedef struct
{
    const char *name;
    hmc_test_function_t function;
} hmc_test_case_t;

#define HMC_TEST_CHECK(expression) \
    do \
    { \
        if (!(expression)) \
        { \
            printf("check failed: %s at %s:%d\n", #expression, __FILE__, __LINE__); \
            return false; \
        } \
    } while (0)

static hmc_enable_prechecks_t hmc_valid_prechecks(void)
{
    hmc_enable_prechecks_t prechecks;

    prechecks.board_identity_valid = true;
    prechecks.parameters_valid = true;
    prechecks.bus_voltage_in_range = true;
    prechecks.current_calibration_valid = true;
    prechecks.temperature_valid = true;
    prechecks.hardware_fault_inactive = true;
    prechecks.command_is_safe = true;
    prechecks.explicit_enable = true;
    prechecks.output_control_available = true;

    return prechecks;
}

static bool test_parameter_validation(void)
{
    hmc_parameter_t parameters[2] = {
        {1U, HMC_PARAMETER_CLASS_BOARD, HMC_PARAMETER_UNIT_VOLT, 48.0F, 20.0F, 60.0F, true},
        {2U, HMC_PARAMETER_CLASS_RUNTIME, HMC_PARAMETER_UNIT_AMPERE, 5.0F, 0.0F, 10.0F, true}
    };
    hmc_parameter_set_t set = {
        HMC_PARAMETER_FORMAT_VERSION,
        2U,
        parameters,
        HMC_PARAMETER_SOURCE_KIT_PROFILE,
        true
    };

    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_OK);

    parameters[1].value = 11.0F;
    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_RANGE);

    parameters[1].value = 5.0F;
    set.integrity_valid = false;
    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_CRC);

    set.integrity_valid = true;
    set.source = HMC_PARAMETER_SOURCE_UNSPECIFIED;
    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_INVALID_ARGUMENT);

    set.source = HMC_PARAMETER_SOURCE_COUNT;
    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_INVALID_ARGUMENT);

    return true;
}

static bool test_duplicate_parameter_ids_are_rejected(void)
{
    hmc_parameter_t parameters[2] = {
        {1U, HMC_PARAMETER_CLASS_BOARD, HMC_PARAMETER_UNIT_VOLT, 48.0F, 20.0F, 60.0F, true},
        {1U, HMC_PARAMETER_CLASS_RUNTIME, HMC_PARAMETER_UNIT_AMPERE, 5.0F, 0.0F, 10.0F, false}
    };
    hmc_parameter_set_t set = {
        HMC_PARAMETER_FORMAT_VERSION,
        2U,
        parameters,
        HMC_PARAMETER_SOURCE_KIT_PROFILE,
        true
    };

    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_INVALID_ARGUMENT);
    return true;
}

static bool test_missing_parameter_sets_are_rejected(void)
{
    hmc_parameter_t parameter = {
        1U,
        HMC_PARAMETER_CLASS_BOARD,
        HMC_PARAMETER_UNIT_VOLT,
        48.0F,
        20.0F,
        60.0F,
        true
    };
    hmc_parameter_set_t set = {
        HMC_PARAMETER_FORMAT_VERSION,
        0U,
        &parameter,
        HMC_PARAMETER_SOURCE_BOARD_BINDING,
        true
    };

    HMC_TEST_CHECK(hmc_parameter_set_validate(0) == HMC_E_INVALID_ARGUMENT);
    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_INVALID_ARGUMENT);

    set.parameter_count = 1U;
    set.parameters = 0;
    HMC_TEST_CHECK(hmc_parameter_set_validate(&set) == HMC_E_INVALID_ARGUMENT);
    return true;
}

static bool test_state_machine_requires_prechecks_and_explicit_enable(void)
{
    hmc_state_machine_t machine;
    hmc_enable_prechecks_t prechecks = hmc_valid_prechecks();

    hmc_state_machine_init(&machine);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_BOOT);
    HMC_TEST_CHECK(!hmc_state_machine_pwm_permitted(&machine));
    HMC_TEST_CHECK(hmc_state_machine_begin_self_test(&machine) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_complete_self_test(&machine, true) == HMC_OK);

    prechecks.bus_voltage_in_range = false;
    HMC_TEST_CHECK(hmc_state_machine_request_arm(&machine, &prechecks) == HMC_E_NOT_READY);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_READY);

    prechecks.bus_voltage_in_range = true;
    prechecks.explicit_enable = false;
    HMC_TEST_CHECK(hmc_state_machine_request_arm(&machine, &prechecks) == HMC_OK);
    HMC_TEST_CHECK(!hmc_state_machine_pwm_permitted(&machine));
    HMC_TEST_CHECK(hmc_state_machine_request_start(&machine, &prechecks) == HMC_E_NOT_READY);

    prechecks.explicit_enable = true;
    HMC_TEST_CHECK(hmc_state_machine_request_start(&machine, &prechecks) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_pwm_permitted(&machine));
    HMC_TEST_CHECK(hmc_state_machine_request_stop(&machine) == HMC_OK);
    HMC_TEST_CHECK(!hmc_state_machine_pwm_permitted(&machine));

    return true;
}

static bool test_state_machine_requires_output_control_authorization(void)
{
    hmc_state_machine_t machine;
    hmc_enable_prechecks_t prechecks = hmc_valid_prechecks();

    hmc_state_machine_init(&machine);
    HMC_TEST_CHECK(hmc_state_machine_begin_self_test(&machine) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_complete_self_test(&machine, true) == HMC_OK);

    prechecks.output_control_available = false;
    HMC_TEST_CHECK(hmc_state_machine_request_arm(&machine, &prechecks) == HMC_E_NOT_READY);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_READY);

    return true;
}

static bool test_faults_require_explicit_clear_conditions(void)
{
    hmc_fault_manager_t faults;
    hmc_state_machine_t machine;

    hmc_fault_manager_init(&faults);
    HMC_TEST_CHECK(hmc_fault_latch(&faults, HMC_FAULT_HARDWARE_ACTIVE, 125U) == HMC_OK);
    HMC_TEST_CHECK(hmc_fault_is_latched(&faults));
    HMC_TEST_CHECK(hmc_fault_latch(&faults, HMC_FAULT_WATCHDOG, 130U) == HMC_OK);
    HMC_TEST_CHECK(faults.latch_count == 2U);
    HMC_TEST_CHECK(faults.first_fault.code == HMC_FAULT_HARDWARE_ACTIVE);
    HMC_TEST_CHECK(faults.last_fault.code == HMC_FAULT_WATCHDOG);
    HMC_TEST_CHECK(hmc_fault_clear(&faults, false, true) == HMC_E_FAULT_ACTIVE);
    HMC_TEST_CHECK(hmc_fault_clear(&faults, true, false) == HMC_E_DENIED);
    HMC_TEST_CHECK(hmc_fault_clear(&faults, true, true) == HMC_OK);
    HMC_TEST_CHECK(!hmc_fault_is_latched(&faults));

    hmc_state_machine_init(&machine);
    hmc_state_machine_latch_fault(&machine);
    HMC_TEST_CHECK(!hmc_state_machine_pwm_permitted(&machine));
    HMC_TEST_CHECK(hmc_state_machine_clear_fault(&machine, false, true) == HMC_E_FAULT_ACTIVE);
    HMC_TEST_CHECK(hmc_state_machine_clear_fault(&machine, true, false) == HMC_E_DENIED);
    HMC_TEST_CHECK(hmc_state_machine_clear_fault(&machine, true, true) == HMC_OK);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_BOOT);

    return true;
}

static bool test_fault_code_strings_are_stable(void)
{
    HMC_TEST_CHECK(strcmp(hmc_fault_code_to_string(HMC_FAULT_NONE), "none") == 0);
    HMC_TEST_CHECK(strcmp(hmc_fault_code_to_string(HMC_FAULT_BUS_VOLTAGE_INVALID),
                          "bus_voltage_invalid") == 0);
    HMC_TEST_CHECK(strcmp(hmc_fault_code_to_string(HMC_FAULT_CURRENT_SENSE_INVALID),
                          "current_sense_invalid") == 0);
    HMC_TEST_CHECK(strcmp(hmc_fault_code_to_string(HMC_FAULT_TEMPERATURE_INVALID),
                          "temperature_invalid") == 0);
    HMC_TEST_CHECK(strcmp(hmc_fault_code_to_string(HMC_FAULT_HARDWARE_ACTIVE),
                          "hardware_active") == 0);
    HMC_TEST_CHECK(strcmp(hmc_fault_code_to_string((hmc_fault_code_t)99), "unknown") == 0);
    return true;
}

static uint32_t test_time_us(void *context)
{
    (void)context;
    return 10U;
}

static hmc_result_t test_watchdog_kick(void *context)
{
    (void)context;
    return HMC_OK;
}

static hmc_result_t test_enter_safe_state(void *context)
{
    bool *called = (bool *)context;
    *called = true;
    return HMC_OK;
}

static hmc_result_t test_log_write(
    void *context,
    hmc_log_level_t level,
    const char *message)
{
    bool *called = (bool *)context;

    if ((level != HMC_LOG_INFO) || (message == 0))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    *called = true;
    return HMC_OK;
}

static bool test_platform_contract_requires_safe_state(void)
{
    bool safe_state_called = false;
    hmc_platform_ops_t incomplete = {0};
    hmc_platform_ops_t complete = {
        &safe_state_called,
        test_time_us,
        test_watchdog_kick,
        test_enter_safe_state,
        test_log_write
    };

    HMC_TEST_CHECK(hmc_platform_ops_validate(&incomplete) == HMC_E_INVALID_ARGUMENT);
    HMC_TEST_CHECK(hmc_platform_ops_validate(&complete) == HMC_OK);
    HMC_TEST_CHECK(hmc_platform_enter_safe_state(&complete) == HMC_OK);
    HMC_TEST_CHECK(safe_state_called);

    safe_state_called = false;
    HMC_TEST_CHECK(hmc_platform_log(&complete, HMC_LOG_INFO, "safe startup") == HMC_OK);
    HMC_TEST_CHECK(safe_state_called);
    HMC_TEST_CHECK(hmc_platform_log(&complete, HMC_LOG_INFO, 0) == HMC_E_INVALID_ARGUMENT);
    HMC_TEST_CHECK(hmc_platform_log(&complete, (hmc_log_level_t)(HMC_LOG_ERROR + 1),
                                    "safe startup") == HMC_E_INVALID_ARGUMENT);
    complete.log_write = 0;
    HMC_TEST_CHECK(hmc_platform_log(&complete, HMC_LOG_INFO, "safe startup") ==
                   HMC_E_UNSUPPORTED);

    return true;
}

int main(void)
{
    const hmc_test_case_t tests[] = {
        {"parameter_validation", test_parameter_validation},
        {"duplicate_parameter_ids_are_rejected", test_duplicate_parameter_ids_are_rejected},
        {"missing_parameter_sets_are_rejected", test_missing_parameter_sets_are_rejected},
        {"state_machine_requires_prechecks_and_explicit_enable", test_state_machine_requires_prechecks_and_explicit_enable},
        {"state_machine_requires_output_control_authorization", test_state_machine_requires_output_control_authorization},
        {"faults_require_explicit_clear_conditions", test_faults_require_explicit_clear_conditions},
        {"fault_code_strings_are_stable", test_fault_code_strings_are_stable},
        {"platform_contract_requires_safe_state", test_platform_contract_requires_safe_state}
    };
    size_t index;
    size_t passed = 0U;

    for (index = 0U; index < (sizeof(tests) / sizeof(tests[0])); index++)
    {
        if (tests[index].function())
        {
            printf("PASS %s\n", tests[index].name);
            passed++;
        }
        else
        {
            printf("FAIL %s\n", tests[index].name);
        }
    }

    printf("%zu/%zu tests passed\n", passed, sizeof(tests) / sizeof(tests[0]));
    return (passed == (sizeof(tests) / sizeof(tests[0]))) ? 0 : 1;
}
