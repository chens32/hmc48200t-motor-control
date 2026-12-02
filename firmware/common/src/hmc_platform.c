#include "hmc/hmc_platform.h"

hmc_result_t hmc_platform_ops_validate(const hmc_platform_ops_t *ops)
{
    if ((ops == 0) || (ops->time_us == 0) ||
        (ops->watchdog_kick == 0) || (ops->enter_safe_state == 0))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    return HMC_OK;
}

hmc_result_t hmc_platform_enter_safe_state(const hmc_platform_ops_t *ops)
{
    hmc_result_t result = hmc_platform_ops_validate(ops);

    if (result != HMC_OK)
    {
        return result;
    }

    return ops->enter_safe_state(ops->context);
}

hmc_result_t hmc_platform_log(
    const hmc_platform_ops_t *ops,
    hmc_log_level_t level,
    const char *message)
{
    hmc_result_t result = hmc_platform_ops_validate(ops);

    if ((result != HMC_OK) || (message == 0) || (level > HMC_LOG_ERROR))
    {
        return (result == HMC_OK) ? HMC_E_INVALID_ARGUMENT : result;
    }

    if (ops->log_write == 0)
    {
        return HMC_E_UNSUPPORTED;
    }

    return ops->log_write(ops->context, level, message);
}
