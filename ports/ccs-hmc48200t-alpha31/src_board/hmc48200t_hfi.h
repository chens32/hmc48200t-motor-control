#ifndef HMC48200T_HFI_H
#define HMC48200T_HFI_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HMC48200T_HFI_TRACE_SAMPLES        (512U)

typedef enum
{
    HMC_HFI_IDLE = 0,
    HMC_HFI_SCANNING,
    HMC_HFI_POLARITY,
    HMC_HFI_QUALIFYING,
    HMC_HFI_QUALIFIED,
    HMC_HFI_FAILED
} HMC48200T_HfiState;

typedef enum
{
    HMC_TRACE_NONE = 0,
    HMC_TRACE_HFI,
    HMC_TRACE_STARTUP
} HMC48200T_TraceType;

typedef struct
{
    uint32_t injection_mV;
    uint32_t injectionTarget_mA;
    uint32_t injectionLimit_mA;
    uint32_t saliencyMin_permille;
    uint32_t snrMin_mdb;
    uint32_t angleStdMax_mdeg;
    uint32_t riseHfiEnd_mHz;
    uint32_t riseEsmoStart_mHz;
    uint32_t fallEsmoEnd_mHz;
    uint32_t fallHfiStart_mHz;
    int32_t demodPolarity;
} HMC48200T_HfiConfig;

typedef struct
{
    int16_t iAlpha_mA;
    int16_t iBeta_mA;
    int16_t demod_mA;
    int16_t injection_mV;
    int16_t hfiAngle_mrad;
    int16_t esmoAngle_mrad;
} HMC48200T_HfiTracePoint;

typedef struct
{
    volatile HMC48200T_HfiState state;
    volatile bool enabled;
    volatile bool qualified;
    volatile bool forced;
    volatile bool observerValid;
    volatile bool traceArmed;
    volatile bool traceReady;
    volatile HMC48200T_TraceType traceType;
    volatile uint16_t traceCount;
    volatile uint16_t traceWrite;
    volatile uint32_t forceChallenge;
    volatile uint32_t saliency_permille;
    volatile uint32_t snr_mdb;
    volatile uint32_t angleStd_mdeg;
    volatile uint32_t quality_permille;
    volatile float32_t angle_rad;
    volatile float32_t speed_Hz;
    volatile float32_t blendedAngle_rad;
    volatile float32_t blend;
    volatile float32_t injection_V;
    volatile float32_t hfCurrent_A;
} HMC48200T_HfiStatus;

extern HMC48200T_HfiConfig hmc48200tHfiConfig;
extern HMC48200T_HfiConfig hmc48200tHfiPending;
extern volatile bool hmc48200tHfiPendingDirty;
extern volatile HMC48200T_HfiStatus hmc48200tHfiStatus;
extern volatile HMC48200T_HfiTracePoint
        hmc48200tHfiTrace[HMC48200T_HFI_TRACE_SAMPLES];

void HMC48200T_hfiInit(void);
void HMC48200T_hfiLoadConfig(const HMC48200T_HfiConfig *config);
bool HMC48200T_hfiValidateConfig(const HMC48200T_HfiConfig *config);
bool HMC48200T_hfiApplyConfig(const HMC48200T_HfiConfig *config);
bool HMC48200T_hfiPendingSet(const char *name, int32_t value);
void HMC48200T_hfiPendingDiscard(void);
bool HMC48200T_hfiQualifyStart(void);
bool HMC48200T_hfiProfileRunStart(float32_t seedAngle_rad);
void HMC48200T_hfiAbort(void);
uint32_t HMC48200T_hfiForceRequest(void);
bool HMC48200T_hfiForceEnable(uint32_t challenge, uint32_t key);
void HMC48200T_hfiForceDisable(void);
void HMC48200T_hfiTraceArm(void);
void HMC48200T_hfiTraceArmStartup(void);
void HMC48200T_hfiTraceFinalizeStartup(void);
void HMC48200T_hfiTraceClear(void);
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
                                     uint16_t recoveryAttempts);
float32_t HMC48200T_hfiRunISR(float32_t iAlpha_A, float32_t iBeta_A,
                              float32_t esmoAngle_rad,
                              float32_t esmoSpeed_Hz, bool running);
float32_t HMC48200T_hfiGetInjectionVoltage(void);

#ifdef __cplusplus
}
#endif

#endif
