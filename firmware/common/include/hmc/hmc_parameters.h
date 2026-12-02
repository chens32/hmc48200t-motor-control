#ifndef HMC_PARAMETERS_H
#define HMC_PARAMETERS_H

#include <stdbool.h>
#include <stdint.h>

#include "hmc/hmc_status.h"

#define HMC_PARAMETER_FORMAT_VERSION 1U

typedef enum
{
    HMC_PARAMETER_CLASS_BOARD = 0,
    HMC_PARAMETER_CLASS_MOTOR,
    HMC_PARAMETER_CLASS_KIT,
    HMC_PARAMETER_CLASS_RUNTIME,
    HMC_PARAMETER_CLASS_PRODUCTION_CALIBRATION,
    HMC_PARAMETER_CLASS_COUNT
} hmc_parameter_class_t;

typedef enum
{
    HMC_PARAMETER_UNIT_NONE = 0,
    HMC_PARAMETER_UNIT_VOLT,
    HMC_PARAMETER_UNIT_AMPERE,
    HMC_PARAMETER_UNIT_AMPERE_RMS,
    HMC_PARAMETER_UNIT_OHM,
    HMC_PARAMETER_UNIT_HENRY,
    HMC_PARAMETER_UNIT_FARAD,
    HMC_PARAMETER_UNIT_CELSIUS,
    HMC_PARAMETER_UNIT_SECOND,
    HMC_PARAMETER_UNIT_HERTZ,
    HMC_PARAMETER_UNIT_RPM,
    HMC_PARAMETER_UNIT_COUNT
} hmc_parameter_unit_t;

typedef enum
{
    HMC_PARAMETER_SOURCE_UNSPECIFIED = 0,
    HMC_PARAMETER_SOURCE_BOARD_BINDING,
    HMC_PARAMETER_SOURCE_MOTOR_PROFILE,
    HMC_PARAMETER_SOURCE_KIT_PROFILE,
    HMC_PARAMETER_SOURCE_RUNTIME_COMMAND,
    HMC_PARAMETER_SOURCE_PRODUCTION_CALIBRATION,
    HMC_PARAMETER_SOURCE_COUNT
} hmc_parameter_source_t;

typedef struct
{
    uint32_t id;
    hmc_parameter_class_t parameter_class;
    hmc_parameter_unit_t unit;
    float value;
    float min_value;
    float max_value;
    bool safety_critical;
} hmc_parameter_t;

typedef struct
{
    uint16_t format_version;
    uint16_t parameter_count;
    const hmc_parameter_t *parameters;
    hmc_parameter_source_t source;
    bool integrity_valid;
} hmc_parameter_set_t;

hmc_result_t hmc_parameter_validate(const hmc_parameter_t *parameter);
hmc_result_t hmc_parameter_set_validate(const hmc_parameter_set_t *set);

#endif
