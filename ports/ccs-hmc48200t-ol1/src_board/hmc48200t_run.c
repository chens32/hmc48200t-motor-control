#include "startup37.h"
static Cross37 checkState37;
#include "hmc48200t_run.h"

#include <stdint.h>
#include <math.h>
#include <string.h>

#include "hmc48200t_config.h"
#include "hmc48200t_hfi.h"
#include "hmc48200t_motor.h"
#include "hmc48200t_safety.h"
#include "user_mtr1.h"

#if defined(HMC_BUILD_LEVEL_5_V2)

#define HMC_RUN_PI                         (3.14159265358979323846f)
#define HMC_RUN_TWO_PI                     (6.28318530717958647692f)
#define HMC_RUN_ISR_HZ                     (20000.0f)
#define HMC_RUN_CURRENT_DESIGN_MAX_mA      (200000UL)
#define HMC_RUN_OBSERVER_LOSS_DWELL_MS     (100U)
#define HMC_RUN_NO_ROTATION_GRACE_MS       (2000U)
#define HMC_RUN_NO_ROTATION_DWELL_MS       (500U)
#define HMC_RUN_STOP_TIMEOUT_MIN_MS        (5000U)
#define HMC_RUN_STOP_TIMEOUT_MAX_MS        (30000U)
#define HMC_RUN_STOP_MARGIN_MS             (2000U)
#define HMC_RUN_STOP_ZERO_DWELL_MS         (500U)
#define HMC_RUN_STOP_BEMF_MAX_mV           (50L)
#define HMC_RUN_FLYING_SEEK_MS             (500U)
#define HMC_RUN_HFI_POLARITY_TIMEOUT_MS    (500U)

typedef struct
{
    MOTOR_Handle motorHandle;
    uint32_t stateElapsed_ms;
    uint16_t olElapsed_ms;       // Whole shot incl. alignment. Never reset by a frequency update.
    uint32_t olTicks;            // ISR backstop, independent of the foreground counter.
    uint16_t lastQualifyTick; // service-owned, reset at each new run
    uint16_t observerInvalid_ms;
    uint16_t noRotation_ms;
    uint16_t stopElapsed_ms;
    uint16_t stopTimeout_ms;
    uint16_t stopZeroDwell_ms;
    uint32_t startupElapsed_ms;
    bool flyingSeek;
    bool hfiPolarityPending;
    bool esmoPolarityResolved;
    bool failureRecordedThisRun;
    float32_t flyingAngle_rad;
    float32_t flyingSpeed_Hz;
    float32_t openLoopAngle_rad;
    float32_t esmoPolarityOffset_rad;
    float32_t torqueReference_A;
    float32_t regenScale;
} HMC48200T_RunRuntime;

#pragma DATA_SECTION(hmc48200tRunActive, "user_data");
HMC48200T_RunConfig hmc48200tRunActive;
#pragma DATA_SECTION(hmc48200tRunPending, "user_data");
HMC48200T_RunConfig hmc48200tRunPending;
#pragma DATA_SECTION(hmc48200tRunPendingDirty, "user_data");
volatile bool hmc48200tRunPendingDirty;
#pragma DATA_SECTION(hmc48200tRunCommand, "user_data");
HMC48200T_RunCommand hmc48200tRunCommand;
#pragma DATA_SECTION(hmc48200tRunStatus, "user_data");
volatile HMC48200T_RunStatus hmc48200tRunStatus;

#pragma DATA_SECTION(hmcRunRuntime, "user_data");
static HMC48200T_RunRuntime hmcRunRuntime;

// Keep only the 20 kHz path in the existing RAM-loaded section. State,
// configuration, protocol, and 1 ms service code remain in Flash.
#pragma CODE_SECTION(HMC48200T_runAngleISR, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_runApplyReferencesISR, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_runLimitVoltageISR, ".TI.ramfunc");
#pragma FUNCTION_OPTIONS(HMC48200T_runWrap, "--opt_level=3 --opt_for_speed=0")
static float32_t HMC48200T_runWrap(float32_t angle)
{
    // Never loop indefinitely in a 20 kHz ISR, even on a corrupt estimator.
    // Supported inputs are a wrapped angle, a directional offset, and 0/pi.
    uint16_t i;
    if(!(fabsf(angle) <= 4.0f * HMC_RUN_PI)) return(NAN);
    for(i = 0U; i < 2U; i++)
    {
        if(angle > HMC_RUN_PI) angle -= HMC_RUN_TWO_PI;
        else if(angle < -HMC_RUN_PI) angle += HMC_RUN_TWO_PI;
        else break;
    }
    return(angle);
}

static int32_t HMC48200T_runSign(int32_t value)
{
    return((value < 0L) ? -1L : 1L);
}

static int32_t HMC48200T_runAbs32(int32_t value)
{
    if(value == INT32_MIN) return(INT32_MAX);
    return((value < 0L) ? -value : value);
}

static int32_t HMC48200T_runRamp(int32_t value, int32_t target,
                                 uint32_t ratePerSecond)
{
    int32_t step = (int32_t)(ratePerSecond / 1000UL);
    if(step < 1L) step = 1L;
    if(value < target)
    {
        value += step;
        if(value > target) value = target;
    }
    else if(value > target)
    {
        value -= step;
        if(value < target) value = target;
    }
    return(value);
}

static uint32_t HMC48200T_runCurrentEnvelope_mA(void)
{
    uint32_t limit = HMC48200T_getCurrentCommandLimit_mA();
    if(limit > HMC_RUN_CURRENT_DESIGN_MAX_mA)
        limit = HMC_RUN_CURRENT_DESIGN_MAX_mA;
    return(limit);
}

static bool HMC48200T_runCurrentsFitEnvelope(
        const HMC48200T_RunConfig *config,
        const HMC48200T_RunCommand *command)
{
    uint32_t limit = HMC48200T_runCurrentEnvelope_mA();
    uint32_t torque = (uint32_t)HMC48200T_runAbs32(command->targetTorque_mA);
    return((config->alignCurrent_mA <= limit) &&
           (config->startupId_mA <= limit) &&
           (config->startupIq_mA <= limit) &&
           (config->recoveryCurrent_mA <= limit) &&
           (command->torqueLimit_mA <= limit) && (torque <= limit));
}

static void HMC48200T_runSeedObserver(MOTOR_Vars_t *motor,
                                      float32_t angle_rad,
                                      float32_t speed_Hz)
{
    ESMO_Handle esmo;
    SPDFR_Obj *speedObserver;
    bool interruptsWereDisabled;

    if((motor == (MOTOR_Vars_t *)0) || !isfinite(angle_rad) ||
       !isfinite(speed_Hz)) return;

    esmo = motor->esmoHandle;
    speedObserver = (SPDFR_Obj *)motor->spdfrHandle;
    interruptsWereDisabled = Interrupt_disableGlobal();
    ESMO_resetPLL(esmo);
    ESMO_setAnglePu(esmo, angle_rad);
    ESMO_setPLLSpeedPu(esmo, speed_Hz);
    speedObserver->theta = angle_rad * MATH_ONE_OVER_TWO_PI;
    speedObserver->thetaPrev = speedObserver->theta;
    speedObserver->speed_Hz = speed_Hz;
    speedObserver->speed_pu = (fabsf(speedObserver->scaleFreq) > 1.0e-12f) ?
            (speed_Hz / speedObserver->scaleFreq) : 0.0f;
    motor->anglePLL_rad = angle_rad;
    motor->speedPLL_Hz = speed_Hz;
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
}

void HMC48200T_runLoadDefaults(HMC48200T_RunConfig *config)
{
    memset(config, 0, sizeof(*config));
    config->schema = HMC48200T_RUN_CONFIG_SCHEMA;
    config->strategy = HMC_RUN_STRATEGY_AUTO;
    config->flyingStart = HMC_RUN_FLYING_OFF;
    config->alignAngle_mdeg = 0L;
    config->alignCurrent_mA = 1500UL;
    config->alignTime_ms = 600UL;
    config->openLoopStart_mHz = 100UL;
    config->startupId_mA = 2000UL;
    config->startupIq_mA = 0UL;
    config->startupAccel_mHzps = 5000UL;
    config->blendStart_mHz = 20000UL;
    config->blendEnd_mHz = 25000UL;
    config->bemfMin_mV = 250UL;
    config->angleErrorMax_mdeg = 30000UL;
    config->speedTrackMin_permille = 600UL;
    config->qualifyTime_ms = 100UL;
    config->recoverySpeed_mHz = 15000UL;
    config->recoveryCurrent_mA = 2000UL;
    config->recoveryTimeout_ms = 2000UL;
    config->speedKp_permille = 1000UL;
    config->speedKi_permille = 1000UL;
    config->idKp_permille = 1000UL;
    config->idKi_permille = 1000UL;
    config->iqKp_permille = 1000UL;
    config->iqKi_permille = 1000UL;
    config->modulationMax_permille = 500UL;
    config->kslideMin_permille = 1000UL;
    config->kslideMax_permille = 1000UL;
    config->pllKpMin_permille = 1000UL;
    config->pllKpMax_permille = 1000UL;
    config->pllKpSf_permille = 1000UL;
    config->pllKi_permille = 1000UL;
    config->bemfFilter_permille = 1000UL;
    config->esmoAngleOffset_mdeg = 0L;
    config->speedFilter_mHz = 200000UL;
    config->regenStartMargin_mV = 1000UL;
}

bool HMC48200T_runValidateConfig(const HMC48200T_RunConfig *c)
{
    if(c == (const HMC48200T_RunConfig *)0) return(false);
    if((c->schema != HMC48200T_RUN_CONFIG_SCHEMA) ||
       (c->strategy > HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING) ||
       (c->flyingStart > HMC_RUN_FLYING_AUTO) ||
       (c->alignAngle_mdeg < -180000L) || (c->alignAngle_mdeg > 180000L) ||
       (c->alignCurrent_mA > HMC_RUN_CURRENT_DESIGN_MAX_mA) ||
       (c->alignTime_ms < 10UL) || (c->alignTime_ms > 5000UL) ||
       (c->openLoopStart_mHz < 100UL) ||
       (c->startupId_mA > HMC_RUN_CURRENT_DESIGN_MAX_mA) ||
       ((c->startupIq_mA < 100UL) && (c->startupId_mA != 2000UL)) ||
       (c->startupIq_mA > HMC_RUN_CURRENT_DESIGN_MAX_mA) ||
       (c->startupAccel_mHzps < 100UL) ||
       (c->startupAccel_mHzps > 200000UL) ||
       (c->blendStart_mHz < 5000UL) ||
       (c->blendEnd_mHz > 2000000UL) ||
       (c->bemfMin_mV < 50UL) || (c->bemfMin_mV > 20000UL) ||
       (c->angleErrorMax_mdeg < 5000UL) ||
       (c->angleErrorMax_mdeg > 90000UL) ||
       (c->speedTrackMin_permille < 100UL) ||
       (c->speedTrackMin_permille > 1500UL) ||
       (c->qualifyTime_ms < 10UL) || (c->qualifyTime_ms > 2000UL) ||
       (c->recoverySpeed_mHz < 1000UL) ||
       (c->recoveryCurrent_mA < 100UL) ||
       (c->recoveryCurrent_mA > HMC_RUN_CURRENT_DESIGN_MAX_mA) ||
       (c->recoveryTimeout_ms < 100UL) ||
       (c->recoveryTimeout_ms > 10000UL) ||
       (c->speedKp_permille < 100UL) || (c->speedKp_permille > 5000UL) ||
       (c->speedKi_permille < 100UL) || (c->speedKi_permille > 5000UL) ||
       (c->idKp_permille < 100UL) || (c->idKp_permille > 5000UL) ||
       (c->idKi_permille < 100UL) || (c->idKi_permille > 5000UL) ||
       (c->iqKp_permille < 100UL) || (c->iqKp_permille > 5000UL) ||
       (c->iqKi_permille < 100UL) || (c->iqKi_permille > 5000UL) ||
       (c->modulationMax_permille < 100UL) ||
       (c->modulationMax_permille > 950UL) ||
       (c->kslideMin_permille < 100UL) ||
       (c->kslideMin_permille > 5000UL) ||
       (c->kslideMax_permille < 100UL) ||
       (c->kslideMax_permille > 5000UL) ||
       (c->pllKpMin_permille < 100UL) ||
       (c->pllKpMin_permille > 5000UL) ||
       (c->pllKpMax_permille < 100UL) ||
       (c->pllKpMax_permille > 5000UL) ||
       (c->pllKpSf_permille < 100UL) ||
       (c->pllKpSf_permille > 5000UL) ||
       (c->pllKi_permille < 100UL) ||
       (c->pllKi_permille > 5000UL) ||
       (c->bemfFilter_permille < 100UL) ||
       (c->bemfFilter_permille > 5000UL) ||
       (c->esmoAngleOffset_mdeg < -180000L) ||
       (c->esmoAngleOffset_mdeg > 180000L) ||
       (c->speedFilter_mHz < 1000UL) ||
       (c->speedFilter_mHz > 2000000UL) ||
       (c->regenStartMargin_mV < 100UL) ||
       (c->regenStartMargin_mV > 10000UL)) return(false);
    return((c->openLoopStart_mHz < c->blendStart_mHz) &&
           (c->blendStart_mHz < c->blendEnd_mHz) &&
           (c->recoverySpeed_mHz <= c->blendStart_mHz) &&
           (c->kslideMin_permille <= c->kslideMax_permille) &&
           (c->pllKpMin_permille <= c->pllKpMax_permille));
}

void HMC48200T_runInit(MOTOR_Handle motorHandle)
{
    memset(&hmcRunRuntime, 0, sizeof(hmcRunRuntime));
    memset((void *)&hmc48200tRunStatus, 0, sizeof(hmc48200tRunStatus));
    hmcRunRuntime.motorHandle = motorHandle;
    HMC48200T_runLoadDefaults(&hmc48200tRunActive);
    hmc48200tRunPending = hmc48200tRunActive;
    hmc48200tRunPendingDirty = false;
    hmc48200tRunStatus.state = HMC_RUN_STOPPED;
    hmc48200tRunCommand.targetSpeed_mHz = 0L;
    hmc48200tRunCommand.targetTorque_mA = 0L;
    hmc48200tRunCommand.accel_mHzps = 5000UL;
    hmc48200tRunCommand.decel_mHzps = 5000UL;
    hmc48200tRunCommand.torqueSlew_mAps = 2000UL;
    hmc48200tRunCommand.torqueLimit_mA = 2000UL;
    hmc48200tRunCommand.mode = HMC_RUN_MODE_SPEED;
    hmcRunRuntime.regenScale = 1.0f;
}

void HMC48200T_runLoadConfig(const HMC48200T_RunConfig *config)
{
    if(!HMC48200T_runValidateConfig(config)) return;
    hmc48200tRunActive = *config;
    hmc48200tRunPending = *config;
    hmc48200tRunPendingDirty = false;
}

#pragma FUNCTION_OPTIONS(HMC48200T_runPendingSet, "--opt_for_space")
bool HMC48200T_runPendingSet(const char *name, int32_t value)
{
    HMC48200T_RunConfig *c = &hmc48200tRunPending;
    if(HMC48200T_isArmed() || (name == (const char *)0)) return(false);
#define HMC_RUN_SET_U32(field, text) \
    else if(strcmp(name, text) == 0) { if(value < 0L) return(false); c->field = (uint32_t)value; }
    if(strcmp(name, "strategy") == 0) c->strategy = (uint16_t)value;
    else if(strcmp(name, "flying_start") == 0) c->flyingStart = (uint16_t)value;
    else if(strcmp(name, "align_angle_mdeg") == 0) c->alignAngle_mdeg = value;
    HMC_RUN_SET_U32(alignCurrent_mA, "align_ma")
    HMC_RUN_SET_U32(alignTime_ms, "align_ms")
    HMC_RUN_SET_U32(openLoopStart_mHz, "open_start_mhz")
    HMC_RUN_SET_U32(startupId_mA, "startup_id_ma")
    HMC_RUN_SET_U32(startupIq_mA, "startup_iq_ma")
    HMC_RUN_SET_U32(startupAccel_mHzps, "startup_accel_mhzps")
    HMC_RUN_SET_U32(blendStart_mHz, "blend_start_mhz")
    HMC_RUN_SET_U32(blendEnd_mHz, "blend_end_mhz")
    HMC_RUN_SET_U32(bemfMin_mV, "bemf_min_mv")
    HMC_RUN_SET_U32(angleErrorMax_mdeg, "angle_error_max_mdeg")
    HMC_RUN_SET_U32(speedTrackMin_permille, "speed_track_min_permille")
    HMC_RUN_SET_U32(qualifyTime_ms, "qualify_ms")
    HMC_RUN_SET_U32(recoverySpeed_mHz, "recovery_speed_mhz")
    HMC_RUN_SET_U32(recoveryCurrent_mA, "recovery_ma")
    HMC_RUN_SET_U32(recoveryTimeout_ms, "recovery_timeout_ms")
    HMC_RUN_SET_U32(speedKp_permille, "speed_kp_permille")
    HMC_RUN_SET_U32(speedKi_permille, "speed_ki_permille")
    HMC_RUN_SET_U32(idKp_permille, "id_kp_permille")
    HMC_RUN_SET_U32(idKi_permille, "id_ki_permille")
    HMC_RUN_SET_U32(iqKp_permille, "iq_kp_permille")
    HMC_RUN_SET_U32(iqKi_permille, "iq_ki_permille")
    HMC_RUN_SET_U32(modulationMax_permille, "modulation_permille")
    HMC_RUN_SET_U32(kslideMin_permille, "kslide_min_permille")
    HMC_RUN_SET_U32(kslideMax_permille, "kslide_max_permille")
    HMC_RUN_SET_U32(pllKpMin_permille, "pll_kp_min_permille")
    HMC_RUN_SET_U32(pllKpMax_permille, "pll_kp_max_permille")
    HMC_RUN_SET_U32(pllKpSf_permille, "pll_kp_sf_permille")
    HMC_RUN_SET_U32(pllKi_permille, "pll_ki_permille")
    HMC_RUN_SET_U32(bemfFilter_permille, "bemf_filter_permille")
    else if(strcmp(name, "esmo_angle_offset_mdeg") == 0)
        c->esmoAngleOffset_mdeg = value;
    HMC_RUN_SET_U32(speedFilter_mHz, "speed_filter_mhz")
    HMC_RUN_SET_U32(regenStartMargin_mV, "regen_margin_mv")
    else return(false);
#undef HMC_RUN_SET_U32
    hmc48200tRunPendingDirty = memcmp(&hmc48200tRunPending,
            &hmc48200tRunActive, sizeof(hmc48200tRunActive)) != 0;
    return(true);
}

void HMC48200T_runPendingDiscard(void)
{
    if(HMC48200T_isArmed()) return;
    hmc48200tRunPending = hmc48200tRunActive;
    hmc48200tRunPendingDirty = false;
}

bool HMC48200T_runApplyPending(void)
{
    if(HMC48200T_isArmed() || !HMC48200T_runValidateConfig(
            &hmc48200tRunPending)) return(false);
    hmc48200tRunActive = hmc48200tRunPending;
    hmc48200tRunPendingDirty = false;
    return(true);
}

// Dedicated open-loop exercise: no torque mode, sensorless transfer or live reversal.
bool HMC48200T_runSetMode(HMC48200T_RunMode mode)
{
    return(mode == HMC_RUN_MODE_SPEED && !hmc48200tRunStatus.active &&
           !HMC48200T_isArmed() && hmc48200tRunCommand.mode == HMC_RUN_MODE_SPEED);
}

static bool olFrequency(int32_t f)
{
    return ((f >= 12000L && f <= 15000L) || (f <= -12000L && f >= -15000L))
           && (f % 1000L == 0L);
}

bool HMC48200T_runSetSpeed(int32_t speed_mHz, uint32_t accel_mHzps, uint32_t decel_mHzps)
{
    bool disabled;
    bool valid;
    if(!olFrequency(speed_mHz) || accel_mHzps!=5000UL || decel_mHzps!=5000UL ||
       !hmc48200tMotorStatus.profileLoaded ||
       (uint32_t)HMC48200T_runAbs32(speed_mHz) >
         hmc48200tMotorStatus.workingProfile.input.maxElectricalFreq_mHz)
        return false;
    disabled = Interrupt_disableGlobal();
    valid = !hmc48200tSafety.latchedFaults && !hmc48200tRunStatus.failure.valid &&
        ((!hmc48200tRunStatus.active && !HMC48200T_isArmed() &&
          !hmc48200tSafety.runRequested && hmc48200tRunStatus.state==HMC_RUN_STOPPED) ||
         (hmc48200tRunStatus.active && HMC48200T_isArmed() &&
          hmc48200tSafety.runRequested && hmc48200tSafety.armLeaseMs>0U &&
          hmc48200tRunStatus.selectedStrategy==HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING &&
          hmc48200tRunStatus.state==HMC_RUN_OPEN_LOOP_ACCEL &&
          !hmc48200tRunStatus.stopRequested && hmc48200tRunCommand.targetSpeed_mHz!=0L &&
          (speed_mHz<0L)==(hmc48200tRunCommand.targetSpeed_mHz<0L)));
    if(valid) hmc48200tRunCommand.targetSpeed_mHz=speed_mHz;
    if(!disabled) Interrupt_enableGlobal();
    return valid;
}

bool HMC48200T_runSetTorque(int32_t current_mA, uint32_t slew_mAps)
{
    (void)current_mA; (void)slew_mAps;
    return false;
}
static inline void HMC48200T_runSyncSpeedPiLimit(MOTOR_Vars_t *motor,
                                                  uint32_t limit_mA)
{
    float32_t limit_A;
    float32_t integrator_A;
    if((motor == (MOTOR_Vars_t *)0) || (motor->piHandle_spd == (PI_Handle)0))
        return;
    limit_A = 0.001f * (float32_t)limit_mA;
    PI_setMinMax(motor->piHandle_spd, -limit_A, limit_A);
    integrator_A = PI_getUi(motor->piHandle_spd);
    PI_setUi(motor->piHandle_spd,
             __fsat(integrator_A, limit_A, -limit_A));
}

bool HMC48200T_runSetTorqueLimit(uint32_t limit_mA)
{
    (void)limit_mA;
    return false;   // Fixed 2 A reference ceiling; not a measured peak current guarantee.
}
static void HMC48200T_runApplyControllerConfig(MOTOR_Vars_t *motor)
{
    ESMO_Handle esmo = motor->esmoHandle;
    USER_Params *user = (USER_Params *)motor->userParamsHandle;
    setupControllers(motor);
    // The profile installs its own gains below. Prevent subsequent generic
    // first-time setup from overwriting them on the next foreground pass.
    motor->flagSetupController = true;
    PI_setGains(motor->piHandle_spd,.1f,.003f);
    PI_setGains(motor->piHandle_Id,user->motor_Ls_d_H*1256.637061f,
        .25f*(user->motor_Rs_Ohm/user->motor_Ls_d_H)*user->ctrlPeriod_sec);
    PI_setGains(motor->piHandle_Iq,user->motor_Ls_q_H*1256.637061f,
        .25f*(user->motor_Rs_Ohm/user->motor_Ls_q_H)*user->ctrlPeriod_sec);
    // Refresh the observer plant whenever a schema-4 motor profile is selected.
    // ESMO_setParams() consumes the profile Rs/Ld/Lq and control period.
    ESMO_setParams(esmo, user);
    ESMO_setBEMFThreshold(esmo,.5f);
    ESMO_setOffsetCoef(esmo,1.f);
    ESMO_setKslideParams(esmo,1.5f,1.5f);
    ESMO_setPLLParams(esmo,6.75f,.75f,5.f);
    ESMO_setPLLKi(esmo,2.8125e-6f);
    ESMO_setBEMFKslfFreq(esmo,1.f);
    ESMO_setSpeedFilterFreq(esmo,200.f);
    ESMO_updateFilterParams(esmo);
    ESMO_setKslide(esmo, esmo->KslideMin);
    ESMO_setPLLKp(esmo, esmo->pll_KpMin);
    ESMO_resetParams(esmo);
    SPDFR_setParams(motor->spdfrHandle, user);
    SPDFR_reset(motor->spdfrHandle);
    getControllers(motor);
    motor->flagEnableTuneController = false;
}

bool HMC48200T_runStart(void)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcRunRuntime.motorHandle;
    HMC48200T_RunFailureSnapshot preservedFailure;
    int32_t speed = hmc48200tRunCommand.targetSpeed_mHz;
    HMC48200T_RunStrategy selected;
    if((motor == (MOTOR_Vars_t *)0) || !HMC48200T_isArmed() ||
       hmc48200tRunStatus.active || !hmc48200tMotorStatus.profileLoaded ||
       (hmc48200tMotorStatus.workingProfile.schema !=
        HMC48200T_MOTOR_SCHEMA_VERSION) ||
       !HMC48200T_runValidateConfig(&hmc48200tRunActive) ||
       !HMC48200T_runCurrentsFitEnvelope(&hmc48200tRunActive,
                                         &hmc48200tRunCommand) ||
       (speed == 0L)) return(false);
    selected = (HMC48200T_RunStrategy)hmc48200tRunActive.strategy;
    {
        USER_Params *p=(USER_Params *)motor->userParamsHandle;
        if(!p || p->motor_numPolePairs!=4U || p->numCtrlTicksPerSpeedTick!=10U ||
           !(fabsf(p->ctrlPeriod_sec-0.00005f)<1.e-8f) ||
           !(fabsf(p->motor_Rs_Ohm-.354379f)<.000002f) ||
           !(fabsf(p->motor_Ls_d_H-.000530098f)<.00000001f) ||
           !(fabsf(p->motor_Ls_q_H-.000530098f)<.00000001f))return false;
    }
    if(hmc48200tRunPendingDirty ||
       (hmc48200tRunActive.alignTime_ms != 600UL) ||
       (hmc48200tRunActive.alignAngle_mdeg != 0L) ||
       (hmc48200tRunActive.alignCurrent_mA != 1500UL) ||
       (hmc48200tRunActive.openLoopStart_mHz != 100UL) ||
       (hmc48200tRunActive.startupId_mA != 2000UL) ||
       (hmc48200tRunActive.startupIq_mA != 0UL) ||
       (hmc48200tRunActive.blendStart_mHz != 20000UL) ||
       (hmc48200tRunActive.blendEnd_mHz != 25000UL) ||
       (hmc48200tRunActive.qualifyTime_ms != 100UL) ||
       (hmc48200tRunActive.angleErrorMax_mdeg != 30000UL) ||
       (hmc48200tRunActive.speedTrackMin_permille != 600UL) ||
       (hmc48200tRunActive.bemfMin_mV != 250UL) ||
       (hmc48200tRunActive.esmoAngleOffset_mdeg != 0L) ||
       (hmc48200tRunActive.startupAccel_mHzps != 5000UL) ||
       (selected != HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING) ||
       hmc48200tSafety.armLeaseMs < 500U || hmc48200tRunStatus.failure.valid ||
       (hmc48200tRunCommand.accel_mHzps != 5000UL) ||
       (hmc48200tRunCommand.decel_mHzps != 5000UL) ||
       (hmc48200tRunCommand.torqueLimit_mA != 2000UL) ||
       hmc48200tRunCommand.targetTorque_mA ||
       hmc48200tMotorStatus.activeProfile != 2U ||
       (hmc48200tRunActive.modulationMax_permille != 500UL) ||
       (hmc48200tRunActive.flyingStart != HMC_RUN_FLYING_OFF) ||
       (hmc48200tRunCommand.mode != HMC_RUN_MODE_SPEED) ||
       !olFrequency(speed) || (uint32_t)HMC48200T_runAbs32(speed) >
         hmc48200tMotorStatus.workingProfile.input.maxElectricalFreq_mHz) return false;
    memcpy(&preservedFailure, (const void *)&hmc48200tRunStatus.failure,
           sizeof(preservedFailure));
    memset((void *)&hmc48200tRunStatus, 0, sizeof(hmc48200tRunStatus));
    memcpy((void *)&hmc48200tRunStatus.failure, &preservedFailure,
           sizeof(preservedFailure));
    hmcRunRuntime.flyingSeek = false;
    hmcRunRuntime.hfiPolarityPending = false;
    hmcRunRuntime.olElapsed_ms = 0U;
    hmcRunRuntime.olTicks = 0UL;
    hmc48200tRunStatus.state = HMC_RUN_ALIGN;
    hmc48200tRunStatus.selectedStrategy = selected;
    hmc48200tRunStatus.mode = (HMC48200T_RunMode)hmc48200tRunCommand.mode;
    hmc48200tRunStatus.active = true;
    hmcRunRuntime.stateElapsed_ms = 0UL;
    hmcRunRuntime.observerInvalid_ms = 0U;
    hmcRunRuntime.noRotation_ms = 0U;
    hmcRunRuntime.stopElapsed_ms = 0U;
    hmcRunRuntime.stopTimeout_ms = HMC_RUN_STOP_TIMEOUT_MIN_MS;
    hmcRunRuntime.stopZeroDwell_ms = 0U;
    memset(&checkState37,0,sizeof checkState37);
    hmcRunRuntime.startupElapsed_ms = 0UL;
    hmcRunRuntime.lastQualifyTick = 0U;
    hmcRunRuntime.esmoPolarityResolved = false;
    hmcRunRuntime.failureRecordedThisRun = false;
    hmcRunRuntime.esmoPolarityOffset_rad = 0.0f;
    hmcRunRuntime.openLoopAngle_rad =
            ((float32_t)hmc48200tRunActive.alignAngle_mdeg * HMC_RUN_PI) /
            180000.0f;
    hmcRunRuntime.torqueReference_A = 0.0f;
    hmcRunRuntime.regenScale = 1.0f;
    hmc48200tRunStatus.openLoopAngle_mrad = (int32_t)(
            hmcRunRuntime.openLoopAngle_rad * 1000.0f);
    hmc48200tRunStatus.fusedAngle_mrad =
            hmc48200tRunStatus.openLoopAngle_mrad;
    HMC48200T_runApplyControllerConfig(motor);
    HMC48200T_runSyncSpeedPiLimit(motor,
                                 hmc48200tRunCommand.torqueLimit_mA);
    // The electrical reference is always generated locally from rest.
    motor->flagEnableFlyingStart = false;
    motor->speedRef_Hz = 0.001f * (float32_t)speed;
    motor->speedForce_Hz = 0.001f *
            (float32_t)hmc48200tRunActive.blendEnd_mHz;
    motor->startCurrent_A = 0.001f *
            (float32_t)hmc48200tRunActive.startupIq_mA;
    motor->alignCurrent_A = 0.001f *
            (float32_t)hmc48200tRunActive.alignCurrent_mA;
    if(!HMC48200T_requestRun())
    {
        HMC48200T_runAbort();
        return(false);
    }
    return(true);
}

void HMC48200T_runRequestStop(void)
{
    // No regenerative stop or observer-controlled braking. Remove the drive.
    HMC48200T_stop();
}

void HMC48200T_runAbort(void)
{
    HMC48200T_hfiTraceFinalizeStartup();
    HMC48200T_hfiAbort();
    hmc48200tRunStatus.active = false;
    hmc48200tRunStatus.stopRequested = false;
    hmc48200tRunStatus.referenceSpeed_mHz = 0L;
    hmc48200tRunStatus.blend_permille = 0U;
    hmc48200tRunCommand.targetSpeed_mHz = 0L;
    hmc48200tRunCommand.targetTorque_mA = 0L;
    hmcRunRuntime.torqueReference_A = 0.0f;
    hmcRunRuntime.flyingSeek = false;
    hmcRunRuntime.hfiPolarityPending = false;
    hmc48200tRunStatus.observerValid = false;
    hmc48200tRunStatus.observerQuality_permille = 0U;
    hmc48200tRunStatus.estimatedSpeed_mHz = 0L;
    hmc48200tRunStatus.bemf_mV = 0L;
    if(!hmc48200tRunStatus.failure.valid)
        hmc48200tRunStatus.state = HMC_RUN_STOPPED;
}

static void HMC48200T_runFail(HMC48200T_RunFailureReason reason,
                              uint32_t fault)
{
    HMC48200T_runRecordFailure(reason);
    hmc48200tRunStatus.state = HMC_RUN_FAULTED;
    HMC48200T_reportControlFault(fault, HMC_DISARM_PROTECTION);
}

void HMC48200T_runService1ms(void)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcRunRuntime.motorHandle;
    int32_t direction;
    int32_t target;
    uint32_t vbus_mV;
    uint32_t regenStart_mV;
    if((motor == (MOTOR_Vars_t *)0) || !hmc48200tRunStatus.active) return;
    if(hmc48200tRunStatus.observerValid &&
       HMC48200T_runAbs32(hmc48200tRunStatus.estimatedSpeed_mHz)>40000L)
    {
        HMC48200T_runFail(HMC_RUN_FAILURE_OBSERVER_LOST,HMC_FAULT_OBSERVER_INVALID);
        return;
    }
    if(hmc48200tRunStatus.selectedStrategy!=HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING ||
       !olFrequency(hmc48200tRunCommand.targetSpeed_mHz) ||
       hmc48200tRunStatus.mode != HMC_RUN_MODE_SPEED ||
       hmc48200tRunStatus.stopRequested)
    {
        HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,HMC_FAULT_OBSERVER_INVALID);
        return;
    }
    if(++hmcRunRuntime.olElapsed_ms>=6000U) {
        HMC48200T_stop();
        return;
    }
    hmcRunRuntime.stateElapsed_ms++;
    if(hmc48200tRunStatus.state != HMC_RUN_ALIGN)
        hmcRunRuntime.startupElapsed_ms++;
    direction = HMC48200T_runSign(hmc48200tRunCommand.targetSpeed_mHz);

    vbus_mV = (hmc48200tSafety.vbusCalibrated_V > 0.0f) ?
            (uint32_t)(hmc48200tSafety.vbusCalibrated_V * 1000.0f) : 0UL;
    regenStart_mV = (hmc48200tConfig.active.vbusMax_mV >
                     hmc48200tRunActive.regenStartMargin_mV) ?
            hmc48200tConfig.active.vbusMax_mV -
                    hmc48200tRunActive.regenStartMargin_mV : 0UL;
    if(vbus_mV >= hmc48200tConfig.active.vbusMax_mV)
    {
        HMC48200T_runFail(HMC_RUN_FAILURE_REGEN_OVERVOLTAGE,HMC_FAULT_VBUS_WINDOW);
        return;
    }
    if((vbus_mV > regenStart_mV) &&
       (hmc48200tRunActive.regenStartMargin_mV > 0UL))
    {
        hmcRunRuntime.regenScale = (float32_t)(
                hmc48200tConfig.active.vbusMax_mV - vbus_mV) /
                (float32_t)hmc48200tRunActive.regenStartMargin_mV;
        hmcRunRuntime.regenScale = __fsat(hmcRunRuntime.regenScale, 1.0f, 0.0f);
    }
    else hmcRunRuntime.regenScale = 1.0f;
    if((vbus_mV >= hmc48200tConfig.active.vbusMax_mV) &&
       ((motor->IdqRef_A.value[1] * motor->speed_Hz) < 0.0f))
    {
        HMC48200T_runFail(HMC_RUN_FAILURE_REGEN_OVERVOLTAGE,
                          HMC_FAULT_VBUS_WINDOW);
        return;
    }

    // Only ALIGN -> forced electrical angle. The observer has no vote in commutation.
    switch(hmc48200tRunStatus.state)
    {
        case HMC_RUN_ALIGN:
            hmc48200tRunStatus.referenceSpeed_mHz = 0L;
            if(hmcRunRuntime.stateElapsed_ms >= hmc48200tRunActive.alignTime_ms)
            {
                hmcRunRuntime.stateElapsed_ms = 0UL;
                hmc48200tRunStatus.referenceSpeed_mHz = direction *
                        (int32_t)hmc48200tRunActive.openLoopStart_mHz;
                hmc48200tRunStatus.state = HMC_RUN_OPEN_LOOP_ACCEL;
                motor->motorState = MOTOR_OL_START;
                // restartMotorControl() resets eSMO immediately before PWM is
                // released. Seed it at the commanded alignment phase before
                // open-loop acceleration so observer and speed differentiator
                // do not begin with an arbitrary angle discontinuity.
                HMC48200T_runSeedObserver(motor,
                        hmcRunRuntime.openLoopAngle_rad,
                        0.001f * (float32_t)
                                hmc48200tRunStatus.referenceSpeed_mHz);
            }
            break;
        case HMC_RUN_OPEN_LOOP_ACCEL:
            target = hmc48200tRunCommand.targetSpeed_mHz;
            hmc48200tRunStatus.referenceSpeed_mHz = HMC48200T_runRamp(
                    hmc48200tRunStatus.referenceSpeed_mHz, target,
                    hmc48200tRunActive.startupAccel_mHzps);
            break;
        default:
            HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,HMC_FAULT_OBSERVER_INVALID);
            return;
    }

    if(hmc48200tRunStatus.state == HMC_RUN_OPEN_LOOP_ACCEL)
    {
        uint32_t rotationThreshold_mHz =
                hmc48200tRunActive.blendStart_mHz / 4UL;
        uint32_t referenceAbs_mHz = (uint32_t)HMC48200T_runAbs32(
                hmc48200tRunStatus.referenceSpeed_mHz);
        uint32_t estimateAbs_mHz = (uint32_t)HMC48200T_runAbs32(
                hmc48200tRunStatus.estimatedSpeed_mHz);
        if(rotationThreshold_mHz < 5000UL) rotationThreshold_mHz = 5000UL;
        if((hmcRunRuntime.startupElapsed_ms >=
            HMC_RUN_NO_ROTATION_GRACE_MS) &&
           (referenceAbs_mHz >= rotationThreshold_mHz) &&
           ((estimateAbs_mHz * 5UL < referenceAbs_mHz) ||
            (hmc48200tRunStatus.estimatedSpeed_mHz < 0L) !=
            (hmc48200tRunStatus.referenceSpeed_mHz < 0L) ||
            hmc48200tRunStatus.bemf_mV < (int32_t)hmc48200tRunActive.bemfMin_mV))
        {
            if(hmcRunRuntime.noRotation_ms < HMC_RUN_NO_ROTATION_DWELL_MS)
                hmcRunRuntime.noRotation_ms++;
            if(hmcRunRuntime.noRotation_ms >= HMC_RUN_NO_ROTATION_DWELL_MS)
            {
                HMC48200T_runFail(HMC_RUN_FAILURE_NO_ROTATION,
                                  HMC_FAULT_OBSERVER_INVALID);
                return;
            }
        }
        else hmcRunRuntime.noRotation_ms = 0U;
    }
    else hmcRunRuntime.noRotation_ms = 0U;

    // Startup capture is diagnostic work. Keep it out of the 20 kHz control
    // ISR so a trace write cannot consume the hard real-time budget.
    HMC48200T_hfiTraceRecordStartup(
            hmc48200tRunStatus.openLoopAngle_mrad,
            hmc48200tRunStatus.esmoAngle_mrad,
            (int32_t)(hmc48200tHfiStatus.angle_rad * 1000.0f),
            hmc48200tRunStatus.fusedAngle_mrad,
            hmc48200tRunStatus.bemf_mV,
            hmc48200tRunStatus.referenceSpeed_mHz,
            hmc48200tRunStatus.estimatedSpeed_mHz,
            (int32_t)(motor->Idq_in_A.value[0] * 1000.0f),
            (int32_t)(motor->Idq_in_A.value[1] * 1000.0f),
            (uint16_t)hmc48200tRunStatus.state,
            hmc48200tRunStatus.observerQuality_permille,
            hmc48200tRunStatus.recoveryAttempts);

    if(!hmc48200tRunStatus.active) return;
    motor->speedRef_Hz = 0.001f *
            (float32_t)hmc48200tRunCommand.targetSpeed_mHz;
    motor->speed_int_Hz = 0.001f *
            (float32_t)hmc48200tRunStatus.referenceSpeed_mHz;
    TRAJ_setIntValue(motor->trajHandle_spd, motor->speed_int_Hz);
    TRAJ_setTargetValue(motor->trajHandle_spd, motor->speed_int_Hz);
    motor->enableSpeedCtrl = false;
}

#pragma FUNCTION_OPTIONS(HMC48200T_runAngleISR, "--opt_level=3 --opt_for_speed=0")
float32_t HMC48200T_runAngleISR(MOTOR_Handle motorHandle,
                                float32_t openLoopAngle_rad,
                                float32_t esmoAngle_rad,
                                float32_t esmoSpeed_Hz)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)motorHandle;
    ESMO_Handle esmo;
    float32_t reference_Hz;
    float32_t angleError;
    float32_t bemf_V;
    float32_t adjustedEsmoAngle_rad;
    float32_t directionalOffset_rad;
    float32_t speedRatio;
    float32_t quality;
    float32_t angle;
    bool directionValid;
    bool angleCheckRequired;
    bool esmoDataFinite;
    bool esmoValid;
    (void)openLoopAngle_rad;
    if((motor == (MOTOR_Vars_t *)0) || !hmc48200tRunStatus.active)
        return(esmoAngle_rad);
    // This counter is not the wrapping 16-bit diagnostic observation tick.
    // A delayed foreground task must not make a jog indefinite.
    if(++hmcRunRuntime.olTicks >= 124000UL ||
       hmc48200tRunStatus.selectedStrategy != HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING ||
       (hmc48200tRunStatus.state!=HMC_RUN_ALIGN && hmc48200tRunStatus.state!=HMC_RUN_OPEN_LOOP_ACCEL) ||
       hmcRunRuntime.flyingSeek || hmcRunRuntime.hfiPolarityPending ||
       hmc48200tRunStatus.blend_permille != 0U ||
       hmc48200tRunStatus.referenceSpeed_mHz > 15000L ||
       hmc48200tRunStatus.referenceSpeed_mHz < -15000L ||
       (hmc48200tRunStatus.state==HMC_RUN_ALIGN && hmcRunRuntime.olTicks>14000UL))
    {
        HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,HMC_FAULT_OBSERVER_INVALID);
        return 0.f;
    }
    esmo = motor->esmoHandle;
    // Reject before wrap or any float-to-integer conversion. Bounds also reject
    // values too large for the intended signal representation.
    if((esmo == (ESMO_Handle)0) ||
       !(fabsf(esmoAngle_rad) <= 2.0f * HMC_RUN_PI) ||
       !(fabsf(esmoSpeed_Hz) <= 10000.0f) ||
       !(fabsf(hmcRunRuntime.openLoopAngle_rad) <= 2.0f * HMC_RUN_PI) ||
       !(fabsf(hmcRunRuntime.esmoPolarityOffset_rad) <= HMC_RUN_PI) ||
       !(esmo->voltage_sf > 1.0e-12f && esmo->voltage_sf <= 1.0f) ||
       !(esmo->Eq_mag >= 0.0f && esmo->Eq_mag <= 300.0f*esmo->voltage_sf) ||
       HMC48200T_runAbs32(hmc48200tRunStatus.referenceSpeed_mHz) > 2000000L)
    {
        hmc48200tRunStatus.validSamples = 0U;
        hmc48200tRunStatus.observerValid = false;
        hmc48200tRunStatus.observerQuality_permille = 0U;
        HMC48200T_runFail(HMC_RUN_FAILURE_OBSERVER_LOST, HMC_FAULT_OBSERVER_INVALID);
        return(0.0f);
    }
    reference_Hz = 0.001f *
            (float32_t)hmc48200tRunStatus.referenceSpeed_mHz;
    hmcRunRuntime.openLoopAngle_rad = HMC48200T_runWrap(
            hmcRunRuntime.openLoopAngle_rad + HMC_RUN_TWO_PI *
            reference_Hz / HMC_RUN_ISR_HZ);
    directionalOffset_rad = ((float32_t)
            hmc48200tRunActive.esmoAngleOffset_mdeg * HMC_RUN_PI) / 180000.0f;
    if((hmcRunRuntime.flyingSeek ? esmoSpeed_Hz : reference_Hz) < 0.0f)
        directionalOffset_rad = -directionalOffset_rad;
    adjustedEsmoAngle_rad = HMC48200T_runWrap(esmoAngle_rad +
            directionalOffset_rad +
            hmcRunRuntime.esmoPolarityOffset_rad);
    angleError = HMC48200T_runWrap(adjustedEsmoAngle_rad -
                                   hmcRunRuntime.openLoopAngle_rad);
    // Eq_mag is in the observer's internal per-unit voltage domain.  From
    // ESMO_setParams(), 1/(3*voltage_sf) equals the physical voltage scale.
    bemf_V = (isfinite(esmo->voltage_sf) &&
              (fabsf(esmo->voltage_sf) > 1.0e-12f)) ?
            fabsf(esmo->Eq_mag) / (3.0f * fabsf(esmo->voltage_sf)) : NAN;
    speedRatio = (fabsf(reference_Hz) > 0.1f) ?
            fabsf(esmoSpeed_Hz / reference_Hz) : 0.0f;
    directionValid = (fabsf(reference_Hz) > 0.1f) &&
            ((reference_Hz * esmoSpeed_Hz) > 0.0f);
    esmoDataFinite = isfinite(adjustedEsmoAngle_rad) &&
            isfinite(esmoSpeed_Hz) && isfinite(bemf_V);
    angleCheckRequired =
            (hmc48200tRunStatus.state == HMC_RUN_OPEN_LOOP_ACCEL) ||
            (hmc48200tRunStatus.state == HMC_RUN_OBSERVER_QUALIFY) ||
            (hmc48200tRunStatus.state == HMC_RUN_BLEND_TO_ESMO) ||
            (hmc48200tRunStatus.state == HMC_RUN_CLOSED_LOOP_SPEED) ||
            (hmc48200tRunStatus.state == HMC_RUN_CLOSED_LOOP_TORQUE) ||
            (hmc48200tRunStatus.state == HMC_RUN_DEGRADED_OPEN_LOOP) ||
            (hmc48200tRunStatus.state == HMC_RUN_STOPPING);
    if(hmcRunRuntime.flyingSeek)
    {
        esmoValid =
                esmoDataFinite &&
                (bemf_V * 1000.0f >=
                 (float32_t)hmc48200tRunActive.bemfMin_mV) &&
                (fabsf(esmoSpeed_Hz) * 1000.0f >=
                 (float32_t)hmc48200tRunActive.blendStart_mHz) &&
                ((esmoSpeed_Hz * (float32_t)
                  hmc48200tRunCommand.targetSpeed_mHz) > 0.0f);
    }
    else
    {
        esmoValid =
                esmoDataFinite &&
                (bemf_V * 1000.0f >=
                 (float32_t)hmc48200tRunActive.bemfMin_mV) &&
                directionValid &&
                (speedRatio * 1000.0f >=
                 (float32_t)hmc48200tRunActive.speedTrackMin_permille) &&
                (!angleCheckRequired ||
                 (fabsf(angleError) * 180000.0f / HMC_RUN_PI <=
                  (float32_t)hmc48200tRunActive.angleErrorMax_mdeg));
    }
    {
        USER_Params *p=(USER_Params *)motor->userParamsHandle;
        uint16_t n=check37(&checkState37,hmc48200tSafety.phaseCurrentValid &&
            hmc48200tSafety.driverVerified && esmoDataFinite,
            motor->adcData.VdcBus_V,motor->pwmData.Vabc_pu.value[0],
            motor->pwmData.Vabc_pu.value[1],motor->pwmData.Vabc_pu.value[2],
            motor->estInputData.Iab_A.value[0],motor->estInputData.Iab_A.value[1],
            p->motor_Rs_Ohm,p->motor_Ls_d_H,esmoSpeed_Hz,adjustedEsmoAngle_rad);
        if(hmc48200tRunStatus.state==HMC_RUN_OBSERVER_QUALIFY &&
           (!hmcRunRuntime.esmoPolarityResolved || n<3U))esmoValid=false;
        if(((hmc48200tRunStatus.state==HMC_RUN_BLEND_TO_ESMO ||
             hmc48200tRunStatus.state==HMC_RUN_CLOSED_LOOP_SPEED ||
             hmc48200tRunStatus.state==HMC_RUN_STOPPING) && (!n || !esmoValid)) ||
             hmc48200tRunStatus.state==HMC_RUN_DEGRADED_OPEN_LOOP){
            HMC48200T_runFail(HMC_RUN_FAILURE_OBSERVER_LOST,HMC_FAULT_OBSERVER_INVALID);
            return 0.f;
        }
    }
    hmc48200tRunStatus.observerValid = esmoValid;
    quality = esmoDataFinite ? fminf(1.0f, (bemf_V * 1000.0f) /
                    (float32_t)hmc48200tRunActive.bemfMin_mV) : 0.0f;
    if(hmcRunRuntime.flyingSeek)
    {
        // Flying start has no open-loop speed reference.  Score the captured
        // speed against the minimum observer crossover speed instead.
        quality = fminf(quality, fminf(1.0f,
                fabsf(esmoSpeed_Hz) * 1000.0f /
                (float32_t)hmc48200tRunActive.blendStart_mHz));
    }
    else
    {
        quality = fminf(quality, fminf(1.0f, speedRatio * 1000.0f /
                        (float32_t)hmc48200tRunActive.speedTrackMin_permille));
        if(angleCheckRequired)
            quality = fminf(quality, fmaxf(0.0f, 1.0f - fabsf(angleError) /
                            ((float32_t)hmc48200tRunActive.angleErrorMax_mdeg *
                             HMC_RUN_PI / 180000.0f)));
    }
    hmc48200tRunStatus.observerQuality_permille =
            (uint16_t)(1000.0f * quality);
    // Do not cast or forward a non-finite observer value into Park/IPARK.
    // Open-loop angle remains continuous while the 1 ms loss guard handles it.
    if(!isfinite(adjustedEsmoAngle_rad))
        adjustedEsmoAngle_rad = hmcRunRuntime.openLoopAngle_rad;
    if(!isfinite(esmoSpeed_Hz)) esmoSpeed_Hz = 0.0f;
    if(!isfinite(bemf_V)) bemf_V = 0.0f;
    if(!isfinite(angleError)) angleError = 0.0f;
    hmc48200tRunStatus.estimatedSpeed_mHz = (int32_t)(esmoSpeed_Hz * 1000.0f);
    hmc48200tRunStatus.openLoopAngle_mrad = (int32_t)(
            hmcRunRuntime.openLoopAngle_rad * 1000.0f);
    hmc48200tRunStatus.esmoAngle_mrad = (int32_t)(
            adjustedEsmoAngle_rad * 1000.0f);
    hmc48200tRunStatus.bemf_mV = (int32_t)(bemf_V * 1000.0f);
    hmc48200tRunStatus.angleError_mdeg = (int32_t)(
            angleError * 180000.0f / HMC_RUN_PI);
    hmc48200tRunStatus.observationTick++;
    angle = (hmc48200tRunStatus.state==HMC_RUN_ALIGN) ?
           align37(hmc48200tRunStatus.observationTick,
                   HMC48200T_runSign(hmc48200tRunCommand.targetSpeed_mHz)) :
           hmcRunRuntime.openLoopAngle_rad;
    hmc48200tRunStatus.fusedAngle_mrad = (int32_t)(angle * 1000.0f);
    return(angle);
}

#pragma FUNCTION_OPTIONS(HMC48200T_runApplyReferencesISR, "--opt_level=3 --opt_for_speed=3")
void HMC48200T_runApplyReferencesISR(MOTOR_Handle motorHandle,
                                     MATH_Vec2 *reference_A)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)motorHandle;
    float32_t limit_A;
    float32_t magnitude;
    float32_t scale;
    if((motor == (MOTOR_Vars_t *)0) ||
       (reference_A == (MATH_Vec2 *)0) ||
       !hmc48200tRunStatus.active ||
       (HMC48200T_getControlOwner() != HMC_CONTROL_PROFILE_RUN)) return;
    if(!isfinite(reference_A->value[0]) || !isfinite(reference_A->value[1]))
    {
        reference_A->value[0] = 0.0f;
        reference_A->value[1] = 0.0f;
        HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,
                          HMC_FAULT_OBSERVER_INVALID);
        return;
    }
    switch(hmc48200tRunStatus.state)
    {
        case HMC_RUN_ALIGN:
            reference_A->value[0]=idAlign37(hmc48200tRunStatus.observationTick);
            reference_A->value[1]=0.f;
            break;
        case HMC_RUN_OPEN_LOOP_ACCEL:
            reference_A->value[0]=idStart37(hmcRunRuntime.startupElapsed_ms);
            reference_A->value[1]=0.f;
            break;
        default:
            reference_A->value[0]=reference_A->value[1]=0.f;
            HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,HMC_FAULT_OBSERVER_INVALID);
            return;
    }
    if((reference_A->value[1] * motor->speed_Hz) < 0.0f)
        reference_A->value[1] *= hmcRunRuntime.regenScale;
    limit_A = 0.001f * (float32_t)HMC48200T_runCurrentEnvelope_mA();
    if((hmc48200tRunCommand.torqueLimit_mA > 0UL) &&
       (0.001f * (float32_t)hmc48200tRunCommand.torqueLimit_mA < limit_A))
        limit_A = 0.001f *
                (float32_t)hmc48200tRunCommand.torqueLimit_mA;
    magnitude = sqrtf(reference_A->value[0] * reference_A->value[0] +
                      reference_A->value[1] * reference_A->value[1]);
    if(!isfinite(magnitude) || !(limit_A>0.f)){
        reference_A->value[0]=reference_A->value[1]=0.f;
        HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,HMC_FAULT_OBSERVER_INVALID);
        return;
    }
    if(limit_A>2.f)limit_A=2.f;
    hmc48200tRunStatus.referenceLimited = magnitude > limit_A;
    if((limit_A > 0.0f) && (magnitude > limit_A))
    {
        scale = limit_A / magnitude;
        reference_A->value[0] *= scale;
        reference_A->value[1] *= scale;
    }
}

#pragma FUNCTION_OPTIONS(HMC48200T_runLimitVoltageISR, "--opt_level=3 --opt_for_speed=3")
void HMC48200T_runLimitVoltageISR(MOTOR_Handle motorHandle,
                                  MATH_Vec2 *voltage_V)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)motorHandle;
    float32_t limit_V;
    float32_t magnitude_V;
    float32_t scale;
    if((motor == (MOTOR_Vars_t *)0) ||
       (voltage_V == (MATH_Vec2 *)0) ||
       !hmc48200tRunStatus.active ||
       (HMC48200T_getControlOwner() != HMC_CONTROL_PROFILE_RUN)) return;
    if(!isfinite(voltage_V->value[0]) || !isfinite(voltage_V->value[1]) ||
       !isfinite(motor->adcData.VdcBus_V) ||
       (motor->adcData.VdcBus_V <= 0.0f))
    {
        voltage_V->value[0] = 0.0f;
        voltage_V->value[1] = 0.0f;
        HMC48200T_runFail(HMC_RUN_FAILURE_COMMAND_INVALID,
                          HMC_FAULT_OBSERVER_INVALID);
        return;
    }
    limit_V = motor->adcData.VdcBus_V * 0.001f *
            (float32_t)hmc48200tRunActive.modulationMax_permille;
    magnitude_V = sqrtf(voltage_V->value[0] * voltage_V->value[0] +
                        voltage_V->value[1] * voltage_V->value[1]);
    if((limit_V > 0.0f) && (magnitude_V > limit_V))
    {
        scale = limit_V / magnitude_V;
        voltage_V->value[0] *= scale;
        voltage_V->value[1] *= scale;
    }
}

#pragma FUNCTION_OPTIONS(HMC48200T_runRecordFailure, "--opt_for_space")
void HMC48200T_runRecordFailure(HMC48200T_RunFailureReason reason)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcRunRuntime.motorHandle;
    HMC48200T_RunFailureSnapshot *f =
            (HMC48200T_RunFailureSnapshot *)&hmc48200tRunStatus.failure;
    uint16_t phase;
    if((reason == HMC_RUN_FAILURE_NONE) ||
       hmcRunRuntime.failureRecordedThisRun) return;
    memset(f, 0, sizeof(*f));
    f->reason = (uint16_t)reason;
    f->state = (uint16_t)hmc48200tRunStatus.state;
    f->strategy = (uint16_t)hmc48200tRunStatus.selectedStrategy;
    f->mode = (uint16_t)hmc48200tRunStatus.mode;
    f->recoveryAttempts = hmc48200tRunStatus.recoveryAttempts;
    f->targetSpeed_mHz = hmc48200tRunCommand.targetSpeed_mHz;
    f->referenceSpeed_mHz = hmc48200tRunStatus.referenceSpeed_mHz;
    f->estimatedSpeed_mHz = hmc48200tRunStatus.estimatedSpeed_mHz;
    f->openLoopAngle_mrad = hmc48200tRunStatus.openLoopAngle_mrad;
    f->esmoAngle_mrad = hmc48200tRunStatus.esmoAngle_mrad;
    f->fusedAngle_mrad = hmc48200tRunStatus.fusedAngle_mrad;
    f->angleError_mdeg = hmc48200tRunStatus.angleError_mdeg;
    f->bemf_mV = hmc48200tRunStatus.bemf_mV;
    f->observerQuality_permille = hmc48200tRunStatus.observerQuality_permille;
    f->vbus_mV = (int32_t)(hmc48200tSafety.vbusCalibrated_V * 1000.0f);
    f->ibus_mA = (int32_t)(hmc48200tSafety.ibus_A * 1000.0f);
    f->pwmEnabled = HMC48200T_getPwmEnabledLive() ? 1U : 0U;
    if(motor != (MOTOR_Vars_t *)0)
    {
        f->idRef_mA = (int32_t)(motor->IdqRef_A.value[0] * 1000.0f);
        f->iqRef_mA = (int32_t)(motor->IdqRef_A.value[1] * 1000.0f);
        f->idMeasured_mA = (int32_t)(motor->Idq_in_A.value[0] * 1000.0f);
        f->iqMeasured_mA = (int32_t)(motor->Idq_in_A.value[1] * 1000.0f);
        f->vd_mV = (int32_t)(motor->Vdq_out_V.value[0] * 1000.0f);
        f->vq_mV = (int32_t)(motor->Vdq_out_V.value[1] * 1000.0f);
        for(phase = 0U; phase < 3U; phase++)
            f->phaseCurrent_mA[phase] = (int32_t)(
                    motor->adcData.I_A.value[phase] * 1000.0f);
    }
    f->valid = true;
    hmcRunRuntime.failureRecordedThisRun = true;
}

void HMC48200T_runProtectionFault(void)
{
    if(!hmc48200tRunStatus.active) return;
    HMC48200T_runRecordFailure(HMC_RUN_FAILURE_PROTECTION);
    hmc48200tRunStatus.state = HMC_RUN_FAULTED;
    hmc48200tRunStatus.active = false;
    hmc48200tRunStatus.stopRequested = false;
    hmc48200tHfiStatus.enabled = false;
}

void HMC48200T_runFailureClear(void)
{
    if(HMC48200T_isArmed()) return;
    memset((void *)&hmc48200tRunStatus.failure, 0,
           sizeof(hmc48200tRunStatus.failure));
    hmcRunRuntime.failureRecordedThisRun = false;
    if(!hmc48200tRunStatus.active) hmc48200tRunStatus.state = HMC_RUN_STOPPED;
}

const char *HMC48200T_runFailureName(HMC48200T_RunFailureReason reason)
{
    switch(reason)
    {
        case HMC_RUN_FAILURE_NO_ROTATION: return("no_rotation");
        case HMC_RUN_FAILURE_OBSERVER_TIMEOUT: return("observer_timeout");
        case HMC_RUN_FAILURE_OBSERVER_LOST: return("observer_lost");
        case HMC_RUN_FAILURE_RECOVERY_FAILED:
            return("observer_recovery_failed");
        case HMC_RUN_FAILURE_COMMAND_INVALID: return("command_invalid");
        case HMC_RUN_FAILURE_REGEN_OVERVOLTAGE: return("regen_overvoltage");
        case HMC_RUN_FAILURE_PROTECTION: return("protection");
        default: return("none");
    }
}

#endif  // HMC_BUILD_LEVEL_5_V2
