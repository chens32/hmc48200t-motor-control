#ifndef HMC48200T_SAFETY_H
#define HMC48200T_SAFETY_H

#include "motor_common.h"
#include "hmc48200t_config.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HMC48200T_BL2_FREQ_MIN_MHZ        (-50000L)
#define HMC48200T_BL2_FREQ_MAX_MHZ        (50000L)
#define HMC48200T_BL2_VOLT_MAX_MV         (6000L)
#define HMC48200T_BL2_ACCEL_MIN_MHZPS     (1000L)
#define HMC48200T_BL2_ACCEL_MAX_MHZPS     (50000L)

typedef enum
{
    HMC_STATE_SAFE_OFF = 0,
    HMC_STATE_DIAGNOSTIC,
    HMC_STATE_READY,
    HMC_STATE_ARMED_BL1,
    HMC_STATE_ARMED_BL2,
    HMC_STATE_ARMED_BL3,
    HMC_STATE_ARMED_BL4,
    HMC_STATE_ARMED_BL5,
    HMC_STATE_FAULT_LATCHED
} HMC48200T_State;

typedef enum
{
    HMC_DISARM_RESET = 0,
    HMC_DISARM_EXPLICIT,
    HMC_DISARM_COMM_TIMEOUT,
    HMC_DISARM_SELF_TEST,
    HMC_DISARM_DRIVER_FAULT,
    HMC_DISARM_PROTECTION
} HMC48200T_DisarmReason;

typedef enum
{
    HMC_CONTROL_SAFE = 0,
    HMC_CONTROL_BL2_VF,
    HMC_CONTROL_HOST_CURRENT,
    HMC_CONTROL_FAST_ID,
    HMC_CONTROL_HFI_QUALIFY,
    HMC_CONTROL_PROFILE_RUN
} HMC48200T_ControlOwner;

typedef enum
{
    HMC_CURRENT_PROTECTION_SOFTWARE = 0,
    HMC_CURRENT_PROTECTION_HARDWARE_ONLY = 1
} HMC48200T_CurrentProtectionMode;

typedef enum
{
    HMC_VBUS_CAL_NONE = 0,
    HMC_VBUS_CAL_NOMINAL,
    HMC_VBUS_CAL_TWO_POINT
} HMC48200T_VbusCalibrationSource;

typedef enum
{
    HMC_FAULT_CLEAR_NONE = 0,
    HMC_FAULT_CLEAR_OK,
    HMC_FAULT_CLEAR_PRECONDITION,
    HMC_FAULT_CLEAR_PGD,
    HMC_FAULT_CLEAR_DRV_READBACK,
    HMC_FAULT_CLEAR_NFAULT,
    HMC_FAULT_CLEAR_PHASE_OFFSET,
    HMC_FAULT_CLEAR_ACTIVE
} HMC48200T_FaultClearResult;

enum
{
    HMC_FAULT_PGD              = (1UL << 0),
    HMC_FAULT_DRV_NFAULT       = (1UL << 1),
    HMC_FAULT_DRV_SPI          = (1UL << 2),
    HMC_FAULT_PHASE_OFFSET     = (1UL << 3),
    HMC_FAULT_BUS_OFFSET       = (1UL << 4),
    HMC_FAULT_VBUS_CAL         = (1UL << 5),
    HMC_FAULT_VBUS_WINDOW      = (1UL << 6),
    HMC_FAULT_PHASE_CURRENT    = (1UL << 7),
    HMC_FAULT_BUS_CURRENT      = (1UL << 8),
    HMC_FAULT_NTC0             = (1UL << 9),
    HMC_FAULT_NTC1             = (1UL << 10),
    HMC_FAULT_MOTOR_PARAMS     = (1UL << 11),
    HMC_FAULT_HW_TRIP          = (1UL << 12),
    HMC_FAULT_COMM_TIMEOUT     = (1UL << 13),
    HMC_FAULT_CMPSS_ACTIVE     = (1UL << 14),
    HMC_FAULT_OBSERVER_INVALID = (1UL << 15),
    HMC_FAULT_MOTOR_ID         = (1UL << 16),
    HMC_FAULT_PROFILE_INVALID  = (1UL << 17),
    HMC_FAULT_ISR_OVERRUN      = (1UL << 18),
    HMC_FAULT_INVALID_CURRENT  = (1UL << 19)
};

typedef struct
{
    volatile HMC48200T_IbusSnapshot ibusFault;
    volatile uint32_t bootResetCause;
    volatile HMC48200T_State state;
    volatile HMC48200T_DisarmReason lastDisarmReason;
    volatile HMC48200T_FaultClearResult lastFaultClearResult;
    volatile uint32_t activeFaults;
    volatile uint32_t latchedFaults;
    volatile uint32_t faultCauseMask;
    volatile uint32_t armDeniedCount;
    volatile uint16_t armLeaseMs;
    volatile uint16_t phaseOverCurrentMs;
    volatile uint16_t phaseFastOverCurrentSamples;
    volatile uint16_t autoClearElapsedMs;
    volatile uint16_t autoClearRemainingMs;
    volatile bool autoClearEligible;
    volatile uint32_t telemetrySequence;
    volatile bool driverVerified;
    volatile bool phaseOffsetsValid;
    volatile bool phaseCurrentValid;
    volatile bool busOffsetValid;
    volatile bool vbusCalibrationVerified;
    volatile HMC48200T_VbusCalibrationSource vbusCalibrationSource;
    volatile bool motorParametersVerified;
    volatile float32_t vbusGain;
    volatile float32_t vbusOffset_V;
    volatile float32_t vbusRaw_V;
    volatile float32_t vbusCalibrated_V;
    volatile float32_t ibus_A;
    volatile uint16_t vbusAdc;
    volatile uint16_t vbusAdcA3;
    volatile uint16_t vbusAdcB9;
    volatile uint16_t ibusAdc;
    volatile uint16_t phaseAdc[3];
    volatile uint16_t tripFlags[3];
    volatile bool protectionSnapshotValid;
    volatile uint16_t cmpss1Status;
    volatile uint16_t cmpss3Status;
    volatile uint16_t cmpUlow;
    volatile uint16_t cmpVlow;
    volatile uint16_t cmpVhigh;
    volatile uint16_t cmpWhigh;
    volatile uint16_t protectionAdc[3];
    volatile uint16_t protectionGateEnable;
    volatile uint16_t protectionNfault;
    volatile uint16_t protectionPgd;
    volatile uint16_t protectionPwmCmpA[3];
    volatile uint16_t protectionPwmCounter[3];
    volatile uint16_t protectionFastOverCurrentSamples;
    volatile int32_t protectionPhaseCurrent_mA[3];
    volatile uint16_t armTraceStage;
    volatile uint16_t armGateBeforeEnable;
    volatile uint16_t armGateAfterEnable;
    volatile uint16_t armGateAfterDelay;
    volatile uint16_t armAuthAfterEnable;
    volatile uint16_t armAuthAfterDelay;
    volatile uint16_t armTripAfterEnable[3];
    volatile float32_t phaseCurrent_A[3];
    volatile float32_t phaseOffset_ad[3];
    volatile float32_t ibusOffset_ad;
    volatile float32_t ntc0_C;
    volatile float32_t ntc1_C;
    volatile uint16_t ntc0Adc;
    volatile uint16_t ntc1Adc;
    volatile int32_t bl2Frequency_mHz;
    volatile int32_t bl2Voltage_mV;
    volatile int32_t bl2Accel_mHzps;
    volatile int32_t phaseCommand_mA;
    volatile bool runRequested;
    volatile HMC48200T_CurrentProtectionMode currentProtectionMode;
    volatile HMC48200T_ControlOwner controlOwner;
} HMC48200T_SafetyStatus;

extern volatile bool hmc48200tPowerArmAuthorized;
extern volatile HMC48200T_SafetyStatus hmc48200tSafety;

void HMC48200T_init(MOTOR_Handle motorHandle);
void HMC48200T_resetCurrentControl(MOTOR_Vars_t *motor);
void HMC48200T_setDriverVerified(bool verified);
void HMC48200T_notifyDriverDisabled(void);
void HMC48200T_setVbusCalibration(float32_t gain, float32_t offset_V,
                                  bool verified);
bool HMC48200T_runSelfTest(void);
bool HMC48200T_runFastProtection(void);
bool HMC48200T_setBl2Command(int32_t frequency_mHz, int32_t voltage_mV,
                            int32_t accel_mHzps);
bool HMC48200T_setCurrentCommand(int32_t current_mA);
uint32_t HMC48200T_getCurrentCommandLimit_mA(void);
bool HMC48200T_requestRun(void);
bool HMC48200T_requestIdentificationRun(void);
bool HMC48200T_requestHfiQualificationRun(void);
bool HMC48200T_pauseIdentificationPass(void);
void HMC48200T_endIdentificationPass(void);
void HMC48200T_stop(void);
bool HMC48200T_calibrateVbus(int32_t raw1_mV, int32_t dmm1_mV,
                            int32_t raw2_mV, int32_t dmm2_mV);
bool HMC48200T_clearFaults(void);
HMC48200T_ConfigResult HMC48200T_applyProtectionConfig(
        const HMC48200T_ProtectionConfig *config);
uint16_t HMC48200T_getCmpssDeltaCounts(void);
void HMC48200T_applyCommissioningCommand(void);

typedef struct {
    uint16_t tried,spi,postN,ok,zero[3],peak[3],pre[3];
    int32_t postSum[3],drift[3];
} Static382;
extern volatile Static382 static382;
bool HMC48200T_staticCheck382(void);
bool HMC48200T_held382(void);
bool HMC48200T_requestArm(HMC48200T_CurrentProtectionMode mode);
void HMC48200T_disarm(HMC48200T_DisarmReason reason);
void HMC48200T_tick1ms(void);
void HMC48200T_refreshCommLease(void);
bool HMC48200T_isArmed(void);
bool HMC48200T_getGateEnableLive(void);
bool HMC48200T_getPwmEnabledLive(void);
uint16_t HMC48200T_getTripFlagLive(uint16_t phase);
HMC48200T_ControlOwner HMC48200T_getControlOwner(void);
bool HMC48200T_acquireControl(HMC48200T_ControlOwner owner);
void HMC48200T_releaseControl(HMC48200T_ControlOwner owner);
#if defined(HMC_BUILD_LEVEL_5_V2)
const char *HMC48200T_controlOwnerName(HMC48200T_ControlOwner owner);
#endif
void HMC48200T_reportControlFault(uint32_t faultMask,
                                  HMC48200T_DisarmReason reason);

#ifdef __cplusplus
}
#endif

#endif
