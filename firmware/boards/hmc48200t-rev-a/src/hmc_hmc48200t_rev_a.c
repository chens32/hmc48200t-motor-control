#include "hmc_board/hmc_hmc48200t_rev_a.h"

#define HMC_MAIN_MCP_SOURCE_CROSSCHECK \
    "Main MCP source audit 2026-07-16: component pins and named-net labels"
#define HMC_SOURCE_U301(pin) \
    "ODB++ 2026-07-15: U301 pad " #pin "; " HMC_MAIN_MCP_SOURCE_CROSSCHECK
#define HMC_SOURCE_U301_U401(pin, driver_pin) \
    "ODB++ 2026-07-15: U301 pad " #pin "; U401 pad " #driver_pin "; " \
    HMC_MAIN_MCP_SOURCE_CROSSCHECK
#define HMC_DERIVED_BLOCKED \
    HMC_BOARD_EVIDENCE_DESIGN_DERIVED_UNVERIFIED, HMC_BOARD_CONFIGURATION_BLOCKED
#define HMC_INSUFFICIENT_BLOCKED \
    HMC_BOARD_EVIDENCE_INSUFFICIENT, HMC_BOARD_CONFIGURATION_BLOCKED
#define HMC_BLOCKER_MAIN_PROOF \
    "The dated Main MCP source audit records only package-pad and named-net-label " \
    "evidence. It does not prove this signal's end-to-end MCU path, active " \
    "polarity, power-on default, or applicable connector semantics."

static const hmc_board_signal_t hmc_hmc48200t_rev_a_signal_map[] = {
    {"gdrv_fault", "GDRV_FAULT", 80U, "driver fault input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_DRIVER,
     HMC_SOURCE_U301_U401(80, 26), HMC_BLOCKER_MAIN_PROOF},
    {"gdrv_enable", "GDRV_EN", 82U, "driver enable output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_DRIVER,
     HMC_SOURCE_U301_U401(82, 31), HMC_BLOCKER_MAIN_PROOF},
    {"gdrv_spi_chip_select", "GDRV_SPI_CS", 95U, "SPI chip-select output",
     HMC_BOARD_DIRECTION_OUTPUT, HMC_BOARD_POLARITY_UNCONFIRMED,
     HMC_BOARD_SAFE_LEVEL_UNCONFIRMED, HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_SPI,
     HMC_SOURCE_U301_U401(95, 30), HMC_BLOCKER_MAIN_PROOF},
    {"gdrv_spi_miso", "GDRV_SPI_MISO", 97U, "SPI data input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_SPI,
     HMC_SOURCE_U301_U401(97, 27), HMC_BLOCKER_MAIN_PROOF},
    {"gdrv_spi_mosi", "GDRV_SPI_MOSI", 98U, "SPI data output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_SPI,
     HMC_SOURCE_U301_U401(98, 28), HMC_BLOCKER_MAIN_PROOF},
    {"gdrv_spi_clock", "GDRV_SPI_CLK", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU pad unresolved", HMC_BOARD_DIRECTION_OUTPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_UNCONFIRMED, HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_SPI,
     "ODB++ 2026-07-15: U401 pad 29 is GDRV_SPI_CLK; no U301 pad carries that named net; "
     "U301 pads 6 and 7 are MCU_GPIO47 and MCU_GPIO48; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "The Main MCP source audit confirms control- and driver-page clock labels only; do not infer an MCU tie or pin mux without a pin-by-pin source review."},
    {"phase_u_current", "ISNS_U_OUT", 19U, "analog current-sense input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_CURRENT_SENSE, HMC_SOURCE_U301_U401(19, 23), HMC_BLOCKER_MAIN_PROOF},
    {"phase_v_current", "ISNS_V_OUT", 20U, "analog current-sense input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_CURRENT_SENSE, HMC_SOURCE_U301_U401(20, 22), HMC_BLOCKER_MAIN_PROOF},
    {"phase_w_current", "ISNS_W_OUT", 21U, "analog current-sense input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_CURRENT_SENSE, HMC_SOURCE_U301_U401(21, 21), HMC_BLOCKER_MAIN_PROOF},
    {"bus_voltage", "VBUS_SNS_OUT", 17U, "analog bus-voltage input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_BUS_SENSE, HMC_SOURCE_U301(17), HMC_BLOCKER_MAIN_PROOF},
    {"dclink_voltage", "VSNS_DCLINK", 18U, "analog DC-link input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_BUS_SENSE, HMC_SOURCE_U301(18), HMC_BLOCKER_MAIN_PROOF},
    {"temperature_ntc0", "TEMP_NTC0", 14U, "analog temperature input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_TEMPERATURE, HMC_SOURCE_U301(14), HMC_BLOCKER_MAIN_PROOF},
    {"temperature_ntc1", "TEMP_NTC1", 15U, "analog temperature input",
     HMC_BOARD_DIRECTION_ANALOG_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_DERIVED_BLOCKED,
     HMC_BOARD_PERIPHERAL_TEMPERATURE, HMC_SOURCE_U301(15), HMC_BLOCKER_MAIN_PROOF},
    {"can_primary_tx", "CAN_TX", 50U, "CAN transmit output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_CAN,
     "ODB++ 2026-07-15: U301 pad 50; U302 pad 1; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"can_primary_rx", "CAN_RX", 51U, "CAN receive input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_CAN,
     "ODB++ 2026-07-15: U301 pad 51; U302 pad 4; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"can_primary_standby", "CAN_STB", 52U, "CAN standby output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_CAN,
     "ODB++ 2026-07-15: U301 pad 52; U302 pad 8; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"can_fd_tx", "FDCAN_TX", 48U, "CAN-FD transmit output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_CAN,
     "ODB++ 2026-07-15: U301 pad 48; U303 pad 1; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"can_fd_rx", "FDCAN_RX", 49U, "CAN-FD receive input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_CAN,
     "ODB++ 2026-07-15: U301 pad 49; U303 pad 4; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"can_fd_standby", "FDCAN_STB", 53U, "CAN-FD standby output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_CAN,
     "ODB++ 2026-07-15: U301 pad 53; U303 pad 8; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"rs485_tx", "SCIB_TX_RS485", 65U, "SCIB transmit output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_RS485,
     "ODB++ 2026-07-15: U301 pad 65; U304 pad 4; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"rs485_rx", "SCIB_RX_RS485", 66U, "SCIB receive input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_RS485,
     "ODB++ 2026-07-15: U301 pad 66; U304 pad 1; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"rs485_driver_enable", "RS485_DE", 67U, "RS485 driver-enable output",
     HMC_BOARD_DIRECTION_OUTPUT, HMC_BOARD_POLARITY_UNCONFIRMED,
     HMC_BOARD_SAFE_LEVEL_UNCONFIRMED, HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_RS485,
     "ODB++ 2026-07-15: U301 pad 67; U304 pads 2 and 3; " HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     HMC_BLOCKER_MAIN_PROOF},
    {"scia_tx", "SCIA_TX", 100U, "SCIA transmit output", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_SCIA,
     HMC_SOURCE_U301(100), HMC_BLOCKER_MAIN_PROOF},
    {"scia_rx", "SCIA_RX", 1U, "SCIA receive input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_NON_BOOLEAN, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_DERIVED_BLOCKED, HMC_BOARD_PERIPHERAL_SCIA,
     HMC_SOURCE_U301(1), HMC_BLOCKER_MAIN_PROOF},
    {"jtag_tck", "JTAG_TCK", 60U, "dedicated debug clock input",
     HMC_BOARD_DIRECTION_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_DEBUG,
     "ODB++ 2026-07-15: U301 pad 60; P301 pad 11; named net JTAG_TCK; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Blocked pending a direct Main/P301 review of header orientation, reference/reset nets, voltage domain, and debug-session safety."},
    {"jtag_tms", "JTAG_TMS", 62U, "dedicated debug mode-select input",
     HMC_BOARD_DIRECTION_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_DEBUG,
     "ODB++ 2026-07-15: U301 pad 62; P301 pad 1; named net JTAG_TMS; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Blocked pending a direct Main/P301 review of header orientation, reference/reset nets, voltage domain, and debug-session safety."},
    {"jtag_tdi", "JTAG_TDI", 63U, "dedicated debug data input",
     HMC_BOARD_DIRECTION_INPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_DEBUG,
     "ODB++ 2026-07-15: U301 pad 63; P301 pad 3; named net JTAG_TDI; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Blocked pending a direct Main/P301 review of header orientation, reference/reset nets, voltage domain, and debug-session safety."},
    {"jtag_tdo", "JTAG_TDO", 61U, "dedicated debug data output",
     HMC_BOARD_DIRECTION_OUTPUT, HMC_BOARD_POLARITY_NON_BOOLEAN,
     HMC_BOARD_SAFE_LEVEL_UNCONFIRMED, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_DEBUG,
     "ODB++ 2026-07-15: U301 pad 61; P301 pad 7; named net JTAG_TDO; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Blocked pending a direct Main/P301 review of header orientation, reference/reset nets, voltage domain, and debug-session safety."},
    {"eqep_hall_a", "EQEP1_A/HALL_A", 9U, "shared eQEP/Hall input",
     HMC_BOARD_DIRECTION_INPUT, HMC_BOARD_POLARITY_UNCONFIRMED,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_EQEP_HALL, HMC_SOURCE_U301(9),
     "A pin-by-pin Main and connector option review must select eQEP or Hall semantics."},
    {"eqep_hall_b", "EQEP1_B/HALL_B", 10U, "shared eQEP/Hall input",
     HMC_BOARD_DIRECTION_INPUT, HMC_BOARD_POLARITY_UNCONFIRMED,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_EQEP_HALL, HMC_SOURCE_U301(10),
     "A pin-by-pin Main and connector option review must select eQEP or Hall semantics."},
    {"eqep_strobe_hall_c", "EQEP1_STROBE/HALL_C", 11U, "shared eQEP/Hall input",
     HMC_BOARD_DIRECTION_INPUT, HMC_BOARD_POLARITY_UNCONFIRMED,
     HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE, HMC_INSUFFICIENT_BLOCKED,
     HMC_BOARD_PERIPHERAL_EQEP_HALL, HMC_SOURCE_U301(11),
     "A pin-by-pin Main and connector option review must select eQEP strobe or Hall C semantics."},
    {"eqep_index", "EQEP1_INDEX", 12U, "eQEP index input", HMC_BOARD_DIRECTION_INPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_EQEP_HALL, HMC_SOURCE_U301(12),
     "A pin-by-pin Main and connector option review must establish index polarity and pull state."},
    {"pwm1p", "PWM1P", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU source unresolved through unnamed interstage net", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_PWM,
     "ODB++ 2026-07-15: U401 pad 32; no direct named U301 net; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Do not configure PWM until a pin-by-pin Main review establishes the MCU-side path and output polarity."},
    {"pwm1n", "PWM1N", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU source unresolved through unnamed interstage net", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_PWM,
     "ODB++ 2026-07-15: U401 pad 33; no direct named U301 net; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Do not configure PWM until a pin-by-pin Main review establishes the MCU-side path and output polarity."},
    {"pwm2p", "PWM2P", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU source unresolved through unnamed interstage net", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_PWM,
     "ODB++ 2026-07-15: U401 pad 34; no direct named U301 net; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Do not configure PWM until a pin-by-pin Main review establishes the MCU-side path and output polarity."},
    {"pwm2n", "PWM2N", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU source unresolved through unnamed interstage net", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_PWM,
     "ODB++ 2026-07-15: U401 pad 35; no direct named U301 net; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Do not configure PWM until a pin-by-pin Main review establishes the MCU-side path and output polarity."},
    {"pwm3p", "PWM3P", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU source unresolved through unnamed interstage net", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_PWM,
     "ODB++ 2026-07-15: U401 pad 36; no direct named U301 net; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Do not configure PWM until a pin-by-pin Main review establishes the MCU-side path and output polarity."},
    {"pwm3n", "PWM3N", HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED,
     "MCU source unresolved through unnamed interstage net", HMC_BOARD_DIRECTION_OUTPUT,
     HMC_BOARD_POLARITY_UNCONFIRMED, HMC_BOARD_SAFE_LEVEL_UNCONFIRMED,
     HMC_INSUFFICIENT_BLOCKED, HMC_BOARD_PERIPHERAL_PWM,
     "ODB++ 2026-07-15: U401 pad 37; no direct named U301 net; "
     HMC_MAIN_MCP_SOURCE_CROSSCHECK,
     "Do not configure PWM until a pin-by-pin Main review establishes the MCU-side path and output polarity."}
};

static bool hmc_hmc48200t_rev_a_is_output(hmc_board_direction_t direction)
{
    return (direction == HMC_BOARD_DIRECTION_OUTPUT) ||
           (direction == HMC_BOARD_DIRECTION_ANALOG_OUTPUT) ||
           (direction == HMC_BOARD_DIRECTION_BIDIRECTIONAL);
}

const hmc_board_signal_t *hmc_hmc48200t_rev_a_signals(size_t *count)
{
    if (count != 0)
    {
        *count = sizeof(hmc_hmc48200t_rev_a_signal_map) /
                 sizeof(hmc_hmc48200t_rev_a_signal_map[0]);
    }

    return hmc_hmc48200t_rev_a_signal_map;
}

hmc_result_t hmc_hmc48200t_rev_a_validate_mapping(void)
{
    size_t count = 0U;
    const hmc_board_signal_t *signals = hmc_hmc48200t_rev_a_signals(&count);
    size_t index;
    size_t comparison_index;

    if ((signals == 0) || (count == 0U))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    for (index = 0U; index < count; index++)
    {
        const hmc_board_signal_t *signal = &signals[index];

        if ((signal->logical_name == 0) || (signal->logical_name[0] == '\0') ||
            (signal->net_name == 0) || (signal->net_name[0] == '\0') ||
            (signal->mcu_function == 0) || (signal->mcu_function[0] == '\0') ||
            (signal->source_reference == 0) || (signal->source_reference[0] == '\0') ||
            (signal->direction > HMC_BOARD_DIRECTION_BIDIRECTIONAL) ||
            (signal->polarity > HMC_BOARD_POLARITY_UNCONFIRMED) ||
            (signal->power_on_default > HMC_BOARD_SAFE_LEVEL_UNCONFIRMED) ||
            (signal->evidence_status > HMC_BOARD_EVIDENCE_INSUFFICIENT) ||
            (signal->configuration_status > HMC_BOARD_CONFIGURATION_AVAILABLE) ||
            (signal->peripheral > HMC_BOARD_PERIPHERAL_POWER))
        {
            return HMC_E_INVALID_ARGUMENT;
        }

        if ((signal->mcu_package_pin == HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED) &&
            (signal->configuration_status != HMC_BOARD_CONFIGURATION_BLOCKED))
        {
            return HMC_E_INVALID_ARGUMENT;
        }

        if ((signal->mcu_package_pin > 100U) ||
            ((signal->polarity == HMC_BOARD_POLARITY_UNCONFIRMED) &&
              (signal->configuration_status != HMC_BOARD_CONFIGURATION_BLOCKED)) ||
            ((signal->power_on_default == HMC_BOARD_SAFE_LEVEL_UNCONFIRMED) &&
             (signal->configuration_status != HMC_BOARD_CONFIGURATION_BLOCKED)) ||
            ((signal->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED) &&
              ((signal->blocker == 0) || (signal->blocker[0] == '\0'))))
        {
            return HMC_E_INVALID_ARGUMENT;
        }

        /* A pre-silicon map cannot promote a label-derived signal to configurable. */
        if (signal->configuration_status != HMC_BOARD_CONFIGURATION_BLOCKED)
        {
            return HMC_E_INVALID_ARGUMENT;
        }

        if (hmc_hmc48200t_rev_a_is_output(signal->direction) &&
            (signal->power_on_default != HMC_BOARD_SAFE_LEVEL_UNCONFIRMED))
        {
            return HMC_E_INVALID_ARGUMENT;
        }

        if (!hmc_hmc48200t_rev_a_is_output(signal->direction) &&
            (signal->power_on_default != HMC_BOARD_SAFE_LEVEL_NOT_APPLICABLE))
        {
            return HMC_E_INVALID_ARGUMENT;
        }

        for (comparison_index = (size_t)(index + 1U);
             comparison_index < count;
             comparison_index++)
        {
            const hmc_board_signal_t *comparison = &signals[comparison_index];

            if ((signal->mcu_package_pin != HMC_HMC48200T_REV_A_MCU_PIN_UNRESOLVED) &&
                (signal->mcu_package_pin == comparison->mcu_package_pin))
            {
                return HMC_E_INVALID_ARGUMENT;
            }
        }
    }

    return HMC_OK;
}

const char *hmc_hmc48200t_rev_a_interface_id(void)
{
    return HMC_HMC48200T_REV_A_INTERFACE_ID;
}

bool hmc_hmc48200t_rev_a_signal_is_known(const hmc_board_signal_t *signal)
{
    size_t count = 0U;
    const hmc_board_signal_t *signals = hmc_hmc48200t_rev_a_signals(&count);
    size_t index;

    for (index = 0U; index < count; index++)
    {
        if (signal == &signals[index])
        {
            return true;
        }
    }

    return false;
}

hmc_board_voltage_domain_t hmc_hmc48200t_rev_a_signal_voltage_domain(
    const hmc_board_signal_t *signal)
{
    if (!hmc_hmc48200t_rev_a_signal_is_known(signal))
    {
        return HMC_BOARD_VOLTAGE_DOMAIN_UNCONFIRMED;
    }

    switch (signal->peripheral)
    {
        case HMC_BOARD_PERIPHERAL_CURRENT_SENSE:
        case HMC_BOARD_PERIPHERAL_BUS_SENSE:
        case HMC_BOARD_PERIPHERAL_TEMPERATURE:
            return HMC_BOARD_VOLTAGE_DOMAIN_ANALOG_UNVERIFIED;

        default:
            return HMC_BOARD_VOLTAGE_DOMAIN_MCU_LOGIC_UNVERIFIED;
    }
}

hmc_board_failure_state_t hmc_hmc48200t_rev_a_signal_failure_state(
    const hmc_board_signal_t *signal)
{
    if (!hmc_hmc48200t_rev_a_signal_is_known(signal) ||
        (signal->configuration_status == HMC_BOARD_CONFIGURATION_BLOCKED))
    {
        return HMC_BOARD_FAILURE_STATE_NO_CONFIGURATION;
    }

    if ((signal->peripheral == HMC_BOARD_PERIPHERAL_CAN) ||
        (signal->peripheral == HMC_BOARD_PERIPHERAL_RS485) ||
        (signal->peripheral == HMC_BOARD_PERIPHERAL_SCIA))
    {
        return HMC_BOARD_FAILURE_STATE_DIAGNOSTIC_ONLY;
    }

    if ((signal->peripheral == HMC_BOARD_PERIPHERAL_SPI) ||
        hmc_hmc48200t_rev_a_is_output(signal->direction) ||
        (signal->peripheral == HMC_BOARD_PERIPHERAL_DRIVER) ||
        (signal->peripheral == HMC_BOARD_PERIPHERAL_CURRENT_SENSE) ||
        (signal->peripheral == HMC_BOARD_PERIPHERAL_BUS_SENSE) ||
        (signal->peripheral == HMC_BOARD_PERIPHERAL_TEMPERATURE))
    {
        return HMC_BOARD_FAILURE_STATE_OUTPUT_DISABLED;
    }

    return HMC_BOARD_FAILURE_STATE_DIAGNOSTIC_ONLY;
}

bool hmc_hmc48200t_rev_a_signal_configuration_available(
    const hmc_board_signal_t *signal)
{
    (void)signal;
    return false;
}

bool hmc_hmc48200t_rev_a_output_control_available(void)
{
    return false;
}

hmc_hmc48200t_rev_a_diagnostic_flag_t
hmc_hmc48200t_rev_a_peripheral_diagnostics(
    const hmc_hmc48200t_rev_a_peripheral_snapshot_t *snapshot)
{
    uint32_t diagnostics = HMC_HMC48200T_REV_A_DIAGNOSTIC_NONE;

    if (snapshot == 0)
    {
        return HMC_HMC48200T_REV_A_DIAGNOSTIC_SNAPSHOT_INVALID;
    }

    if (!snapshot->driver_spi_transport_ready)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_DRIVER_SPI_UNAVAILABLE;
    }
    if (!snapshot->can_primary_bus_healthy)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_PRIMARY_UNHEALTHY;
    }
    if (!snapshot->can_secondary_bus_healthy)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_CAN_SECONDARY_UNHEALTHY;
    }
    if (!snapshot->rs485_bus_healthy)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_RS485_UNHEALTHY;
    }
    if (!snapshot->scia_console_healthy)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_SCIA_UNHEALTHY;
    }
    if (!snapshot->eqep_input_present)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_EQEP_MISSING;
    }
    if (!snapshot->hall_input_present)
    {
        diagnostics |= HMC_HMC48200T_REV_A_DIAGNOSTIC_HALL_MISSING;
    }

    return (hmc_hmc48200t_rev_a_diagnostic_flag_t)diagnostics;
}

hmc_enable_prechecks_t hmc_hmc48200t_rev_a_make_enable_prechecks(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot)
{
    hmc_enable_prechecks_t prechecks = {false, false, false, false, false, false, false, false, false};

    if (snapshot != 0)
    {
        prechecks.board_identity_valid = snapshot->board_identity_valid;
        prechecks.parameters_valid = snapshot->parameter_set_valid;
        prechecks.bus_voltage_in_range = snapshot->bus_voltage_in_range;
        prechecks.current_calibration_valid = snapshot->current_calibration_valid;
        prechecks.temperature_valid = snapshot->temperature_valid;
        prechecks.hardware_fault_inactive = snapshot->driver_fault_inactive;
        prechecks.command_is_safe = snapshot->command_is_safe;
        prechecks.explicit_enable = snapshot->explicit_enable_requested;
    }

    prechecks.output_control_available = hmc_hmc48200t_rev_a_output_control_available();
    return prechecks;
}

hmc_fault_code_t hmc_hmc48200t_rev_a_snapshot_fault(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot)
{
    if (snapshot == 0)
    {
        return HMC_FAULT_CONFIGURATION_INVALID;
    }

    if (!snapshot->board_identity_valid)
    {
        return HMC_FAULT_CONFIGURATION_INVALID;
    }

    if (!snapshot->parameter_set_valid)
    {
        return HMC_FAULT_PARAMETER_INVALID;
    }

    if (!snapshot->bus_voltage_in_range)
    {
        return HMC_FAULT_BUS_VOLTAGE_INVALID;
    }

    if (!snapshot->current_calibration_valid)
    {
        return HMC_FAULT_CURRENT_SENSE_INVALID;
    }

    if (!snapshot->temperature_valid)
    {
        return HMC_FAULT_TEMPERATURE_INVALID;
    }

    if (!snapshot->driver_fault_inactive)
    {
        return HMC_FAULT_HARDWARE_ACTIVE;
    }

    if (!snapshot->command_is_safe || !snapshot->explicit_enable_requested)
    {
        return HMC_FAULT_COMMAND_INVALID;
    }

    /* A nominal host snapshot cannot authorize an unproven board binding. */
    if (!hmc_hmc48200t_rev_a_output_control_available())
    {
        return HMC_FAULT_CONFIGURATION_INVALID;
    }

    return HMC_FAULT_NONE;
}

hmc_hmc48200t_rev_a_safety_event_t hmc_hmc48200t_rev_a_snapshot_event(
    const hmc_hmc48200t_rev_a_input_snapshot_t *snapshot)
{
    const hmc_fault_code_t fault = hmc_hmc48200t_rev_a_snapshot_fault(snapshot);
    hmc_hmc48200t_rev_a_safety_event_t event;

    event.fault = fault;
    event.level = (fault == HMC_FAULT_NONE) ? HMC_LOG_INFO : HMC_LOG_ERROR;
    event.message = (fault == HMC_FAULT_NONE) ? "safe_snapshot" : hmc_fault_code_to_string(fault);
    return event;
}
