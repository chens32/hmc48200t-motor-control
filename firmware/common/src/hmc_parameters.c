#include <float.h>

#include "hmc/hmc_parameters.h"

static bool hmc_float_is_finite(float value)
{
    return (value == value) && (value <= FLT_MAX) && (value >= -FLT_MAX);
}

hmc_result_t hmc_parameter_validate(const hmc_parameter_t *parameter)
{
    if (parameter == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if ((parameter->id == 0U) ||
        (parameter->parameter_class >= HMC_PARAMETER_CLASS_COUNT) ||
        (parameter->unit >= HMC_PARAMETER_UNIT_COUNT))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (!hmc_float_is_finite(parameter->value) ||
        !hmc_float_is_finite(parameter->min_value) ||
        !hmc_float_is_finite(parameter->max_value))
    {
        return HMC_E_RANGE;
    }

    if ((parameter->min_value > parameter->max_value) ||
        (parameter->value < parameter->min_value) ||
        (parameter->value > parameter->max_value))
    {
        return HMC_E_RANGE;
    }

    return HMC_OK;
}

hmc_result_t hmc_parameter_set_validate(const hmc_parameter_set_t *set)
{
    uint16_t index;
    uint16_t comparison_index;

    if (set == 0)
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (set->format_version != HMC_PARAMETER_FORMAT_VERSION)
    {
        return HMC_E_UNSUPPORTED;
    }

    if ((set->source <= HMC_PARAMETER_SOURCE_UNSPECIFIED) ||
        (set->source >= HMC_PARAMETER_SOURCE_COUNT))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    if (!set->integrity_valid)
    {
        return HMC_E_CRC;
    }

    if ((set->parameter_count == 0U) || (set->parameters == 0))
    {
        return HMC_E_INVALID_ARGUMENT;
    }

    for (index = 0U; index < set->parameter_count; index++)
    {
        hmc_result_t result = hmc_parameter_validate(&set->parameters[index]);
        if (result != HMC_OK)
        {
            return result;
        }

        for (comparison_index = (uint16_t)(index + 1U);
             comparison_index < set->parameter_count;
             comparison_index++)
        {
            if (set->parameters[index].id == set->parameters[comparison_index].id)
            {
                return HMC_E_INVALID_ARGUMENT;
            }
        }
    }

    return HMC_OK;
}
