#ifndef HMC48200T_IBUS_SNAPSHOT_H
#define HMC48200T_IBUS_SNAPSHOT_H

#include <stdint.h>

/* Rev A INA240A1 conversion, unchanged from the original HAL expression. */
#define HMC48200T_IBUS_SCALE_A_PER_COUNT (0.08056640625f)
#define HMC_IBUS_SOURCE_FAST              (1U)
#define HMC_IBUS_SOURCE_BACKGROUND        (2U)

typedef struct
{
    uint32_t sequence;
    float offset_ad;
    uint16_t raw;
} HMC48200T_IbusSample;

typedef struct
{
    uint32_t sequence;
    uint32_t offset_f32;
    uint32_t scale_f32;
    uint32_t current_f32;
    uint32_t limit_mA;
    uint16_t raw;
    uint16_t source;
    uint16_t valid;
} HMC48200T_IbusSnapshot;

/* Caller excludes concurrent writers. Publish valid last; the first IBUS
 * shutdown survives subsequent DISARM, ID abort/discard, and other faults.
 * Read only while disarmed. Valid=0 means all payload fields are unavailable. */
static inline void HMC48200T_ibusSnapshotCapture(
        volatile HMC48200T_IbusSnapshot *snapshot,
        const HMC48200T_IbusSample *sample, float current_A,
        uint32_t limit_mA, uint16_t source)
{
    union { float f; uint32_t u; } bits;
    if(snapshot->valid) return;
    snapshot->sequence = sample->sequence;
    snapshot->raw = sample->raw;
    bits.f = sample->offset_ad;
    snapshot->offset_f32 = bits.u;
    bits.f = HMC48200T_IBUS_SCALE_A_PER_COUNT;
    snapshot->scale_f32 = bits.u;
    bits.f = current_A;
    snapshot->current_f32 = bits.u;
    snapshot->limit_mA = limit_mA;
    snapshot->source = source;
    snapshot->valid = 1U;
}

#endif
