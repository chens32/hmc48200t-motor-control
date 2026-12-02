#ifndef HMC48200T_CONFIG_H
#define HMC48200T_CONFIG_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HMC48200T_CONFIG_SCHEMA_VERSION     (2U)
#define HMC48200T_PHASE_DESIGN_LIMIT_MA     (200000UL)
#define HMC48200T_IBUS_DESIGN_LIMIT_MA      (50000UL)

#define HMC48200T_DEFAULT_PHASE_PREARM_MA   (10000UL)
#define HMC48200T_DEFAULT_PHASE_FAST_MA     (10000UL)
#define HMC48200T_DEFAULT_PHASE_RUN_MA      (2000UL)
#define HMC48200T_DEFAULT_PHASE_COMMAND_MA  (2000UL)
#define HMC48200T_DEFAULT_IBUS_STOP_MA      (5000UL)
#define HMC48200T_DEFAULT_CMPSS_TRIP_MA     (30000UL)

typedef enum
{
    HMC_LATCH_MANUAL = 0,
    HMC_LATCH_AUTO_RECOVERABLE = 1
} HMC48200T_LatchMode;

typedef enum
{
    HMC_DRV_OCP_LATCHED = 0,
    HMC_DRV_OCP_RETRY = 1
} HMC48200T_DrvOcpMode;

typedef enum
{
    HMC_CONFIG_OK = 0,
    HMC_CONFIG_ARMED,
    HMC_CONFIG_BAD_ARGUMENT,
    HMC_CONFIG_OUT_OF_RANGE,
    HMC_CONFIG_CONSTRAINT,
    HMC_CONFIG_DRV_READBACK,
    HMC_CONFIG_FLASH_ERASE,
    HMC_CONFIG_FLASH_PROGRAM,
    HMC_CONFIG_FLASH_VERIFY,
    HMC_CONFIG_NO_PENDING,
    HMC_CONFIG_PENDING_DIRTY,
    HMC_CONFIG_UNSUPPORTED_BUILD
} HMC48200T_ConfigResult;

typedef struct
{
    uint16_t schemaVersion;
    uint16_t latchMode;
    uint32_t vbusMin_mV;
    uint32_t vbusMax_mV;
    uint32_t phasePrearm_mA;
    uint32_t phaseFast_mA;
    uint16_t phaseFastSamples;
    uint32_t phaseRun_mA;
    uint16_t phaseRun_ms;
    uint32_t phaseCommandMax_mA;
    uint32_t ibusStop_mA;
    int16_t ntc0Max_cC;
    int16_t ntc1Max_cC;
    uint16_t lease_ms;
    uint16_t autoClearDwell_ms;
    uint32_t cmpssTrip_mA;
    uint16_t gateSource_mA;
    uint16_t gateSink_mA;
    uint16_t tdrive_ns;
    uint16_t deadtime_ns;
    uint16_t vds_mV;
    uint16_t ocpDeg_us;
    uint16_t sen_mV;
    uint16_t ocpMode;
    uint16_t retry_us;
} HMC48200T_ProtectionConfig;

typedef enum
{
    HMC_CONFIG_SOURCE_DEFAULTS = 0,
    HMC_CONFIG_SOURCE_FLASH = 1,
    HMC_CONFIG_SOURCE_RAM = 2
} HMC48200T_ConfigSource;

typedef struct
{
    HMC48200T_ProtectionConfig defaults;
    HMC48200T_ProtectionConfig active;
    HMC48200T_ProtectionConfig pending;
    HMC48200T_ProtectionConfig persisted;
    uint32_t generation;
    uint32_t activeCrc;
    uint32_t pendingCrc;
    HMC48200T_ConfigSource source;
    bool pendingDirty;
    bool persistedValid;
} HMC48200T_ConfigStore;

typedef struct
{
    uint16_t sourceCode;
    uint16_t sinkCode;
    uint16_t tdriveCode;
    uint16_t deadtimeCode;
    uint16_t vdsCode;
    uint16_t ocpDegCode;
    uint16_t senCode;
    uint16_t ocpModeCode;
    uint16_t retryCode;
} HMC48200T_DrvRegisterCodes;

extern HMC48200T_ConfigStore hmc48200tConfig;

void HMC48200T_configInit(void);
HMC48200T_ConfigResult HMC48200T_configValidate(
        const HMC48200T_ProtectionConfig *config);
HMC48200T_ConfigResult HMC48200T_configSet(const char *name,
                                           const char *value);
HMC48200T_ConfigResult HMC48200T_configApply(void);
HMC48200T_ConfigResult HMC48200T_configSave(void);
void HMC48200T_configDiscard(void);
void HMC48200T_configLoadDefaults(void);
uint32_t HMC48200T_configCrc32(const HMC48200T_ProtectionConfig *config);
bool HMC48200T_configEncodeDrv(const HMC48200T_ProtectionConfig *config,
                              HMC48200T_DrvRegisterCodes *codes);
const char *HMC48200T_configResultCode(HMC48200T_ConfigResult result);

#ifdef __cplusplus
}
#endif

#endif
