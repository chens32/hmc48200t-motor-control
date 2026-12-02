#ifndef HMC_PLATFORM_H
#define HMC_PLATFORM_H

#include <stdint.h>

#include "hmc/hmc_status.h"

typedef enum
{
    HMC_LOG_DEBUG = 0,
    HMC_LOG_INFO,
    HMC_LOG_WARNING,
    HMC_LOG_ERROR
} hmc_log_level_t;

typedef struct
{
    void *context;
    uint32_t (*time_us)(void *context);
    hmc_result_t (*watchdog_kick)(void *context);
    hmc_result_t (*enter_safe_state)(void *context);
    hmc_result_t (*log_write)(
        void *context,
        hmc_log_level_t level,
        const char *message);
} hmc_platform_ops_t;

hmc_result_t hmc_platform_ops_validate(const hmc_platform_ops_t *ops);
hmc_result_t hmc_platform_enter_safe_state(const hmc_platform_ops_t *ops);
hmc_result_t hmc_platform_log(
    const hmc_platform_ops_t *ops,
    hmc_log_level_t level,
    const char *message);

#endif
