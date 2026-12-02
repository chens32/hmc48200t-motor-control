#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "hmc/hmc_state_machine.h"
#include "hmc_board/hmc_hmc48200t_rev_a.h"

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

static hmc_hmc48200t_rev_a_input_snapshot_t hmc_valid_snapshot(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot;

    memset(&snapshot, 0, sizeof(snapshot));
    snapshot.board_identity_valid = true;
    snapshot.parameter_set_valid = true;
    snapshot.bus_voltage_in_range = true;
    snapshot.current_calibration_valid = true;
    snapshot.temperature_valid = true;
    snapshot.driver_fault_inactive = true;
    snapshot.command_is_safe = true;
    snapshot.explicit_enable_requested = true;
    snapshot.peripherals.driver_spi_transport_ready = true;
    snapshot.peripherals.can_primary_bus_healthy = true;
    snapshot.peripherals.can_secondary_bus_healthy = true;
    snapshot.peripherals.rs485_bus_healthy = true;
    snapshot.peripherals.scia_console_healthy = true;
    snapshot.peripherals.eqep_input_present = true;
    snapshot.peripherals.hall_input_present = true;
    return snapshot;
}

static const hmc_board_signal_t *hmc_find_signal(const char *logical_name)
{
    size_t count = 0U;
    const hmc_board_signal_t *signals = hmc_hmc48200t_rev_a_signals(&count);
    size_t index;

    for (index = 0U; index < count; index++)
    {
        if (strcmp(signals[index].logical_name, logical_name) == 0)
        {
            return &signals[index];
        }
    }

    return 0;
}

static const char *const hmc_expected_signal_names[] = {
    "gdrv_fault", "gdrv_enable", "gdrv_spi_chip_select", "gdrv_spi_miso",
    "gdrv_spi_mosi", "gdrv_spi_clock", "phase_u_current", "phase_v_current",
    "phase_w_current", "bus_voltage", "dclink_voltage", "temperature_ntc0",
    "temperature_ntc1", "can_primary_tx", "can_primary_rx", "can_primary_standby",
    "can_fd_tx", "can_fd_rx", "can_fd_standby", "rs485_tx", "rs485_rx",
    "rs485_driver_enable", "scia_tx", "scia_rx", "jtag_tck", "jtag_tms",
    "jtag_tdi", "jtag_tdo", "eqep_hall_a", "eqep_hall_b",
    "eqep_strobe_hall_c", "eqep_index", "pwm1p", "pwm1n", "pwm2p",
    "pwm2n", "pwm3p", "pwm3n"
};

static bool test_mapping_is_complete_and_safe(void)
{
    size_t count = 0U;
    const hmc_board_signal_t *signals = hmc_hmc48200t_rev_a_signals(&count);
    size_t index;

    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_validate_mapping() == HMC_OK);
    HMC_TEST_CHECK(signals != 0);
    HMC_TEST_CHECK(count == (sizeof(hmc_expected_signal_names) /
                             sizeof(hmc_expected_signal_names[0])));

    for (index = 0U; index < count; index++)
    {
        HMC_TEST_CHECK(signals[index].logical_name != 0);
        HMC_TEST_CHECK(signals[index].logical_name[0] != '\0');
        HMC_TEST_CHECK(signals[index].net_name != 0);
        HMC_TEST_CHECK(signals[index].net_name[0] != '\0');
        HMC_TEST_CHECK(signals[index].mcu_function != 0);
        HMC_TEST_CHECK(signals[index].mcu_function[0] != '\0');
        HMC_TEST_CHECK(signals[index].source_reference != 0);
        HMC_TEST_CHECK(signals[index].source_reference[0] != '\0');
        HMC_TEST_CHECK(strstr(signals[index].source_reference, "ODB++") != 0);
        HMC_TEST_CHECK(strstr(signals[index].source_reference, "Main MCP source audit") != 0);
        HMC_TEST_CHECK(signals[index].mcu_package_pin <= 100U);
        HMC_TEST_CHECK(signals[index].direction <= HMC_BOARD_DIRECTION_BIDIRECTIONAL);
        HMC_TEST_CHECK(signals[index].polarity <= HMC_BOARD_POLARITY_UNCONFIRMED);
        HMC_TEST_CHECK(signals[index].power_on_default <= HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
        HMC_TEST_CHECK(signals[index].evidence_status <= HMC_BOARD_EVIDENCE_INSUFFICIENT);
        HMC_TEST_CHECK(signals[index].configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
        HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_signal_configuration_available(&signals[index]));
        HMC_TEST_CHECK((signals[index].polarity != HMC_BOARD_POLARITY_UNCONFIRMED) ||
                       (signals[index].configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED));

        if ((signals[index].direction == HMC_BOARD_DIRECTION_OUTPUT) ||
            (signals[index].direction == HMC_BOARD_DIRECTION_ANALOG_OUTPUT) ||
            (signals[index].direction == HMC_BOARD_DIRECTION_BIDIRECTIONAL))
        {
            HMC_TEST_CHECK(signals[index].power_on_default ==
                           HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
        }
        else
        {
            HMC_TEST_CHECK(signals[index].power_on_default ==
                           HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE);
        }

        HMC_TEST_CHECK(signals[index].blocker != 0);
        HMC_TEST_CHECK(signals[index].blocker[0] != '\0');
    }

    for (index = 0U;
         index < (sizeof(hmc_expected_signal_names) / sizeof(hmc_expected_signal_names[0]));
         index++)
    {
        HMC_TEST_CHECK(hmc_find_signal(hmc_expected_signal_names[index]) != 0);
    }

    return true;
}

static bool test_unconfirmed_signals_and_defaults_are_blocked(void)
{
    const hmc_board_signal_t *pwm1p = hmc_find_signal("pwm1p");
    const hmc_board_signal_t *pwm3n = hmc_find_signal("pwm3n");
    const hmc_board_signal_t *spi_clock = hmc_find_signal("gdrv_spi_clock");
    const hmc_board_signal_t *eqep_a = hmc_find_signal("eqep_hall_a");
    const hmc_board_signal_t *driver_fault = hmc_find_signal("gdrv_fault");
    const hmc_board_signal_t *driver_enable = hmc_find_signal("gdrv_enable");
    const hmc_board_signal_t *can_standby = hmc_find_signal("can_primary_standby");
    const hmc_board_signal_t *rs485_enable = hmc_find_signal("rs485_driver_enable");
    hmc_board_signal_t unknown = {0};

    HMC_TEST_CHECK(pwm1p != 0);
    HMC_TEST_CHECK(pwm1p->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(pwm1p->mcu_package_pin == HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED);
    HMC_TEST_CHECK(pwm1p->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(pwm1p->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
    HMC_TEST_CHECK(pwm3n != 0);
    HMC_TEST_CHECK(pwm3n->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(pwm3n->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
    HMC_TEST_CHECK(spi_clock != 0);
    HMC_TEST_CHECK(spi_clock->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(spi_clock->mcu_package_pin == HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED);
    HMC_TEST_CHECK(strstr(spi_clock->source_reference, "U401 pad 29") != 0);
    HMC_TEST_CHECK(strstr(spi_clock->source_reference, "MCU_GPIO47") != 0);
    HMC_TEST_CHECK(strstr(spi_clock->source_reference, "share GDRV_SPI_CLK") == 0);
    HMC_TEST_CHECK(eqep_a != 0);
    HMC_TEST_CHECK(eqep_a->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(eqep_a->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(driver_fault != 0);
    HMC_TEST_CHECK(driver_fault->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(driver_fault->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(driver_enable != 0);
    HMC_TEST_CHECK(driver_enable->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(driver_enable->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
    HMC_TEST_CHECK(driver_enable->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(can_standby != 0);
    HMC_TEST_CHECK(can_standby->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(can_standby->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
    HMC_TEST_CHECK(can_standby->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(rs485_enable != 0);
    HMC_TEST_CHECK(rs485_enable->polarity == HMC_BOARD_POLARITY_UNCONFIRMED);
    HMC_TEST_CHECK(rs485_enable->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
    HMC_TEST_CHECK(rs485_enable->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_is_known(pwm1p));
    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_signal_is_known(&unknown));
    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_signal_configuration_available(0));
    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_signal_configuration_available(&unknown));
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_voltage_domain(&unknown) ==
                   HMC_BOARD_VOLTAGE_DOMAIN_UNCONFIRMED);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(&unknown) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    return true;
}

static bool test_debug_connector_evidence_is_blocked(void)
{
    const hmc_board_signal_t *tck = hmc_find_signal("jtag_tck");
    const hmc_board_signal_t *tms = hmc_find_signal("jtag_tms");
    const hmc_board_signal_t *tdi = hmc_find_signal("jtag_tdi");
    const hmc_board_signal_t *tdo = hmc_find_signal("jtag_tdo");

    HMC_TEST_CHECK(tck != 0);
    HMC_TEST_CHECK(tms != 0);
    HMC_TEST_CHECK(tdi != 0);
    HMC_TEST_CHECK(tdo != 0);
    HMC_TEST_CHECK(tck->mcu_package_pin == 60U);
    HMC_TEST_CHECK(tms->mcu_package_pin == 62U);
    HMC_TEST_CHECK(tdi->mcu_package_pin == 63U);
    HMC_TEST_CHECK(tdo->mcu_package_pin == 61U);
    HMC_TEST_CHECK(tck->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(tms->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(tdi->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(tdo->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
    HMC_TEST_CHECK(tdo->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED);
    HMC_TEST_CHECK(strstr(tck->source_reference, "P301 pad 11") != 0);
    HMC_TEST_CHECK(strstr(tms->source_reference, "P301 pad 1") != 0);
    HMC_TEST_CHECK(strstr(tdi->source_reference, "P301 pad 3") != 0);
    HMC_TEST_CHECK(strstr(tdo->source_reference, "P301 pad 7") != 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(tdo) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_signal_configuration_available(tck));
    return true;
}

static bool test_interface_contract_and_failure_states(void)
{
    const hmc_board_signal_t *driver_fault = hmc_find_signal("gdrv_fault");
    const hmc_board_signal_t *spi_miso = hmc_find_signal("gdrv_spi_miso");
    const hmc_board_signal_t *phase_current = hmc_find_signal("phase_u_current");
    const hmc_board_signal_t *can_tx = hmc_find_signal("can_primary_tx");
    const hmc_board_signal_t *can_rx = hmc_find_signal("can_primary_rx");
    const hmc_board_signal_t *can_standby = hmc_find_signal("can_primary_standby");
    const hmc_board_signal_t *rs485_tx = hmc_find_signal("rs485_tx");
    const hmc_board_signal_t *rs485_driver_enable = hmc_find_signal("rs485_driver_enable");
    const hmc_board_signal_t *scia_tx = hmc_find_signal("scia_tx");
    const hmc_board_signal_t *pwm1p = hmc_find_signal("pwm1p");

    HMC_TEST_CHECK(strcmp(hmc_hmc48200t_rev_a_interface_id(),
                          HMC_HMC48200T_REV_A_INTERFACE_ID) == 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_voltage_domain(0) ==
                   HMC_BOARD_VOLTAGE_DOMAIN_UNCONFIRMED);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(0) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);

    HMC_TEST_CHECK(driver_fault != 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_voltage_domain(driver_fault) ==
                   HMC_BOARD_VOLTAGE_DOMAIN_MCU_LOGIC_UNVERIFIED);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(driver_fault) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);

    HMC_TEST_CHECK(spi_miso != 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(spi_miso) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);

    HMC_TEST_CHECK(phase_current != 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_voltage_domain(phase_current) ==
                   HMC_BOARD_VOLTAGE_DOMAIN_ANALOG_UNVERIFIED);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(phase_current) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);

    HMC_TEST_CHECK(can_tx != 0);
    HMC_TEST_CHECK(can_rx != 0);
    HMC_TEST_CHECK(can_standby != 0);
    HMC_TEST_CHECK(rs485_tx != 0);
    HMC_TEST_CHECK(rs485_driver_enable != 0);
    HMC_TEST_CHECK(scia_tx != 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(can_tx) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(can_rx) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(can_standby) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(rs485_tx) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(rs485_driver_enable) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(scia_tx) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);

    HMC_TEST_CHECK(pwm1p != 0);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(pwm1p) ==
                   HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION);
    return true;
}

static bool test_all_failure_states_match_pre_silicon_contract(void)
{
    size_t count = 0U;
    const hmc_board_signal_t *signals = hmc_hmc48200t_rev_a_signals(&count);
    size_t index;

    HMC_TEST_CHECK(signals != 0);

    for (index = 0U; index < count; index++)
    {
        const hmc_board_signal_t *signal = &signals[index];
        hmc_board_failure_state_t expected;

        HMC_TEST_CHECK(signal->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED);
        expected = HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION;

        HMC_TEST_CHECK(hmc_hmc48200t_rev_a_signal_failure_state(signal) == expected);
    }

    return true;
}

static bool test_peripheral_diagnostics_are_safe(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot = hmc_valid_snapshot();

    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_NONE);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(0) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_SNAPSHOT_INVALID);

    snapshot.peripherals.driver_spi_transport_ready = false;
    HMC_TEST_CHECK((hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) &
                    HMC_HMC48200T_REV_A_DIAGNOSTIC_DRIVER_SPI_UNAVAILABLE) != 0U);
    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_output_control_available());

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.can_primary_bus_healthy = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_PRIMARY_UNHEALTHY);
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_CONFIGURATION_INVALID);

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.can_secondary_bus_healthy = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_SECONDARY_UNHEALTHY);

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.rs485_bus_healthy = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_RS485_UNHEALTHY);

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.scia_console_healthy = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_SCIA_UNHEALTHY);

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.eqep_input_present = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_EQEP_MISSING);

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.hall_input_present = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   HMC_HMC48200T_REV_A_DIAGNOSTIC_HALL_MISSING);

    snapshot = hmc_valid_snapshot();
    snapshot.peripherals.can_primary_bus_healthy = false;
    snapshot.peripherals.hall_input_present = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_peripheral_diagnostics(&snapshot.peripherals) ==
                   (HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_PRIMARY_UNHEALTHY |
                    HMC_HMC48200T_REV_A_DIAGNOSTIC_HALL_MISSING));
    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_output_control_available());
    return true;
}

static bool test_output_control_cannot_be_enabled(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot = hmc_valid_snapshot();
    hmc_enable_prechecks_t prechecks =
        hmc_hmc48200t_rev_a_make_enable_prechecks(&snapshot);
    hmc_state_machine_t machine;

    HMC_TEST_CHECK(!hmc_hmc48200t_rev_a_output_control_available());
    HMC_TEST_CHECK(!prechecks.output_control_available);
    HMC_TEST_CHECK(prechecks.explicit_enable);

    hmc_state_machine_init(&machine);
    HMC_TEST_CHECK(hmc_state_machine_begin_self_test(&machine) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_complete_self_test(&machine, true) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_request_arm(&machine, &prechecks) == HMC_E_NOT_READY);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_READY);
    HMC_TEST_CHECK(hmc_state_machine_request_start(&machine, &prechecks) ==
                   HMC_E_INVALID_STATE);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_READY);
    HMC_TEST_CHECK(!hmc_state_machine_pwm_permitted(&machine));
    return true;
}

static bool hmc_snapshot_cannot_arm(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot)
{
    hmc_enable_prechecks_t prechecks =
        hmc_hmc48200t_rev_a_make_enable_prechecks(snapshot);
    hmc_state_machine_t machine;

    HMC_TEST_CHECK(!prechecks.output_control_available);
    hmc_state_machine_init(&machine);
    HMC_TEST_CHECK(hmc_state_machine_begin_self_test(&machine) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_complete_self_test(&machine, true) == HMC_OK);
    HMC_TEST_CHECK(hmc_state_machine_request_arm(&machine, &prechecks) == HMC_E_NOT_READY);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_READY);
    HMC_TEST_CHECK(hmc_state_machine_request_start(&machine, &prechecks) ==
                   HMC_E_INVALID_STATE);
    HMC_TEST_CHECK(machine.state == HMC_DRIVE_STATE_READY);
    HMC_TEST_CHECK(!hmc_state_machine_pwm_permitted(&machine));
    return true;
}

static bool test_all_safety_snapshots_reject_output_path(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot;
    hmc_hmc48200t_rev_a_safety_event_t event;

#define HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(mutation, expected_fault) \
    do \
    { \
        snapshot = hmc_valid_snapshot(); \
        mutation; \
        event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot); \
        HMC_TEST_CHECK(event.fault == (expected_fault)); \
        HMC_TEST_CHECK(event.level == \
                       (((expected_fault) == HMC_FAULT_NONE) ? HMC_LOG_INFO : HMC_LOG_ERROR)); \
        HMC_TEST_CHECK(strcmp(event.message, \
                              ((expected_fault) == HMC_FAULT_NONE) ? \
                                  "safe_snapshot" : hmc_fault_code_to_string(expected_fault)) == 0); \
        HMC_TEST_CHECK(hmc_snapshot_cannot_arm(&snapshot)); \
    } while (0)

    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT((void)0, HMC_FAULT_CONFIGURATION_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.board_identity_valid = false,
                                     HMC_FAULT_CONFIGURATION_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.parameter_set_valid = false,
                                     HMC_FAULT_PARAMETER_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.bus_voltage_in_range = false,
                                     HMC_FAULT_BUS_VOLTAGE_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.current_calibration_valid = false,
                                     HMC_FAULT_CURRENT_SENSE_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.temperature_valid = false,
                                     HMC_FAULT_TEMPERATURE_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.driver_fault_inactive = false,
                                     HMC_FAULT_HARDWARE_ACTIVE);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.command_is_safe = false,
                                     HMC_FAULT_COMMAND_INVALID);
    HMC_TEST_SNAPSHOT_REJECTS_OUTPUT(snapshot.explicit_enable_requested = false,
                                     HMC_FAULT_COMMAND_INVALID);

#undef HMC_TEST_SNAPSHOT_REJECTS_OUTPUT

    event = hmc_hmc48200t_rev_a_snapshot_event(0);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_CONFIGURATION_INVALID);
    HMC_TEST_CHECK(event.level == HMC_LOG_ERROR);
    HMC_TEST_CHECK(strcmp(event.message, "configuration_invalid") == 0);
    HMC_TEST_CHECK(hmc_snapshot_cannot_arm(0));
    return true;
}

static bool test_snapshot_fault_mapping(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot = hmc_valid_snapshot();

    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_CONFIGURATION_INVALID);
    snapshot.bus_voltage_in_range = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_BUS_VOLTAGE_INVALID);
    snapshot = hmc_valid_snapshot();
    snapshot.current_calibration_valid = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_CURRENT_SENSE_INVALID);
    snapshot = hmc_valid_snapshot();
    snapshot.temperature_valid = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_TEMPERATURE_INVALID);
    snapshot = hmc_valid_snapshot();
    snapshot.driver_fault_inactive = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_HARDWARE_ACTIVE);
    snapshot = hmc_valid_snapshot();
    snapshot.parameter_set_valid = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_PARAMETER_INVALID);
    snapshot = hmc_valid_snapshot();
    snapshot.explicit_enable_requested = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_COMMAND_INVALID);
    snapshot = hmc_valid_snapshot();
    snapshot.board_identity_valid = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_CONFIGURATION_INVALID);
    snapshot = hmc_valid_snapshot();
    snapshot.command_is_safe = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) == HMC_FAULT_COMMAND_INVALID);
    return true;
}

static bool test_snapshot_fault_priority(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot = hmc_valid_snapshot();

    snapshot.board_identity_valid = false;
    snapshot.parameter_set_valid = false;
    snapshot.bus_voltage_in_range = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_CONFIGURATION_INVALID);

    snapshot = hmc_valid_snapshot();
    snapshot.parameter_set_valid = false;
    snapshot.bus_voltage_in_range = false;
    snapshot.current_calibration_valid = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_PARAMETER_INVALID);

    snapshot = hmc_valid_snapshot();
    snapshot.bus_voltage_in_range = false;
    snapshot.current_calibration_valid = false;
    snapshot.temperature_valid = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_BUS_VOLTAGE_INVALID);

    snapshot = hmc_valid_snapshot();
    snapshot.current_calibration_valid = false;
    snapshot.temperature_valid = false;
    snapshot.driver_fault_inactive = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_CURRENT_SENSE_INVALID);

    snapshot = hmc_valid_snapshot();
    snapshot.temperature_valid = false;
    snapshot.driver_fault_inactive = false;
    snapshot.command_is_safe = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_TEMPERATURE_INVALID);

    snapshot = hmc_valid_snapshot();
    snapshot.driver_fault_inactive = false;
    snapshot.command_is_safe = false;
    snapshot.explicit_enable_requested = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_HARDWARE_ACTIVE);

    snapshot = hmc_valid_snapshot();
    snapshot.command_is_safe = false;
    snapshot.explicit_enable_requested = false;
    HMC_TEST_CHECK(hmc_hmc48200t_rev_a_snapshot_fault(&snapshot) ==
                   HMC_FAULT_COMMAND_INVALID);
    return true;
}

static bool test_snapshot_events_are_safe_and_descriptive(void)
{
    hmc_hmc48200t_rev_a_input_snapshot_t snapshot = hmc_valid_snapshot();
    hmc_hmc48200t_rev_a_safety_event_t event =
        hmc_hmc48200t_rev_a_snapshot_event(&snapshot);

    HMC_TEST_CHECK(event.fault == HMC_FAULT_CONFIGURATION_INVALID);
    HMC_TEST_CHECK(event.level == HMC_LOG_ERROR);
    HMC_TEST_CHECK(strcmp(event.message, "configuration_invalid") == 0);

    snapshot.bus_voltage_in_range = false;
    event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_BUS_VOLTAGE_INVALID);
    HMC_TEST_CHECK(event.level == HMC_LOG_ERROR);
    HMC_TEST_CHECK(strcmp(event.message, "bus_voltage_invalid") == 0);

    snapshot = hmc_valid_snapshot();
    snapshot.current_calibration_valid = false;
    event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_CURRENT_SENSE_INVALID);
    HMC_TEST_CHECK(strcmp(event.message, "current_sense_invalid") == 0);

    snapshot = hmc_valid_snapshot();
    snapshot.temperature_valid = false;
    event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_TEMPERATURE_INVALID);
    HMC_TEST_CHECK(strcmp(event.message, "temperature_invalid") == 0);

    snapshot = hmc_valid_snapshot();
    snapshot.driver_fault_inactive = false;
    event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_HARDWARE_ACTIVE);
    HMC_TEST_CHECK(strcmp(event.message, "hardware_active") == 0);

    snapshot = hmc_valid_snapshot();
    snapshot.parameter_set_valid = false;
    event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_PARAMETER_INVALID);
    HMC_TEST_CHECK(strcmp(event.message, "parameter_invalid") == 0);

    snapshot = hmc_valid_snapshot();
    snapshot.explicit_enable_requested = false;
    event = hmc_hmc48200t_rev_a_snapshot_event(&snapshot);
    HMC_TEST_CHECK(event.fault == HMC_FAULT_COMMAND_INVALID);
    HMC_TEST_CHECK(strcmp(event.message, "command_invalid") == 0);
    return true;
}

int main(void)
{
    const hmc_test_case_t tests[] = {
        {"mapping_is_complete_and_safe", test_mapping_is_complete_and_safe},
        {"unconfirmed_signals_and_defaults_are_blocked",
         test_unconfirmed_signals_and_defaults_are_blocked},
        {"debug_connector_evidence_is_blocked", test_debug_connector_evidence_is_blocked},
        {"interface_contract_and_failure_states", test_interface_contract_and_failure_states},
        {"all_failure_states_match_pre_silicon_contract", test_all_failure_states_match_pre_silicon_contract},
        {"peripheral_diagnostics_are_safe", test_peripheral_diagnostics_are_safe},
        {"output_control_cannot_be_enabled", test_output_control_cannot_be_enabled},
        {"all_safety_snapshots_reject_output_path", test_all_safety_snapshots_reject_output_path},
        {"snapshot_fault_mapping", test_snapshot_fault_mapping},
        {"snapshot_fault_priority", test_snapshot_fault_priority},
        {"snapshot_events_are_safe_and_descriptive", test_snapshot_events_are_safe_and_descriptive}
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
