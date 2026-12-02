#include "hmc/hmc_platform.h"
#include "hmc/hmc_state_machine.h"
#include "hmc_platform/hmc_f28003x_platform.h"

int main(void)
{
    hmc_state_machine_t machine;
    const hmc_platform_ops_t *platform;

    hmc_f28003x_platform_bootstrap();
    platform = hmc_f28003x_platform_ops();
    hmc_state_machine_init(&machine);
    (void)hmc_platform_enter_safe_state(platform);
    (void)hmc_platform_log(platform, HMC_LOG_INFO, "pre-silicon safe startup");
    (void)hmc_state_machine_begin_self_test(&machine);
    (void)hmc_state_machine_complete_self_test(&machine, true);

    for (;;)
    {
        (void)platform->watchdog_kick(platform->context);
    }
}
