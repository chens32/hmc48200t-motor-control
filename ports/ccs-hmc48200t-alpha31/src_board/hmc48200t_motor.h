#ifndef HMC48200T_MOTOR_H
#define HMC48200T_MOTOR_H

#include "motor_common.h"
#include "hmc48200t_hfi.h"
#include "hmc48200t_run.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HMC48200T_MOTOR_SCHEMA_VERSION       (4U)
#define HMC48200T_MOTOR_PROFILE_COUNT        (4U)
#define HMC48200T_MOTOR_ID_KEY               (48200UL)

#define HMC_MOTOR_ID_INVALID_RS               (1UL << 0)
#define HMC_MOTOR_ID_INVALID_LD               (1UL << 1)
#define HMC_MOTOR_ID_INVALID_LQ               (1UL << 2)
#define HMC_MOTOR_ID_INVALID_FLUX             (1UL << 3)
#define HMC_MOTOR_ID_INSUFFICIENT_ADC_SPAN    (1UL << 4)

typedef enum
{
    HMC_MOTOR_QUALITY_EMPTY = 0,
    HMC_MOTOR_QUALITY_IDENTIFIED_UNVERIFIED,
    HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED,
    HMC_MOTOR_QUALITY_EXTERNAL_VERIFIED,
    HMC_MOTOR_QUALITY_HFI_QUALIFIED
} HMC48200T_MotorQuality;

typedef enum
{
    HMC_MOTOR_ID_IDLE = 0,
    HMC_MOTOR_ID_PRECHECK,
    HMC_MOTOR_ID_RS,
    HMC_MOTOR_ID_LS,
    HMC_MOTOR_ID_FLUX,
    HMC_MOTOR_ID_COMPLETE_PASS1,
    HMC_MOTOR_ID_PASS2,
    HMC_MOTOR_ID_REVIEW,
    HMC_MOTOR_ID_ABORTED,
    HMC_MOTOR_ID_FAILED
} HMC48200T_MotorIdState;

typedef enum
{
    HMC_MOTOR_OK = 0,
    HMC_MOTOR_BAD_ARGUMENT,
    HMC_MOTOR_OUT_OF_RANGE,
    HMC_MOTOR_CONSTRAINT,
    HMC_MOTOR_ARMED,
    HMC_MOTOR_NOT_ARMED,
    HMC_MOTOR_NOT_READY,
    HMC_MOTOR_UNSUPPORTED_BUILD,
    HMC_MOTOR_FLASH_ERASE,
    HMC_MOTOR_FLASH_PROGRAM,
    HMC_MOTOR_FLASH_VERIFY,
    HMC_MOTOR_PROFILE_INVALID,
    HMC_MOTOR_CONTROL_BUSY,
    HMC_MOTOR_DEPRECATED_ARGUMENT
} HMC48200T_MotorResult;

typedef struct
{
    uint16_t polePairs;
    uint16_t reserved;
    uint32_t ratedVoltage_mV;
    uint32_t ratedCurrent_mA;
    uint32_t maxElectricalFreq_mHz;
    uint32_t resEstCurrent_mA;
    uint32_t indEstCurrent_mA;
    uint32_t speedPiMaxCurrent_mA;
    uint32_t fluxExcFreq_mHz;
    uint32_t volrecDeadtime_ns;
    uint32_t volrecMosDrop_mV;
    uint32_t volrecDutyMargin_permille;
} HMC48200T_MotorIdConfig;

typedef struct
{
    uint32_t rs_uOhm;
    uint32_t ld_nH;
    uint32_t lq_nH;
    uint32_t flux_uWb;
} HMC48200T_MotorIdResult;

typedef enum
{
    HMC_MOTOR_PHASE_IDLE = 0,
    HMC_MOTOR_PHASE_ROVERL,
    HMC_MOTOR_PHASE_RS,
    HMC_MOTOR_PHASE_RAMPUP,
    HMC_MOTOR_PHASE_CONSTSPEED,
    HMC_MOTOR_PHASE_IDRATED,
    HMC_MOTOR_PHASE_RATEDFLUX_OL,
    HMC_MOTOR_PHASE_RATEDFLUX,
    HMC_MOTOR_PHASE_RAMPDOWN,
    HMC_MOTOR_PHASE_LOCKROTOR,
    HMC_MOTOR_PHASE_LS,
    HMC_MOTOR_PHASE_COMPLETE,
    HMC_MOTOR_PHASE_OTHER
} HMC48200T_MotorIdPhase;

typedef enum
{
    HMC_MOTOR_ID_FAILURE_NONE = 0,
    HMC_MOTOR_ID_FAILURE_FAST_ERROR,
    HMC_MOTOR_ID_FAILURE_TRAJECTORY_ERROR,
    HMC_MOTOR_ID_FAILURE_REFERENCE_LIMIT,
    HMC_MOTOR_ID_FAILURE_NO_ROTATION,
    HMC_MOTOR_ID_FAILURE_CONTROL_FAULT,
    HMC_MOTOR_ID_FAILURE_PASS_TRANSITION
} HMC48200T_MotorIdFailureReason;

typedef struct
{
    bool valid;
    uint16_t reason;
    uint16_t controlOwner;
    uint16_t idState;
    uint16_t projectPhase;
    uint16_t estState;
    uint16_t estErrorCode;
    uint16_t trajectoryError;
    uint16_t pwmEnabled;
    int32_t speedRef_mHz;
    int32_t speedEst_mHz;
    int32_t speedPiOutput_mA;
    int32_t idRef_mA;
    int32_t iqRef_mA;
    int32_t idMeasured_mA;
    int32_t iqMeasured_mA;
    int32_t phaseCurrent_mA[3];
    int32_t vbus_mV;
    int32_t ibus_mA;
    int32_t vd_mV;
    int32_t vq_mV;
    uint32_t maxReference_mA;
    uint32_t maxMeasuredCurrent_mA;
    uint32_t minVbus_mV;
} HMC48200T_MotorIdFailureSnapshot;

typedef struct
{
    uint16_t schema;
    uint16_t profileIndex;
    uint32_t generation;
    uint32_t hardwareId;
    HMC48200T_MotorQuality quality;
    HMC48200T_MotorIdConfig input;
    HMC48200T_MotorIdResult pass[2];
    HMC48200T_MotorIdResult average;
    uint32_t rsDelta_permille;
    uint32_t ldDelta_permille;
    uint32_t lqDelta_permille;
    uint32_t fluxDelta_permille;
    HMC48200T_HfiConfig hfi;
    uint32_t hfiSaliency_permille;
    uint32_t hfiSnr_mdb;
    uint32_t hfiAngleStd_mdeg;
    HMC48200T_RunConfig run;
    uint32_t crc32;
} HMC48200T_MotorProfile;

typedef struct
{
    volatile HMC48200T_MotorIdState idState;
    volatile uint16_t idPass;
    volatile uint16_t estState;
    volatile uint16_t projectPhase;
    volatile uint16_t estErrorCode;
    volatile bool trajectoryError;
    volatile uint16_t progress_permille;
    volatile bool resultAvailable;
    volatile bool resultAccepted;
    volatile bool repeatabilityPassed;
    volatile bool profileLoaded;
    volatile uint16_t activeProfile;
    volatile uint32_t activeGeneration;
    volatile uint32_t isrLastCycles;
    volatile uint32_t isrMaxCycles;
    volatile uint32_t isrUtil_permille;
    volatile uint32_t isrTimeouts;
    volatile uint32_t resultInvalidMask[2];
    volatile uint32_t resultFluxMax_uWb;
    volatile uint16_t resEstCurrentAdcCounts;
    volatile uint16_t indEstCurrentAdcCounts;
    volatile uint16_t speedPiMaxCurrentAdcCounts;
    volatile bool referenceLimited;
    volatile uint16_t referenceLimitSamples;
    volatile uint16_t noRotationGraceRemaining_ms;
    volatile uint16_t noRotationElapsed_ms;
    volatile uint16_t passTransitionRemaining_ms;
    volatile uint16_t speedTracking_permille;
    volatile uint16_t speedPiSaturation_permille;
    HMC48200T_MotorIdFailureSnapshot failure;
    HMC48200T_MotorIdConfig pendingConfig;
    HMC48200T_MotorProfile workingProfile;
} HMC48200T_MotorStatus;

extern HMC48200T_MotorStatus hmc48200tMotorStatus;

void HMC48200T_motorInit(MOTOR_Handle motorHandle);
void HMC48200T_motorService1ms(void);
void HMC48200T_motorRecordIsrCycles(uint32_t cycles);
bool HMC48200T_motorLimitIdqReference(MATH_Vec2 *reference_A);
void HMC48200T_motorRecordFailure(HMC48200T_MotorIdFailureReason reason);
HMC48200T_MotorResult HMC48200T_motorFailureClear(void);
const char *HMC48200T_motorFailureReasonName(
        HMC48200T_MotorIdFailureReason reason);
HMC48200T_MotorResult HMC48200T_motorConfigSet(const char *name,
                                               int32_t value);
HMC48200T_MotorResult HMC48200T_motorConfigValidate(void);
void HMC48200T_motorCompensateVolrecDuty(const MATH_Vec3 *commandedDuty,
                                         const MATH_Vec3 *phaseCurrent_A,
                                         float32_t vbus_V,
                                         MATH_Vec3 *appliedDuty);
HMC48200T_MotorResult HMC48200T_motorIdStart(uint32_t key);
void HMC48200T_motorIdAbort(void);
HMC48200T_MotorResult HMC48200T_motorIdAccept(void);
void HMC48200T_motorIdDiscard(void);
HMC48200T_MotorResult HMC48200T_motorProfileSave(uint16_t profileIndex);
HMC48200T_MotorResult HMC48200T_motorProfileSaveRunConfig(void);
HMC48200T_MotorResult HMC48200T_motorProfileSelect(uint16_t profileIndex);
HMC48200T_MotorResult HMC48200T_motorProfileErase(uint16_t profileIndex);
bool HMC48200T_motorProfileGet(uint16_t profileIndex,
                              HMC48200T_MotorProfile *profile);
bool HMC48200T_motorHfiQualificationReady(void);
uint32_t HMC48200T_motorProfileCrc32(const HMC48200T_MotorProfile *profile);
bool HMC48200T_motorProfileValidate(const HMC48200T_MotorProfile *profile,
                                    uint16_t expectedIndex);
const char *HMC48200T_motorResultCode(HMC48200T_MotorResult result);

#ifdef __cplusplus
}
#endif

#endif
