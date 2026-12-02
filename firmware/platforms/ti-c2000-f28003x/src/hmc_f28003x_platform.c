#include <stdbool.h>
#include <stdint.h>

#include "driverlib.h"
#include "hmc_platform/hmc_f28003x_platform.h"

static volatile uint32_t hmc_f28003x_timebase_ticks;
static volatile bool hmc_f28003x_safe_state_requested;

static void hmc_f28003x_configure_watchdog(void)
{
    /* Keep reset recovery active without changing clocks, pins, or peripherals. */
    SysCtl_serviceWatchdog();
    SysCtl_setWatchdogMode(SYSCTL_WD_MODE_RESET);
    SysCtl_setWatchdogPredivider(SYSCTL_WD_PREDIV_512);
    SysCtl_setWatchdogPrescaler(SYSCTL_WD_PRESCALE_64);
    SysCtl_enableWatchdog();
    SysCtl_serviceWatchdog();
}

static uint32_t hmc_f28003x_time_us(void *context)
{
    (void)context;
    return hmc_f28003x_timebase_ticks;
}

static hmc_result_t hmc_f28003x_watchdog_kick(void *context)
{
    (void)context;
    SysCtl_serviceWatchdog();
    return HMC_OK;
}

static hmc_result_t hmc_f28003x_enter_safe_state(void *context)
{
    (void)context;
    hmc_f28003x_safe_state_requested = true;
    return HMC_OK;
}

static hmc_result_t hmc_f28003x_log_write(
    void *context,
    hmc_log_level_t level,
    const char *message)
{
    (void)context;
    (void)level;
    (void)message;
    return HMC_OK;
}

static const hmc_platform_ops_t hmc_f28003x_ops = {
    0,
    hmc_f28003x_time_us,
    hmc_f28003x_watchdog_kick,
    hmc_f28003x_enter_safe_state,
    hmc_f28003x_log_write
};

void hmc_f28003x_platform_bootstrap(void)
{
    /* The reset clock remains unchanged until the board clock path is verified. */
    hmc_f28003x_configure_watchdog();
    hmc_f28003x_timebase_ticks = 0U;
    hmc_f28003x_safe_state_requested = true;
}

const hmc_platform_ops_t *hmc_f28003x_platform_ops(void)
{
    return &hmc_f28003x_ops;
}
