#include "trace37.h"
#include "sense38.h"
static Balance38 balance;
static Flat39 flat39;
#include "hmc48200t_safety.h"
#include "motor1_drive.h"
#if defined(HMC_BUILD_LEVEL_5_V2)
#include "hmc48200t_hfi.h"
#include "hmc48200t_motor.h"
#include "hmc48200t_run.h"
#endif

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define HMC_NTC_PULLUP_OHM          (10000.0f)
#define HMC_NTC_R25_OHM             (10000.0f)
#define HMC_NTC_BETA_K              (3950.0f)
#define HMC_NTC_T25_K               (298.15f)
#define HMC_NTC_ADC_MIN             (16U)
#define HMC_NTC_ADC_MAX             (4079U)
#define HMC_OFFSET_MIN_AD           (1400.0f)
#define HMC_OFFSET_MAX_AD           (2700.0f)
#define HMC_PREARM_DEFERRED_FAULTS  (HMC_FAULT_DRV_SPI | \
                                     HMC_FAULT_PHASE_OFFSET | \
                                     HMC_FAULT_MOTOR_PARAMS)
#define HMC_RECOVERABLE_FAULTS      (HMC_FAULT_COMM_TIMEOUT | \
                                     HMC_FAULT_VBUS_WINDOW | \
                                     HMC_FAULT_NTC0 | HMC_FAULT_NTC1)

volatile bool hmc48200tPowerArmAuthorized = false;
volatile HMC48200T_SafetyStatus hmc48200tSafety;

static MOTOR_Handle hmcMotorHandle;
volatile bool hmc48200tRelease386 = false;

static void HMC48200T_tripPwmOnly(MOTOR_Vars_t *motor)
{
    HAL_tripPWMOnly(motor->halMtrHandle);
}

#define HMC_CMPSS_FILTER_OUTPUT_MASK  (CMPSS_STS_HI_FILTOUT | \
                                       CMPSS_STS_LO_FILTOUT)

uint16_t HMC48200T_getCmpssDeltaCounts(void)
{
    uint32_t delta = ((hmc48200tConfig.active.cmpssTrip_mA * 4096UL) +
                      330000UL) / 660000UL;
    return((uint16_t)delta);
}

static float32_t HMC48200T_ntcToC(uint16_t adc)
{
    float32_t resistance;
    float32_t invTemperature;

    if((adc <= HMC_NTC_ADC_MIN) || (adc >= HMC_NTC_ADC_MAX))
    {
        return(200.0f);
    }

    // Main Rev A uses a 10 kOhm pull-up and a 10 kOhm B3950 NTC to ground.
    resistance = HMC_NTC_PULLUP_OHM * (float32_t)adc /
                 (4095.0f - (float32_t)adc);
    invTemperature = (1.0f / HMC_NTC_T25_K) +
                     (logf(resistance / HMC_NTC_R25_OHM) /
                      HMC_NTC_BETA_K);

    return((1.0f / invTemperature) - 273.15f);
}

static bool HMC48200T_offsetsAreValid(const MOTOR_Vars_t *motor)
{
    uint16_t index;

    for(index = 0U; index < 3U; index++)
    {
        if((motor->adcData.offset_I_ad.value[index] < HMC_OFFSET_MIN_AD) ||
           (motor->adcData.offset_I_ad.value[index] > HMC_OFFSET_MAX_AD))
        {
            return(false);
        }
    }

    return(true);
}

static uint16_t HMC48200T_captureTripFlags(const MOTOR_Vars_t *motor)
{
    uint16_t index;
    uint16_t combined = 0U;

    for(index = 0U; index < 3U; index++)
    {
        hmc48200tSafety.tripFlags[index] =
                HAL_getMtrTripFaultForPhase(motor->halMtrHandle, index);
        combined |= hmc48200tSafety.tripFlags[index];
    }

    return(combined);
}

static void HMC48200T_captureProtectionSnapshot(const MOTOR_Vars_t *motor)
{
    HAL_MTR_Obj *hal = (HAL_MTR_Obj *)motor->halMtrHandle;

    if(hmc48200tSafety.protectionSnapshotValid)
    {
        return;
    }

    hmc48200tSafety.cmpss1Status = CMPSS_getStatus(MTR1_CMPSS_V_BASE);
    hmc48200tSafety.cmpss3Status = CMPSS_getStatus(MTR1_CMPSS_U_BASE);
    hmc48200tSafety.cmpUlow =
            CMPSS_getDACValueLow(hal->cmpssHandle[0]);
    hmc48200tSafety.cmpVlow =
            CMPSS_getDACValueLow(hal->cmpssHandle[1]);
    hmc48200tSafety.cmpVhigh =
            CMPSS_getDACValueHigh(hal->cmpssHandle[1]);
    hmc48200tSafety.cmpWhigh =
            CMPSS_getDACValueHigh(hal->cmpssHandle[2]);
    hmc48200tSafety.protectionAdc[0] =
            ADC_readResult(MTR1_IU_ADCRES_BASE, MTR1_IU_ADC_SOC_NUM);
    hmc48200tSafety.protectionAdc[1] =
            ADC_readResult(MTR1_IV_ADCRES_BASE, MTR1_IV_ADC_SOC_NUM);
    hmc48200tSafety.protectionAdc[2] =
            ADC_readResult(MTR1_IW_ADCRES_BASE, MTR1_IW_ADC_SOC_NUM);
    hmc48200tSafety.protectionGateEnable =
            (uint16_t)GPIO_readPin(MTR1_GATE_EN_GPIO);
    hmc48200tSafety.protectionNfault =
            (uint16_t)GPIO_readPin(MTR1_PM_nFAULT_GPIO);
    hmc48200tSafety.protectionPgd = (uint16_t)GPIO_readPin(54U);
    hmc48200tSafety.protectionPwmCmpA[0] = EPWM_getCounterCompareValue(
            hal->pwmHandle[0], EPWM_COUNTER_COMPARE_A);
    hmc48200tSafety.protectionPwmCmpA[1] = EPWM_getCounterCompareValue(
            hal->pwmHandle[1], EPWM_COUNTER_COMPARE_A);
    hmc48200tSafety.protectionPwmCmpA[2] = EPWM_getCounterCompareValue(
            hal->pwmHandle[2], EPWM_COUNTER_COMPARE_A);
    hmc48200tSafety.protectionPwmCounter[0] =
            EPWM_getTimeBaseCounterValue(hal->pwmHandle[0]);
    hmc48200tSafety.protectionPwmCounter[1] =
            EPWM_getTimeBaseCounterValue(hal->pwmHandle[1]);
    hmc48200tSafety.protectionPwmCounter[2] =
            EPWM_getTimeBaseCounterValue(hal->pwmHandle[2]);
    hmc48200tSafety.protectionFastOverCurrentSamples =
            hmc48200tSafety.phaseFastOverCurrentSamples;
    hmc48200tSafety.protectionPhaseCurrent_mA[0] =
            (int32_t)(motor->adcData.I_A.value[0] * 1000.0f);
    hmc48200tSafety.protectionPhaseCurrent_mA[1] =
            (int32_t)(motor->adcData.I_A.value[1] * 1000.0f);
    hmc48200tSafety.protectionPhaseCurrent_mA[2] =
            (int32_t)(motor->adcData.I_A.value[2] * 1000.0f);
    hmc48200tSafety.protectionSnapshotValid = true;
}

void HMC48200T_resetCurrentControl(MOTOR_Vars_t *motor)
{
    USER_Params *user;

    hmc48200tSafety.phaseCommand_mA = 0L;
    hmc48200tSafety.runRequested = false;
    if(motor == (MOTOR_Vars_t *)0)
    {
        return;
    }

    user = (USER_Params *)motor->userParamsHandle;
    motor->IsSet_A = 0.0f;
    motor->IsRef_A = 0.0f;
#if(DMC_BUILDLEVEL <= DMC_LEVEL_3)
    motor->Idq_set_A.value[0] = 0.0f;
    motor->Idq_set_A.value[1] = 0.0f;
#endif
    motor->Idq_out_A.value[0] = 0.0f;
    motor->Idq_out_A.value[1] = 0.0f;
    motor->IdqRef_A.value[0] = 0.0f;
    motor->IdqRef_A.value[1] = 0.0f;
    if(motor->piHandle_Id != (PI_Handle)0) PI_setUi(motor->piHandle_Id, 0.0f);
    if(motor->piHandle_Iq != (PI_Handle)0) PI_setUi(motor->piHandle_Iq, 0.0f);
    if(motor->piHandle_spd != (PI_Handle)0) PI_setUi(motor->piHandle_spd, 0.0f);
    if(user != (USER_Params *)0)
    {
        motor->maxCurrent_A = user->maxCurrent_A;
        if(motor->piHandle_spd != (PI_Handle)0)
        {
            PI_setMinMax(motor->piHandle_spd,
                         -user->maxCurrent_A, user->maxCurrent_A);
        }
    }
}

#if defined(HMC_POWER_OUTPUT_ALLOWED)
static uint16_t HMC48200T_prepareCmpssForArm(const MOTOR_Vars_t *motor)
{
    HAL_MTR_Obj *hal = (HAL_MTR_Obj *)motor->halMtrHandle;
    uint16_t cmpss1Status;
    uint16_t cmpss3Status;

    // Re-seed the filter from the settled VREF/2 current-sense outputs after
    // the dynamic DAC thresholds have been loaded. This removes filter history
    // collected while GDRV_EN and the CSA outputs were disabled.
    CMPSS_initFilterLow(hal->cmpssHandle[0]);
    CMPSS_initFilterHigh(hal->cmpssHandle[1]);
    CMPSS_initFilterLow(hal->cmpssHandle[1]);
    CMPSS_initFilterHigh(hal->cmpssHandle[2]);
    CMPSS_clearFilterLatchLow(hal->cmpssHandle[0]);
    CMPSS_clearFilterLatchHigh(hal->cmpssHandle[1]);
    CMPSS_clearFilterLatchLow(hal->cmpssHandle[1]);
    CMPSS_clearFilterLatchHigh(hal->cmpssHandle[2]);
    DEVICE_DELAY_US(5.0f);

    cmpss1Status = CMPSS_getStatus(MTR1_CMPSS_V_BASE);
    cmpss3Status = CMPSS_getStatus(MTR1_CMPSS_U_BASE);

    return((cmpss1Status | cmpss3Status) & HMC_CMPSS_FILTER_OUTPUT_MASK);
}
#endif

static void HMC48200T_latchFault(HMC48200T_DisarmReason reason)
{
    uint32_t faultsToLatch;
    bool priorIrq386=Interrupt_disableGlobal();
    bool pwmAtFault386=false;
    // Force OST before the diagnostic copy and any controller clean-up.
    // EN stays readable for the snapshot, then HAL_disablePWM deasserts it.
    if(hmcMotorHandle){
        MOTOR_Vars_t *m386=(MOTOR_Vars_t *)hmcMotorHandle;
        pwmAtFault386=HAL_getPwmEnableStatus(m386->halMtrHandle);
        HMC48200T_tripPwmOnly(m386);
    }

    if(reason == HMC_DISARM_COMM_TIMEOUT)
    {
        hmc48200tSafety.activeFaults |= HMC_FAULT_COMM_TIMEOUT;
    }

    if((hmcMotorHandle != (MOTOR_Handle)0) && HMC48200T_isArmed())
    {
        HMC48200T_captureProtectionSnapshot(
                (const MOTOR_Vars_t *)hmcMotorHandle);
    }

#if defined(HMC_BUILD_LEVEL_5_V2)
    if(hmc48200tSafety.controlOwner == HMC_CONTROL_FAST_ID)
    {
        HMC48200T_motorRecordFailure(
                HMC_MOTOR_ID_FAILURE_CONTROL_FAULT);
    }
    else if(hmc48200tSafety.controlOwner == HMC_CONTROL_PROFILE_RUN)
    {
        bool active386=hmc48200tRunStatus.active;
        HMC48200T_runProtectionFault();
        if(active386 && hmc48200tRunStatus.failure.valid &&
           hmc48200tRunStatus.failure.reason==HMC_RUN_FAILURE_PROTECTION)
            hmc48200tRunStatus.failure.pwmEnabled=pwmAtFault386 ? 1U : 0U;
    }
#endif

    hmc48200tRelease386 = false;
    hmc48200tPowerArmAuthorized = false;
    hmc48200tSafety.armLeaseMs = 0U;
    hmc48200tSafety.currentProtectionMode =
            HMC_CURRENT_PROTECTION_SOFTWARE;
    hmc48200tSafety.controlOwner = HMC_CONTROL_SAFE;
    hmc48200tSafety.bl2Frequency_mHz = 0L;
    hmc48200tSafety.bl2Voltage_mV = 0L;
    hmc48200tSafety.phaseOverCurrentMs = 0U;
    hmc48200tSafety.phaseFastOverCurrentSamples = 0U;
    if(hmcMotorHandle != (MOTOR_Handle)0)
    {
        MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorHandle;
        HMC48200T_resetCurrentControl(motor);
        motor->flagRunIdentAndOnLine = false;
        motor->flagEnableRunAndIdentify = false;
        motor->enableSpeedCtrl = false;
        motor->enableCurrentCtrl = false;
        HAL_disablePWM(motor->halMtrHandle);
    }
    hmc48200tSafety.lastDisarmReason = reason;
    // A communication lease expiry must not inherit preparation-only state.
    // For other shutdowns, DRV SPI and phase-offset faults are real causes and
    // remain latched; missing motor parameters is always only a RUN interlock.
    faultsToLatch = hmc48200tSafety.activeFaults &
            ~((reason == HMC_DISARM_COMM_TIMEOUT) ?
              HMC_PREARM_DEFERRED_FAULTS : HMC_FAULT_MOTOR_PARAMS);
    hmc48200tSafety.latchedFaults |= faultsToLatch;
    hmc48200tSafety.faultCauseMask |= faultsToLatch;
    hmc48200tSafety.autoClearElapsedMs = 0U;
    hmc48200tSafety.autoClearRemainingMs =
            hmc48200tConfig.active.autoClearDwell_ms;
    hmc48200tSafety.autoClearEligible = false;
    hmc48200tSafety.state = HMC_STATE_FAULT_LATCHED;
    if(!priorIrq386) Interrupt_enableGlobal();
}

void HMC48200T_reportControlFault(uint32_t faultMask,
                                  HMC48200T_DisarmReason reason)
{
    if(faultMask == 0UL)
    {
        return;
    }

    hmc48200tSafety.activeFaults |= faultMask;
    HMC48200T_latchFault(reason);
}

void HMC48200T_init(MOTOR_Handle motorHandle)
{
    uint16_t index;

    init37();
    hmcMotorHandle = motorHandle;
    hmc48200tSafety.ibusFault.valid = 0U;
    HMC48200T_configInit();
    hmc48200tPowerArmAuthorized = false;
    hmc48200tSafety.state = HMC_STATE_SAFE_OFF;
    hmc48200tSafety.controlOwner = HMC_CONTROL_SAFE;
    hmc48200tSafety.lastDisarmReason = HMC_DISARM_RESET;
    hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_NONE;
    hmc48200tSafety.activeFaults = 0UL;
    hmc48200tSafety.latchedFaults = 0UL;
    hmc48200tSafety.faultCauseMask = 0UL;
    hmc48200tSafety.armDeniedCount = 0UL;
    hmc48200tSafety.armLeaseMs = 0U;
    hmc48200tSafety.phaseOverCurrentMs = 0U;
    hmc48200tSafety.phaseFastOverCurrentSamples = 0U;
    hmc48200tSafety.autoClearElapsedMs = 0U;
    hmc48200tSafety.autoClearRemainingMs = 0U;
    hmc48200tSafety.autoClearEligible = false;
    hmc48200tSafety.telemetrySequence = 0UL;
    hmc48200tSafety.driverVerified = false;
    hmc48200tSafety.phaseOffsetsValid = false;
    hmc48200tSafety.phaseCurrentValid = false;
    hmc48200tSafety.busOffsetValid = false;
    hmc48200tSafety.protectionSnapshotValid = false;
    hmc48200tSafety.cmpss1Status = 0U;
    hmc48200tSafety.cmpss3Status = 0U;
    hmc48200tSafety.cmpUlow = 0U;
    hmc48200tSafety.cmpVlow = 0U;
    hmc48200tSafety.cmpVhigh = 0U;
    hmc48200tSafety.cmpWhigh = 0U;
    hmc48200tSafety.protectionFastOverCurrentSamples = 0U;
    hmc48200tSafety.protectionGateEnable = 0U;
    hmc48200tSafety.protectionNfault = 0U;
    hmc48200tSafety.protectionPgd = 0U;
    hmc48200tSafety.armTraceStage = 0U;
    hmc48200tSafety.armGateBeforeEnable = 0U;
    hmc48200tSafety.armGateAfterEnable = 0U;
    hmc48200tSafety.armGateAfterDelay = 0U;
    hmc48200tSafety.armAuthAfterEnable = 0U;
    hmc48200tSafety.armAuthAfterDelay = 0U;
    // Rev A uses the reviewed 260 kOhm / 10 kOhm divider and 3.3 V external
    // VREFHI. The resulting 89.1 V full-scale board binding is the default
    // commissioning scale; the optional two-point command refines it.
    hmc48200tSafety.vbusCalibrationVerified = true;
    hmc48200tSafety.vbusCalibrationSource = HMC_VBUS_CAL_NOMINAL;
    hmc48200tSafety.motorParametersVerified = false;
    hmc48200tSafety.vbusGain = 1.0f;
    hmc48200tSafety.vbusOffset_V = 0.0f;
    hmc48200tSafety.vbusRaw_V = 0.0f;
    hmc48200tSafety.vbusCalibrated_V = 0.0f;
    hmc48200tSafety.ibus_A = 0.0f;
    hmc48200tSafety.vbusAdc = 0U;
    hmc48200tSafety.vbusAdcA3 = 0U;
    hmc48200tSafety.vbusAdcB9 = 0U;
    hmc48200tSafety.ibusAdc = 0U;
    hmc48200tSafety.ntc0_C = 200.0f;
    hmc48200tSafety.ntc1_C = 200.0f;
    hmc48200tSafety.ntc0Adc = 0U;
    hmc48200tSafety.ntc1Adc = 0U;
    hmc48200tSafety.bl2Frequency_mHz = 0L;
    hmc48200tSafety.bl2Voltage_mV = 0L;
    hmc48200tSafety.bl2Accel_mHzps = 5000L;
    HMC48200T_resetCurrentControl((MOTOR_Vars_t *)motorHandle);
    hmc48200tSafety.currentProtectionMode =
            HMC_CURRENT_PROTECTION_SOFTWARE;

    for(index = 0U; index < 3U; index++)
    {
        hmc48200tSafety.phaseAdc[index] = 0U;
        hmc48200tSafety.tripFlags[index] = 0U;
        hmc48200tSafety.protectionAdc[index] = 0U;
        hmc48200tSafety.protectionPwmCmpA[index] = 0U;
        hmc48200tSafety.protectionPwmCounter[index] = 0U;
        hmc48200tSafety.protectionPhaseCurrent_mA[index] = 0L;
        hmc48200tSafety.armTripAfterEnable[index] = 0U;
        hmc48200tSafety.phaseCurrent_A[index] = 0.0f;
        hmc48200tSafety.phaseOffset_ad[index] = 0.0f;
    }

    if(motorHandle != (MOTOR_Handle)0)
    {
        MOTOR_Vars_t *motor = (MOTOR_Vars_t *)motorHandle;
        motor->flagEnableRunAndIdentify = false;
        motor->speedRef_Hz = 0.0f;
        motor->VsMax_V = 0.0f;
        HAL_disablePWM(motor->halMtrHandle);
    }

    hmc48200tSafety.state = HMC_STATE_DIAGNOSTIC;
}

void HMC48200T_setDriverVerified(bool verified)
{
    hmc48200tSafety.driverVerified = verified;
    if(verified == false)
    {
        hmc48200tSafety.phaseOffsetsValid = false;
        hmc48200tSafety.phaseCurrentValid = false;
    }
}

void HMC48200T_notifyDriverDisabled(void)
{
    hmc48200tSafety.driverVerified = false;
    hmc48200tSafety.phaseOffsetsValid = false;
    hmc48200tSafety.phaseCurrentValid = false;
}

void HMC48200T_setVbusCalibration(float32_t gain, float32_t offset_V,
                                  bool verified)
{
    bool calibrationValid;

    hmc48200tSafety.vbusGain = gain;
    hmc48200tSafety.vbusOffset_V = offset_V;
    calibrationValid = verified && isfinite(gain) &&
            isfinite(offset_V) && (gain > 0.5f) && (gain < 1.5f) &&
            (offset_V > -5.0f) && (offset_V < 5.0f);
    hmc48200tSafety.vbusCalibrationVerified = calibrationValid;
    hmc48200tSafety.vbusCalibrationSource = calibrationValid ?
            HMC_VBUS_CAL_TWO_POINT : HMC_VBUS_CAL_NONE;
}

bool HMC48200T_setBl2Command(int32_t frequency_mHz, int32_t voltage_mV,
                            int32_t accel_mHzps)
{
#if defined(HMC_BUILD_LEVEL_2) && defined(HMC_POWER_OUTPUT_ALLOWED)
    bool interruptsWereDisabled;

    if((frequency_mHz < HMC48200T_BL2_FREQ_MIN_MHZ) ||
       (frequency_mHz > HMC48200T_BL2_FREQ_MAX_MHZ) ||
       (voltage_mV < 0L) || (voltage_mV > HMC48200T_BL2_VOLT_MAX_MV) ||
       (accel_mHzps < HMC48200T_BL2_ACCEL_MIN_MHZPS) ||
       (accel_mHzps > HMC48200T_BL2_ACCEL_MAX_MHZPS))
    {
        return(false);
    }

    interruptsWereDisabled = Interrupt_disableGlobal();
    hmc48200tSafety.bl2Frequency_mHz = frequency_mHz;
    hmc48200tSafety.bl2Voltage_mV = voltage_mV;
    hmc48200tSafety.bl2Accel_mHzps = accel_mHzps;
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }
    return(true);
#else
    (void)frequency_mHz;
    (void)voltage_mV;
    (void)accel_mHzps;
    return(false);
#endif

}

bool HMC48200T_setCurrentCommand(int32_t current_mA)
{
#if defined(HMC_POWER_OUTPUT_ALLOWED) && \
    (defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
     defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2))
    uint32_t magnitude = (current_mA < 0L) ?
            ((uint32_t)(-(current_mA + 1L)) + 1UL) :
            (uint32_t)current_mA;
    bool interruptsWereDisabled;

    if((hmc48200tSafety.controlOwner != HMC_CONTROL_SAFE) &&
       (hmc48200tSafety.controlOwner != HMC_CONTROL_HOST_CURRENT) &&
       (hmc48200tSafety.controlOwner != HMC_CONTROL_PROFILE_RUN))
    {
        return(false);
    }

    if(magnitude > HMC48200T_getCurrentCommandLimit_mA())
    {
        return(false);
    }

    interruptsWereDisabled = Interrupt_disableGlobal();
    hmc48200tSafety.phaseCommand_mA = current_mA;
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }
    return(true);
#else
    (void)current_mA;
    return(false);
#endif
}

uint32_t HMC48200T_getCurrentCommandLimit_mA(void)
{
    return(hmc48200tSafety.currentProtectionMode ==
           HMC_CURRENT_PROTECTION_HARDWARE_ONLY) ?
            HMC48200T_PHASE_DESIGN_LIMIT_MA :
            hmc48200tConfig.active.phaseCommandMax_mA;
}

bool HMC48200T_calibrateVbus(int32_t raw1_mV, int32_t dmm1_mV,
                            int32_t raw2_mV, int32_t dmm2_mV)
{
    float32_t gain;
    float32_t offset_V;
    int32_t rawDelta_mV;
    int32_t dmmDelta_mV;

    if(HMC48200T_isArmed() || (raw1_mV < 1000L) ||
       (raw1_mV > 100000L) || (raw2_mV < 1000L) ||
       (raw2_mV > 100000L) ||
       (dmm1_mV < 21000L) || (dmm1_mV > 28000L) ||
       (dmm2_mV < 21000L) || (dmm2_mV > 28000L) ||
       (hmc48200tSafety.state == HMC_STATE_FAULT_LATCHED))
    {
        return(false);
    }

    rawDelta_mV = raw2_mV - raw1_mV;
    dmmDelta_mV = dmm2_mV - dmm1_mV;
    if((labs(rawDelta_mV) < 4000L) || (labs(dmmDelta_mV) < 4000L))
    {
        return(false);
    }

    gain = (float32_t)dmmDelta_mV / (float32_t)rawDelta_mV;
    offset_V = ((float32_t)dmm1_mV - gain * (float32_t)raw1_mV) * 0.001f;
    HMC48200T_setVbusCalibration(gain, offset_V, true);

    return(hmc48200tSafety.vbusCalibrationVerified);
}

HMC48200T_ConfigResult HMC48200T_applyProtectionConfig(
        const HMC48200T_ProtectionConfig *config)
{
    MOTOR_Vars_t *motor;
    uint16_t offsetU = 2048U;
    uint16_t offsetV = 2048U;
    uint16_t offsetW = 2048U;
    uint16_t delta;

    if((config == (const HMC48200T_ProtectionConfig *)0) ||
       (hmcMotorHandle == (MOTOR_Handle)0))
        return(HMC_CONFIG_BAD_ARGUMENT);
    if(HMC48200T_isArmed()) return(HMC_CONFIG_ARMED);
    if(HMC48200T_configValidate(config) != HMC_CONFIG_OK)
        return(HMC48200T_configValidate(config));

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    hmc48200tPowerArmAuthorized = false;
    motor->flagEnableRunAndIdentify = false;
    HAL_disablePWM(motor->halMtrHandle);

    if(HMC48200T_offsetsAreValid(motor))
    {
        offsetU = (uint16_t)motor->adcData.offset_I_ad.value[0];
        offsetV = (uint16_t)motor->adcData.offset_I_ad.value[1];
        offsetW = (uint16_t)motor->adcData.offset_I_ad.value[2];
    }
    delta = (uint16_t)(((config->cmpssTrip_mA * 4096UL) + 330000UL) /
                       660000UL);
    HAL_setMtrCMPSSDACValueHMC(motor->halMtrHandle, offsetU, offsetV,
                               offsetW, delta);

#if defined(HMC_POWER_OUTPUT_ALLOWED)
    if(HAL_MTR_setGateDriverConfig(motor->halMtrHandle, config))
    {
        HAL_setMtrCMPSSDACValueHMC(motor->halMtrHandle, offsetU, offsetV,
                offsetW, HMC48200T_getCmpssDeltaCounts());
        HAL_disablePWM(motor->halMtrHandle);
        return(HMC_CONFIG_DRV_READBACK);
    }
    HAL_disablePWM(motor->halMtrHandle);
#else
    if(memcmp(config, &hmc48200tConfig.active, sizeof(*config)) != 0)
    {
        if((config->gateSource_mA != hmc48200tConfig.active.gateSource_mA) ||
           (config->gateSink_mA != hmc48200tConfig.active.gateSink_mA) ||
           (config->tdrive_ns != hmc48200tConfig.active.tdrive_ns) ||
           (config->deadtime_ns != hmc48200tConfig.active.deadtime_ns) ||
           (config->vds_mV != hmc48200tConfig.active.vds_mV) ||
           (config->ocpDeg_us != hmc48200tConfig.active.ocpDeg_us) ||
           (config->sen_mV != hmc48200tConfig.active.sen_mV) ||
           (config->ocpMode != hmc48200tConfig.active.ocpMode) ||
           (config->retry_us != hmc48200tConfig.active.retry_us))
        {
            HAL_setMtrCMPSSDACValueHMC(motor->halMtrHandle, offsetU, offsetV,
                    offsetW, HMC48200T_getCmpssDeltaCounts());
            return(HMC_CONFIG_UNSUPPORTED_BUILD);
        }
    }
#endif
    return(HMC_CONFIG_OK);
}

bool HMC48200T_clearFaults(void)
{
#if !defined(HMC_POWER_OUTPUT_ALLOWED)
    // Diagnostic images must not contain a reachable path that wakes or
    // prepares the gate driver, even for fault acknowledgement.
    hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_PRECONDITION;
    return(false);
#else
    MOTOR_Vars_t *motor;
    uint32_t blockingActiveFaults;

    if(HMC48200T_isArmed() || (hmcMotorHandle == (MOTOR_Handle)0) ||
       (hmc48200tSafety.state != HMC_STATE_FAULT_LATCHED) ||
       (hmc48200tSafety.latchedFaults == 0UL))
    {
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_PRECONDITION;
        return(false);
    }
    if(GPIO_readPin(54U) == 0U)
    {
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_PGD;
        return(false);
    }

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    hmc48200tPowerArmAuthorized = false;
    motor->flagEnableRunAndIdentify = false;
    HAL_disablePWM(motor->halMtrHandle);

    if(((hmc48200tSafety.latchedFaults & ~HMC_RECOVERABLE_FAULTS) == 0UL) &&
       ((hmc48200tSafety.activeFaults &
         ~(HMC_PREARM_DEFERRED_FAULTS | HMC_RECOVERABLE_FAULTS)) == 0UL) &&
       ((hmc48200tSafety.activeFaults & HMC_RECOVERABLE_FAULTS) == 0UL))
    {
        hmc48200tSafety.latchedFaults = 0UL;
        hmc48200tSafety.faultCauseMask = 0UL;
        hmc48200tSafety.autoClearElapsedMs = 0U;
        hmc48200tSafety.autoClearRemainingMs = 0U;
        hmc48200tSafety.autoClearEligible = false;
        hmc48200tSafety.state = HMC_STATE_DIAGNOSTIC;
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_OK;
        hmc48200tSafety.ibusFault.valid = 0U;
        return(true);
    }

    // Acknowledge a latched fault only after a complete safe-state
    // revalidation. The ePWM OST remains asserted during DRV SPI readback and
    // static current-offset calibration.
    motor->faultMtrNow.bit.gateDriver =
            HAL_MTR_setGateDriver(motor->halMtrHandle);
    HMC48200T_setDriverVerified(
            motor->faultMtrNow.bit.gateDriver == 0U);
    if(hmc48200tSafety.driverVerified == false)
    {
        HAL_disablePWM(motor->halMtrHandle);
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_DRV_READBACK;
        return(false);
    }
    if(GPIO_readPin(MTR1_PM_nFAULT_GPIO) == 0U)
    {
        HAL_disablePWM(motor->halMtrHandle);
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_NFAULT;
        return(false);
    }

    motor->faultMtrNow.bit.currentOffset = 0U;
    motor->flagEnableOffsetCalc = true;
    runMotor1OffsetsCalculation(motor);
    hmc48200tSafety.phaseOffsetsValid = hmc48200tSafety.driverVerified &&
            HMC48200T_offsetsAreValid(motor);
    hmc48200tSafety.phaseCurrentValid =
            hmc48200tSafety.phaseOffsetsValid;
    if((hmc48200tSafety.phaseOffsetsValid == false) ||
       (motor->faultMtrNow.bit.currentOffset != 0U))
    {
        HAL_disablePWM(motor->halMtrHandle);
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_PHASE_OFFSET;
        return(false);
    }

    HMC48200T_runSelfTest();
    blockingActiveFaults = hmc48200tSafety.activeFaults;
#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    // An unverified motor profile is a RUN interlock, not a live electrical
    // fault. Preserve it in telemetry but do not prevent fault acknowledgement.
    blockingActiveFaults &= ~HMC_FAULT_MOTOR_PARAMS;
#endif
    if(blockingActiveFaults != 0UL)
    {
        HAL_disablePWM(motor->halMtrHandle);
        hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_ACTIVE;
        return(false);
    }

    hmc48200tSafety.latchedFaults = 0UL;
    hmc48200tSafety.faultCauseMask = 0UL;
    hmc48200tSafety.phaseOverCurrentMs = 0U;
    hmc48200tSafety.armLeaseMs = 0U;
    hmc48200tSafety.autoClearElapsedMs = 0U;
    hmc48200tSafety.autoClearRemainingMs = 0U;
    hmc48200tSafety.autoClearEligible = false;

    // Successful acknowledgement never leaves the gate driver energized.
    // Driver verification is intentionally invalidated by HAL_disablePWM, so
    // the next ARM request must repeat the complete preparation sequence.
    HAL_disablePWM(motor->halMtrHandle);
#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    hmc48200tSafety.activeFaults &= HMC_FAULT_MOTOR_PARAMS;
#else
    hmc48200tSafety.activeFaults = 0UL;
#endif
    hmc48200tSafety.state = HMC_STATE_DIAGNOSTIC;

    // Clear only the generic software-latched motor faults covered by the TI
    // commissioning mask. HAL_clearMtrFaultStatus is deliberately not called,
    // so CMPSS and ePWM hardware latches remain asserted while disarmed.
    motor->faultMtrNow.all &= MTR_FAULT_CLEAR;
    motor->faultMtrUse.all = motor->faultMtrNow.all & motor->faultMtrMask.all;
    hmc48200tSafety.lastFaultClearResult = HMC_FAULT_CLEAR_OK;
    hmc48200tSafety.ibusFault.valid = 0U;
    return(true);
#endif
}

void HMC48200T_applyCommissioningCommand(void)
{
#if defined(HMC_BUILD_LEVEL_2) && defined(HMC_POWER_OUTPUT_ALLOWED)
    MOTOR_Vars_t *motor;
    bool interruptsWereDisabled;

    if((hmcMotorHandle == (MOTOR_Handle)0) ||
       (hmc48200tSafety.controlOwner != HMC_CONTROL_BL2_VF))
    {
        return;
    }

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    interruptsWereDisabled = Interrupt_disableGlobal();
    motor->speedRef_Hz = (float32_t)hmc48200tSafety.bl2Frequency_mHz * 0.001f;
    motor->accelerationMax_Hzps =
            (float32_t)hmc48200tSafety.bl2Accel_mHzps * 0.001f;
    motor->accelerationStart_Hzps = motor->accelerationMax_Hzps;
    motor->VsMax_V = (float32_t)hmc48200tSafety.bl2Voltage_mV * 0.001f;
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }
#endif

#if defined(HMC_POWER_OUTPUT_ALLOWED) && \
    (defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
     defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2))
    if((hmcMotorHandle != (MOTOR_Handle)0) &&
       (hmc48200tSafety.controlOwner == HMC_CONTROL_HOST_CURRENT))
    {
        MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorHandle;
        bool commandEnabled = HMC48200T_isArmed() &&
                hmc48200tSafety.runRequested &&
                hmc48200tSafety.motorParametersVerified &&
                (hmc48200tSafety.activeFaults == 0UL) &&
                (hmc48200tSafety.latchedFaults == 0UL);
        float32_t command_A = commandEnabled ?
                ((float32_t)hmc48200tSafety.phaseCommand_mA * 0.001f) : 0.0f;
        bool interruptsWereDisabled = Interrupt_disableGlobal();

#if defined(HMC_BUILD_LEVEL_3)
        motor->Idq_set_A.value[0] = 0.0f;
        motor->Idq_set_A.value[1] = command_A;
#else
        float32_t limit_A =
                (float32_t)HMC48200T_getCurrentCommandLimit_mA() * 0.001f;
        motor->IsSet_A = command_A;
        // runMotor1Control() refreshes the speed PI from maxCurrent_A. Keep
        // that functional controller bound aligned with the selected session
        // envelope without changing the persisted motor profile.
        motor->maxCurrent_A = limit_A;
        PI_setMinMax(motor->piHandle_spd, -limit_A, limit_A);
#endif
        if(interruptsWereDisabled == false)
        {
            Interrupt_enableGlobal();
        }
    }
#endif
}

bool HMC48200T_runSelfTest(void)
{
    MOTOR_Vars_t *motor;
    uint32_t faults = 0UL;
    uint32_t blockingFaults;
    uint16_t index;
    bool interruptsWereDisabled;
    bool checkTripFlags;
    HMC48200T_IbusSample ibusSample;
    float32_t ibusCurrent_A;

    if(hmcMotorHandle == (MOTOR_Handle)0)
    {
        return(false);
    }

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    interruptsWereDisabled = Interrupt_disableGlobal();
    hmc48200tSafety.phaseOffsetsValid = hmc48200tSafety.driverVerified &&
            HMC48200T_offsetsAreValid(motor);
    hmc48200tSafety.phaseCurrentValid =
            hmc48200tSafety.phaseOffsetsValid;
    hmc48200tSafety.ibusOffset_ad = motor->adcData.IbusOffset_ad;
    hmc48200tSafety.busOffsetValid =
            (motor->adcData.IbusOffset_ad > 16.0f) &&
            (motor->adcData.IbusOffset_ad < 4079.0f);
    hmc48200tSafety.vbusRaw_V = motor->adcData.VdcBus_V;
    hmc48200tSafety.vbusCalibrated_V =
            hmc48200tSafety.vbusRaw_V * hmc48200tSafety.vbusGain +
            hmc48200tSafety.vbusOffset_V;
    hmc48200tSafety.ibus_A = motor->adcData.Ibus_A;
    ibusCurrent_A = motor->adcData.Ibus_A;
    ibusSample = motor->adcData.ibusSample;
    hmc48200tSafety.vbusAdc = ADC_readResult(MTR1_VDC_ADCRES_BASE,
                                             MTR1_VDC_ADC_SOC_NUM);
#if !defined(HMC_POWER_OUTPUT_ALLOWED)
    hmc48200tSafety.vbusAdcA3 = ADC_readResult(ADCARESULT_BASE,
                                               HMC_VDC_ADCA_SOC_NUM);
    hmc48200tSafety.vbusAdcB9 = ADC_readResult(ADCBRESULT_BASE,
                                               HMC_VDC_ADCB_SOC_NUM);
#endif
    hmc48200tSafety.ibusAdc = ibusSample.raw;
    hmc48200tSafety.phaseAdc[0] = ADC_readResult(MTR1_IU_ADCRES_BASE,
                                                 MTR1_IU_ADC_SOC_NUM);
    hmc48200tSafety.phaseAdc[1] = ADC_readResult(MTR1_IV_ADCRES_BASE,
                                                 MTR1_IV_ADC_SOC_NUM);
    hmc48200tSafety.phaseAdc[2] = ADC_readResult(MTR1_IW_ADCRES_BASE,
                                                 MTR1_IW_ADC_SOC_NUM);
    hmc48200tSafety.ntc0Adc = motor->adcData.ntc0Adc;
    hmc48200tSafety.ntc1Adc = motor->adcData.ntc1Adc;
    hmc48200tSafety.ntc0_C = HMC48200T_ntcToC(motor->adcData.ntc0Adc);
    hmc48200tSafety.ntc1_C = HMC48200T_ntcToC(motor->adcData.ntc1Adc);

    for(index = 0U; index < 3U; index++)
    {
        hmc48200tSafety.phaseCurrent_A[index] =
                hmc48200tSafety.phaseCurrentValid ?
                motor->adcData.I_A.value[index] : 0.0f;
        hmc48200tSafety.phaseOffset_ad[index] =
                motor->adcData.offset_I_ad.value[index];
    }

    checkTripFlags = HMC48200T_isArmed();
#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    checkTripFlags = checkTripFlags && hmc48200tSafety.runRequested;
#endif
    if(checkTripFlags)
    {
        HMC48200T_captureTripFlags(motor);
    }
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }

    if(GPIO_readPin(54U) == 0U) faults |= HMC_FAULT_PGD;
    if(GPIO_readPin(MTR1_PM_nFAULT_GPIO) == 0U) faults |= HMC_FAULT_DRV_NFAULT;
    if(hmc48200tSafety.driverVerified == false) faults |= HMC_FAULT_DRV_SPI;
    if(hmc48200tSafety.phaseOffsetsValid == false) faults |= HMC_FAULT_PHASE_OFFSET;
    if(HMC48200T_isArmed() &&
       ((hmc48200tSafety.tripFlags[0] |
         hmc48200tSafety.tripFlags[1] |
         hmc48200tSafety.tripFlags[2]) != 0U))
    {
        faults |= HMC_FAULT_HW_TRIP;
    }
    if(hmc48200tSafety.busOffsetValid == false) faults |= HMC_FAULT_BUS_OFFSET;
#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    if(hmc48200tSafety.motorParametersVerified == false)
        faults |= HMC_FAULT_MOTOR_PARAMS;
#endif
    if((hmc48200tSafety.vbusCalibrationVerified == false) ||
       (isfinite(hmc48200tSafety.vbusCalibrated_V) == false))
        faults |= HMC_FAULT_VBUS_CAL;
    if((isfinite(hmc48200tSafety.vbusCalibrated_V) == false) ||
       (hmc48200tSafety.vbusCalibrated_V <
        ((float32_t)hmc48200tConfig.active.vbusMin_mV * 0.001f)) ||
       (hmc48200tSafety.vbusCalibrated_V >
        ((float32_t)hmc48200tConfig.active.vbusMax_mV * 0.001f)))
        faults |= HMC_FAULT_VBUS_WINDOW;
    if(HMC48200T_isArmed() && hmc48200tSafety.phaseCurrentValid &&
       (hmc48200tSafety.currentProtectionMode ==
        HMC_CURRENT_PROTECTION_SOFTWARE))
    {
        if((fabsf(hmc48200tSafety.phaseCurrent_A[0]) * 1000.0f >
            (float32_t)hmc48200tConfig.active.phaseRun_mA) ||
           (fabsf(hmc48200tSafety.phaseCurrent_A[1]) * 1000.0f >
            (float32_t)hmc48200tConfig.active.phaseRun_mA) ||
           (fabsf(hmc48200tSafety.phaseCurrent_A[2]) * 1000.0f >
            (float32_t)hmc48200tConfig.active.phaseRun_mA))
        {
            if(hmc48200tSafety.phaseOverCurrentMs <
               hmc48200tConfig.active.phaseRun_ms)
            {
                hmc48200tSafety.phaseOverCurrentMs++;
            }
            if(hmc48200tSafety.phaseOverCurrentMs >=
               hmc48200tConfig.active.phaseRun_ms)
            {
                faults |= HMC_FAULT_PHASE_CURRENT;
            }
        }
        else
        {
            hmc48200tSafety.phaseOverCurrentMs = 0U;
        }
    }
    else if(HMC48200T_isArmed() == false)
    {
        hmc48200tSafety.phaseOverCurrentMs = 0U;
        if(hmc48200tSafety.phaseCurrentValid &&
            ((fabsf(hmc48200tSafety.phaseCurrent_A[0]) * 1000.0f >
              (float32_t)hmc48200tConfig.active.phasePrearm_mA) ||
             (fabsf(hmc48200tSafety.phaseCurrent_A[1]) * 1000.0f >
              (float32_t)hmc48200tConfig.active.phasePrearm_mA) ||
             (fabsf(hmc48200tSafety.phaseCurrent_A[2]) * 1000.0f >
              (float32_t)hmc48200tConfig.active.phasePrearm_mA)))
        {
            faults |= HMC_FAULT_PHASE_CURRENT;
        }
    }
    if(((HMC48200T_isArmed() == false) ||
        (hmc48200tSafety.currentProtectionMode ==
         HMC_CURRENT_PROTECTION_SOFTWARE)) &&
       (fabsf(hmc48200tSafety.ibus_A) * 1000.0f >
        (float32_t)hmc48200tConfig.active.ibusStop_mA))
        faults |= HMC_FAULT_BUS_CURRENT;
    if((hmc48200tSafety.ntc0Adc <= HMC_NTC_ADC_MIN) ||
       (hmc48200tSafety.ntc0Adc >= HMC_NTC_ADC_MAX) ||
       (hmc48200tSafety.ntc0_C * 100.0f >
        (float32_t)hmc48200tConfig.active.ntc0Max_cC))
        faults |= HMC_FAULT_NTC0;
    if((hmc48200tSafety.ntc1Adc <= HMC_NTC_ADC_MIN) ||
       (hmc48200tSafety.ntc1Adc >= HMC_NTC_ADC_MAX) ||
       (hmc48200tSafety.ntc1_C * 100.0f >
        (float32_t)hmc48200tConfig.active.ntc1Max_cC))
        faults |= HMC_FAULT_NTC1;

    hmc48200tSafety.activeFaults = faults;
    blockingFaults = faults;
#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    // Missing motor parameters prevent RUN, but ARM is allowed to prepare and
    // inspect the driver while every PWM output remains OST-tripped. FAST
    // Motor ID is the only powered operation that must also run before those
    // parameters exist; every normal RUN path still requires a valid profile.
    if((hmc48200tSafety.runRequested == false)
#if defined(HMC_BUILD_LEVEL_5_V2)
       || ((hmc48200tMotorStatus.idState >= HMC_MOTOR_ID_PRECHECK) &&
           (hmc48200tMotorStatus.idState <= HMC_MOTOR_ID_PASS2))
#endif
      )
    {
        blockingFaults &= ~HMC_FAULT_MOTOR_PARAMS;
    }
#endif

    if(HMC48200T_isArmed() && (blockingFaults != 0UL))
    {
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        /* Power is already disabled. Use the copy that produced this scan's
         * comparison, even if an ISR has since acquired another ADC sample. */
        if(faults & HMC_FAULT_BUS_CURRENT)
        {
            interruptsWereDisabled = Interrupt_disableGlobal();
            HMC48200T_ibusSnapshotCapture(&hmc48200tSafety.ibusFault,
                    &ibusSample, ibusCurrent_A,
                    hmc48200tConfig.active.ibusStop_mA,
                    HMC_IBUS_SOURCE_BACKGROUND);
            if(interruptsWereDisabled == false) Interrupt_enableGlobal();
        }
        return(false);
    }

    if((hmc48200tSafety.state != HMC_STATE_FAULT_LATCHED) &&
       (HMC48200T_isArmed() == false))
    {
        hmc48200tSafety.state = (faults == 0UL) ?
                HMC_STATE_READY : HMC_STATE_DIAGNOSTIC;
    }

    return(blockingFaults == 0UL);
}

static inline bool HMC48200T_finiteADC36(float32_t x)
{
    uint32_t bits;
    typedef char HMC_FloatWidth36[(sizeof(float32_t)==sizeof(uint32_t)) ? 1 : -1];
    memcpy(&bits, &x, sizeof(bits));
    return((bits & 0x7F800000UL) != 0x7F800000UL);
}


/* The software authorisation and the actual release are different operations.
 * This check runs at each sample while waiting for RUN, and inside the final
 * critical section before OST is released. A peripheral can still assert a
 * fault asynchronously. This is NOT a substitute for physical interlocks. */
static inline uint32_t pinFault386(void)
{
    uint32_t f = 0UL;
    if(!GPIO_readPin(54U)) f |= HMC_FAULT_PGD;
    if(!GPIO_readPin(MTR1_PM_nFAULT_GPIO)) f |= HMC_FAULT_DRV_NFAULT;
    if(!GPIO_readPin(MTR1_GATE_EN_GPIO)) f |= HMC_FAULT_DRV_SPI;
    if((CMPSS_getStatus(MTR1_CMPSS_V_BASE) |
        CMPSS_getStatus(MTR1_CMPSS_U_BASE)) &
       (HMC_CMPSS_FILTER_OUTPUT_MASK | CMPSS_STS_HI_LATCHFILTOUT |
        CMPSS_STS_LO_LATCHFILTOUT))
        f |= HMC_FAULT_CMPSS_ACTIVE;
    return f;
}

static uint32_t preRelease386(MOTOR_Vars_t *m)
{
    uint16_t k;
    uint32_t f=pinFault386();
    float32_t v=(m->adcData.VdcBus_V*hmc48200tSafety.vbusGain+
                 hmc48200tSafety.vbusOffset_V)*1000.0f;
    if(!hmc48200tPowerArmAuthorized || !hmc48200tSafety.armLeaseMs)
        f|=HMC_FAULT_COMM_TIMEOUT;
    if(!hmc48200tSafety.driverVerified) f|=HMC_FAULT_DRV_SPI;
    if(!hmc48200tSafety.phaseOffsetsValid || !hmc48200tSafety.phaseCurrentValid)
        f|=HMC_FAULT_PHASE_OFFSET;
    if(!hmc48200tSafety.busOffsetValid) f|=HMC_FAULT_BUS_OFFSET;
    if(!hmc48200tSafety.vbusCalibrationVerified ||
       !HMC48200T_finiteADC36(v)) f|=HMC_FAULT_VBUS_CAL;
    else if(v<=(float32_t)hmc48200tConfig.active.vbusMin_mV ||
            v>=(float32_t)hmc48200tConfig.active.vbusMax_mV) f|=HMC_FAULT_VBUS_WINDOW;
    if(!HMC48200T_finiteADC36(m->adcData.Ibus_A)) f|=HMC_FAULT_INVALID_CURRENT;
    else if(fabsf(m->adcData.Ibus_A)*1000.0f >=
            (float32_t)hmc48200tConfig.active.ibusStop_mA) f|=HMC_FAULT_BUS_CURRENT;
    if(HAL_getPwmEnableStatus(m->halMtrHandle)) f|=HMC_FAULT_HW_TRIP;
    for(k=0U;k<3U;k++){
        if(!(HAL_getMtrTripFaultForPhase(m->halMtrHandle,k)&EPWM_TZ_FLAG_OST))
            f|=HMC_FAULT_HW_TRIP;
        if(!HMC48200T_finiteADC36(m->adcData.I_A.value[k])) f|=HMC_FAULT_INVALID_CURRENT;
        // Lost PG or EN is itself a hard veto. A sleeping amplifier
        // cannot also supply evidence of phase overcurrent.
        else if(!(f & (HMC_FAULT_DRV_SPI | HMC_FAULT_PGD | HMC_FAULT_PHASE_OFFSET)) &&
                fabsf(m->adcData.I_A.value[k])*1000.0f >=
                (float32_t)hmc48200tConfig.active.phasePrearm_mA) f|=HMC_FAULT_PHASE_CURRENT;
    }
    return f;
}

#pragma FUNCTION_OPTIONS(HMC48200T_runFastProtection, "--opt_level=3 --opt_for_speed=3")
bool HMC48200T_runFastProtection(void)
{
    MOTOR_Vars_t *motor;
    uint32_t faults = 0UL;
    bool busValid36, overPhase386=false;

    if((hmcMotorHandle == (MOTOR_Handle)0) ||
       (HMC48200T_isArmed() == false))
    {
        return(false);
    }

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
#if defined(HMC_BUILD_LEVEL_5_V2)
    // FAST can publish the identified flag between the background service and
    // this ISR.  Mark the run paused before asserting OST so the 1 ms safety
    // scan treats that trip as intentional.  Keep intercepting subsequent
    // ISRs until the Motor ID service captures the completed pass.
    if((hmc48200tSafety.controlOwner == HMC_CONTROL_FAST_ID) &&
       motor->flagMotorIdentified)
    {
        hmc48200tSafety.runRequested = false;
        HMC48200T_tripPwmOnly(motor);
        return(true);
    }
#endif

#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    // Advanced builds intentionally remain OST-tripped between ARM and RUN.
    // Require all three commanded OST bits while waiting, not zero.
    if(hmc48200tSafety.runRequested == false)
    {
        faults=preRelease386(motor);
        if(!faults) return(false);
        hmc48200tSafety.activeFaults |= faults;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        if(faults & HMC_FAULT_BUS_CURRENT)
            HMC48200T_ibusSnapshotCapture(&hmc48200tSafety.ibusFault,
                    &motor->adcData.ibusSample, motor->adcData.Ibus_A,
                    hmc48200tConfig.active.ibusStop_mA, HMC_IBUS_SOURCE_FAST);
        return(true);
    }
#endif
    if(imbalance38(&balance,hmc48200tSafety.phaseCurrentValid,ppb37[0],ppb37[1],ppb37[2]))
        faults |= HMC_FAULT_INVALID_CURRENT;
#if defined(HMC_BUILD_LEVEL_5_V2)
    if(hmc48200tSafety.controlOwner==HMC_CONTROL_PROFILE_RUN &&
       frozen39(&flat39,hmc48200tRunStatus.referenceSpeed_mHz>=15000L ||
                          hmc48200tRunStatus.referenceSpeed_mHz<=-15000L,
                fabsf(motor->IdqRef_A.value[0])>=0.25f ||
                fabsf(motor->IdqRef_A.value[1])>=0.25f,ppb37))
        faults |= HMC_FAULT_INVALID_CURRENT;

#endif
    busValid36 = HMC48200T_finiteADC36(motor->adcData.Ibus_A);
    if(!busValid36 ||
       !HMC48200T_finiteADC36(motor->adcData.I_A.value[0]) ||
       !HMC48200T_finiteADC36(motor->adcData.I_A.value[1]) ||
       !HMC48200T_finiteADC36(motor->adcData.I_A.value[2]))
        faults |= HMC_FAULT_INVALID_CURRENT;
    if((hmc48200tSafety.driverVerified == false) ||
       (hmc48200tSafety.phaseCurrentValid == false))
    {
        faults |= (hmc48200tSafety.driverVerified == false) ?
                HMC_FAULT_DRV_SPI : HMC_FAULT_PHASE_OFFSET;
    }
    else if((hmc48200tSafety.currentProtectionMode ==
             HMC_CURRENT_PROTECTION_SOFTWARE) &&
            ((fabsf(motor->adcData.I_A.value[0]) * 1000.0f >
             (float32_t)hmc48200tConfig.active.phaseFast_mA) ||
            (fabsf(motor->adcData.I_A.value[1]) * 1000.0f >
             (float32_t)hmc48200tConfig.active.phaseFast_mA) ||
            (fabsf(motor->adcData.I_A.value[2]) * 1000.0f >
             (float32_t)hmc48200tConfig.active.phaseFast_mA)))
    {
        if(hmc48200tSafety.phaseFastOverCurrentSamples <
           hmc48200tConfig.active.phaseFastSamples)
        {
            hmc48200tSafety.phaseFastOverCurrentSamples++;
        }
        if(hmc48200tSafety.phaseFastOverCurrentSamples >=
           hmc48200tConfig.active.phaseFastSamples)
        {
            overPhase386=true;
        }
    }
    else
    {
        hmc48200tSafety.phaseFastOverCurrentSamples = 0U;
    }
    if(busValid36 && (hmc48200tSafety.currentProtectionMode ==
        HMC_CURRENT_PROTECTION_SOFTWARE) &&
       (fabsf(motor->adcData.Ibus_A) * 1000.0f >
        (float32_t)hmc48200tConfig.active.ibusStop_mA))
    {
        faults |= HMC_FAULT_BUS_CURRENT;
    }
    faults |= pinFault386();
    // Independent, additive raw-code veto. Keep the 5 A / three-sample
    // protection unchanged. One valid extreme conversion must not vanish
    // in that persistence window. No inferred zero shift or KCL correction.
    // Always trip on lost EN or PG. Do not present an invalid sample as
    // a third overcurrent point or a second, independently measured cause.
    if(hmc48200tSafety.phaseCurrentValid &&
       !(faults & (HMC_FAULT_DRV_SPI | HMC_FAULT_PGD)) &&
       (overPhase386 || ppb37[0]>=64 || ppb37[0]<=-64 || ppb37[1]>=64 || ppb37[1]<=-64 ||
        ppb37[2]>=64 || ppb37[2]<=-64))
        faults |= HMC_FAULT_PHASE_CURRENT;
    if(HMC48200T_captureTripFlags(motor) != 0U)
    {
        faults |= HMC_FAULT_HW_TRIP;
    }

    if(faults != 0UL)
    {
        hmc48200tSafety.activeFaults |= faults;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        /* ISR still owns this exact HAL sample; shutdown does not resample or
         * modify its IBUS conversion. Capture only after the original trip. */
        if(faults & HMC_FAULT_BUS_CURRENT)
            HMC48200T_ibusSnapshotCapture(&hmc48200tSafety.ibusFault,
                    &motor->adcData.ibusSample, motor->adcData.Ibus_A,
                    hmc48200tConfig.active.ibusStop_mA,
                    HMC_IBUS_SOURCE_FAST);
        return(true);
    }

    return(false);
}


volatile Static382 static382;
static bool held382(MOTOR_Vars_t *m)
{
    uint16_t i;
    if(hmc48200tPowerArmAuthorized || HMC48200T_isArmed() ||
       hmc48200tSafety.armLeaseMs || hmc48200tSafety.runRequested ||
       hmc48200tSafety.controlOwner!=HMC_CONTROL_SAFE ||
       m->flagRunIdentAndOnLine || m->flagEnableRunAndIdentify ||
       HAL_getPwmEnableStatus(m->halMtrHandle))
        return false;
    for(i=0U;i<3U;i++)
        if(!(HAL_getMtrTripFaultForPhase(m->halMtrHandle,i)&EPWM_TZ_FLAG_OST))
            return false;
    return true;
}
bool HMC48200T_held382(void)
{
    return hmcMotorHandle && held382((MOTOR_Vars_t *)hmcMotorHandle) &&
           GPIO_readPin(MTR1_GATE_EN_GPIO) && GPIO_readPin(MTR1_PM_nFAULT_GPIO) &&
           GPIO_readPin(54U);
}
static bool prepare382(HMC48200T_CurrentProtectionMode mode)
{
#if !defined(HMC_POWER_OUTPUT_ALLOWED)
    (void)mode;
    hmc48200tSafety.armDeniedCount++;
    return(false);
#else
    MOTOR_Vars_t *motor;


    // Manual bench build: do not silently accept old high-current Flash
    // settings, substitute ID results, or bypass software protection.
#if defined(HMC_BUILD_LEVEL_5_V2)
    // This manual candidate is *only* for the reviewed G1 protection
    // record after the existing in-RAM limits have been applied. A CRC
    // checks consistency; it does not certify a device or a measurement.
    // Refuse a mismatch BEFORE the driver wake, also on the second pass.
    if(!hmc48200tConfig.persistedValid ||
       hmc48200tConfig.source!=HMC_CONFIG_SOURCE_RAM ||
       hmc48200tConfig.generation!=1UL ||
       hmc48200tConfig.activeCrc!=0x0E8FCB70UL ||
       hmc48200tConfig.pendingCrc!=0x0E8FCB70UL ||
       HMC48200T_configCrc32(&hmc48200tConfig.active)!=0x0E8FCB70UL ||
       hmc48200tConfig.active.ocpMode!=HMC_DRV_OCP_LATCHED ||
       hmc48200tConfig.active.cmpssTrip_mA!=20000UL)
    {
        hmc48200tSafety.armDeniedCount++;
        return false;
    }
    if((mode != HMC_CURRENT_PROTECTION_SOFTWARE) ||
       !hmc48200tMotorStatus.profileLoaded ||
       (hmc48200tMotorStatus.activeProfile != 2U) ||
       (hmc48200tMotorStatus.workingProfile.quality != HMC_MOTOR_QUALITY_EXTERNAL_VERIFIED) ||
       (hmc48200tMotorStatus.workingProfile.generation != 0UL) ||
       !HMC48200T_motorProfileValidate(&hmc48200tMotorStatus.workingProfile,2U) ||
       (hmc48200tMotorStatus.workingProfile.input.polePairs != 4U) ||
       (hmc48200tMotorStatus.workingProfile.input.maxElectricalFreq_mHz < 30000UL) ||
       hmc48200tConfig.pendingDirty ||
       (hmc48200tConfig.active.latchMode != HMC_LATCH_MANUAL) ||
       (hmc48200tConfig.active.vbusMin_mV < 21000UL) ||
       (hmc48200tConfig.active.vbusMax_mV > 28000UL) ||
       (hmc48200tMotorStatus.activeProfile >= HMC48200T_MOTOR_PROFILE_COUNT) ||
       (hmc48200tMotorStatus.workingProfile.quality < HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED) ||
       (hmc48200tConfig.active.phaseFastSamples > 3U) ||
       (hmc48200tConfig.active.phaseRun_ms > 3U) ||
       (hmc48200tConfig.active.cmpssTrip_mA > 50000UL) ||
       (hmc48200tConfig.active.phasePrearm_mA > 5000UL) ||
       (hmc48200tConfig.active.phaseCommandMax_mA > 2000UL) ||
       (hmc48200tConfig.active.phaseFast_mA > 5000UL) ||
       (hmc48200tConfig.active.phaseRun_mA > 5000UL) ||
       (hmc48200tConfig.active.ibusStop_mA > 2500UL) ||
       (hmc48200tConfig.active.lease_ms > 1000U))
    {
        hmc48200tSafety.armDeniedCount++;
        return(false);
    }
#endif
    if((mode > HMC_CURRENT_PROTECTION_HARDWARE_ONLY) ||
       (hmcMotorHandle == (MOTOR_Handle)0) ||
       HMC48200T_isArmed() ||
       (hmc48200tSafety.state == HMC_STATE_FAULT_LATCHED))
    {
        hmc48200tSafety.armDeniedCount++;
        return(false);
    }

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    if(!held382(motor) || GPIO_readPin(MTR1_GATE_EN_GPIO))return false;
    HMC48200T_runSelfTest();
    if((hmc48200tSafety.activeFaults & ~HMC_PREARM_DEFERRED_FAULTS) != 0UL)
    {
        hmc48200tSafety.armDeniedCount++;
        return(false);
    }

    // Driver preparation is performed with all physical PWM outputs tripped.
    HAL_disablePWM(motor->halMtrHandle);
    motor->faultMtrNow.bit.gateDriver =
            HAL_MTR_setGateDriver(motor->halMtrHandle);
    HMC48200T_setDriverVerified(
            motor->faultMtrNow.bit.gateDriver == 0U);

    if(hmc48200tSafety.driverVerified == false)
    {
        hmc48200tSafety.activeFaults |= HMC_FAULT_DRV_SPI;
        HMC48200T_latchFault(HMC_DISARM_DRIVER_FAULT);
        return(false);
    }

    if(GPIO_readPin(MTR1_PM_nFAULT_GPIO) == 0U)
    {
        hmc48200tSafety.activeFaults |= HMC_FAULT_DRV_NFAULT;
        HMC48200T_latchFault(HMC_DISARM_DRIVER_FAULT);
        return(false);
    }

    if(!held382(motor)){
        hmc48200tSafety.activeFaults |= HMC_FAULT_HW_TRIP;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return false;
    }
    if(static382.tried==1U)static382.spi=1U;
    motor->faultMtrNow.bit.currentOffset = 0U;
    motor->flagEnableOffsetCalc = true;
    runMotor1OffsetsCalculation(motor);
    hmc48200tSafety.phaseOffsetsValid = HMC48200T_offsetsAreValid(motor);

    if((hmc48200tSafety.phaseOffsetsValid == false) ||
       (motor->faultMtrNow.bit.currentOffset != 0U))
    {
        hmc48200tSafety.activeFaults |= HMC_FAULT_PHASE_OFFSET;
        HMC48200T_latchFault(HMC_DISARM_SELF_TEST);
        return(false);
    }

    HMC48200T_runSelfTest();
    if((hmc48200tSafety.activeFaults & ~HMC_FAULT_MOTOR_PARAMS) != 0UL)
    {
        HMC48200T_latchFault(HMC_DISARM_SELF_TEST);
        return(false);
    }

    memset(&flat39,0,sizeof flat39);
    balance.n=balance.bad=0U;
    balance.sum=0L;
    hmc48200tSafety.protectionSnapshotValid = false;
    hmc48200tSafety.protectionFastOverCurrentSamples = 0U;
    hmc48200tSafety.protectionPhaseCurrent_mA[0] = 0L;
    hmc48200tSafety.protectionPhaseCurrent_mA[1] = 0L;
    hmc48200tSafety.protectionPhaseCurrent_mA[2] = 0L;
    if(HMC48200T_prepareCmpssForArm(motor) != 0U)
    {
        HMC48200T_captureProtectionSnapshot(motor);
        hmc48200tSafety.activeFaults |= HMC_FAULT_CMPSS_ACTIVE;
        HMC48200T_latchFault(HMC_DISARM_SELF_TEST);
        return(false);
    }


    return true;
#endif
}

// This entry cannot grant run permission. Never send a response before shutdown.
// No retries, no clear, no automatic re-arm; result is archived only until next ARM.
bool HMC48200T_staticCheck382(void)
{
    MOTOR_Vars_t *m=(MOTOR_Vars_t *)hmcMotorHandle;
    bool passed;
    if(!m || static382.tried || hmc48200tSafety.latchedFaults ||
       (hmc48200tSafety.state!=HMC_STATE_DIAGNOSTIC &&
        hmc48200tSafety.state!=HMC_STATE_READY) ||
       GPIO_readPin(MTR1_GATE_EN_GPIO) || !held382(m)) return false;
    static382.tried=1U;
    passed=prepare382(HMC_CURRENT_PROTECTION_SOFTWARE) &&
           held382(m) && static382.spi && static382.postN==256U &&
           hmc48200tSafety.phaseCurrentValid && !hmc48200tSafety.activeFaults &&
           GPIO_readPin(54U) && GPIO_readPin(MTR1_PM_nFAULT_GPIO) &&
           GPIO_readPin(MTR1_GATE_EN_GPIO);
    HAL_disablePWM(m->halMtrHandle);
    if(GPIO_readPin(MTR1_GATE_EN_GPIO) || !held382(m)){
        hmc48200tSafety.activeFaults |= HMC_FAULT_HW_TRIP;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return false;
    }
    HMC48200T_runSelfTest();
    static382.ok=passed && !(hmc48200tSafety.activeFaults &
             ~(HMC_FAULT_DRV_SPI|HMC_FAULT_PHASE_OFFSET)) ? 1U:0U;
    passed=static382.ok!=0U;
    return passed;
}

bool HMC48200T_requestArm(HMC48200T_CurrentProtectionMode mode)
{
#if !defined(HMC_POWER_OUTPUT_ALLOWED)
    (void)mode;
    return false;
#else
    MOTOR_Vars_t *motor=(MOTOR_Vars_t *)hmcMotorHandle;
    bool interruptsWereDisabled;
    if(!motor || HMC48200T_isArmed())return false;
    // A static report is required once per boot. It cannot grant a lease.
    // Preserve the snapshot after success and repeat full checks on each ARM.
    if((static382.tried!=1U && static382.tried!=2U) ||
       static382.ok!=1U || static382.spi!=1U || static382.postN!=256U)
        return false;
    static382.tried=2U;
    if(!prepare382(mode)){
        static382.ok=0U;
        return false;
    }
    if(!HMC48200T_held382()){
        static382.ok=0U;
        hmc48200tSafety.activeFaults |= HMC_FAULT_HW_TRIP;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return false;
    }
    // Make the software armed state and physical PWM release indivisible from
    // the control ISR's point of view.
    interruptsWereDisabled = Interrupt_disableGlobal();
    if((GPIO_readPin(54U) == 0U) ||
       (GPIO_readPin(MTR1_PM_nFAULT_GPIO) == 0U))
    {
        if(interruptsWereDisabled == false)
        {
            Interrupt_enableGlobal();
        }
        hmc48200tSafety.activeFaults |=
                (GPIO_readPin(54U) == 0U) ? HMC_FAULT_PGD : 0UL;
        hmc48200tSafety.activeFaults |=
                (GPIO_readPin(MTR1_PM_nFAULT_GPIO) == 0U) ?
                HMC_FAULT_DRV_NFAULT : 0UL;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return(false);
    }
    hmc48200tSafety.bl2Frequency_mHz = 0L;
    hmc48200tSafety.bl2Voltage_mV = 0L;
    motor->speedRef_Hz = 0.0f;
    motor->VsMax_V = 0.0f;
    hmc48200tSafety.currentProtectionMode = mode;
    hmc48200tPowerArmAuthorized = true;
    hmc48200tSafety.phaseOverCurrentMs = 0U;
    hmc48200tSafety.phaseFastOverCurrentSamples = 0U;
    hmc48200tSafety.armLeaseMs = hmc48200tConfig.active.lease_ms;
    hmc48200tSafety.tripFlags[0] = 0U;
    hmc48200tSafety.tripFlags[1] = 0U;
    hmc48200tSafety.tripFlags[2] = 0U;
#if defined(HMC_BUILD_LEVEL_5_V2) || defined(HMC_BUILD_LEVEL_5)
    hmc48200tSafety.state = HMC_STATE_ARMED_BL5;
#elif defined(HMC_BUILD_LEVEL_4)
    hmc48200tSafety.state = HMC_STATE_ARMED_BL4;
#elif defined(HMC_BUILD_LEVEL_3)
    hmc48200tSafety.state = HMC_STATE_ARMED_BL3;
#elif defined(HMC_BUILD_LEVEL_2)
    hmc48200tSafety.state = HMC_STATE_ARMED_BL2;
    hmc48200tSafety.controlOwner = HMC_CONTROL_BL2_VF;
#else
    hmc48200tSafety.state = HMC_STATE_ARMED_BL1;
#endif
    hmc48200tSafety.armTraceStage = 1U;
    hmc48200tSafety.armGateBeforeEnable =
            (uint16_t)GPIO_readPin(MTR1_GATE_EN_GPIO);
#if defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
    defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2)
    hmc48200tSafety.runRequested = false;
    hmc48200tSafety.phaseCommand_mA = 0L;
    motor->flagEnableRunAndIdentify = false;
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }
    return(true);
#else
    HAL_enablePWM(motor->halMtrHandle);
    hmc48200tSafety.armGateAfterEnable =
            (uint16_t)GPIO_readPin(MTR1_GATE_EN_GPIO);
    hmc48200tSafety.armAuthAfterEnable =
            hmc48200tPowerArmAuthorized ? 1U : 0U;
    hmc48200tSafety.armTripAfterEnable[0] =
            HAL_getMtrTripFaultForPhase(motor->halMtrHandle, 0U);
    hmc48200tSafety.armTripAfterEnable[1] =
            HAL_getMtrTripFaultForPhase(motor->halMtrHandle, 1U);
    hmc48200tSafety.armTripAfterEnable[2] =
            HAL_getMtrTripFaultForPhase(motor->halMtrHandle, 2U);
    hmc48200tSafety.armTraceStage = 2U;
    DEVICE_DELAY_US(5.0f);
    hmc48200tSafety.armGateAfterDelay =
            (uint16_t)GPIO_readPin(MTR1_GATE_EN_GPIO);
    hmc48200tSafety.armAuthAfterDelay =
            hmc48200tPowerArmAuthorized ? 1U : 0U;
    hmc48200tSafety.armTraceStage = 3U;

    if(HMC48200T_captureTripFlags(motor) != 0U)
    {
        HMC48200T_captureProtectionSnapshot(motor);
        if(interruptsWereDisabled == false)
        {
            Interrupt_enableGlobal();
        }
        hmc48200tSafety.activeFaults |= HMC_FAULT_HW_TRIP;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return(false);
    }

    motor->flagEnableRunAndIdentify = true;
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }
    return(true);
#endif
#endif
}

bool HMC48200T_requestRun(void)
{
#if defined(HMC_POWER_OUTPUT_ALLOWED) && \
    (defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
     defined(HMC_BUILD_LEVEL_5) || defined(HMC_BUILD_LEVEL_5_V2))
    MOTOR_Vars_t *motor;
    HMC48200T_ControlOwner requestedOwner;
    bool interruptsWereDisabled;

    if((hmcMotorHandle == (MOTOR_Handle)0) ||
       !HMC48200T_isArmed() || hmc48200tSafety.runRequested ||
       !hmc48200tSafety.motorParametersVerified ||
       !hmc48200tSafety.driverVerified ||
       (hmc48200tSafety.activeFaults != 0UL) ||
       (hmc48200tSafety.latchedFaults != 0UL))
    {
        return(false);
    }
#if defined(HMC_BUILD_LEVEL_5_V2)
    if(!hmc48200tMotorStatus.profileLoaded ||
       (hmc48200tMotorStatus.workingProfile.schema !=
        HMC48200T_MOTOR_SCHEMA_VERSION))
        return(false);
    requestedOwner = HMC_CONTROL_PROFILE_RUN;
#else
    requestedOwner = HMC_CONTROL_HOST_CURRENT;
#endif

    if(!HMC48200T_acquireControl(requestedOwner)) return(false);
#if defined(HMC_BUILD_LEVEL_5_V2)
    hmc48200tHfiStatus.enabled =
            (hmc48200tRunStatus.selectedStrategy ==
             HMC_RUN_STRATEGY_HFI_ESMO);
#endif

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
#if defined(HMC_BUILD_LEVEL_5_V2)
    if(HAL_getPwmEnableStatus(motor->halMtrHandle))
    {
        HMC48200T_releaseControl(requestedOwner);
        return(false);
    }
    motor->flagEnableMotorIdentify = false;
    motor->flagMotorIdentified = true;
    motor->estimatorMode = ESTIMATOR_MODE_ESMO;
    motor->flagEnableRunAndIdentify = true;
    restartMotorControl(motor);
    if(!motor->flagRunIdentAndOnLine)
    {
        motor->flagEnableRunAndIdentify = false;
        HMC48200T_releaseControl(requestedOwner);
        return(false);
    }
#endif
    interruptsWereDisabled = Interrupt_disableGlobal();
    {
        uint32_t veto=preRelease386(motor);
        if(!HMC48200T_isArmed() || hmc48200tSafety.runRequested ||
           hmc48200tSafety.controlOwner!=requestedOwner ||
           hmc48200tSafety.currentProtectionMode!=HMC_CURRENT_PROTECTION_SOFTWARE ||
           hmc48200tSafety.latchedFaults || hmc48200tSafety.activeFaults ||
           !hmc48200tSafety.motorParametersVerified ||
           !hmc48200tRunStatus.active || !static382.ok || static382.tried!=2U)
            veto|=HMC_FAULT_HW_TRIP;
        if(veto){
            hmc48200tSafety.activeFaults |= veto;
            HMC48200T_latchFault(HMC_DISARM_PROTECTION);
            if(!interruptsWereDisabled)Interrupt_enableGlobal();
            return false;
        }
    }
    hmc48200tSafety.runRequested = true;
    // Apply a zero or previously requested current command and its controller
    // envelope before releasing the one-shot trip. The 1 ms service keeps it
    // synchronized while RUN owns the power stage.
    HMC48200T_applyCommissioningCommand();
    motor->flagEnableRunAndIdentify = true;
    hmc48200tRelease386 = true;
    HAL_enablePWM(motor->halMtrHandle);
    hmc48200tRelease386 = false;
    {
        uint32_t veto=pinFault386();
        if(!HAL_getPwmEnableStatus(motor->halMtrHandle) ||
           HMC48200T_captureTripFlags(motor)) veto|=HMC_FAULT_HW_TRIP;
        if(veto){
            hmc48200tSafety.activeFaults |= veto;
            HMC48200T_latchFault(HMC_DISARM_PROTECTION);
            if(!interruptsWereDisabled)Interrupt_enableGlobal();
            return false;
        }
    }
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }
    return(true);
#else
    return(false);
#endif
}

bool HMC48200T_requestIdentificationRun(void)
{
#if defined(HMC_BUILD_LEVEL_5_V2) && defined(HMC_POWER_OUTPUT_ALLOWED)
    MOTOR_Vars_t *motor;
    bool interruptsWereDisabled;
    uint32_t blockingFaults = hmc48200tSafety.activeFaults &
            ~HMC_FAULT_MOTOR_PARAMS;
    if((hmcMotorHandle == (MOTOR_Handle)0) || !HMC48200T_isArmed() ||
       (hmc48200tSafety.currentProtectionMode !=
        HMC_CURRENT_PROTECTION_SOFTWARE) ||
       hmc48200tSafety.runRequested || !hmc48200tSafety.driverVerified ||
       (blockingFaults != 0UL) ||
       (hmc48200tSafety.latchedFaults != 0UL)) return(false);
    if(!HMC48200T_acquireControl(HMC_CONTROL_FAST_ID)) return(false);
    motor = (MOTOR_Vars_t *)hmcMotorHandle;

    // The generic UMCL background path enables FAST only when it observes a
    // disabled PWM. HMC releases PWM inside this safety transaction, so first
    // perform the same restart preparation while OST is still asserted. This
    // prevents HAL_getPwmEnableStatus() from causing EST_enable() to be
    // skipped after the physical outputs have already been released.
    if(HAL_getPwmEnableStatus(motor->halMtrHandle))
    {
        HMC48200T_releaseControl(HMC_CONTROL_FAST_ID);
        return(false);
    }
    motor->flagEnableRunAndIdentify = true;
    restartMotorControl(motor);

    // BL5v2 intentionally compiles both FAST and eSMO. The generic UMCL
    // restart path selects eSMO when both are present, but FAST Motor ID must
    // close its current loop with the FAST identification angle. Restore that
    // ownership while PWM remains OST-tripped and before enabling EST.
    motor->estimatorMode = ESTIMATOR_MODE_FAST;

    if(motor->flagRunIdentAndOnLine == false)
    {
        motor->flagEnableRunAndIdentify = false;
        HMC48200T_releaseControl(HMC_CONTROL_FAST_ID);
        return(false);
    }
    PI_setMinMax(motor->piHandle_spd,
            -0.001f * (float32_t)
             hmc48200tMotorStatus.pendingConfig.speedPiMaxCurrent_mA,
             0.001f * (float32_t)
             hmc48200tMotorStatus.pendingConfig.speedPiMaxCurrent_mA);

    interruptsWereDisabled = Interrupt_disableGlobal();
    hmc48200tSafety.runRequested = true;
    motor->flagEnableRunAndIdentify = true;
    EST_enable(motor->estHandle);
    EST_enableTraj(motor->estHandle);
    HAL_enablePWM(motor->halMtrHandle);
    if(HMC48200T_captureTripFlags(motor) != 0U)
    {
        if(interruptsWereDisabled == false) Interrupt_enableGlobal();
        hmc48200tSafety.activeFaults |= HMC_FAULT_HW_TRIP;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return(false);
    }
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(true);
#else
    return(false);
#endif
}

bool HMC48200T_requestHfiQualificationRun(void)
{
#if defined(HMC_BUILD_LEVEL_5_V2) && defined(HMC_POWER_OUTPUT_ALLOWED)
    MOTOR_Vars_t *motor;
    float32_t vbus_V;
    bool interruptsWereDisabled;
    if((hmcMotorHandle == (MOTOR_Handle)0) || !HMC48200T_isArmed() ||
       (hmc48200tSafety.currentProtectionMode !=
        HMC_CURRENT_PROTECTION_SOFTWARE) ||
       hmc48200tSafety.runRequested || !hmc48200tSafety.driverVerified ||
       (hmc48200tSafety.activeFaults != 0UL) ||
       (hmc48200tSafety.latchedFaults != 0UL)) return(false);
    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    vbus_V = motor->adcData.VdcBus_V;
    if(!isfinite(vbus_V) || (vbus_V <= 0.1f))
        return(false);
    if(!HMC48200T_acquireControl(HMC_CONTROL_HFI_QUALIFY)) return(false);
    interruptsWereDisabled = Interrupt_disableGlobal();
    HMC48200T_resetCurrentControl(motor);
    hmc48200tSafety.runRequested = true;
    motor->flagEnableRunAndIdentify = false;
    motor->flagRunIdentAndOnLine = false;
    motor->enableCurrentCtrl = false;
    motor->enableSpeedCtrl = false;
    // The HFI generator is independently saturated to the same 4 V ceiling.
    motor->VsMax_V = 4.0f;
    motor->Vdq_out_V.value[0] = 0.0f;
    motor->Vdq_out_V.value[1] = 0.0f;
    HAL_enablePWM(motor->halMtrHandle);
    if(HMC48200T_captureTripFlags(motor) != 0U)
    {
        if(interruptsWereDisabled == false) Interrupt_enableGlobal();
        hmc48200tSafety.activeFaults |= HMC_FAULT_HW_TRIP;
        HMC48200T_latchFault(HMC_DISARM_PROTECTION);
        return(false);
    }
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(true);
#else
    return(false);
#endif
}

bool HMC48200T_pauseIdentificationPass(void)
{
#if defined(HMC_BUILD_LEVEL_5_V2) && defined(HMC_POWER_OUTPUT_ALLOWED)
    MOTOR_Vars_t *motor;
    bool interruptsWereDisabled;

    if((hmcMotorHandle == (MOTOR_Handle)0) ||
       !HMC48200T_isArmed() || !hmc48200tSafety.driverVerified ||
       (HMC48200T_getControlOwner() != HMC_CONTROL_FAST_ID))
    {
        return(false);
    }

    motor = (MOTOR_Vars_t *)hmcMotorHandle;
    interruptsWereDisabled = Interrupt_disableGlobal();
    HMC48200T_tripPwmOnly(motor);
    hmc48200tSafety.runRequested = false;
    motor->flagEnableRunAndIdentify = false;
    EST_disable(motor->estHandle);
    EST_disableTraj(motor->estHandle);
    HMC48200T_resetCurrentControl(motor);
    motor->Vdq_out_V.value[0] = 0.0f;
    motor->Vdq_out_V.value[1] = 0.0f;
    motor->pwmData.Vabc_pu.value[0] = 0.0f;
    motor->pwmData.Vabc_pu.value[1] = 0.0f;
    motor->pwmData.Vabc_pu.value[2] = 0.0f;
    HAL_writePWMData(motor->halMtrHandle, &motor->pwmData);
    if(interruptsWereDisabled == false)
    {
        Interrupt_enableGlobal();
    }

    return(hmc48200tSafety.driverVerified &&
           (GPIO_readPin(MTR1_GATE_EN_GPIO) != 0U) &&
           (GPIO_readPin(MTR1_PM_nFAULT_GPIO) != 0U));
#else
    return(false);
#endif
}

void HMC48200T_endIdentificationPass(void)
{
#if defined(HMC_BUILD_LEVEL_5_V2)
    hmc48200tSafety.runRequested = false;
    HMC48200T_releaseControl(HMC_CONTROL_FAST_ID);
    if(hmcMotorHandle != (MOTOR_Handle)0)
    {
        MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorHandle;
        motor->flagEnableRunAndIdentify = false;
        HAL_disablePWM(motor->halMtrHandle);
    }
#endif
}

void HMC48200T_stop(void)
{
    hmc48200tSafety.runRequested = false;
    hmc48200tSafety.phaseCommand_mA = 0L;
    HMC48200T_disarm(HMC_DISARM_EXPLICIT);
}

void HMC48200T_disarm(HMC48200T_DisarmReason reason)
{
    bool interruptsWereDisabled = Interrupt_disableGlobal();
#if defined(HMC_BUILD_LEVEL_5_V2)
    HMC48200T_runAbort();
    HMC48200T_hfiAbort();
#endif
    hmc48200tPowerArmAuthorized = false;
    hmc48200tSafety.currentProtectionMode =
            HMC_CURRENT_PROTECTION_SOFTWARE;
    hmc48200tSafety.bl2Frequency_mHz = 0L;
    hmc48200tSafety.bl2Voltage_mV = 0L;
    hmc48200tSafety.controlOwner = HMC_CONTROL_SAFE;
    if(hmcMotorHandle != (MOTOR_Handle)0)
    {
        MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorHandle;
        HMC48200T_resetCurrentControl(motor);
        motor->flagEnableRunAndIdentify = false;
        motor->flagRunIdentAndOnLine = false;
        HAL_disablePWM(motor->halMtrHandle);
#if defined(HMC_BUILD_LEVEL_5_V2)
        EST_disable(motor->estHandle);
        EST_disableTraj(motor->estHandle);
#endif
        motor->enableSpeedCtrl = false;
        motor->enableCurrentCtrl = false;
        motor->Vdq_out_V.value[0] = 0.0f;
        motor->Vdq_out_V.value[1] = 0.0f;
        motor->pwmData.Vabc_pu.value[0] = 0.0f;
        motor->pwmData.Vabc_pu.value[1] = 0.0f;
        motor->pwmData.Vabc_pu.value[2] = 0.0f;
        HAL_writePWMData(motor->halMtrHandle, &motor->pwmData);
    }
    hmc48200tSafety.armLeaseMs = 0U;
    hmc48200tSafety.phaseOverCurrentMs = 0U;
    if(hmc48200tSafety.state != HMC_STATE_FAULT_LATCHED)
    {
        hmc48200tSafety.lastDisarmReason = reason;
        hmc48200tSafety.state = HMC_STATE_SAFE_OFF;
    }
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
}

void HMC48200T_tick1ms(void)
{
    uint32_t blockingLiveFaults;

    hmc48200tSafety.telemetrySequence++;
    HMC48200T_applyCommissioningCommand();

    if(HMC48200T_isArmed())
    {
        if(hmc48200tSafety.armLeaseMs > 0U)
            hmc48200tSafety.armLeaseMs--;
        if(!hmc48200tSafety.armLeaseMs)
        {
            HMC48200T_latchFault(HMC_DISARM_COMM_TIMEOUT);
        }
    }

    if((hmc48200tSafety.state == HMC_STATE_FAULT_LATCHED) &&
       (hmc48200tConfig.active.latchMode == HMC_LATCH_AUTO_RECOVERABLE) &&
       (hmc48200tSafety.latchedFaults != 0UL) &&
       ((hmc48200tSafety.latchedFaults & ~HMC_RECOVERABLE_FAULTS) == 0UL))
    {
        blockingLiveFaults = hmc48200tSafety.activeFaults &
                ~(HMC_PREARM_DEFERRED_FAULTS | HMC_RECOVERABLE_FAULTS);
        hmc48200tSafety.autoClearEligible =
                (blockingLiveFaults == 0UL) &&
                ((hmc48200tSafety.activeFaults & HMC_RECOVERABLE_FAULTS) == 0UL);
        if(hmc48200tSafety.autoClearEligible)
        {
            if(hmc48200tSafety.autoClearElapsedMs <
               hmc48200tConfig.active.autoClearDwell_ms)
                hmc48200tSafety.autoClearElapsedMs++;
            hmc48200tSafety.autoClearRemainingMs =
                    hmc48200tConfig.active.autoClearDwell_ms -
                    hmc48200tSafety.autoClearElapsedMs;
            if(hmc48200tSafety.autoClearElapsedMs >=
               hmc48200tConfig.active.autoClearDwell_ms)
            {
                hmc48200tSafety.latchedFaults = 0UL;
                hmc48200tSafety.faultCauseMask = 0UL;
                hmc48200tSafety.autoClearElapsedMs = 0U;
                hmc48200tSafety.autoClearRemainingMs = 0U;
                hmc48200tSafety.autoClearEligible = false;
                hmc48200tSafety.lastDisarmReason = HMC_DISARM_EXPLICIT;
                hmc48200tSafety.state = HMC_STATE_DIAGNOSTIC;
            }
        }
        else
        {
            hmc48200tSafety.autoClearElapsedMs = 0U;
            hmc48200tSafety.autoClearRemainingMs =
                    hmc48200tConfig.active.autoClearDwell_ms;
        }
    }
    else
    {
        hmc48200tSafety.autoClearEligible = false;
        hmc48200tSafety.autoClearElapsedMs = 0U;
        hmc48200tSafety.autoClearRemainingMs = 0U;
    }
}

void HMC48200T_refreshCommLease(void)
{
    bool irq = Interrupt_disableGlobal();
    if(HMC48200T_isArmed() && hmc48200tSafety.armLeaseMs &&
       hmc48200tSafety.runRequested && hmc48200tRunStatus.active &&
       !hmc48200tSafety.latchedFaults && hmc48200tPowerArmAuthorized)
        hmc48200tSafety.armLeaseMs = hmc48200tConfig.active.lease_ms;
    if(!irq)Interrupt_enableGlobal();
}

bool HMC48200T_isArmed(void)
{
    return((hmc48200tSafety.state == HMC_STATE_ARMED_BL1) ||
           (hmc48200tSafety.state == HMC_STATE_ARMED_BL2) ||
           (hmc48200tSafety.state == HMC_STATE_ARMED_BL3) ||
           (hmc48200tSafety.state == HMC_STATE_ARMED_BL4) ||
           (hmc48200tSafety.state == HMC_STATE_ARMED_BL5));
}

bool HMC48200T_getGateEnableLive(void)
{
    return(GPIO_readPin(MTR1_GATE_EN_GPIO) != 0U);
}

bool HMC48200T_getPwmEnabledLive(void)
{
    if(hmcMotorHandle != (MOTOR_Handle)0)
    {
        const MOTOR_Vars_t *motor = (const MOTOR_Vars_t *)hmcMotorHandle;
        const HAL_MTR_Obj *hal = (const HAL_MTR_Obj *)motor->halMtrHandle;
        return(hal->flagEnablePWM);
    }

    return(false);
}

uint16_t HMC48200T_getTripFlagLive(uint16_t phase)
{
    if(hmcMotorHandle != (MOTOR_Handle)0)
    {
        const MOTOR_Vars_t *motor = (const MOTOR_Vars_t *)hmcMotorHandle;
        return(HAL_getMtrTripFaultForPhase(motor->halMtrHandle, phase));
    }

    return(0U);
}

HMC48200T_ControlOwner HMC48200T_getControlOwner(void)
{
    return(hmc48200tSafety.controlOwner);
}

bool HMC48200T_acquireControl(HMC48200T_ControlOwner owner)
{
    bool acquired = false;
    bool interruptsWereDisabled;

    if(owner == HMC_CONTROL_SAFE) return(false);
    interruptsWereDisabled = Interrupt_disableGlobal();
    if((hmc48200tSafety.controlOwner == HMC_CONTROL_SAFE) ||
       (hmc48200tSafety.controlOwner == owner))
    {
        hmc48200tSafety.controlOwner = owner;
        acquired = true;
    }
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(acquired);
}

void HMC48200T_releaseControl(HMC48200T_ControlOwner owner)
{
    bool interruptsWereDisabled = Interrupt_disableGlobal();
    if(hmc48200tSafety.controlOwner == owner)
    {
        hmc48200tSafety.controlOwner = HMC_CONTROL_SAFE;
    }
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
}

#if defined(HMC_BUILD_LEVEL_5_V2)
const char *HMC48200T_controlOwnerName(HMC48200T_ControlOwner owner)
{
    switch(owner)
    {
        case HMC_CONTROL_BL2_VF: return("bl2_vf");
        case HMC_CONTROL_HOST_CURRENT: return("host_current");
        case HMC_CONTROL_FAST_ID: return("fast_id");
        case HMC_CONTROL_HFI_QUALIFY: return("hfi_qualify");
        case HMC_CONTROL_PROFILE_RUN: return("profile_run");
        default: return("safe");
    }
}
#endif
