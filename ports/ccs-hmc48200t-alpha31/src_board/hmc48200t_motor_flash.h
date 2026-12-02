#ifndef HMC48200T_MOTOR_FLASH_H
#define HMC48200T_MOTOR_FLASH_H

#include "hmc48200t_motor.h"

bool HMC48200T_motorFlashLoadProfile(uint16_t profileIndex,
                                    HMC48200T_MotorProfile *profile);
uint16_t HMC48200T_motorFlashStoredProfileSchema(uint16_t profileIndex,
                                                uint32_t *generation);
HMC48200T_MotorResult HMC48200T_motorFlashSaveProfile(
        uint16_t profileIndex, const HMC48200T_MotorProfile *profile);
HMC48200T_MotorResult HMC48200T_motorFlashEraseProfile(uint16_t profileIndex);
bool HMC48200T_motorFlashLoadActive(uint16_t *profileIndex,
                                   uint32_t *generation);
HMC48200T_MotorResult HMC48200T_motorFlashSaveActive(uint16_t profileIndex,
                                                    uint32_t generation);

#endif
