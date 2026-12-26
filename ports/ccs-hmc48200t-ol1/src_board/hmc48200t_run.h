#ifndef HMC48200T_RUN_H
#define HMC48200T_RUN_H

#include "motor_common.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HMC48200T_RUN_CONFIG_SCHEMA       (1U)

typedef enum
{
    HMC_RUN_STOPPED = 0,
    HMC_RUN_ALIGN,
    HMC_RUN_OPEN_LOOP_ACCEL,
    HMC_RUN_OBSERVER_QUALIFY,
    HMC_RUN_BLEND_TO_ESMO,
    HMC_RUN_CLOSED_LOOP_SPEED,
    HMC_RUN_CLOSED_LOOP_TORQUE,
    HMC_RUN_DEGRADED_OPEN_LOOP,
    HMC_RUN_STOPPING,
    HMC_RUN_FAULTED
} HMC48200T_RunState;

typedef enum
{
    HMC_RUN_STRATEGY_AUTO = 0,
    HMC_RUN_STRATEGY_ALIGN_ESMO,
    HMC_RUN_STRATEGY_HFI_ESMO,
    HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING
} HMC48200T_RunStrategy;

typedef enum
{
    HMC_RUN_MODE_SPEED = 0,
    HMC_RUN_MODE_TORQUE
} HMC48200T_RunMode;

typedef enum
{
    HMC_RUN_FLYING_OFF = 0,
    HMC_RUN_FLYING_AUTO
} HMC48200T_FlyingStartMode;

typedef enum
{
    HMC_RUN_FAILURE_NONE = 0,
    HMC_RUN_FAILURE_NO_ROTATION,
    HMC_RUN_FAILURE_OBSERVER_TIMEOUT,
    HMC_RUN_FAILURE_OBSERVER_LOST,
    HMC_RUN_FAILURE_RECOVERY_FAILED,
    HMC_RUN_FAILURE_COMMAND_INVALID,
    HMC_RUN_FAILURE_REGEN_OVERVOLTAGE,
    HMC_RUN_FAILURE_PROTECTION
} HMC48200T_RunFailureReason;

typedef struct
{
    uint16_t schema;
    uint16_t strategy;
    uint16_t flyingStart;
    uint16_t reserved;
    int32_t alignAngle_mdeg;
    uint32_t alignCurrent_mA;
    uint32_t alignTime_ms;
    uint32_t openLoopStart_mHz;
    uint32_t startupId_mA;
    uint32_t startupIq_mA;
    uint32_t startupAccel_mHzps;
    uint32_t blendStart_mHz;
    uint32_t blendEnd_mHz;
    uint32_t bemfMin_mV;
    uint32_t angleErrorMax_mdeg;
    uint32_t speedTrackMin_permille;
    uint32_t qualifyTime_ms;
    uint32_t recoverySpeed_mHz;
    uint32_t recoveryCurrent_mA;
    uint32_t recoveryTimeout_ms;
    uint32_t speedKp_permille;
    uint32_t speedKi_permille;
    uint32_t idKp_permille;
    uint32_t idKi_permille;
    uint32_t iqKp_permille;
    uint32_t iqKi_permille;
    uint32_t modulationMax_permille;
    uint32_t kslideMin_permille;
    uint32_t kslideMax_permille;
    uint32_t pllKpMin_permille;
    uint32_t pllKpMax_permille;
    uint32_t pllKpSf_permille;
    uint32_t pllKi_permille;
    uint32_t bemfFilter_permille;
    int32_t esmoAngleOffset_mdeg;
    uint32_t speedFilter_mHz;
    uint32_t regenStartMargin_mV;
} HMC48200T_RunConfig;

typedef struct
{
    int32_t targetSpeed_mHz;
    int32_t targetTorque_mA;
    uint32_t accel_mHzps;
    uint32_t decel_mHzps;
    uint32_t torqueSlew_mAps;
    uint32_t torqueLimit_mA;
    uint16_t mode;
    uint16_t reserved;
} HMC48200T_RunCommand;

typedef struct
{
    bool valid;
    uint16_t reason;
    uint16_t state;
    uint16_t strategy;
    uint16_t mode;
    uint16_t recoveryAttempts;
    int32_t targetSpeed_mHz;
    int32_t referenceSpeed_mHz;
    int32_t estimatedSpeed_mHz;
    int32_t openLoopAngle_mrad;
    int32_t esmoAngle_mrad;
    int32_t fusedAngle_mrad;
    int32_t angleError_mdeg;
    int32_t bemf_mV;
    int32_t idRef_mA;
    int32_t iqRef_mA;
    int32_t idMeasured_mA;
    int32_t iqMeasured_mA;
    int32_t phaseCurrent_mA[3];
    int32_t vbus_mV;
    int32_t ibus_mA;
    int32_t vd_mV;
    int32_t vq_mV;
    uint16_t observerQuality_permille;
    uint16_t pwmEnabled;
} HMC48200T_RunFailureSnapshot;

typedef struct
{
    volatile HMC48200T_RunState state;
    volatile HMC48200T_RunStrategy selectedStrategy;
    volatile HMC48200T_RunMode mode;
    volatile bool active;
    volatile bool stopRequested;
    volatile bool observerValid;
    volatile bool referenceLimited;
    volatile uint16_t observerQuality_permille;
    volatile uint16_t qualifyElapsed_ms;
    volatile uint16_t observationTick;
    volatile uint16_t validSamples;
    volatile uint16_t longestValid;
    volatile uint16_t invalidSamples;
    volatile uint16_t lowEmfSamples;
    volatile uint16_t recoveryElapsed_ms;
    volatile uint16_t recoveryAttempts;
    volatile int32_t referenceSpeed_mHz;
    volatile int32_t estimatedSpeed_mHz;
    volatile int32_t openLoopAngle_mrad;
    volatile int32_t esmoAngle_mrad;
    volatile int32_t fusedAngle_mrad;
    volatile int32_t bemf_mV;
    volatile int32_t angleError_mdeg;
    volatile uint16_t blend_permille;
    HMC48200T_RunFailureSnapshot failure;
} HMC48200T_RunStatus;

extern HMC48200T_RunConfig hmc48200tRunActive;
extern HMC48200T_RunConfig hmc48200tRunPending;
extern volatile bool hmc48200tRunPendingDirty;
extern HMC48200T_RunCommand hmc48200tRunCommand;
extern volatile HMC48200T_RunStatus hmc48200tRunStatus;

void HMC48200T_runInit(MOTOR_Handle motorHandle);
void HMC48200T_runLoadConfig(const HMC48200T_RunConfig *config);
void HMC48200T_runLoadDefaults(HMC48200T_RunConfig *config);
bool HMC48200T_runValidateConfig(const HMC48200T_RunConfig *config);
bool HMC48200T_runPendingSet(const char *name, int32_t value);
void HMC48200T_runPendingDiscard(void);
bool HMC48200T_runApplyPending(void);
bool HMC48200T_runSetMode(HMC48200T_RunMode mode);
bool HMC48200T_runSetSpeed(int32_t speed_mHz, uint32_t accel_mHzps,
                           uint32_t decel_mHzps);
bool HMC48200T_runSetTorque(int32_t current_mA, uint32_t slew_mAps);
bool HMC48200T_runSetTorqueLimit(uint32_t limit_mA);
bool HMC48200T_runStart(void);
void HMC48200T_runRequestStop(void);
void HMC48200T_runAbort(void);
void HMC48200T_runService1ms(void);
float32_t HMC48200T_runAngleISR(MOTOR_Handle motorHandle,
                                float32_t openLoopAngle_rad,
                                float32_t esmoAngle_rad,
                                float32_t esmoSpeed_Hz);
void HMC48200T_runApplyReferencesISR(MOTOR_Handle motorHandle,
                                     MATH_Vec2 *reference_A);
void HMC48200T_runLimitVoltageISR(MOTOR_Handle motorHandle,
                                  MATH_Vec2 *voltage_V);
void HMC48200T_runRecordFailure(HMC48200T_RunFailureReason reason);
void HMC48200T_runProtectionFault(void);
void HMC48200T_runFailureClear(void);
const char *HMC48200T_runFailureName(HMC48200T_RunFailureReason reason);

#ifdef __cplusplus
}
#endif

#endif
