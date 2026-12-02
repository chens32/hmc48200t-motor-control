#ifndef HMC48200T_CONFIG_FLASH_H
#define HMC48200T_CONFIG_FLASH_H

#include "hmc48200t_config.h"

bool HMC48200T_configFlashLoad(HMC48200T_ProtectionConfig *config,
                               uint32_t *generation);
HMC48200T_ConfigResult HMC48200T_configFlashSave(
        const HMC48200T_ProtectionConfig *config, uint32_t generation);

#endif
