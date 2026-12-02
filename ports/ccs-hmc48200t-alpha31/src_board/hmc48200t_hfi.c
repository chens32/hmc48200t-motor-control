#include "hmc48200t_hfi.h"

#include <math.h>
#include <string.h>

#include "hmc48200t_safety.h"
#include "ssipd.h"

#if defined(HMC_BUILD_LEVEL_5_V2)

#define HMC_HFI_ISR_HZ              (20000.0f)
#define HMC_HFI_CARRIER_HZ          (1000.0f)
#define HMC_HFI_TWO_PI              (6.28318530718f)
#define HMC_HFI_PI                  (3.14159265359f)
#define HMC_HFI_QUALIFY_SAMPLES     (10000UL)
#define HMC_HFI_FORCE_KEY           (48200UL)
#define HMC_HFI_BLEND_ERROR_RAD     (0.78539816339f)
#define HMC_HFI_BLEND_ERROR_SAMPLES (400U)
#define HMC_HFI_INVALID_SAMPLES     (20U)
#define HMC_STARTUP_TRACE_DIVIDER   (20U)  // 20 ms in the 1 kHz service

HMC48200T_HfiConfig hmc48200tHfiConfig;
HMC48200T_HfiConfig hmc48200tHfiPending;
volatile bool hmc48200tHfiPendingDirty;
volatile HMC48200T_HfiStatus hmc48200tHfiStatus;
volatile HMC48200T_HfiTracePoint
        hmc48200tHfiTrace[HMC48200T_HFI_TRACE_SAMPLES];
#pragma DATA_SECTION(hmc48200tHfiTrace, "datalog_data");
#pragma DATA_SECTION(hmc48200tHfiStatus, "sys_data");

typedef struct
{
    float32_t carrierPhase;
    float32_t previousIAlpha;
    float32_t previousIBeta;
    float32_t hpAlpha;
    float32_t hpBeta;
    float32_t demod;
    float32_t noise;
    float32_t pllIntegral;
    float32_t previousAngle;
    float32_t angleMean;
    float32_t angleM2;
    float32_t saliencyMax;
    float32_t saliencyMin;
    float32_t injectionAmplitude_V;
    float32_t previousSpeedAbs_Hz;
    uint32_t sampleCount;
    uint32_t challengeCounter;
    uint16_t blendErrorCount;
    uint16_t invalidCount;
    uint16_t snrDivider;
    uint16_t startupTraceDivider;
    bool increasingSpeed;
    bool runPolarityOnly;
} HMC48200T_HfiRuntime;

static HMC48200T_HfiRuntime hfiRuntime;
static SSIPD_Obj hfiSsipdObj;
static SSIPD_Handle hfiSsipdHandle;

#pragma CODE_SECTION(HMC48200T_hfiRunISR, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_hfiGetInjectionVoltage, ".TI.ramfunc");

static float32_t HMC48200T_hfiWrap(float32_t angle)
{
    while(angle > HMC_HFI_PI) angle -= HMC_HFI_TWO_PI;
    while(angle < -HMC_HFI_PI) angle += HMC_HFI_TWO_PI;
    return(angle);
}

static float32_t HMC48200T_hfiBlendAngle(float32_t hfiAngle,
                                         float32_t esmoAngle,
                                         float32_t weight)
{
    float32_t x = (1.0f - weight) * cosf(hfiAngle) +
                  weight * cosf(esmoAngle);
    float32_t y = (1.0f - weight) * sinf(hfiAngle) +
                  weight * sinf(esmoAngle);
    return(atan2f(y, x));
}

static uint16_t HMC48200T_hfiSaturate16(float32_t value)
{
    if(value > 32767.0f) return(32767U);
    if(value < -32768.0f) return((uint16_t)-32768);
    return((uint16_t)((int16_t)value));
}

static void HMC48200T_hfiResetQualificationStats(void)
{
    hfiRuntime.sampleCount = 0UL;
    hfiRuntime.angleMean = hmc48200tHfiStatus.angle_rad;
    hfiRuntime.angleM2 = 0.0f;
    hfiRuntime.saliencyMax = 0.0f;
    hfiRuntime.saliencyMin = 1.0e9f;
}

static void HMC48200T_hfiUpdateQuality(void)
{
    uint32_t saliencyQuality = (hmc48200tHfiConfig.saliencyMin_permille > 0U) ?
            ((hmc48200tHfiStatus.saliency_permille * 1000UL) /
             hmc48200tHfiConfig.saliencyMin_permille) : 1000UL;
    uint32_t snrQuality = (hmc48200tHfiConfig.snrMin_mdb > 0U) ?
            ((hmc48200tHfiStatus.snr_mdb * 1000UL) /
             hmc48200tHfiConfig.snrMin_mdb) : 1000UL;
    uint32_t stabilityQuality = (hmc48200tHfiStatus.angleStd_mdeg > 0U) ?
            ((hmc48200tHfiConfig.angleStdMax_mdeg * 1000UL) /
             hmc48200tHfiStatus.angleStd_mdeg) : 1000UL;
    uint32_t quality = saliencyQuality;
    if(snrQuality < quality) quality = snrQuality;
    if(stabilityQuality < quality) quality = stabilityQuality;
    hmc48200tHfiStatus.quality_permille =
            (quality > 1000UL) ? 1000U : (uint16_t)quality;
}

void HMC48200T_hfiInit(void)
{
    memset(&hfiRuntime, 0, sizeof(hfiRuntime));
    memset((void *)&hmc48200tHfiStatus, 0, sizeof(hmc48200tHfiStatus));
    hmc48200tHfiConfig.injection_mV = 250U;
    hmc48200tHfiConfig.injectionTarget_mA = 3000U;
    hmc48200tHfiConfig.injectionLimit_mA = 5000U;
    hmc48200tHfiConfig.saliencyMin_permille = 100U;
    hmc48200tHfiConfig.snrMin_mdb = 6000U;
    hmc48200tHfiConfig.angleStdMax_mdeg = 10000U;
    hmc48200tHfiConfig.riseHfiEnd_mHz = 15000U;
    hmc48200tHfiConfig.riseEsmoStart_mHz = 25000U;
    hmc48200tHfiConfig.fallEsmoEnd_mHz = 20000U;
    hmc48200tHfiConfig.fallHfiStart_mHz = 10000U;
    hmc48200tHfiConfig.demodPolarity = 1L;
    hmc48200tHfiPending = hmc48200tHfiConfig;
    hmc48200tHfiPendingDirty = false;
    hmc48200tHfiStatus.state = HMC_HFI_IDLE;
    hmc48200tHfiStatus.observerValid = false;
    hfiRuntime.increasingSpeed = true;
    hfiSsipdHandle = SSIPD_init(&hfiSsipdObj, sizeof(hfiSsipdObj));
    SSIPD_setParams(hfiSsipdHandle, 0.25f, HMC_HFI_PI / 3.0f, 10U);
    SSIPD_reset(hfiSsipdHandle);
}

bool HMC48200T_hfiValidateConfig(const HMC48200T_HfiConfig *config)
{
    if(config == (const HMC48200T_HfiConfig *)0) return(false);
    if((config->injection_mV < 50U) || (config->injection_mV > 4000U) ||
       (config->injectionTarget_mA < 250U) ||
       (config->injectionTarget_mA > config->injectionLimit_mA) ||
       (config->injectionLimit_mA > hmc48200tConfig.active.phaseFast_mA) ||
       (config->saliencyMin_permille < 20U) ||
       (config->saliencyMin_permille > 1000U) ||
       (config->snrMin_mdb > 30000U) ||
       (config->angleStdMax_mdeg < 1000U) ||
       (config->angleStdMax_mdeg > 45000U) ||
       (config->riseHfiEnd_mHz >= config->riseEsmoStart_mHz) ||
       (config->fallHfiStart_mHz >= config->fallEsmoEnd_mHz) ||
       ((config->demodPolarity != 1L) && (config->demodPolarity != -1L)))
    {
        return(false);
    }
    return(true);
}

void HMC48200T_hfiLoadConfig(const HMC48200T_HfiConfig *config)
{
    if(!HMC48200T_hfiValidateConfig(config)) return;
    hmc48200tHfiConfig = *config;
    hmc48200tHfiPending = *config;
    hmc48200tHfiPendingDirty = false;
}

bool HMC48200T_hfiApplyConfig(const HMC48200T_HfiConfig *config)
{
    if(HMC48200T_isArmed() || !HMC48200T_hfiValidateConfig(config))
        return(false);
    HMC48200T_hfiLoadConfig(config);
    return(true);
}

bool HMC48200T_hfiPendingSet(const char *name, int32_t value)
{
    HMC48200T_HfiConfig candidate = hmc48200tHfiPending;
    if(HMC48200T_isArmed()) return(false);
    if((name == (const char *)0) || (value < 0L &&
       strcmp(name, "polarity") != 0)) return(false);
    if(strcmp(name, "injection_mv") == 0) candidate.injection_mV = value;
    else if(strcmp(name, "target_ma") == 0)
        candidate.injectionTarget_mA = value;
    else if(strcmp(name, "limit_ma") == 0) candidate.injectionLimit_mA = value;
    else if(strcmp(name, "saliency_permille") == 0)
        candidate.saliencyMin_permille = value;
    else if(strcmp(name, "snr_mdb") == 0) candidate.snrMin_mdb = value;
    else if(strcmp(name, "std_mdeg") == 0) candidate.angleStdMax_mdeg = value;
    else if(strcmp(name, "rise_hfi_mhz") == 0) candidate.riseHfiEnd_mHz = value;
    else if(strcmp(name, "rise_esmo_mhz") == 0) candidate.riseEsmoStart_mHz = value;
    else if(strcmp(name, "fall_hfi_mhz") == 0) candidate.fallHfiStart_mHz = value;
    else if(strcmp(name, "fall_esmo_mhz") == 0) candidate.fallEsmoEnd_mHz = value;
    else if(strcmp(name, "polarity") == 0) candidate.demodPolarity = value;
    else return(false);
    hmc48200tHfiPending = candidate;
    hmc48200tHfiPendingDirty =
            memcmp(&hmc48200tHfiPending, &hmc48200tHfiConfig,
                   sizeof(hmc48200tHfiConfig)) != 0;
    return(true);
}

void HMC48200T_hfiPendingDiscard(void)
{
    hmc48200tHfiPending = hmc48200tHfiConfig;
    hmc48200tHfiPendingDirty = false;
}

bool HMC48200T_hfiQualifyStart(void)
{
    if(!HMC48200T_isArmed() || hmc48200tSafety.runRequested) return(false);
    if(!HMC48200T_requestHfiQualificationRun()) return(false);
    HMC48200T_hfiResetQualificationStats();
    hfiRuntime.injectionAmplitude_V =
            0.001f * (float32_t)hmc48200tHfiConfig.injection_mV;
    hfiRuntime.previousSpeedAbs_Hz = 0.0f;
    hfiRuntime.increasingSpeed = true;
    hfiRuntime.blendErrorCount = 0U;
    hfiRuntime.invalidCount = 0U;
    hmc48200tHfiStatus.qualified = false;
    hmc48200tHfiStatus.enabled = true;
    hmc48200tHfiStatus.state = HMC_HFI_SCANNING;
    return(true);
}

bool HMC48200T_hfiProfileRunStart(float32_t seedAngle_rad)
{
    if(!HMC48200T_isArmed() ||
       (!hmc48200tHfiStatus.qualified && !hmc48200tHfiStatus.forced))
        return(false);
    hfiRuntime.injectionAmplitude_V =
            0.001f * (float32_t)hmc48200tHfiConfig.injection_mV;
    hfiRuntime.previousSpeedAbs_Hz = 0.0f;
    hfiRuntime.increasingSpeed = true;
    hfiRuntime.blendErrorCount = 0U;
    hfiRuntime.invalidCount = 0U;
    hfiRuntime.pllIntegral = 0.0f;
    hfiRuntime.runPolarityOnly = true;
    hmc48200tHfiStatus.angle_rad = HMC48200T_hfiWrap(seedAngle_rad);
    hmc48200tHfiStatus.enabled = true;
    hmc48200tHfiStatus.observerValid = false;
    hmc48200tHfiStatus.state = HMC_HFI_POLARITY;
    SSIPD_reset(hfiSsipdHandle);
    SSIPD_setParams(hfiSsipdHandle,
            0.001f * (float32_t)hmc48200tHfiConfig.injection_mV,
            HMC_HFI_PI / 3.0f, 10U);
    SSIPD_start(hfiSsipdHandle);
    return(true);
}

void HMC48200T_hfiAbort(void)
{
    hmc48200tHfiStatus.enabled = false;
    hmc48200tHfiStatus.forced = false;
    hmc48200tHfiStatus.observerValid = false;
    hmc48200tHfiStatus.injection_V = 0.0f;
    hfiRuntime.injectionAmplitude_V = 0.0f;
    hfiRuntime.runPolarityOnly = false;
    if((hmc48200tHfiStatus.state != HMC_HFI_QUALIFIED) &&
       (hmc48200tHfiStatus.state != HMC_HFI_FAILED))
        hmc48200tHfiStatus.state = HMC_HFI_IDLE;
}

uint32_t HMC48200T_hfiForceRequest(void)
{
    hfiRuntime.challengeCounter += 0x1F123BB5UL;
    hmc48200tHfiStatus.forceChallenge =
            hfiRuntime.challengeCounter ^ hmc48200tSafety.telemetrySequence ^
            0x48464934UL;
    return(hmc48200tHfiStatus.forceChallenge);
}

bool HMC48200T_hfiForceEnable(uint32_t challenge, uint32_t key)
{
    if((key != HMC_HFI_FORCE_KEY) || (challenge == 0UL) ||
       (challenge != hmc48200tHfiStatus.forceChallenge) ||
       !HMC48200T_isArmed()) return(false);
    hmc48200tHfiStatus.forceChallenge = 0UL;
    hmc48200tHfiStatus.forced = true;
    hmc48200tHfiStatus.enabled = true;
    return(true);
}

void HMC48200T_hfiForceDisable(void)
{
    hmc48200tHfiStatus.forced = false;
    hmc48200tHfiStatus.forceChallenge = 0UL;
}

void HMC48200T_hfiTraceArm(void)
{
    hmc48200tHfiStatus.traceWrite = 0U;
    hmc48200tHfiStatus.traceCount = 0U;
    hmc48200tHfiStatus.traceReady = false;
    hmc48200tHfiStatus.traceType = HMC_TRACE_HFI;
    hmc48200tHfiStatus.traceArmed = true;
}

void HMC48200T_hfiTraceArmStartup(void)
{
    hmc48200tHfiStatus.traceWrite = 0U;
    hmc48200tHfiStatus.traceCount = 0U;
    hmc48200tHfiStatus.traceReady = false;
    hmc48200tHfiStatus.traceType = HMC_TRACE_STARTUP;
    hfiRuntime.startupTraceDivider = 0U;
    hmc48200tHfiStatus.traceArmed = true;
}

void HMC48200T_hfiTraceFinalizeStartup(void)
{
    if(hmc48200tHfiStatus.traceArmed &&
       (hmc48200tHfiStatus.traceType == HMC_TRACE_STARTUP))
    {
        hmc48200tHfiStatus.traceArmed = false;
        hmc48200tHfiStatus.traceReady =
                (hmc48200tHfiStatus.traceCount >= 2U);
    }
}

void HMC48200T_hfiTraceClear(void)
{
    hmc48200tHfiStatus.traceArmed = false;
    hmc48200tHfiStatus.traceReady = false;
    hmc48200tHfiStatus.traceWrite = 0U;
    hmc48200tHfiStatus.traceCount = 0U;
    hmc48200tHfiStatus.traceType = HMC_TRACE_NONE;
    hfiRuntime.startupTraceDivider = 0U;
}

void HMC48200T_hfiTraceRecordStartup(int32_t openAngle_mrad,
                                     int32_t esmoAngle_mrad,
                                     int32_t hfiAngle_mrad,
                                     int32_t fusedAngle_mrad,
                                     int32_t bemf_mV,
                                     int32_t referenceSpeed_mHz,
                                     int32_t estimatedSpeed_mHz,
                                     int32_t id_mA,
                                     int32_t iq_mA,
                                     uint16_t runState,
                                     uint16_t observerQuality_permille,
                                     uint16_t recoveryAttempts)
{
    int32_t values[12];
    volatile int16_t *words;
    uint16_t index;
    if(!hmc48200tHfiStatus.traceArmed ||
       (hmc48200tHfiStatus.traceType != HMC_TRACE_STARTUP)) return;

    hfiRuntime.startupTraceDivider++;
    if(hfiRuntime.startupTraceDivider < HMC_STARTUP_TRACE_DIVIDER) return;
    hfiRuntime.startupTraceDivider = 0U;
    if(hmc48200tHfiStatus.traceWrite >
       (HMC48200T_HFI_TRACE_SAMPLES - 2U)) return;

    // Startup samples use two adjacent six-word trace records. Speeds are
    // stored in 0.1 electrical-Hz units so the signed 16-bit format covers
    // the complete configured operating range.
    values[0] = openAngle_mrad;
    values[1] = esmoAngle_mrad;
    values[2] = hfiAngle_mrad;
    values[3] = fusedAngle_mrad;
    values[4] = bemf_mV;
    values[5] = referenceSpeed_mHz / 100L;
    values[6] = estimatedSpeed_mHz / 100L;
    values[7] = id_mA;
    values[8] = iq_mA;
    values[9] = (int32_t)runState;
    values[10] = (int32_t)observerQuality_permille;
    values[11] = (int32_t)recoveryAttempts;
    words = (volatile int16_t *)&hmc48200tHfiTrace[
            hmc48200tHfiStatus.traceWrite];
    for(index = 0U; index < 12U; index++)
    {
        if(values[index] > 32767L) words[index] = 32767;
        else if(values[index] < -32768L) words[index] = -32768;
        else words[index] = (int16_t)values[index];
    }
    hmc48200tHfiStatus.traceWrite += 2U;
    hmc48200tHfiStatus.traceCount += 2U;
    if(hmc48200tHfiStatus.traceWrite >= HMC48200T_HFI_TRACE_SAMPLES)
    {
        hmc48200tHfiStatus.traceWrite = 0U;
        hmc48200tHfiStatus.traceArmed = false;
        hmc48200tHfiStatus.traceReady = true;
    }
}

#pragma FUNCTION_OPTIONS(HMC48200T_hfiRunISR, "--opt_level=3 --opt_for_speed=3")
float32_t HMC48200T_hfiRunISR(float32_t iAlpha_A, float32_t iBeta_A,
                              float32_t esmoAngle_rad,
                              float32_t esmoSpeed_Hz, bool running)
{
    float32_t carrier;
    float32_t hpQ;
    float32_t error;
    float32_t speedAbs = fabsf(esmoSpeed_Hz);
    float32_t startHz;
    float32_t endHz;
    float32_t delta;
    float32_t variance;
    bool hfiSignalValid;
    bool esmoSignalValid;
    bool blendAgreementValid = true;

    if(hmc48200tHfiStatus.state == HMC_HFI_POLARITY)
    {
        MATH_Vec2 iab;
        iab.value[0] = iAlpha_A;
        iab.value[1] = iBeta_A;
        SSIPD_inine_run(hfiSsipdHandle, &iab);
        hmc48200tHfiStatus.angle_rad =
                HMC48200T_hfiWrap(SSIPD_getAngleCmd_rad(hfiSsipdHandle));
        hmc48200tHfiStatus.blendedAngle_rad = hmc48200tHfiStatus.angle_rad;
        hmc48200tHfiStatus.blend = 0.0f;
        hmc48200tHfiStatus.injection_V =
                SSIPD_getFlagEnablePWM(hfiSsipdHandle) ?
                SSIPD_getVolInject_V(hfiSsipdHandle) : 0.0f;
        if(SSIPD_getDoneStatus(hfiSsipdHandle))
        {
            hmc48200tHfiStatus.angle_rad = HMC48200T_hfiWrap(
                    SSIPD_getAngleOut_rad(hfiSsipdHandle));
            if(hfiRuntime.runPolarityOnly)
            {
                hfiRuntime.runPolarityOnly = false;
                hfiRuntime.pllIntegral = 0.0f;
                hmc48200tHfiStatus.state = HMC_HFI_QUALIFIED;
            }
            else
            {
                HMC48200T_hfiResetQualificationStats();
                hmc48200tHfiStatus.state = HMC_HFI_QUALIFYING;
            }
        }
        return(hmc48200tHfiStatus.blendedAngle_rad);
    }

    if(!hmc48200tHfiStatus.enabled)
    {
        hmc48200tHfiStatus.blendedAngle_rad = esmoAngle_rad;
        hmc48200tHfiStatus.injection_V = 0.0f;
        return(esmoAngle_rad);
    }

    hfiRuntime.carrierPhase +=
            HMC_HFI_TWO_PI * HMC_HFI_CARRIER_HZ / HMC_HFI_ISR_HZ;
    if(hfiRuntime.carrierPhase >= HMC_HFI_TWO_PI)
        hfiRuntime.carrierPhase -= HMC_HFI_TWO_PI;
    carrier = sinf(hfiRuntime.carrierPhase);

    hfiRuntime.hpAlpha = 0.94f * (hfiRuntime.hpAlpha + iAlpha_A -
                                 hfiRuntime.previousIAlpha);
    hfiRuntime.hpBeta = 0.94f * (hfiRuntime.hpBeta + iBeta_A -
                                hfiRuntime.previousIBeta);
    hfiRuntime.previousIAlpha = iAlpha_A;
    hfiRuntime.previousIBeta = iBeta_A;
    hpQ = -sinf(hmc48200tHfiStatus.angle_rad) * hfiRuntime.hpAlpha +
           cosf(hmc48200tHfiStatus.angle_rad) * hfiRuntime.hpBeta;
    error = hpQ * carrier * (float32_t)hmc48200tHfiConfig.demodPolarity;
    hfiRuntime.demod += 0.025f * (error - hfiRuntime.demod);
    hfiRuntime.noise += 0.025f * (fabsf(error - hfiRuntime.demod) -
                                 hfiRuntime.noise);

    hfiRuntime.pllIntegral += 0.0008f * hfiRuntime.demod;
    if(hfiRuntime.pllIntegral > 300.0f) hfiRuntime.pllIntegral = 300.0f;
    if(hfiRuntime.pllIntegral < -300.0f) hfiRuntime.pllIntegral = -300.0f;
    hmc48200tHfiStatus.speed_Hz =
            0.08f * hfiRuntime.demod + hfiRuntime.pllIntegral;
    hmc48200tHfiStatus.angle_rad = HMC48200T_hfiWrap(
            hmc48200tHfiStatus.angle_rad + HMC_HFI_TWO_PI *
            hmc48200tHfiStatus.speed_Hz / HMC_HFI_ISR_HZ);
    hmc48200tHfiStatus.hfCurrent_A = sqrtf(hfiRuntime.hpAlpha *
            hfiRuntime.hpAlpha + hfiRuntime.hpBeta * hfiRuntime.hpBeta);

    if(hfiRuntime.injectionAmplitude_V <= 0.0f)
        hfiRuntime.injectionAmplitude_V =
                0.001f * (float32_t)hmc48200tHfiConfig.injection_mV;
    if(hmc48200tHfiStatus.hfCurrent_A * 1000.0f >
       (float32_t)hmc48200tHfiConfig.injectionLimit_mA)
    {
        hfiRuntime.injectionAmplitude_V *= 0.90f;
    }
    else if((hmc48200tHfiStatus.blend <= 0.1f) &&
            (hmc48200tHfiStatus.hfCurrent_A * 1000.0f <
            (float32_t)hmc48200tHfiConfig.injectionTarget_mA)
            )
    {
        // 1 V/s amplitude ramp at 20 kHz. Protection remains independent.
        hfiRuntime.injectionAmplitude_V += 0.00005f;
    }
    else if((hmc48200tHfiStatus.blend <= 0.1f) &&
            (hmc48200tHfiStatus.hfCurrent_A * 1000.0f >
             (1.10f * (float32_t)hmc48200tHfiConfig.injectionTarget_mA)))
    {
        hfiRuntime.injectionAmplitude_V -= 0.00010f;
    }
    else if((hmc48200tHfiStatus.blend >= 0.9f) &&
            (hfiRuntime.injectionAmplitude_V >
             (0.001f * (float32_t)hmc48200tHfiConfig.injection_mV)))
    {
        hfiRuntime.injectionAmplitude_V -= 0.00010f;
    }
    hfiRuntime.injectionAmplitude_V = __fsat(
            hfiRuntime.injectionAmplitude_V, 4.0f, 0.05f);

    if(speedAbs > (hfiRuntime.previousSpeedAbs_Hz + 0.01f))
        hfiRuntime.increasingSpeed = true;
    else if(speedAbs < (hfiRuntime.previousSpeedAbs_Hz - 0.01f))
        hfiRuntime.increasingSpeed = false;
    hfiRuntime.previousSpeedAbs_Hz = speedAbs;
    if(hfiRuntime.increasingSpeed)
    {
        startHz = 0.001f * (float32_t)hmc48200tHfiConfig.riseHfiEnd_mHz;
        endHz = 0.001f * (float32_t)hmc48200tHfiConfig.riseEsmoStart_mHz;
    }
    else
    {
        startHz = 0.001f * (float32_t)hmc48200tHfiConfig.fallHfiStart_mHz;
        endHz = 0.001f * (float32_t)hmc48200tHfiConfig.fallEsmoEnd_mHz;
    }
    hmc48200tHfiStatus.blend = (speedAbs <= startHz) ? 0.0f :
            ((speedAbs >= endHz) ? 1.0f :
             ((speedAbs - startHz) / (endHz - startHz)));
    hmc48200tHfiStatus.injection_V = hfiRuntime.injectionAmplitude_V *
            carrier * (1.0f - hmc48200tHfiStatus.blend);
    hmc48200tHfiStatus.blendedAngle_rad = HMC48200T_hfiBlendAngle(
            hmc48200tHfiStatus.angle_rad, esmoAngle_rad,
            hmc48200tHfiStatus.blend);

    // Demodulation remains at 20 samples/carrier. SNR is telemetry and
    // qualification evidence, so its logarithm only needs one update per
    // carrier instead of consuming time in every 20 kHz control ISR.
    hfiRuntime.snrDivider++;
    if(hfiRuntime.snrDivider >= 20U)
    {
        hfiRuntime.snrDivider = 0U;
        error = 20000.0f * log10f((fabsf(hfiRuntime.demod) + 0.000001f) /
                                  (hfiRuntime.noise + 0.000001f));
        hmc48200tHfiStatus.snr_mdb =
                (error > 0.0f) ? (uint32_t)error : 0UL;
    }
    hfiSignalValid = (hmc48200tHfiStatus.qualified ||
                      hmc48200tHfiStatus.forced) &&
            (hmc48200tHfiStatus.snr_mdb >=
             (hmc48200tHfiStatus.forced ? 1000U :
              hmc48200tHfiConfig.snrMin_mdb));
    esmoSignalValid = (speedAbs >= startHz) &&
            (fabsf(esmoAngle_rad) <= (HMC_HFI_PI + 0.01f));
    if((hmc48200tHfiStatus.blend > 0.1f) &&
       (hmc48200tHfiStatus.blend < 0.9f))
    {
        if(fabsf(HMC48200T_hfiWrap(hmc48200tHfiStatus.angle_rad -
                                   esmoAngle_rad)) > HMC_HFI_BLEND_ERROR_RAD)
        {
            if(hfiRuntime.blendErrorCount < HMC_HFI_BLEND_ERROR_SAMPLES)
                hfiRuntime.blendErrorCount++;
        }
        else hfiRuntime.blendErrorCount = 0U;
        blendAgreementValid =
                (hfiRuntime.blendErrorCount < HMC_HFI_BLEND_ERROR_SAMPLES);
    }
    else hfiRuntime.blendErrorCount = 0U;
    hmc48200tHfiStatus.observerValid =
            (hmc48200tHfiStatus.blend <= 0.1f) ? hfiSignalValid :
            ((hmc48200tHfiStatus.blend >= 0.9f) ? esmoSignalValid :
             (hfiSignalValid && esmoSignalValid && blendAgreementValid));

    if((hmc48200tHfiStatus.state == HMC_HFI_SCANNING) ||
       (hmc48200tHfiStatus.state == HMC_HFI_QUALIFYING))
    {
        hfiRuntime.sampleCount++;
        delta = HMC48200T_hfiWrap(hmc48200tHfiStatus.angle_rad -
                                  hfiRuntime.angleMean);
        hfiRuntime.angleMean = HMC48200T_hfiWrap(hfiRuntime.angleMean +
                delta / (float32_t)hfiRuntime.sampleCount);
        hfiRuntime.angleM2 += delta * HMC48200T_hfiWrap(
                hmc48200tHfiStatus.angle_rad - hfiRuntime.angleMean);
        if(hmc48200tHfiStatus.hfCurrent_A > hfiRuntime.saliencyMax)
            hfiRuntime.saliencyMax = hmc48200tHfiStatus.hfCurrent_A;
        if(hmc48200tHfiStatus.hfCurrent_A < hfiRuntime.saliencyMin)
            hfiRuntime.saliencyMin = hmc48200tHfiStatus.hfCurrent_A;
        if(hfiRuntime.sampleCount >= HMC_HFI_QUALIFY_SAMPLES)
        {
            variance = hfiRuntime.angleM2 /
                    (float32_t)(hfiRuntime.sampleCount - 1UL);
            hmc48200tHfiStatus.angleStd_mdeg =
                    (uint32_t)(sqrtf(fabsf(variance)) * 57295.7795f);
            hmc48200tHfiStatus.saliency_permille =
                    (uint32_t)(1000.0f * (hfiRuntime.saliencyMax -
                    hfiRuntime.saliencyMin) /
                    (hfiRuntime.saliencyMax + hfiRuntime.saliencyMin +
                     0.000001f));
            HMC48200T_hfiUpdateQuality();
            if(hmc48200tHfiStatus.state == HMC_HFI_SCANNING)
            {
                if((hmc48200tHfiStatus.saliency_permille <
                    hmc48200tHfiConfig.saliencyMin_permille) ||
                   (hmc48200tHfiStatus.snr_mdb <
                    hmc48200tHfiConfig.snrMin_mdb))
                {
                    hmc48200tHfiStatus.state = HMC_HFI_FAILED;
                    hmc48200tHfiStatus.enabled = false;
                    HMC48200T_disarm(HMC_DISARM_EXPLICIT);
                }
                else
                {
                    SSIPD_reset(hfiSsipdHandle);
                    SSIPD_setParams(hfiSsipdHandle,
                            0.001f * (float32_t)hmc48200tHfiConfig.injection_mV,
                            HMC_HFI_PI / 3.0f, 10U);
                    SSIPD_start(hfiSsipdHandle);
                    hmc48200tHfiStatus.state = HMC_HFI_POLARITY;
                }
                return(hmc48200tHfiStatus.blendedAngle_rad);
            }
            hmc48200tHfiStatus.qualified =
                    (hmc48200tHfiStatus.saliency_permille >=
                     hmc48200tHfiConfig.saliencyMin_permille) &&
                    (hmc48200tHfiStatus.snr_mdb >=
                     hmc48200tHfiConfig.snrMin_mdb) &&
                    (hmc48200tHfiStatus.angleStd_mdeg <=
                     hmc48200tHfiConfig.angleStdMax_mdeg);
            hmc48200tHfiStatus.state = hmc48200tHfiStatus.qualified ?
                    HMC_HFI_QUALIFIED : HMC_HFI_FAILED;
            if(!hmc48200tHfiStatus.qualified)
                hmc48200tHfiStatus.enabled = false;
            HMC48200T_disarm(HMC_DISARM_EXPLICIT);
        }
    }

    if(hmc48200tHfiStatus.traceArmed &&
       (hmc48200tHfiStatus.traceType == HMC_TRACE_HFI))
    {
        volatile HMC48200T_HfiTracePoint *point =
                &hmc48200tHfiTrace[hmc48200tHfiStatus.traceWrite];
        point->iAlpha_mA = (int16_t)HMC48200T_hfiSaturate16(iAlpha_A * 1000.0f);
        point->iBeta_mA = (int16_t)HMC48200T_hfiSaturate16(iBeta_A * 1000.0f);
        point->demod_mA = (int16_t)HMC48200T_hfiSaturate16(
                hfiRuntime.demod * 1000.0f);
        point->injection_mV = (int16_t)HMC48200T_hfiSaturate16(
                hmc48200tHfiStatus.injection_V * 1000.0f);
        point->hfiAngle_mrad = (int16_t)HMC48200T_hfiSaturate16(
                hmc48200tHfiStatus.angle_rad * 1000.0f);
        point->esmoAngle_mrad = (int16_t)HMC48200T_hfiSaturate16(
                esmoAngle_rad * 1000.0f);
        hmc48200tHfiStatus.traceWrite++;
        hmc48200tHfiStatus.traceCount++;
        if(hmc48200tHfiStatus.traceWrite >= HMC48200T_HFI_TRACE_SAMPLES)
        {
            hmc48200tHfiStatus.traceWrite = 0U;
            hmc48200tHfiStatus.traceArmed = false;
            hmc48200tHfiStatus.traceReady = true;
        }
    }

    if(running && !hmc48200tHfiStatus.observerValid)
    {
        if(hfiRuntime.invalidCount < HMC_HFI_INVALID_SAMPLES)
            hfiRuntime.invalidCount++;
        if(hfiRuntime.invalidCount >= HMC_HFI_INVALID_SAMPLES)
        {
            HMC48200T_reportControlFault(HMC_FAULT_OBSERVER_INVALID,
                                         HMC_DISARM_PROTECTION);
        }
    }
    else hfiRuntime.invalidCount = 0U;
    return(hmc48200tHfiStatus.blendedAngle_rad);
}

float32_t HMC48200T_hfiGetInjectionVoltage(void)
{
    return(hmc48200tHfiStatus.injection_V);
}

#endif  // HMC_BUILD_LEVEL_5_V2
