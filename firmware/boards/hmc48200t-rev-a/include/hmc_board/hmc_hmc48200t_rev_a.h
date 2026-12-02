#ifndef HMC_HMC48200T_REV_A_H
#define HMC_HMC48200T_REV_A_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hmc/hmc_fault.h"
#include "hmc/hmc_platform.h"
#include "hmc/hmc_state_machine.h"

#define HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED 0U
#define HMC_HMC48200T_REV_A_INTERFACE_ID \
    "hmc-if-hmc48200t-rev-a-pre-silicon-v2"

typedef enum
{
    HMC_BOARD_DIRECTION_INPUT = 0,
    HMC_BOARD_DIRECTION_OUTPUT,
    HMC_BOARD_DIRECTION_ANALOG_INPUT,
    HMC_BOARD_DIRECTION_ANALOG_OUTPUT,
    HMC_BOARD_DIRECTION_BIDIRECTIONAL
} hmc_board_direction_t;

typedef enum
{
    HMC_BOARD_POLARITY_ACTIVE_HIGH = 0,
    HMC_BOARD_POLARITY_ACTIVE_LOW,
    HMC_BOARD_POLARITY_NON_BOOLEAN,
    HMC_BOARD_POLARITY_UNCONFIRMED
} hmc_board_polarity_t;

typedef enum
{
    HMC_BOARD_SAFE_LEVEL_LOW = 0,
    HMC_BOARD_SAFE_LEVEL_HIGH,
    HMC_BOARD_SAFE_LEVEL_HIGH_IMPEDANCE,
    HMC_BOARD_SAFE_LEVEL_NO_DRIVE,
    HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
    HMC_BOARD_SAFE_LEVEL_UNCONFIRMED
} hmc_board_safe_level_t;

typedef enum
{
    HMC_BOARD_VOLTAGE_DOMAIN_UNCONFIRMED = 0,
    HMC_BOARD_VOLTAGE_DOMAIN_MCU_LOGIC_UNVERIFIED,
    HMC_BOARD_VOLTAGE_DOMAIN_ANALOG_UNVERIFIED
} hmc_board_voltage_domain_t;

typedef enum
{
    HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION = 0,
    HMC_BOARD_FAILURE_STATE_OUTPUT_DISABLED,
    HMC_BOARD_FAILURE_STATE_DIAGNOSTIC_ONLY
} hmc_board_failure_state_t;

typedef enum
{
    HMC_BOARD_EVIDENCE_DESIGN_DERIVED_UNVERIFIED = 0,
    HMC_BOARD_EVIDENCE_INSUFFICIENT
} hmc_board_evidence_status_t;

typedef enum
{
    HMC_BOARD_CONFIGURATION_BLOCKED = 0,
    HMC_BOARD_CONFIGURATION_AVAILABLE
} hmc_board_configuration_status_t;

typedef enum
{
    HMC_BOARD_PERIPHERAL_DRIVER = 0,
    HMC_BOARD_PERIPHERAL_SPI,
    HMC_BOARD_PERIPHERAL_CURRENT_SENSE,
    HMC_BOARD_PERIPHERAL_BUS_SENSE,
    HMC_BOARD_PERIPHERAL_TEMPERATURE,
    HMC_BOARD_PERIPHERAL_CAN,
    HMC_BOARD_PERIPHERAL_RS485,
    HMC_BOARD_PERIPHERAL_SCIA,
    HMC_BOARD_PERIPHERAL_EQEP_HALL,
    HMC_BOARD_PERIPHERAL_PWM,
    HMC_BOARD_PERIPHERAL_DEBUG,
    HMC_BOARD_PERIPHERAL_POWER
} hmc_board_peripheral_t;

typedef struct
{
    const char *logical_name;
    const char *net_name;
    uint16_t mcu_package_pin;
    const char *mcu_function;
    hmc_board_direction_t direction;
    hmc_board_polarity_t polarity;
    hmc_board_safe_level_t power_on_default;
    hmc_board_evidence_status_t evidence_status;
    hmc_board_configuration_status_t configuration_status;
    hmc_board_peripheral_t peripheral;
    const char *source_reference;
    const char *blocker;
} hmc_board_signal_t;

typedef struct
{
    bool driver_spi_transport_ready;
    bool can_primary_bus_healthy;
    bool can_secondary_bus_healthy;
    bool rs485_bus_healthy;
    bool scia_console_healthy;
    bool eqep_input_present;
    bool hall_input_present;
} hmc_hmc48200t_rev_a_peripheral_snapshot_t;

typedef enum
{
    HMC_HMC48200T_REV_A_DIAGNOSTIC_NONE = 0U,
    HMC_HMC48200T_REV_A_DIAGNOSTIC_DRIVER_SPI_UNAVAILABLE = (1U << 0),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_PRIMARY_UNHEALTHY = (1U << 1),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_SECONDARY_UNHEALTHY = (1U << 2),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_RS485_UNHEALTHY = (1U << 3),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_SCIA_UNHEALTHY = (1U << 4),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_EQEP_MISSING = (1U << 5),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_HALL_MISSING = (1U << 6),
    HMC_HMC48200T_REV_A_DIAGNOSTIC_SNAPSHOT_INVALID = (1U << 7)
} hmc_hmc48200t_rev_a_diagnostic_flag_t;

typedef struct
{
    bool board_identity_valid;
    bool parameter_set_valid;
    bool bus_voltage_in_range;
    bool current_calibration_valid;
    bool temperature_valid;
    bool driver_fault_inactive;
    bool command_is_safe;
    bool explicit_enable_requested;
    hmc_hmc48200t_rev_a_peripheral_snapshot_t peripherals;
} hmc_hmc48200t_rev_a_input_snapshot_t;

typedef struct
{
    hmc_fault_code_t fault;
    hmc_log_level_t level;
    const char *message;
} hmc_hmc48200t_rev_a_safety_event_t;

const hmc_board_signal_t *hmc_hmc48200t_rev_a_signals(size_t *count);
hmc_result_t hmc_hmc48200t_rev_a_validate_mapping(void);
const char *hmc_hmc48200t_rev_a_interface_id(void);
bool hmc_hmc48200t_rev_a_signal_is_known(const hmc_board_signal_t *signal);
hmc_board_voltage_domain_t hmc_hmc48200t_rev_a_signal_voltage_domain(
    const hmc_board_signal_t *signal);
hmc_board_failure_state_t hmc_hmc48200t_rev_a_signal_failure_state(
    const hmc_board_signal_t *signal);
bool hmc_hmc48200t_rev_a_signal_configuration_available(
    const hmc_board_signal_t *signal);
bool hmc_hmc48200t_rev_a_output_control_available(void);
hmc_hmc48200t_rev_a_diagnostic_flag_t
hmc_hmc48200t_rev_a_peripheral_diagnostics(
    const hmc_hmc48200t_rev_a_peripheral_snapshot_t *snapshot);
hmc_enable_prechecks_t hmc_hmc48200t_rev_a_make_enable_prechecks(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot);
hmc_fault_code_t hmc_hmc48200t_rev_a_snapshot_fault(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot);
hmc_hmc48200t_rev_a_safety_event_t hmc_hmc48200t_rev_a_snapshot_event(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot);

#endif
