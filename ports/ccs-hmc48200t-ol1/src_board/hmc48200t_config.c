#include "hmc48200t_config.h"

#include "hmc48200t_config_flash.h"
#include "hmc48200t_safety.h"

#include <string.h>

#pragma DATA_SECTION(hmc48200tConfig, "sys_data");
HMC48200T_ConfigStore hmc48200tConfig;

static const HMC48200T_ProtectionConfig hmcConfigDefaults =
{
    HMC48200T_CONFIG_SCHEMA_VERSION,
    HMC_LATCH_MANUAL,
    21000UL, 28000UL,
    HMC48200T_DEFAULT_PHASE_PREARM_MA,
    HMC48200T_DEFAULT_PHASE_FAST_MA, 3U,
    HMC48200T_DEFAULT_PHASE_RUN_MA, 3U,
    HMC48200T_DEFAULT_PHASE_COMMAND_MA,
    HMC48200T_DEFAULT_IBUS_STOP_MA,
    9000, 9000,
    1000U, 2000U,
    HMC48200T_DEFAULT_CMPSS_TRIP_MA,
    300U, 600U,
    2000U, 200U,
    200U, 4U, 250U,
    HMC_DRV_OCP_LATCHED, 8000U
};

static bool HMC48200T_configValueInSet(uint32_t value,
                                      const uint16_t *values,
                                      uint16_t count)
{
    uint16_t index;
    for(index = 0U; index < count; index++)
    {
        if(value == values[index]) return(true);
    }
    return(false);
}

static bool HMC48200T_configEncodeValue(uint16_t value,
                                       const uint16_t *values,
                                       const uint16_t *codes,
                                       uint16_t count,
                                       uint16_t *encoded)
{
    uint16_t index;
    for(index = 0U; index < count; index++)
    {
        if(value == values[index])
        {
            *encoded = codes[index];
            return(true);
        }
    }
    return(false);
}

bool HMC48200T_configEncodeDrv(const HMC48200T_ProtectionConfig *config,
                              HMC48200T_DrvRegisterCodes *codes)
{
    static const uint16_t sourceValues[] = {50U, 100U, 150U, 300U, 350U, 400U, 450U};
    static const uint16_t sourceCodes[] = {0U, 2U, 3U, 4U, 5U, 6U, 7U};
    static const uint16_t sinkValues[] = {100U, 200U, 300U, 600U, 700U, 800U, 900U};
    static const uint16_t sinkCodes[] = {0U, 2U, 3U, 4U, 5U, 6U, 7U};
    static const uint16_t tdriveValues[] = {500U, 1000U, 2000U, 4000U};
    static const uint16_t linearCodes[] = {0U, 1U, 2U, 3U};
    static const uint16_t deadtimeValues[] = {50U, 100U, 200U, 400U};
    static const uint16_t vdsValues[] = {60U, 70U, 80U, 90U, 100U, 200U,
                                        300U, 400U, 500U, 600U, 700U, 800U};
    static const uint16_t vdsCodes[] = {0U, 1U, 2U, 3U, 4U, 5U,
                                       6U, 7U, 8U, 9U, 10U, 11U};
    static const uint16_t degValues[] = {1U, 2U, 4U, 8U};
    static const uint16_t senValues[] = {250U, 500U, 750U, 1000U};

    if((config == (const HMC48200T_ProtectionConfig *)0) ||
       (codes == (HMC48200T_DrvRegisterCodes *)0)) return(false);
    if(!HMC48200T_configEncodeValue(config->gateSource_mA, sourceValues,
                                    sourceCodes, 7U, &codes->sourceCode) ||
       !HMC48200T_configEncodeValue(config->gateSink_mA, sinkValues,
                                    sinkCodes, 7U, &codes->sinkCode) ||
       !HMC48200T_configEncodeValue(config->tdrive_ns, tdriveValues,
                                    linearCodes, 4U, &codes->tdriveCode) ||
       !HMC48200T_configEncodeValue(config->deadtime_ns, deadtimeValues,
                                    linearCodes, 4U, &codes->deadtimeCode) ||
       !HMC48200T_configEncodeValue(config->vds_mV, vdsValues,
                                    vdsCodes, 12U, &codes->vdsCode) ||
       !HMC48200T_configEncodeValue(config->ocpDeg_us, degValues,
                                    linearCodes, 4U, &codes->ocpDegCode) ||
       !HMC48200T_configEncodeValue(config->sen_mV, senValues,
                                    linearCodes, 4U, &codes->senCode))
        return(false);
    if(config->ocpMode > HMC_DRV_OCP_RETRY) return(false);
    codes->ocpModeCode = config->ocpMode;
    codes->retryCode = (config->retry_us == 50U) ? 1U :
                       (config->retry_us == 8000U) ? 0U : 0xFFFFU;
    return(codes->retryCode != 0xFFFFU);
}

static bool HMC48200T_configParseUnsigned(const char *text, uint32_t *value)
{
    uint32_t parsed = 0UL;
    uint32_t digit;

    if((text == (const char *)0) || (*text == '\0')) return(false);
    if(*text == '+') text++;
    if(*text == '\0') return(false);
    while(*text != '\0')
    {
        if((*text < '0') || (*text > '9')) return(false);
        digit = (uint32_t)(*text++ - '0');
        if(parsed > ((0xFFFFFFFFUL - digit) / 10UL)) return(false);
        parsed = (parsed * 10UL) + digit;
    }
    *value = parsed;
    return(true);
}

static void HMC48200T_configRefreshPending(void)
{
    hmc48200tConfig.activeCrc = HMC48200T_configCrc32(&hmc48200tConfig.active);
    hmc48200tConfig.pendingCrc = HMC48200T_configCrc32(&hmc48200tConfig.pending);
    hmc48200tConfig.pendingDirty =
            memcmp(&hmc48200tConfig.active, &hmc48200tConfig.pending,
                   sizeof(hmc48200tConfig.active)) != 0;
}

uint32_t HMC48200T_configCrc32(const HMC48200T_ProtectionConfig *config)
{
    uint16_t words[33];
    uint16_t count = 0U;
    uint32_t crc = 0xFFFFFFFFUL;
    uint16_t index;
    uint16_t bit;
    uint16_t value;

#define HMC_CRC_PUT16(field) words[count++] = (uint16_t)(field)
#define HMC_CRC_PUT32(field)                         \
    do                                                \
    {                                                 \
        uint32_t hmcCrcValue = (uint32_t)(field);    \
        words[count++] = (uint16_t)hmcCrcValue;      \
        words[count++] = (uint16_t)(hmcCrcValue >> 16U); \
    } while(0)

    if(config == (const HMC48200T_ProtectionConfig *)0) return(0UL);
    HMC_CRC_PUT16(config->schemaVersion);
    HMC_CRC_PUT16(config->latchMode);
    HMC_CRC_PUT32(config->vbusMin_mV);
    HMC_CRC_PUT32(config->vbusMax_mV);
    HMC_CRC_PUT32(config->phasePrearm_mA);
    HMC_CRC_PUT32(config->phaseFast_mA);
    HMC_CRC_PUT16(config->phaseFastSamples);
    HMC_CRC_PUT32(config->phaseRun_mA);
    HMC_CRC_PUT16(config->phaseRun_ms);
    HMC_CRC_PUT32(config->phaseCommandMax_mA);
    HMC_CRC_PUT32(config->ibusStop_mA);
    HMC_CRC_PUT16(config->ntc0Max_cC);
    HMC_CRC_PUT16(config->ntc1Max_cC);
    HMC_CRC_PUT16(config->lease_ms);
    HMC_CRC_PUT16(config->autoClearDwell_ms);
    HMC_CRC_PUT32(config->cmpssTrip_mA);
    HMC_CRC_PUT16(config->gateSource_mA);
    HMC_CRC_PUT16(config->gateSink_mA);
    HMC_CRC_PUT16(config->tdrive_ns);
    HMC_CRC_PUT16(config->deadtime_ns);
    HMC_CRC_PUT16(config->vds_mV);
    HMC_CRC_PUT16(config->ocpDeg_us);
    HMC_CRC_PUT16(config->sen_mV);
    HMC_CRC_PUT16(config->ocpMode);
    HMC_CRC_PUT16(config->retry_us);

#undef HMC_CRC_PUT32
#undef HMC_CRC_PUT16

    for(index = 0U; index < count; index++)
    {
        value = words[index];
        crc ^= (uint32_t)(value & 0x00FFU);
        for(bit = 0U; bit < 8U; bit++)
            crc = (crc >> 1U) ^ ((crc & 1UL) ? 0xEDB88320UL : 0UL);
        crc ^= (uint32_t)((value >> 8U) & 0x00FFU);
        for(bit = 0U; bit < 8U; bit++)
            crc = (crc >> 1U) ^ ((crc & 1UL) ? 0xEDB88320UL : 0UL);
    }
    return(~crc);
}

HMC48200T_ConfigResult HMC48200T_configValidate(
        const HMC48200T_ProtectionConfig *config)
{
    static const uint16_t sourceValues[] = {50U, 100U, 150U, 300U, 350U, 400U, 450U};
    static const uint16_t sinkValues[] = {100U, 200U, 300U, 600U, 700U, 800U, 900U};
    static const uint16_t tdriveValues[] = {500U, 1000U, 2000U, 4000U};
    static const uint16_t deadtimeValues[] = {50U, 100U, 200U, 400U};
    static const uint16_t vdsValues[] = {60U, 70U, 80U, 90U, 100U, 200U,
                                        300U, 400U, 500U, 600U, 700U, 800U};
    static const uint16_t degValues[] = {1U, 2U, 4U, 8U};
    static const uint16_t senValues[] = {250U, 500U, 750U, 1000U};
    static const uint16_t retryValues[] = {50U, 8000U};
    uint32_t cmpDelta;

    if(config == (const HMC48200T_ProtectionConfig *)0)
        return(HMC_CONFIG_BAD_ARGUMENT);
    if(config->schemaVersion != HMC48200T_CONFIG_SCHEMA_VERSION)
        return(HMC_CONFIG_BAD_ARGUMENT);
    if((config->latchMode > HMC_LATCH_AUTO_RECOVERABLE) ||
       (config->ocpMode > HMC_DRV_OCP_RETRY))
        return(HMC_CONFIG_OUT_OF_RANGE);
    if((config->vbusMin_mV < 18000UL) || (config->vbusMin_mV > 26000UL) ||
       (config->vbusMax_mV < 22000UL) || (config->vbusMax_mV > 30000UL) ||
       (config->phasePrearm_mA < 1000UL) ||
       (config->phasePrearm_mA > HMC48200T_PHASE_DESIGN_LIMIT_MA) ||
       (config->phaseFast_mA < 5000UL) ||
       (config->phaseFast_mA > HMC48200T_PHASE_DESIGN_LIMIT_MA) ||
       (config->phaseFastSamples < 1U) || (config->phaseFastSamples > 20U) ||
       (config->phaseRun_mA < 500UL) ||
       (config->phaseRun_mA > HMC48200T_PHASE_DESIGN_LIMIT_MA) ||
       (config->phaseRun_ms < 1U) || (config->phaseRun_ms > 100U) ||
       (config->phaseCommandMax_mA < 100UL) ||
       (config->phaseCommandMax_mA > HMC48200T_PHASE_DESIGN_LIMIT_MA) ||
       (config->ibusStop_mA < 1000UL) ||
       (config->ibusStop_mA > HMC48200T_IBUS_DESIGN_LIMIT_MA) ||
       (config->ntc0Max_cC < 4000) || (config->ntc0Max_cC > 11000) ||
       (config->ntc1Max_cC < 4000) || (config->ntc1Max_cC > 11000) ||
       (config->lease_ms < 250U) || (config->lease_ms > 5000U) ||
       (config->autoClearDwell_ms < 100U) || (config->autoClearDwell_ms > 30000U) ||
       (config->cmpssTrip_mA < 20000UL) ||
       (config->cmpssTrip_mA > HMC48200T_PHASE_DESIGN_LIMIT_MA))
        return(HMC_CONFIG_OUT_OF_RANGE);
    if((config->vbusMin_mV + 2000UL > config->vbusMax_mV) ||
       (config->phasePrearm_mA > config->phaseFast_mA) ||
       (config->phaseCommandMax_mA > config->phaseRun_mA) ||
       (config->phaseRun_mA > config->phaseFast_mA) ||
       (config->phaseFast_mA > config->cmpssTrip_mA))
        return(HMC_CONFIG_CONSTRAINT);
    if(!HMC48200T_configValueInSet(config->gateSource_mA, sourceValues, 7U) ||
       !HMC48200T_configValueInSet(config->gateSink_mA, sinkValues, 7U) ||
       !HMC48200T_configValueInSet(config->tdrive_ns, tdriveValues, 4U) ||
       !HMC48200T_configValueInSet(config->deadtime_ns, deadtimeValues, 4U) ||
       !HMC48200T_configValueInSet(config->vds_mV, vdsValues, 12U) ||
       !HMC48200T_configValueInSet(config->ocpDeg_us, degValues, 4U) ||
       !HMC48200T_configValueInSet(config->sen_mV, senValues, 4U) ||
       !HMC48200T_configValueInSet(config->retry_us, retryValues, 2U))
        return(HMC_CONFIG_OUT_OF_RANGE);

    cmpDelta = ((config->cmpssTrip_mA * 4096UL) + 330000UL) / 660000UL;
    if((cmpDelta < 16UL) || (cmpDelta > 2031UL))
        return(HMC_CONFIG_CONSTRAINT);
    return(HMC_CONFIG_OK);
}

void HMC48200T_configInit(void)
{
    HMC48200T_ProtectionConfig persisted;
    uint32_t generation = 0UL;

    hmc48200tConfig.defaults = hmcConfigDefaults;
    hmc48200tConfig.active = hmcConfigDefaults;
    hmc48200tConfig.source = HMC_CONFIG_SOURCE_DEFAULTS;
    hmc48200tConfig.generation = 0UL;
    hmc48200tConfig.persistedValid = false;
    if(HMC48200T_configFlashLoad(&persisted, &generation) &&
       (HMC48200T_configValidate(&persisted) == HMC_CONFIG_OK))
    {
        hmc48200tConfig.active = persisted;
        hmc48200tConfig.source = HMC_CONFIG_SOURCE_FLASH;
        hmc48200tConfig.generation = generation;
        hmc48200tConfig.persisted = persisted;
        hmc48200tConfig.persistedValid = true;
    }
    // This board only: tighten the archived generation-1 settings in RAM.
    // Unknown configurations remain unchanged and cannot use bench4.
    if(hmc48200tConfig.persistedValid && generation == 1UL &&
       HMC48200T_configCrc32(&persisted) == 0x63991DCBUL)
    {
        persisted.phasePrearm_mA = 5000UL;
        persisted.phaseFast_mA = 5000UL;
        persisted.phaseFastSamples = 3U;
        persisted.phaseRun_mA = 5000UL;
        persisted.phaseRun_ms = 3U;
        persisted.phaseCommandMax_mA = 2000UL;
        persisted.ibusStop_mA = 2500UL;
        persisted.cmpssTrip_mA = 20000UL;
        if(HMC48200T_configValidate(&persisted) == HMC_CONFIG_OK)
        {
            hmc48200tConfig.active = persisted;
            hmc48200tConfig.source = HMC_CONFIG_SOURCE_RAM;
        }
    }
    hmc48200tConfig.pending = hmc48200tConfig.active;
    HMC48200T_configRefreshPending();
}

HMC48200T_ConfigResult HMC48200T_configSet(const char *name,
                                           const char *value)
{
    HMC48200T_ProtectionConfig *config = &hmc48200tConfig.pending;
    uint32_t parsed;

    if(HMC48200T_isArmed()) return(HMC_CONFIG_ARMED);
    if((name == (const char *)0) || (value == (const char *)0))
        return(HMC_CONFIG_BAD_ARGUMENT);
    if(strcmp(name, "latch_mode") == 0)
    {
        if(strcmp(value, "manual") == 0) config->latchMode = HMC_LATCH_MANUAL;
        else if(strcmp(value, "auto_recoverable") == 0)
            config->latchMode = HMC_LATCH_AUTO_RECOVERABLE;
        else return(HMC_CONFIG_BAD_ARGUMENT);
    }
    else if(strcmp(name, "ocp_mode") == 0)
    {
        if(strcmp(value, "latched") == 0) config->ocpMode = HMC_DRV_OCP_LATCHED;
        else if(strcmp(value, "retry") == 0) config->ocpMode = HMC_DRV_OCP_RETRY;
        else return(HMC_CONFIG_BAD_ARGUMENT);
    }
    else
    {
        if(!HMC48200T_configParseUnsigned(value, &parsed))
            return(HMC_CONFIG_BAD_ARGUMENT);
        if(parsed > 65535UL)
        {
            if((strcmp(name, "vbus_min_mV") != 0) &&
               (strcmp(name, "vbus_max_mV") != 0) &&
               (strcmp(name, "phase_prearm_mA") != 0) &&
               (strcmp(name, "phase_fast_mA") != 0) &&
               (strcmp(name, "phase_run_mA") != 0) &&
               (strcmp(name, "phase_command_max_mA") != 0) &&
               (strcmp(name, "ibus_stop_mA") != 0) &&
               (strcmp(name, "cmpss_trip_mA") != 0))
                return(HMC_CONFIG_OUT_OF_RANGE);
        }
        if(((strcmp(name, "ntc0_max_cC") == 0) ||
            (strcmp(name, "ntc1_max_cC") == 0)) && (parsed > 32767UL))
            return(HMC_CONFIG_OUT_OF_RANGE);
        if(strcmp(name, "vbus_min_mV") == 0) config->vbusMin_mV = parsed;
        else if(strcmp(name, "vbus_max_mV") == 0) config->vbusMax_mV = parsed;
        else if(strcmp(name, "phase_prearm_mA") == 0) config->phasePrearm_mA = parsed;
        else if(strcmp(name, "phase_fast_mA") == 0) config->phaseFast_mA = parsed;
        else if(strcmp(name, "phase_fast_samples") == 0) config->phaseFastSamples = (uint16_t)parsed;
        else if(strcmp(name, "phase_run_mA") == 0) config->phaseRun_mA = parsed;
        else if(strcmp(name, "phase_run_ms") == 0) config->phaseRun_ms = (uint16_t)parsed;
        else if(strcmp(name, "phase_command_max_mA") == 0) config->phaseCommandMax_mA = parsed;
        else if(strcmp(name, "ibus_stop_mA") == 0) config->ibusStop_mA = parsed;
        else if(strcmp(name, "ntc0_max_cC") == 0) config->ntc0Max_cC = (int16_t)parsed;
        else if(strcmp(name, "ntc1_max_cC") == 0) config->ntc1Max_cC = (int16_t)parsed;
        else if(strcmp(name, "lease_ms") == 0) config->lease_ms = (uint16_t)parsed;
        else if(strcmp(name, "auto_clear_dwell_ms") == 0) config->autoClearDwell_ms = (uint16_t)parsed;
        else if(strcmp(name, "cmpss_trip_mA") == 0) config->cmpssTrip_mA = parsed;
        else if(strcmp(name, "gate_source_mA") == 0) config->gateSource_mA = (uint16_t)parsed;
        else if(strcmp(name, "gate_sink_mA") == 0) config->gateSink_mA = (uint16_t)parsed;
        else if(strcmp(name, "tdrive_ns") == 0) config->tdrive_ns = (uint16_t)parsed;
        else if(strcmp(name, "deadtime_ns") == 0) config->deadtime_ns = (uint16_t)parsed;
        else if(strcmp(name, "vds_mV") == 0) config->vds_mV = (uint16_t)parsed;
        else if(strcmp(name, "ocp_deg_us") == 0) config->ocpDeg_us = (uint16_t)parsed;
        else if(strcmp(name, "sen_mV") == 0) config->sen_mV = (uint16_t)parsed;
        else if(strcmp(name, "retry_us") == 0) config->retry_us = (uint16_t)parsed;
        else return(HMC_CONFIG_BAD_ARGUMENT);
    }
    HMC48200T_configRefreshPending();
    return(HMC_CONFIG_OK);
}

HMC48200T_ConfigResult HMC48200T_configApply(void)
{
    HMC48200T_ConfigResult result;
    HMC48200T_ProtectionConfig previousActive;

    if(HMC48200T_isArmed()) return(HMC_CONFIG_ARMED);
    if(!hmc48200tConfig.pendingDirty) return(HMC_CONFIG_NO_PENDING);
    result = HMC48200T_configValidate(&hmc48200tConfig.pending);
    if(result != HMC_CONFIG_OK) return(result);

    previousActive = hmc48200tConfig.active;
    result = HMC48200T_applyProtectionConfig(&hmc48200tConfig.pending);
    if(result != HMC_CONFIG_OK)
    {
        // Re-establish every hardware setting from the last known-good
        // configuration. Outputs remain OST-tripped even if rollback fails.
        (void)HMC48200T_applyProtectionConfig(&previousActive);
        return(result);
    }
    hmc48200tConfig.active = hmc48200tConfig.pending;
    hmc48200tConfig.source = HMC_CONFIG_SOURCE_RAM;
    HMC48200T_configRefreshPending();
    return(HMC_CONFIG_OK);
}

HMC48200T_ConfigResult HMC48200T_configSave(void)
{
    HMC48200T_ConfigResult result;
    uint32_t generation;
    if(HMC48200T_isArmed()) return(HMC_CONFIG_ARMED);
    if(hmc48200tConfig.pendingDirty) return(HMC_CONFIG_PENDING_DIRTY);
    result = HMC48200T_configValidate(&hmc48200tConfig.active);
    if(result != HMC_CONFIG_OK) return(result);
    generation = hmc48200tConfig.generation + 1UL;
    result = HMC48200T_configFlashSave(&hmc48200tConfig.active, generation);
    if(result == HMC_CONFIG_OK)
    {
        hmc48200tConfig.generation = generation;
        hmc48200tConfig.source = HMC_CONFIG_SOURCE_FLASH;
        hmc48200tConfig.persisted = hmc48200tConfig.active;
        hmc48200tConfig.persistedValid = true;
    }
    return(result);
}

void HMC48200T_configDiscard(void)
{
    if(HMC48200T_isArmed()) return;
    hmc48200tConfig.pending = hmc48200tConfig.active;
    HMC48200T_configRefreshPending();
}

void HMC48200T_configLoadDefaults(void)
{
    if(HMC48200T_isArmed()) return;
    hmc48200tConfig.pending = hmc48200tConfig.defaults;
    HMC48200T_configRefreshPending();
}

const char *HMC48200T_configResultCode(HMC48200T_ConfigResult result)
{
    static const char * const codes[] =
    {
        "ok", "armed", "bad_argument", "out_of_range", "constraint",
        "drv_readback", "flash_erase", "flash_program", "flash_verify",
        "no_pending", "pending_dirty", "unsupported_build"
    };
    if((uint16_t)result >= (uint16_t)(sizeof(codes) / sizeof(codes[0])))
        return("bad_argument");
    return(codes[(uint16_t)result]);
}
