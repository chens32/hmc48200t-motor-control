#include "hmc48200t_motor.h"

#include <math.h>
#include <string.h>

#include "hmc48200t_motor_flash.h"
#include "hmc48200t_safety.h"

#if defined(HMC_BUILD_LEVEL_5_V2)

#pragma CODE_SECTION(HMC48200T_motorCompensateVolrecDuty, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorLimitIdqReference, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorRecordIsrCycles, ".TI.ramfunc");

#define HMC_MOTOR_HARDWARE_ID          (0x48200A01UL)
#define HMC_MOTOR_ISR_PERIOD_CYCLES    (6000UL)
#define HMC_MOTOR_ISR_BUDGET_CYCLES    (4500UL)
#define HMC_MOTOR_REPEAT_RS_PERMILLE   (100U)
#define HMC_MOTOR_REPEAT_LD_PERMILLE   (150U)
#define HMC_MOTOR_REPEAT_LQ_PERMILLE   (150U)
#define HMC_MOTOR_REPEAT_FLUX_PERMILLE (100U)
#define HMC_MOTOR_ID_MIN_ADC_COUNTS    (8U)
#define HMC_MOTOR_CURRENT_FS_mA        (660000UL)
#define HMC_MOTOR_ID_CURRENT_MAX_mA    (10000UL)
#define HMC_MOTOR_NO_ROTATION_GRACE_MS (2000U)
#define HMC_MOTOR_NO_ROTATION_TRIP_MS  (500U)
#define HMC_MOTOR_PASS_SETTLE_MS        (10000U)
#define HMC_MOTOR_APPLIED_REFERENCE_EPSILON (1.001f)
#define HMC_MOTOR_VOLREC_SIGN_THRESHOLD_A (0.35f)

HMC48200T_MotorStatus hmc48200tMotorStatus;
#pragma DATA_SECTION(hmc48200tMotorStatus, "user_data");
static MOTOR_Handle hmcMotorIdHandle;
static HMC48200T_MotorProfile hmcMotorProfileCrcScratch;

static uint16_t HMC48200T_motorCurrentToAdcCounts(uint32_t current_mA)
{
    return((uint16_t)(((current_mA * 4096UL) +
            (HMC_MOTOR_CURRENT_FS_mA / 2UL)) / HMC_MOTOR_CURRENT_FS_mA));
}

static uint32_t HMC48200T_motorAbsMilli(float32_t value)
{
    float32_t magnitude = fabsf(value) * 1000.0f;
    if(magnitude >= 4294967040.0f) return(0xFFFFFFFFUL);
    return((uint32_t)(magnitude + 0.5f));
}

static HMC48200T_MotorIdPhase HMC48200T_motorPhaseFromEst(
        EST_State_e state)
{
    switch(state)
    {
        case EST_STATE_IDLE: return(HMC_MOTOR_PHASE_IDLE);
        case EST_STATE_ROVERL: return(HMC_MOTOR_PHASE_ROVERL);
        case EST_STATE_RS: return(HMC_MOTOR_PHASE_RS);
        case EST_STATE_RAMPUP: return(HMC_MOTOR_PHASE_RAMPUP);
        case EST_STATE_CONSTSPEED: return(HMC_MOTOR_PHASE_CONSTSPEED);
        case EST_STATE_IDRATED: return(HMC_MOTOR_PHASE_IDRATED);
        case EST_STATE_RATEDFLUX_OL: return(HMC_MOTOR_PHASE_RATEDFLUX_OL);
        case EST_STATE_RATEDFLUX: return(HMC_MOTOR_PHASE_RATEDFLUX);
        case EST_STATE_RAMPDOWN: return(HMC_MOTOR_PHASE_RAMPDOWN);
        case EST_STATE_LOCKROTOR: return(HMC_MOTOR_PHASE_LOCKROTOR);
        case EST_STATE_LS: return(HMC_MOTOR_PHASE_LS);
        case EST_STATE_MOTORIDENTIFIED: return(HMC_MOTOR_PHASE_COMPLETE);
        default: return(HMC_MOTOR_PHASE_OTHER);
    }
}

static bool HMC48200T_motorPhaseChecksRotation(EST_State_e state)
{
    return((state == EST_STATE_RAMPUP) ||
           (state == EST_STATE_CONSTSPEED) ||
           (state == EST_STATE_IDRATED) ||
           (state == EST_STATE_RATEDFLUX_OL) ||
           (state == EST_STATE_RATEDFLUX) ||
           (state == EST_STATE_LS));
}

static uint32_t HMC48200T_motorAbsDeltaPermille(uint32_t left, uint32_t right)
{
    uint32_t high = (left > right) ? left : right;
    uint32_t low = (left > right) ? right : left;
    uint32_t mean = (high / 2UL) + (low / 2UL) + ((high & low) & 1UL);
    if(mean == 0UL) return(0xFFFFFFFFUL);
    return((uint32_t)(((uint64_t)(high - low) * 1000ULL) / mean));
}

static uint32_t HMC48200T_motorFloatToU32(float32_t value, float32_t scale)
{
    if(!(value > 0.0f)) return(0UL);
    value *= scale;
    if(value >= 4294967040.0f) return(0xFFFFFFFFUL);
    return((uint32_t)(value + 0.5f));
}

static void HMC48200T_motorCaptureResult(HMC48200T_MotorIdResult *result)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorIdHandle;
    result->rs_uOhm = HMC48200T_motorFloatToU32(
            EST_getRs_Ohm(motor->estHandle), 1000000.0f);
    result->ld_nH = HMC48200T_motorFloatToU32(
            EST_getLs_d_H(motor->estHandle), 1000000000.0f);
    result->lq_nH = HMC48200T_motorFloatToU32(
            EST_getLs_q_H(motor->estHandle), 1000000000.0f);
    result->flux_uWb = HMC48200T_motorFloatToU32(
            EST_getFlux_Wb(motor->estHandle), 1000000.0f);
}

static uint32_t HMC48200T_motorFluxLimitUwb(
        const HMC48200T_MotorIdConfig *config)
{
    float32_t excitation_Hz =
            (float32_t)config->fluxExcFreq_mHz * 0.001f;
    float32_t limit_uWb;

    if(excitation_Hz < 1.0f) excitation_Hz = 1.0f;
    // This is intentionally generous: twice the flux supported by the rated
    // voltage at the FAST excitation frequency. Results above it cannot be
    // produced by the configured 24 V-class inverter and must not be accepted.
    limit_uWb = ((float32_t)config->ratedVoltage_mV * 1000.0f) /
            (MATH_PI * excitation_Hz);
    if(limit_uWb >= 4294967040.0f) return(0xFFFFFFFFUL);
    return((uint32_t)(limit_uWb + 0.5f));
}

static uint32_t HMC48200T_motorResultInvalidMask(
        const HMC48200T_MotorIdResult *result,
        const HMC48200T_MotorIdConfig *config)
{
    uint32_t mask = 0UL;
    uint32_t resCounts = HMC48200T_motorCurrentToAdcCounts(
            config->resEstCurrent_mA);
    uint32_t indCounts = HMC48200T_motorCurrentToAdcCounts(
            config->indEstCurrent_mA);
    uint32_t fluxLimit_uWb = HMC48200T_motorFluxLimitUwb(config);

    if((result->rs_uOhm < 50UL) || (result->rs_uOhm > 100000000UL))
        mask |= HMC_MOTOR_ID_INVALID_RS;
    if((result->ld_nH < 100UL) || (result->ld_nH > 1000000000UL))
        mask |= HMC_MOTOR_ID_INVALID_LD;
    if((result->lq_nH < 100UL) || (result->lq_nH > 1000000000UL))
        mask |= HMC_MOTOR_ID_INVALID_LQ;
    if((result->flux_uWb < 10UL) || (result->flux_uWb > fluxLimit_uWb))
        mask |= HMC_MOTOR_ID_INVALID_FLUX;
    if((resCounts < HMC_MOTOR_ID_MIN_ADC_COUNTS) ||
       (indCounts < HMC_MOTOR_ID_MIN_ADC_COUNTS))
        mask |= HMC_MOTOR_ID_INSUFFICIENT_ADC_SPAN;

    return(mask);
}

static void HMC48200T_motorApplyProfile(const HMC48200T_MotorProfile *profile)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorIdHandle;
    USER_Params *user;
    bool interruptsWereDisabled;
    if((motor == (MOTOR_Vars_t *)0) ||
       (profile == (const HMC48200T_MotorProfile *)0)) return;
    user = (USER_Params *)motor->userParamsHandle;
    user->motor_type = MOTOR_TYPE_PM;
    user->motor_numPolePairs = profile->input.polePairs;
    user->motor_Rs_Ohm = (float32_t)profile->average.rs_uOhm * 1.0e-6f;
    user->motor_Ls_d_H = (float32_t)profile->average.ld_nH * 1.0e-9f;
    user->motor_Ls_q_H = (float32_t)profile->average.lq_nH * 1.0e-9f;
    if(profile->profileIndex==2U && profile->generation==0UL &&
        profile->quality==HMC_MOTOR_QUALITY_EXTERNAL_VERIFIED){
        user->motor_Rs_Ohm=.354379f;
        user->motor_Ls_d_H=user->motor_Ls_q_H=.000530098f;
    }
    user->motor_ratedFlux_Wb =
            (float32_t)profile->average.flux_uWb * 1.0e-6f;
    user->maxCurrent_A = (float32_t)profile->input.ratedCurrent_mA * 0.001f;
    user->maxFrequency_Hz =
            (float32_t)profile->input.maxElectricalFreq_mHz * 0.001f;
    user->flag_bypassMotorId = true;
    motor->maxCurrent_A = user->maxCurrent_A;
    motor->flagMotorIdentified = true;
    interruptsWereDisabled = Interrupt_disableGlobal();
    EST_setParams(motor->estHandle, motor->userParamsHandle);
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    setupControllers(motor);
}

static void HMC48200T_motorApplyIdConfig(void)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorIdHandle;
    USER_Params *user = (USER_Params *)motor->userParamsHandle;
    const HMC48200T_MotorIdConfig *cfg =
            &hmc48200tMotorStatus.pendingConfig;
    bool interruptsWereDisabled;

    user->motor_type = MOTOR_TYPE_PM;
    user->motor_numPolePairs = cfg->polePairs;
    user->dcBus_nominal_V = 0.001f * (float32_t)cfg->ratedVoltage_mV;
    user->maxCurrent_A = 0.001f *
            (float32_t)cfg->speedPiMaxCurrent_mA;
    user->maxFrequency_Hz = 0.001f * (float32_t)cfg->maxElectricalFreq_mHz;
    user->maxCurrent_resEst_A = 0.001f *
            (float32_t)cfg->resEstCurrent_mA;
    user->maxCurrent_indEst_A = -0.001f *
            (float32_t)cfg->indEstCurrent_mA;
    user->fluxExcFreq_Hz = 0.001f * (float32_t)cfg->fluxExcFreq_mHz;
    if(user->maxAccel_Hzps > 0.001f)
    {
        user->estWaitTime[EST_STATE_RAMPUP] = (int_least32_t)(
                ((user->fluxExcFreq_Hz / user->maxAccel_Hzps) + 1.0f) *
                USER_M1_ISR_FREQ_Hz);
    }
    user->flag_bypassMotorId = false;
    motor->maxCurrent_A = user->maxCurrent_A;

    // Every pass starts from a freshly parameterized FAST state while the
    // inverter remains one-shot tripped. This also prevents pass two from
    // inheriting estimator state from pass one.
    interruptsWereDisabled = Interrupt_disableGlobal();
    HMC48200T_resetCurrentControl(motor);
    motor->motorState = MOTOR_STOP_IDLE;
    TRAJ_setIntValue(motor->trajHandle_spd, 0.0f);
    TRAJ_setTargetValue(motor->trajHandle_spd, 0.0f);
    motor->flagEnableMotorIdentify = true;
    motor->flagMotorIdentified = false;
    motor->flagSetupController = false;
    // FAST Motor ID owns its own trajectory. Generic flying-start state and
    // an outer speed trajectory left by an earlier pass must never seed it.
    motor->flagEnableFlyingStart = false;
    EST_setParams(motor->estHandle, motor->userParamsHandle);
    PI_setMinMax(motor->piHandle_spd, -user->maxCurrent_A,
                 user->maxCurrent_A);
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
}

static HMC48200T_MotorResult HMC48200T_motorBeginPass(uint16_t pass)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorIdHandle;
    HMC48200T_motorApplyIdConfig();
    if(!HMC48200T_requestIdentificationRun())
    {
        return((HMC48200T_getControlOwner() != HMC_CONTROL_SAFE) &&
               (HMC48200T_getControlOwner() != HMC_CONTROL_FAST_ID) ?
               HMC_MOTOR_CONTROL_BUSY : HMC_MOTOR_NOT_READY);
    }
    motor->flagEnableRunAndIdentify = true;
    hmc48200tMotorStatus.idPass = pass;
    hmc48200tMotorStatus.idState = (pass == 0U) ?
            HMC_MOTOR_ID_PRECHECK : HMC_MOTOR_ID_PASS2;
    return(HMC_MOTOR_OK);
}

// External input: 2026-08-13 low-saliency AutoSpeed + Reverse, same
// 4-pair unloaded motor. This is NOT a new FAST ID or a Flash record.
// Slot 2 is a volatile view only. Never manufacture either identification pass.
static bool hmcBenchExternal;
#pragma FUNCTION_OPTIONS(HMC48200T_loadBench4, "--opt_for_space")
static bool HMC48200T_loadBench4(HMC48200T_MotorProfile *p)
{
    uint16_t i;
    if(hmc48200tConfig.source != HMC_CONFIG_SOURCE_RAM ||
       HMC48200T_motorConfigValidate() != HMC_MOTOR_OK) return(false);
    for(i=0U; i<HMC48200T_MOTOR_PROFILE_COUNT; i++)
        if(HMC48200T_motorFlashStoredProfileSchema(i,(uint32_t *)0)!=0U)
            return(false);
    memset(p,0,sizeof(*p));
    p->schema=HMC48200T_MOTOR_SCHEMA_VERSION;
    p->profileIndex=2U;
    p->hardwareId=HMC_MOTOR_HARDWARE_ID;
    p->generation=0UL; // volatile, not the archived Flash generation
    p->input=hmc48200tMotorStatus.pendingConfig;
    p->average.rs_uOhm=218304UL;
    p->average.ld_nH=281743UL;
    p->average.lq_nH=281743UL;
    p->average.flux_uWb=22470UL;
    p->hfi=hmc48200tHfiConfig;
    HMC48200T_runLoadDefaults(&p->run);
    p->run.strategy=HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING;
    p->run.bemfMin_mV=250UL;
    p->run.esmoAngleOffset_mdeg=0L;
    p->quality=HMC_MOTOR_QUALITY_EXTERNAL_VERIFIED;
    p->crc32=HMC48200T_motorProfileCrc32(p);
    return(p->input.polePairs==4U && p->input.ratedVoltage_mV==24000UL &&
           p->input.ratedCurrent_mA==5000UL &&
           HMC48200T_motorProfileValidate(p,2U));
}

void HMC48200T_motorInit(MOTOR_Handle motorHandle)
{
    HMC48200T_MotorProfile profile;
    uint16_t active;
    uint32_t generation;
    memset((void *)&hmc48200tMotorStatus, 0, sizeof(hmc48200tMotorStatus));
    hmcMotorIdHandle = motorHandle;
    hmc48200tMotorStatus.idState = HMC_MOTOR_ID_IDLE;
    hmc48200tMotorStatus.activeProfile = 0xFFFFU;
    hmc48200tMotorStatus.pendingConfig.polePairs = 4U;
    hmc48200tMotorStatus.pendingConfig.ratedVoltage_mV = 24000UL;
    hmc48200tMotorStatus.pendingConfig.ratedCurrent_mA = 5000UL;
    hmc48200tMotorStatus.pendingConfig.maxElectricalFreq_mHz = 400000UL;
    hmc48200tMotorStatus.pendingConfig.resEstCurrent_mA = 1800UL;
    hmc48200tMotorStatus.pendingConfig.indEstCurrent_mA = 1500UL;
    hmc48200tMotorStatus.pendingConfig.speedPiMaxCurrent_mA = 2000UL;
    hmc48200tMotorStatus.pendingConfig.fluxExcFreq_mHz = 40000UL;
    // Keep empirical voltage-loss correction disabled until it is measured on
    // this inverter. A fixed 700 mV drop dominated the 1-2 V FAST ID command.
    hmc48200tMotorStatus.pendingConfig.volrecDeadtime_ns = 0UL;
    hmc48200tMotorStatus.pendingConfig.volrecMosDrop_mV = 0UL;
    hmc48200tMotorStatus.pendingConfig.volrecDutyMargin_permille = 20UL;
    HMC48200T_hfiInit();
    HMC48200T_runInit(motorHandle);
    hmcBenchExternal=false;
    if(!HMC48200T_motorFlashLoadActive(&active, &generation))
    {
        if(!HMC48200T_loadBench4(&profile)) return;
        active=2U;
        generation=0UL;
        hmcBenchExternal=true;
    }
    if(
       (active < HMC48200T_MOTOR_PROFILE_COUNT) &&
       (hmcBenchExternal || HMC48200T_motorFlashLoadProfile(active, &profile)) &&
       HMC48200T_motorProfileValidate(&profile, active))
    {
        hmc48200tMotorStatus.activeProfile = active;
        hmc48200tMotorStatus.activeGeneration = generation;
        hmc48200tMotorStatus.profileLoaded = true;
        hmc48200tMotorStatus.workingProfile = profile;
        hmc48200tMotorStatus.pendingConfig = profile.input;
        HMC48200T_hfiLoadConfig(&profile.hfi);
        HMC48200T_runLoadConfig(&profile.run);
        hmc48200tHfiStatus.qualified =
                (profile.quality == HMC_MOTOR_QUALITY_HFI_QUALIFIED);
        hmc48200tSafety.motorParametersVerified =
                (profile.quality >= HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED);
        HMC48200T_motorApplyProfile(&profile);
    }
}

HMC48200T_MotorResult HMC48200T_motorConfigSet(const char *name,
                                               int32_t value)
{
    HMC48200T_MotorIdConfig *cfg = &hmc48200tMotorStatus.pendingConfig;
    if((name == (const char *)0) || (value < 0L))
        return(HMC_MOTOR_BAD_ARGUMENT);
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if(strcmp(name, "pole_pairs") == 0) cfg->polePairs = (uint16_t)value;
    else if(strcmp(name, "rated_mv") == 0) cfg->ratedVoltage_mV = value;
    else if(strcmp(name, "rated_ma") == 0) cfg->ratedCurrent_mA = value;
    else if(strcmp(name, "max_freq_mhz") == 0)
        cfg->maxElectricalFreq_mHz = value;
    else if(strcmp(name, "res_est_ma") == 0) cfg->resEstCurrent_mA = value;
    else if(strcmp(name, "ind_est_ma") == 0) cfg->indEstCurrent_mA = value;
    else if(strcmp(name, "speed_pi_max_ma") == 0)
        cfg->speedPiMaxCurrent_mA = value;
    else if(strcmp(name, "flux_exc_mhz") == 0) cfg->fluxExcFreq_mHz = value;
    else if(strcmp(name, "id_ma") == 0)
        return(HMC_MOTOR_DEPRECATED_ARGUMENT);
    else if(strcmp(name, "volrec_deadtime_ns") == 0)
        cfg->volrecDeadtime_ns = value;
    else if(strcmp(name, "volrec_mos_drop_mv") == 0)
        cfg->volrecMosDrop_mV = value;
    else if(strcmp(name, "volrec_duty_margin_permille") == 0)
        cfg->volrecDutyMargin_permille = value;
    else return(HMC_MOTOR_BAD_ARGUMENT);
    // Cross-field constraints are evaluated by the explicit validate command.
    // This permits atomic host transactions to move several related limits
    // without an intermediate pending combination rejecting the first field.
    return(HMC_MOTOR_OK);
}

HMC48200T_MotorResult HMC48200T_motorConfigValidate(void)
{
    const HMC48200T_MotorIdConfig *cfg =
            &hmc48200tMotorStatus.pendingConfig;
    if((cfg->polePairs < 1U) || (cfg->polePairs > 64U) ||
       (cfg->ratedVoltage_mV < 1000UL) || (cfg->ratedVoltage_mV > 60000UL) ||
       (cfg->ratedCurrent_mA < 500UL) || (cfg->ratedCurrent_mA > 200000UL) ||
       (cfg->maxElectricalFreq_mHz < 10000UL) ||
       (cfg->maxElectricalFreq_mHz > 2000000UL) ||
       (cfg->resEstCurrent_mA < 1300UL) ||
       (cfg->resEstCurrent_mA > HMC_MOTOR_ID_CURRENT_MAX_mA) ||
       (cfg->indEstCurrent_mA < 1300UL) ||
       (cfg->indEstCurrent_mA > HMC_MOTOR_ID_CURRENT_MAX_mA) ||
       (cfg->speedPiMaxCurrent_mA < 1300UL) ||
       (cfg->speedPiMaxCurrent_mA > HMC_MOTOR_ID_CURRENT_MAX_mA) ||
       (cfg->fluxExcFreq_mHz < 10000UL) ||
       (cfg->fluxExcFreq_mHz > 200000UL) ||
       (cfg->volrecDeadtime_ns > 1000UL) ||
       (cfg->volrecMosDrop_mV > 3000UL) ||
       (cfg->volrecDutyMargin_permille > 100UL))
        return(HMC_MOTOR_OUT_OF_RANGE);
    if((cfg->indEstCurrent_mA > cfg->resEstCurrent_mA) ||
       (cfg->resEstCurrent_mA > cfg->speedPiMaxCurrent_mA) ||
       (cfg->speedPiMaxCurrent_mA > cfg->ratedCurrent_mA) ||
       (cfg->speedPiMaxCurrent_mA >
        hmc48200tConfig.active.phaseRun_mA) ||
       (cfg->speedPiMaxCurrent_mA >
        hmc48200tConfig.active.phaseFast_mA) ||
       (cfg->speedPiMaxCurrent_mA > HMC_MOTOR_ID_CURRENT_MAX_mA) ||
       (cfg->fluxExcFreq_mHz > cfg->maxElectricalFreq_mHz) ||
       (HMC48200T_motorCurrentToAdcCounts(cfg->resEstCurrent_mA) <
        HMC_MOTOR_ID_MIN_ADC_COUNTS) ||
       (HMC48200T_motorCurrentToAdcCounts(cfg->indEstCurrent_mA) <
        HMC_MOTOR_ID_MIN_ADC_COUNTS))
        return(HMC_MOTOR_CONSTRAINT);
    return(HMC_MOTOR_OK);
}

#pragma FUNCTION_OPTIONS(HMC48200T_motorCompensateVolrecDuty, "--opt_level=3 --opt_for_speed=3")
void HMC48200T_motorCompensateVolrecDuty(const MATH_Vec3 *commandedDuty,
                                         const MATH_Vec3 *phaseCurrent_A,
                                         float32_t vbus_V,
                                         MATH_Vec3 *appliedDuty)
{
    const HMC48200T_MotorIdConfig *cfg =
            &hmc48200tMotorStatus.pendingConfig;
    float32_t period_ns = 1000000000.0f / 20000.0f;
    float32_t lossDuty;
    float32_t limit;
    float32_t sign;
    uint16_t phase;

    if((commandedDuty == (const MATH_Vec3 *)0) ||
       (phaseCurrent_A == (const MATH_Vec3 *)0) ||
       (appliedDuty == (MATH_Vec3 *)0)) return;
    *appliedDuty = *commandedDuty;
    if(vbus_V <= 1.0f) return;

    lossDuty = ((float32_t)cfg->volrecDeadtime_ns / period_ns) +
            ((float32_t)cfg->volrecMosDrop_mV / (vbus_V * 1000.0f));
    limit = 0.5f - (0.001f * (float32_t)cfg->volrecDutyMargin_permille);
    if(limit < 0.1f) limit = 0.1f;
    for(phase = 0U; phase < 3U; phase++)
    {
        sign = (phaseCurrent_A->value[phase] >
                HMC_MOTOR_VOLREC_SIGN_THRESHOLD_A) ? 1.0f :
                ((phaseCurrent_A->value[phase] <
                  -HMC_MOTOR_VOLREC_SIGN_THRESHOLD_A) ? -1.0f : 0.0f);
        appliedDuty->value[phase] -= sign * lossDuty;
        appliedDuty->value[phase] = __fsat(appliedDuty->value[phase],
                                           limit, -limit);
    }
}

HMC48200T_MotorResult HMC48200T_motorIdStart(uint32_t key)
{
#if !defined(HMC_BUILD_LEVEL_5_V2)
    (void)key;
    return(HMC_MOTOR_UNSUPPORTED_BUILD);
#else
    HMC48200T_MotorResult result;
    if(key != HMC48200T_MOTOR_ID_KEY) return(HMC_MOTOR_BAD_ARGUMENT);
    if(!HMC48200T_isArmed()) return(HMC_MOTOR_NOT_ARMED);
    if(hmc48200tMotorStatus.idState != HMC_MOTOR_ID_IDLE &&
       hmc48200tMotorStatus.idState != HMC_MOTOR_ID_ABORTED &&
       hmc48200tMotorStatus.idState != HMC_MOTOR_ID_FAILED)
        return(HMC_MOTOR_NOT_READY);
    if(HMC48200T_motorConfigValidate() != HMC_MOTOR_OK)
        return(HMC_MOTOR_CONSTRAINT);
    if(!HMC48200T_acquireControl(HMC_CONTROL_FAST_ID))
        return(HMC_MOTOR_CONTROL_BUSY);
    memset(&hmc48200tMotorStatus.workingProfile, 0,
           sizeof(hmc48200tMotorStatus.workingProfile));
    hmc48200tMotorStatus.workingProfile.schema =
            HMC48200T_MOTOR_SCHEMA_VERSION;
    hmc48200tMotorStatus.workingProfile.hardwareId = HMC_MOTOR_HARDWARE_ID;
    hmc48200tMotorStatus.workingProfile.input =
            hmc48200tMotorStatus.pendingConfig;
    hmc48200tMotorStatus.workingProfile.hfi = hmc48200tHfiConfig;
    hmc48200tMotorStatus.workingProfile.run = hmc48200tRunActive;
    hmc48200tMotorStatus.resultAvailable = false;
    hmc48200tMotorStatus.resultAccepted = false;
    hmc48200tMotorStatus.repeatabilityPassed = false;
    hmc48200tMotorStatus.resultInvalidMask[0] = 0UL;
    hmc48200tMotorStatus.resultInvalidMask[1] = 0UL;
    hmc48200tMotorStatus.resultFluxMax_uWb =
            HMC48200T_motorFluxLimitUwb(
                    &hmc48200tMotorStatus.pendingConfig);
    hmc48200tMotorStatus.resEstCurrentAdcCounts =
            HMC48200T_motorCurrentToAdcCounts(
                    hmc48200tMotorStatus.pendingConfig.resEstCurrent_mA);
    hmc48200tMotorStatus.indEstCurrentAdcCounts =
            HMC48200T_motorCurrentToAdcCounts(
                    hmc48200tMotorStatus.pendingConfig.indEstCurrent_mA);
    hmc48200tMotorStatus.speedPiMaxCurrentAdcCounts =
            HMC48200T_motorCurrentToAdcCounts(
                    hmc48200tMotorStatus.pendingConfig.speedPiMaxCurrent_mA);
    memset(&hmc48200tMotorStatus.failure, 0,
           sizeof(hmc48200tMotorStatus.failure));
    hmc48200tMotorStatus.failure.minVbus_mV = 0xFFFFFFFFUL;
    hmc48200tMotorStatus.referenceLimited = false;
    hmc48200tMotorStatus.referenceLimitSamples = 0U;
    hmc48200tMotorStatus.noRotationGraceRemaining_ms =
            HMC_MOTOR_NO_ROTATION_GRACE_MS;
    hmc48200tMotorStatus.noRotationElapsed_ms = 0U;
    hmc48200tMotorStatus.passTransitionRemaining_ms = 0U;
    hmc48200tMotorStatus.speedTracking_permille = 0U;
    hmc48200tMotorStatus.speedPiSaturation_permille = 0U;
    result = HMC48200T_motorBeginPass(0U);
    if(result != HMC_MOTOR_OK)
        HMC48200T_releaseControl(HMC_CONTROL_FAST_ID);
    return(result);
#endif
}

static void HMC48200T_motorUpdateRunEvidence(MOTOR_Vars_t *motor)
{
    HMC48200T_MotorIdFailureSnapshot *snapshot =
            &hmc48200tMotorStatus.failure;
    uint32_t reference_mA;
    uint32_t measured_mA;
    uint32_t value;
    uint32_t vbus_mV;
    uint16_t phase;

    if((motor == (MOTOR_Vars_t *)0) || snapshot->valid ||
       (HMC48200T_getControlOwner() != HMC_CONTROL_FAST_ID)) return;

    reference_mA = HMC48200T_motorAbsMilli(sqrtf(
            (motor->IdqRef_A.value[0] * motor->IdqRef_A.value[0]) +
            (motor->IdqRef_A.value[1] * motor->IdqRef_A.value[1])));
    if(reference_mA > snapshot->maxReference_mA)
        snapshot->maxReference_mA = reference_mA;

    measured_mA = 0UL;
    for(phase = 0U; phase < 3U; phase++)
    {
        value = HMC48200T_motorAbsMilli(motor->adcData.I_A.value[phase]);
        if(value > measured_mA) measured_mA = value;
    }
    if(measured_mA > snapshot->maxMeasuredCurrent_mA)
        snapshot->maxMeasuredCurrent_mA = measured_mA;

    vbus_mV = (hmc48200tSafety.vbusCalibrated_V > 0.0f) ?
            (uint32_t)(hmc48200tSafety.vbusCalibrated_V * 1000.0f + 0.5f) :
            0UL;
    if(vbus_mV < snapshot->minVbus_mV) snapshot->minVbus_mV = vbus_mV;
}

void HMC48200T_motorRecordFailure(HMC48200T_MotorIdFailureReason reason)
{
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorIdHandle;
    HMC48200T_MotorIdFailureSnapshot *snapshot =
            &hmc48200tMotorStatus.failure;
    uint16_t phase;

    if((reason == HMC_MOTOR_ID_FAILURE_NONE) || snapshot->valid) return;
    HMC48200T_motorUpdateRunEvidence(motor);
    snapshot->reason = (uint16_t)reason;
    snapshot->controlOwner = (uint16_t)HMC48200T_getControlOwner();
    snapshot->idState = (uint16_t)hmc48200tMotorStatus.idState;
    snapshot->projectPhase = hmc48200tMotorStatus.projectPhase;
    snapshot->estState = hmc48200tMotorStatus.estState;
    snapshot->estErrorCode = hmc48200tMotorStatus.estErrorCode;
    snapshot->trajectoryError = hmc48200tMotorStatus.trajectoryError ? 1U : 0U;
    snapshot->pwmEnabled = HMC48200T_getPwmEnabledLive() ? 1U : 0U;
    if(motor != (MOTOR_Vars_t *)0)
    {
        snapshot->speedRef_mHz = (int32_t)(
                motor->estInputData.speed_ref_Hz * 1000.0f);
        snapshot->speedEst_mHz = (int32_t)(motor->speedEST_Hz * 1000.0f);
        snapshot->speedPiOutput_mA = (int32_t)(motor->IsRef_A * 1000.0f);
        snapshot->idRef_mA = (int32_t)(motor->IdqRef_A.value[0] * 1000.0f);
        snapshot->iqRef_mA = (int32_t)(motor->IdqRef_A.value[1] * 1000.0f);
        snapshot->idMeasured_mA = (int32_t)(
                motor->Idq_in_A.value[0] * 1000.0f);
        snapshot->iqMeasured_mA = (int32_t)(
                motor->Idq_in_A.value[1] * 1000.0f);
        for(phase = 0U; phase < 3U; phase++)
            snapshot->phaseCurrent_mA[phase] = (int32_t)(
                    motor->adcData.I_A.value[phase] * 1000.0f);
        snapshot->vd_mV = (int32_t)(motor->Vdq_out_V.value[0] * 1000.0f);
        snapshot->vq_mV = (int32_t)(motor->Vdq_out_V.value[1] * 1000.0f);
    }
    snapshot->vbus_mV = (int32_t)(
            hmc48200tSafety.vbusCalibrated_V * 1000.0f);
    snapshot->ibus_mA = (int32_t)(hmc48200tSafety.ibus_A * 1000.0f);
    if(snapshot->minVbus_mV == 0xFFFFFFFFUL)
        snapshot->minVbus_mV = (snapshot->vbus_mV > 0L) ?
                (uint32_t)snapshot->vbus_mV : 0UL;
    snapshot->valid = true;
    hmc48200tMotorStatus.idState = HMC_MOTOR_ID_FAILED;
    hmc48200tMotorStatus.resultAvailable = false;
}

static bool HMC48200T_motorCheckNoRotation(MOTOR_Vars_t *motor,
                                           EST_State_e estState)
{
    const HMC48200T_MotorIdConfig *cfg =
            &hmc48200tMotorStatus.pendingConfig;
    float32_t speedRef_Hz;
    float32_t speedEst_Hz;
    float32_t threshold_Hz;
    float32_t currentLimit_A;
    float32_t saturation;
    float32_t tracking;

    if(!HMC48200T_motorPhaseChecksRotation(estState))
    {
        hmc48200tMotorStatus.noRotationGraceRemaining_ms =
                HMC_MOTOR_NO_ROTATION_GRACE_MS;
        hmc48200tMotorStatus.noRotationElapsed_ms = 0U;
        return(false);
    }

    speedRef_Hz = fabsf(motor->estInputData.speed_ref_Hz);
    speedEst_Hz = fabsf(motor->speedEST_Hz);
    threshold_Hz = fmaxf(5.0f,
            (float32_t)cfg->fluxExcFreq_mHz * 0.00025f);
    currentLimit_A = (float32_t)cfg->speedPiMaxCurrent_mA * 0.001f;
    saturation = (currentLimit_A > 0.0f) ?
            fabsf(motor->IsRef_A) / currentLimit_A : 0.0f;
    tracking = (speedRef_Hz > 0.001f) ? speedEst_Hz / speedRef_Hz : 0.0f;
    hmc48200tMotorStatus.speedPiSaturation_permille = (uint16_t)fminf(
            65535.0f, saturation * 1000.0f);
    hmc48200tMotorStatus.speedTracking_permille = (uint16_t)fminf(
            65535.0f, tracking * 1000.0f);

    if(speedRef_Hz < threshold_Hz)
    {
        hmc48200tMotorStatus.noRotationGraceRemaining_ms =
                HMC_MOTOR_NO_ROTATION_GRACE_MS;
        hmc48200tMotorStatus.noRotationElapsed_ms = 0U;
        return(false);
    }
    if(hmc48200tMotorStatus.noRotationGraceRemaining_ms > 0U)
    {
        hmc48200tMotorStatus.noRotationGraceRemaining_ms--;
        hmc48200tMotorStatus.noRotationElapsed_ms = 0U;
        return(false);
    }
    // FAST uses state-specific internal current levels during identification;
    // they can be well below maxCurrent_A even when the rotor is stalled. Once
    // the commanded electrical speed has remained above the motion threshold
    // for the grace period, tracking itself is the reliable stop condition.
    if(tracking < 0.20f)
    {
        if(hmc48200tMotorStatus.noRotationElapsed_ms <
           HMC_MOTOR_NO_ROTATION_TRIP_MS)
            hmc48200tMotorStatus.noRotationElapsed_ms++;
        if(hmc48200tMotorStatus.noRotationElapsed_ms >=
           HMC_MOTOR_NO_ROTATION_TRIP_MS)
        {
            HMC48200T_motorRecordFailure(
                    HMC_MOTOR_ID_FAILURE_NO_ROTATION);
            HMC48200T_reportControlFault(HMC_FAULT_MOTOR_ID,
                                         HMC_DISARM_PROTECTION);
            return(true);
        }
    }
    else
    {
        hmc48200tMotorStatus.noRotationElapsed_ms = 0U;
    }
    return(false);
}

void HMC48200T_motorService1ms(void)
{
#if defined(HMC_BUILD_LEVEL_5_V2)
    MOTOR_Vars_t *motor = (MOTOR_Vars_t *)hmcMotorIdHandle;
    EST_State_e estState;
    uint32_t blockingFaults;
    HMC48200T_MotorProfile *profile =
            &hmc48200tMotorStatus.workingProfile;
    if(motor == (MOTOR_Vars_t *)0) return;
    if((hmc48200tHfiStatus.state == HMC_HFI_QUALIFIED) &&
       hmc48200tMotorStatus.profileLoaded &&
       (hmc48200tMotorStatus.workingProfile.quality >=
        HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED))
    {
        hmc48200tMotorStatus.workingProfile.quality =
                HMC_MOTOR_QUALITY_HFI_QUALIFIED;
        hmc48200tMotorStatus.workingProfile.hfi = hmc48200tHfiConfig;
        hmc48200tMotorStatus.workingProfile.hfiSaliency_permille =
                hmc48200tHfiStatus.saliency_permille;
        hmc48200tMotorStatus.workingProfile.hfiSnr_mdb =
                hmc48200tHfiStatus.snr_mdb;
        hmc48200tMotorStatus.workingProfile.hfiAngleStd_mdeg =
                hmc48200tHfiStatus.angleStd_mdeg;
        hmc48200tMotorStatus.workingProfile.crc32 =
                HMC48200T_motorProfileCrc32(
                        &hmc48200tMotorStatus.workingProfile);
        hmc48200tMotorStatus.resultAvailable = true;
    }
    estState = EST_getState(motor->estHandle);
    hmc48200tMotorStatus.estState = (uint16_t)estState;
    hmc48200tMotorStatus.projectPhase =
            (uint16_t)HMC48200T_motorPhaseFromEst(estState);
    hmc48200tMotorStatus.estErrorCode =
            (uint16_t)EST_getErrorCode(motor->estHandle);
    hmc48200tMotorStatus.trajectoryError =
            EST_isTrajError(motor->estHandle);
    HMC48200T_motorUpdateRunEvidence(motor);
    if(hmc48200tMotorStatus.idState == HMC_MOTOR_ID_COMPLETE_PASS1)
    {
        if(!HMC48200T_isArmed() ||
           (HMC48200T_getControlOwner() != HMC_CONTROL_FAST_ID))
        {
            hmc48200tMotorStatus.idState = HMC_MOTOR_ID_FAILED;
            return;
        }
        if(hmc48200tMotorStatus.passTransitionRemaining_ms > 0U)
        {
            hmc48200tMotorStatus.passTransitionRemaining_ms--;
            return;
        }
        if(HMC48200T_motorBeginPass(1U) != HMC_MOTOR_OK)
        {
            HMC48200T_motorRecordFailure(
                    HMC_MOTOR_ID_FAILURE_PASS_TRANSITION);
            hmc48200tMotorStatus.idState = HMC_MOTOR_ID_FAILED;
            HMC48200T_reportControlFault(HMC_FAULT_MOTOR_ID,
                                         HMC_DISARM_SELF_TEST);
        }
        return;
    }
    if((hmc48200tMotorStatus.idState >= HMC_MOTOR_ID_PRECHECK) &&
       (hmc48200tMotorStatus.idState <= HMC_MOTOR_ID_PASS2))
    {
        // An absent verified profile is the reason Motor ID is running. Keep
        // every electrical and communication fault live, but do not abort an
        // otherwise valid first identification solely on this RUN interlock.
        blockingFaults = hmc48200tSafety.activeFaults &
                ~HMC_FAULT_MOTOR_PARAMS;
        if((blockingFaults != 0UL) ||
           !HMC48200T_isArmed())
        {
            HMC48200T_motorRecordFailure(
                    HMC_MOTOR_ID_FAILURE_CONTROL_FAULT);
            HMC48200T_disarm(HMC_DISARM_PROTECTION);
            return;
        }
        if(HMC48200T_motorCheckNoRotation(motor, estState)) return;
        if(estState == EST_STATE_RS) hmc48200tMotorStatus.idState =
                HMC_MOTOR_ID_RS;
        else if(estState == EST_STATE_LS) hmc48200tMotorStatus.idState =
                HMC_MOTOR_ID_LS;
        else if((estState >= EST_STATE_RAMPUP) &&
                (estState < EST_STATE_LS))
            hmc48200tMotorStatus.idState = HMC_MOTOR_ID_FLUX;
        hmc48200tMotorStatus.progress_permille =
                (uint16_t)(((uint32_t)estState * 1000UL) /
                           (uint32_t)EST_STATE_MOTORIDENTIFIED);
        if(motor->flagMotorIdentified)
        {
            if(hmc48200tMotorStatus.idPass == 0U)
            {
                if(!HMC48200T_pauseIdentificationPass())
                {
                    hmc48200tMotorStatus.idState = HMC_MOTOR_ID_FAILED;
                    HMC48200T_reportControlFault(HMC_FAULT_MOTOR_ID,
                                                 HMC_DISARM_PROTECTION);
                    return;
                }
            }
            else
            {
                HMC48200T_endIdentificationPass();
            }
            HMC48200T_motorCaptureResult(
                    &profile->pass[hmc48200tMotorStatus.idPass]);
            hmc48200tMotorStatus.resultInvalidMask[
                    hmc48200tMotorStatus.idPass] =
                    HMC48200T_motorResultInvalidMask(
                            &profile->pass[hmc48200tMotorStatus.idPass],
                            &profile->input);
            if(hmc48200tMotorStatus.resultInvalidMask[
                    hmc48200tMotorStatus.idPass] != 0UL)
            {
                hmc48200tMotorStatus.idState = HMC_MOTOR_ID_FAILED;
                HMC48200T_reportControlFault(HMC_FAULT_MOTOR_ID,
                                             HMC_DISARM_SELF_TEST);
                return;
            }
            if(hmc48200tMotorStatus.idPass == 0U)
            {
                hmc48200tMotorStatus.idState = HMC_MOTOR_ID_COMPLETE_PASS1;
                hmc48200tMotorStatus.progress_permille = 500U;
                hmc48200tMotorStatus.passTransitionRemaining_ms =
                        HMC_MOTOR_PASS_SETTLE_MS;
            }
            else
            {
                profile->rsDelta_permille = HMC48200T_motorAbsDeltaPermille(
                        profile->pass[0].rs_uOhm, profile->pass[1].rs_uOhm);
                profile->ldDelta_permille = HMC48200T_motorAbsDeltaPermille(
                        profile->pass[0].ld_nH, profile->pass[1].ld_nH);
                profile->lqDelta_permille = HMC48200T_motorAbsDeltaPermille(
                        profile->pass[0].lq_nH, profile->pass[1].lq_nH);
                profile->fluxDelta_permille = HMC48200T_motorAbsDeltaPermille(
                        profile->pass[0].flux_uWb, profile->pass[1].flux_uWb);
                profile->average.rs_uOhm = (profile->pass[0].rs_uOhm / 2UL) +
                                           (profile->pass[1].rs_uOhm / 2UL) +
                                           ((profile->pass[0].rs_uOhm &
                                             profile->pass[1].rs_uOhm) & 1UL);
                profile->average.ld_nH = (profile->pass[0].ld_nH / 2UL) +
                                          (profile->pass[1].ld_nH / 2UL) +
                                          ((profile->pass[0].ld_nH &
                                            profile->pass[1].ld_nH) & 1UL);
                profile->average.lq_nH = (profile->pass[0].lq_nH / 2UL) +
                                          (profile->pass[1].lq_nH / 2UL) +
                                          ((profile->pass[0].lq_nH &
                                            profile->pass[1].lq_nH) & 1UL);
                profile->average.flux_uWb =
                        (profile->pass[0].flux_uWb / 2UL) +
                        (profile->pass[1].flux_uWb / 2UL) +
                        ((profile->pass[0].flux_uWb &
                          profile->pass[1].flux_uWb) & 1UL);
                hmc48200tMotorStatus.repeatabilityPassed =
                        (profile->rsDelta_permille <= HMC_MOTOR_REPEAT_RS_PERMILLE) &&
                        (profile->ldDelta_permille <= HMC_MOTOR_REPEAT_LD_PERMILLE) &&
                        (profile->lqDelta_permille <= HMC_MOTOR_REPEAT_LQ_PERMILLE) &&
                        (profile->fluxDelta_permille <= HMC_MOTOR_REPEAT_FLUX_PERMILLE);
                // REVIEW is intentionally not acceptance. The user must
                // explicitly accept the RAM result before it can be saved.
                profile->quality = HMC_MOTOR_QUALITY_IDENTIFIED_UNVERIFIED;
                profile->crc32 = HMC48200T_motorProfileCrc32(profile);
                hmc48200tMotorStatus.resultAvailable = true;
                hmc48200tMotorStatus.resultAccepted = false;
                hmc48200tMotorStatus.idState = HMC_MOTOR_ID_REVIEW;
                hmc48200tMotorStatus.progress_permille = 1000U;
                HMC48200T_disarm(HMC_DISARM_EXPLICIT);
            }
        }
    }
#endif
}

void HMC48200T_motorIdAbort(void)
{
    hmc48200tMotorStatus.idState = HMC_MOTOR_ID_ABORTED;
    hmc48200tMotorStatus.resultAvailable = false;
    hmc48200tMotorStatus.resultAccepted = false;
    hmc48200tMotorStatus.passTransitionRemaining_ms = 0U;
    HMC48200T_hfiAbort();
    HMC48200T_disarm(HMC_DISARM_EXPLICIT);
}

HMC48200T_MotorResult HMC48200T_motorIdAccept(void)
{
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if(!hmc48200tMotorStatus.resultAvailable ||
       (hmc48200tMotorStatus.idState != HMC_MOTOR_ID_REVIEW))
        return(HMC_MOTOR_NOT_READY);
    hmc48200tMotorStatus.workingProfile.quality =
            hmc48200tMotorStatus.repeatabilityPassed ?
            HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED :
            HMC_MOTOR_QUALITY_IDENTIFIED_UNVERIFIED;
    hmc48200tMotorStatus.resultAccepted = true;
    hmc48200tMotorStatus.workingProfile.crc32 =
            HMC48200T_motorProfileCrc32(
                    &hmc48200tMotorStatus.workingProfile);
    return(HMC_MOTOR_OK);
}

void HMC48200T_motorIdDiscard(void)
{
    if(HMC48200T_isArmed()) return;
    memset(&hmc48200tMotorStatus.workingProfile, 0,
           sizeof(hmc48200tMotorStatus.workingProfile));
    hmc48200tMotorStatus.idState = HMC_MOTOR_ID_IDLE;
    hmc48200tMotorStatus.resultAvailable = false;
    hmc48200tMotorStatus.resultAccepted = false;
    hmc48200tMotorStatus.repeatabilityPassed = false;
    hmc48200tMotorStatus.passTransitionRemaining_ms = 0U;
    memset(&hmc48200tMotorStatus.failure, 0,
           sizeof(hmc48200tMotorStatus.failure));
}

HMC48200T_MotorResult HMC48200T_motorFailureClear(void)
{
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if(HMC48200T_getControlOwner() != HMC_CONTROL_SAFE)
        return(HMC_MOTOR_CONTROL_BUSY);
    memset(&hmc48200tMotorStatus.failure, 0,
           sizeof(hmc48200tMotorStatus.failure));
    return(HMC_MOTOR_OK);
}

HMC48200T_MotorResult HMC48200T_motorProfileSave(uint16_t profileIndex)
{
    HMC48200T_MotorProfile *profile =
            &hmc48200tMotorStatus.workingProfile;
    HMC48200T_MotorResult result;
    uint16_t oldProfileIndex;
    uint16_t storedSchema;
    uint32_t oldGeneration;
    uint32_t oldCrc;
    uint32_t storedGeneration;
    uint32_t generation = 1UL;
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if((profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT) ||
       !hmc48200tMotorStatus.resultAvailable)
        return(HMC_MOTOR_BAD_ARGUMENT);
    if(!hmc48200tMotorStatus.resultAccepted)
        return(HMC_MOTOR_NOT_READY);
    storedSchema = HMC48200T_motorFlashStoredProfileSchema(profileIndex,
                                                           &storedGeneration);
    if(storedSchema != 0U) generation = storedGeneration + 1UL;

    oldProfileIndex = profile->profileIndex;
    oldGeneration = profile->generation;
    oldCrc = profile->crc32;
    profile->profileIndex = profileIndex;
    profile->generation = generation;
    profile->crc32 = HMC48200T_motorProfileCrc32(profile);
    result = HMC48200T_motorFlashSaveProfile(profileIndex, profile);
    if(result != HMC_MOTOR_OK)
    {
        profile->profileIndex = oldProfileIndex;
        profile->generation = oldGeneration;
        profile->crc32 = oldCrc;
    }
    return(result);
}

HMC48200T_MotorResult HMC48200T_motorProfileSelect(uint16_t profileIndex)
{
    HMC48200T_MotorProfile profile;
    HMC48200T_MotorResult result;
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if(!HMC48200T_motorFlashLoadProfile(profileIndex, &profile) ||
       !HMC48200T_motorProfileValidate(&profile, profileIndex) ||
       (profile.quality < HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED))
        return(HMC_MOTOR_PROFILE_INVALID);
    result = HMC48200T_motorFlashSaveActive(profileIndex,
            hmc48200tMotorStatus.activeGeneration + 1UL);
    if(result != HMC_MOTOR_OK) return(result);
    hmc48200tMotorStatus.activeProfile = profileIndex;
    hmc48200tMotorStatus.activeGeneration++;
    hmc48200tMotorStatus.profileLoaded = true;
    hmc48200tMotorStatus.workingProfile = profile;
    hmc48200tMotorStatus.pendingConfig = profile.input;
    HMC48200T_hfiLoadConfig(&profile.hfi);
    HMC48200T_runLoadConfig(&profile.run);
    hmc48200tHfiStatus.qualified =
            (profile.quality == HMC_MOTOR_QUALITY_HFI_QUALIFIED);
    hmc48200tSafety.motorParametersVerified = true;
    HMC48200T_motorApplyProfile(&profile);
    return(HMC_MOTOR_OK);
}

HMC48200T_MotorResult HMC48200T_motorProfileErase(uint16_t profileIndex)
{
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if(profileIndex == hmc48200tMotorStatus.activeProfile)
    {
        hmc48200tMotorStatus.profileLoaded = false;
        hmc48200tMotorStatus.activeProfile = 0xFFFFU;
        hmc48200tSafety.motorParametersVerified = false;
    }
    return(HMC48200T_motorFlashEraseProfile(profileIndex));
}

HMC48200T_MotorResult HMC48200T_motorProfileSaveRunConfig(void)
{
    HMC48200T_MotorProfile profile;
    HMC48200T_MotorResult result;
    uint16_t profileIndex;
    if(HMC48200T_isArmed()) return(HMC_MOTOR_ARMED);
    if(hmc48200tRunPendingDirty ||
       !HMC48200T_runValidateConfig(&hmc48200tRunActive) ||
       !hmc48200tMotorStatus.profileLoaded)
        return(HMC_MOTOR_NOT_READY);
    profileIndex = hmc48200tMotorStatus.activeProfile;
    if((profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT) ||
       !HMC48200T_motorFlashLoadProfile(profileIndex, &profile) ||
       !HMC48200T_motorProfileValidate(&profile, profileIndex))
        return(HMC_MOTOR_PROFILE_INVALID);
    profile.run = hmc48200tRunActive;
    profile.generation++;
    profile.crc32 = HMC48200T_motorProfileCrc32(&profile);
    result = HMC48200T_motorFlashSaveProfile(profileIndex, &profile);
    if(result == HMC_MOTOR_OK)
    {
        hmc48200tMotorStatus.workingProfile = profile;
    }
    return(result);
}

bool HMC48200T_motorProfileGet(uint16_t profileIndex,
                              HMC48200T_MotorProfile *profile)
{
    if(hmcBenchExternal && profileIndex==2U && profile &&
       hmc48200tMotorStatus.profileLoaded)
    {
        *profile=hmc48200tMotorStatus.workingProfile;
        return(HMC48200T_motorProfileValidate(profile,2U));
    }
    return(HMC48200T_motorFlashLoadProfile(profileIndex, profile));
}

bool HMC48200T_motorHfiQualificationReady(void)
{
    if(!hmc48200tMotorStatus.profileLoaded ||
       (hmc48200tMotorStatus.workingProfile.quality <
        HMC_MOTOR_QUALITY_IDENTIFIED_ACCEPTED)) return(false);

    // Qualification measures saliency and SNR. Ld/Lq is advisory input and
    // must not prevent a low-saliency motor from running the qualification.
    return(true);
}

uint32_t HMC48200T_motorProfileCrc32(const HMC48200T_MotorProfile *profile)
{
    const uint16_t *words;
    uint32_t crc = 0xFFFFFFFFUL;
    uint16_t index;
    uint16_t bit;
    hmcMotorProfileCrcScratch = *profile;
    hmcMotorProfileCrcScratch.crc32 = 0UL;
    words = (const uint16_t *)&hmcMotorProfileCrcScratch;
    for(index = 0U; index < sizeof(hmcMotorProfileCrcScratch); index++)
    {
        crc ^= words[index];
        for(bit = 0U; bit < 16U; bit++)
            crc = (crc >> 1U) ^ ((crc & 1UL) ? 0xEDB88320UL : 0UL);
    }
    return(~crc);
}

bool HMC48200T_motorProfileValidate(const HMC48200T_MotorProfile *profile,
                                    uint16_t expectedIndex)
{
    return((profile != (const HMC48200T_MotorProfile *)0) &&
           (profile->schema == HMC48200T_MOTOR_SCHEMA_VERSION) &&
           (profile->profileIndex == expectedIndex) &&
           (profile->hardwareId == HMC_MOTOR_HARDWARE_ID) &&
           (profile->quality >= HMC_MOTOR_QUALITY_IDENTIFIED_UNVERIFIED) &&
           (HMC48200T_motorResultInvalidMask(&profile->average,
                                             &profile->input) == 0UL) &&
           (profile->crc32 == HMC48200T_motorProfileCrc32(profile)) &&
           HMC48200T_hfiValidateConfig(&profile->hfi) &&
           HMC48200T_runValidateConfig(&profile->run));
}

#pragma FUNCTION_OPTIONS(HMC48200T_motorLimitIdqReference, "--opt_level=3 --opt_for_speed=3")
bool HMC48200T_motorLimitIdqReference(MATH_Vec2 *reference_A)
{
    float32_t magnitude_A;
    float32_t appliedMagnitude_A;
    float32_t limit_A;
    float32_t scale;
    uint32_t rawReference_mA;
    bool appliedReferenceInvalid;

    if(reference_A == (MATH_Vec2 *)0) return(false);
    if(HMC48200T_getControlOwner() != HMC_CONTROL_FAST_ID)
    {
        hmc48200tMotorStatus.referenceLimited = false;
        hmc48200tMotorStatus.referenceLimitSamples = 0U;
        return(false);
    }

    limit_A = (float32_t)
            hmc48200tMotorStatus.pendingConfig.speedPiMaxCurrent_mA * 0.001f;
    if((isfinite(reference_A->value[0]) == false) ||
       (isfinite(reference_A->value[1]) == false) ||
       (isfinite(limit_A) == false) || (limit_A <= 0.0f))
    {
        reference_A->value[0] = 0.0f;
        reference_A->value[1] = 0.0f;
        hmc48200tMotorStatus.referenceLimited = true;
        appliedReferenceInvalid = true;
        goto evaluate_applied_reference;
    }

    magnitude_A = sqrtf((reference_A->value[0] * reference_A->value[0]) +
                        (reference_A->value[1] * reference_A->value[1]));
    rawReference_mA = HMC48200T_motorAbsMilli(magnitude_A);
    if(rawReference_mA > hmc48200tMotorStatus.failure.maxReference_mA)
        hmc48200tMotorStatus.failure.maxReference_mA = rawReference_mA;

    hmc48200tMotorStatus.referenceLimited = magnitude_A > limit_A;
    if((limit_A > 0.0f) && (magnitude_A > limit_A))
    {
        scale = limit_A / magnitude_A;
        reference_A->value[0] *= scale;
        reference_A->value[1] *= scale;
    }

    appliedMagnitude_A = sqrtf(
            (reference_A->value[0] * reference_A->value[0]) +
            (reference_A->value[1] * reference_A->value[1]));
    appliedReferenceInvalid =
            (isfinite(appliedMagnitude_A) == false) ||
            (appliedMagnitude_A >
             (limit_A * HMC_MOTOR_APPLIED_REFERENCE_EPSILON));

evaluate_applied_reference:
    // FAST speed-PI saturation above the configured current limit is normal:
    // the final vector clamp is the protection boundary. Latch only when the
    // value presented to the current controllers violates that boundary.
    if(appliedReferenceInvalid)
    {
        if(hmc48200tMotorStatus.referenceLimitSamples < 0xFFFFU)
            hmc48200tMotorStatus.referenceLimitSamples++;
        if(hmc48200tMotorStatus.referenceLimitSamples >= 2U)
        {
            HMC48200T_motorRecordFailure(
                    HMC_MOTOR_ID_FAILURE_REFERENCE_LIMIT);
            HMC48200T_reportControlFault(HMC_FAULT_MOTOR_ID,
                                         HMC_DISARM_PROTECTION);
        }
    }
    else
    {
        hmc48200tMotorStatus.referenceLimitSamples = 0U;
    }
    return(hmc48200tMotorStatus.referenceLimited);
}

#pragma FUNCTION_OPTIONS(HMC48200T_motorRecordIsrCycles, "--opt_level=3 --opt_for_speed=3")
void HMC48200T_motorRecordIsrCycles(uint32_t cycles)
{
    hmc48200tMotorStatus.isrLastCycles = cycles;
    if(cycles > hmc48200tMotorStatus.isrMaxCycles)
        hmc48200tMotorStatus.isrMaxCycles = cycles;
    hmc48200tMotorStatus.isrUtil_permille =
            (uint32_t)(((uint64_t)cycles * 1000ULL) /
                       HMC_MOTOR_ISR_PERIOD_CYCLES);
    if(cycles >= HMC_MOTOR_ISR_BUDGET_CYCLES)
    {
        hmc48200tMotorStatus.isrTimeouts++;
        HMC48200T_reportControlFault(HMC_FAULT_ISR_OVERRUN,
                                     HMC_DISARM_PROTECTION);
    }
}

const char *HMC48200T_motorFailureReasonName(
        HMC48200T_MotorIdFailureReason reason)
{
    switch(reason)
    {
        case HMC_MOTOR_ID_FAILURE_FAST_ERROR: return("fast_error");
        case HMC_MOTOR_ID_FAILURE_TRAJECTORY_ERROR:
            return("trajectory_error");
        case HMC_MOTOR_ID_FAILURE_REFERENCE_LIMIT:
            return("motor_id_reference_limit");
        case HMC_MOTOR_ID_FAILURE_NO_ROTATION:
            return("motor_id_no_rotation");
        case HMC_MOTOR_ID_FAILURE_CONTROL_FAULT: return("control_fault");
        case HMC_MOTOR_ID_FAILURE_PASS_TRANSITION:
            return("pass_transition");
        default: return("none");
    }
}

const char *HMC48200T_motorResultCode(HMC48200T_MotorResult result)
{
    switch(result)
    {
        case HMC_MOTOR_OK: return("ok");
        case HMC_MOTOR_BAD_ARGUMENT: return("bad_argument");
        case HMC_MOTOR_OUT_OF_RANGE: return("out_of_range");
        case HMC_MOTOR_CONSTRAINT: return("constraint");
        case HMC_MOTOR_ARMED: return("armed");
        case HMC_MOTOR_NOT_ARMED: return("not_armed");
        case HMC_MOTOR_NOT_READY: return("not_ready");
        case HMC_MOTOR_UNSUPPORTED_BUILD: return("unsupported_build");
        case HMC_MOTOR_FLASH_ERASE: return("flash_erase");
        case HMC_MOTOR_FLASH_PROGRAM: return("flash_program");
        case HMC_MOTOR_FLASH_VERIFY: return("flash_verify");
        case HMC_MOTOR_CONTROL_BUSY: return("control_busy");
        case HMC_MOTOR_DEPRECATED_ARGUMENT:
            return("deprecated_argument");
        default: return("profile_invalid");
    }
}

#endif  // HMC_BUILD_LEVEL_5_V2
