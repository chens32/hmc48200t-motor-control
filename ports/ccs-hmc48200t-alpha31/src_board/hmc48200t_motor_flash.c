#include "hmc48200t_motor_flash.h"

#include <string.h>

#include "driverlib.h"
#include "device.h"
#include "F021_F28003x_C28x.h"

#if defined(HMC_BUILD_LEVEL_5_V2)

#define HMC_MOTOR_BANK2_BASE              (0x0A0000UL)
#define HMC_MOTOR_SECTOR_WORDS            (0x1000UL)
#define HMC_MOTOR_ACTIVE_A                 (0x0A8000UL)
#define HMC_MOTOR_ACTIVE_B                 (0x0A9000UL)
#define HMC_MOTOR_COMMIT_OFFSET_WORDS      (0x0300UL)
#define HMC_MOTOR_MAGIC                    (0x484D5034UL)
#define HMC_MOTOR_ACTIVE_MAGIC             (0x484D4134UL)
#define HMC_MOTOR_COMMIT                   (0x434F4D34UL)
#define HMC_MOTOR_PROGRAM_WORDS            (8U)

typedef struct
{
    uint32_t magic;
    uint16_t schema;
    uint16_t payloadWords;
    uint32_t generation;
    uint32_t payloadCrc;
    HMC48200T_MotorProfile payload;
} HMC48200T_MotorFlashRecord;

typedef struct
{
    uint32_t magic;
    uint16_t schema;
    uint16_t payloadWords;
    uint32_t generation;
    uint32_t payloadCrc;
} HMC48200T_MotorFlashHeader;

typedef struct
{
    uint32_t magic;
    uint16_t schema;
    uint16_t profileIndex;
    uint32_t generation;
    uint32_t crc;
} HMC48200T_MotorActiveRecord;

typedef char HMC48200T_MotorRecordFits[
        (sizeof(HMC48200T_MotorFlashRecord) < HMC_MOTOR_COMMIT_OFFSET_WORDS) ?
        1 : -1];

// The C28x stack is intentionally small. Profile records are larger than a
// normal command frame, so all profile journal reads and writes share one
// main-loop-only scratch record instead of allocating multiple records on the
// stack. Profile flash operations are serialized by the diagnostic service.
#pragma DATA_SECTION(hmcMotorFlashScratch, "user_data")
static HMC48200T_MotorFlashRecord hmcMotorFlashScratch;

#if defined(_FLASH)
#pragma CODE_SECTION(HMC48200T_motorFlashSaveProfile, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorFlashEraseProfile, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorFlashSaveActive, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorFlashProgram, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorFlashErase, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorFlashWait, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_motorFlashSelectBank, ".TI.ramfunc");
#endif

static uint32_t HMC48200T_motorSlotAddress(uint16_t profileIndex,
                                           uint16_t copy)
{
    return(HMC_MOTOR_BANK2_BASE +
           ((uint32_t)(profileIndex * 2U + copy) * HMC_MOTOR_SECTOR_WORDS));
}

static bool HMC48200T_motorGenerationNewer(uint32_t left, uint32_t right)
{
    return((int32_t)(left - right) > 0L);
}

static bool HMC48200T_motorFlashWait(void)
{
    while(Fapi_checkFsmForReady() == Fapi_Status_FsmBusy)
        SysCtl_serviceWatchdog();
    return(Fapi_getFsmStatus() == 0U);
}

static Fapi_StatusType HMC48200T_motorFlashSelectBank(void)
{
    Fapi_StatusType status = Fapi_initializeAPI(F021_CPU0_BASE_ADDRESS,
            DEVICE_SYSCLK_FREQ / 1000000UL);

    if(status != Fapi_Status_Success)
    {
        return(status);
    }

    // Required by the F28003x Flash API prefetch advisory.
    Flash_disablePrefetch(FLASH0CTRL_BASE);
    FLASH_DELAY_CONFIG;
    status = Fapi_setActiveFlashBank(Fapi_FlashBank2);
    Flash_enablePrefetch(FLASH0CTRL_BASE);
    FLASH_DELAY_CONFIG;

    return(status);
}

static HMC48200T_MotorResult HMC48200T_motorFlashProgram(
        uint32_t address, const uint16_t *data, uint16_t wordCount)
{
    uint16_t block[HMC_MOTOR_PROGRAM_WORDS];
    uint16_t offset = 0U;
    uint16_t count;
    uint16_t index;
    const volatile uint16_t *actual;
    Fapi_StatusType status;
    while(offset < wordCount)
    {
        count = wordCount - offset;
        if(count > HMC_MOTOR_PROGRAM_WORDS) count = HMC_MOTOR_PROGRAM_WORDS;
        for(index = 0U; index < HMC_MOTOR_PROGRAM_WORDS; index++)
            block[index] = (index < count) ? data[offset + index] : 0xFFFFU;
        status = Fapi_issueProgrammingCommand((uint32_t *)(address + offset),
                block, HMC_MOTOR_PROGRAM_WORDS, 0, 0,
                Fapi_AutoEccGeneration);
        if((status != Fapi_Status_Success) || !HMC48200T_motorFlashWait())
            return(HMC_MOTOR_FLASH_PROGRAM);
        actual = (const volatile uint16_t *)(address + offset);
        for(index = 0U; index < HMC_MOTOR_PROGRAM_WORDS; index++)
            if(actual[index] != block[index]) return(HMC_MOTOR_FLASH_VERIFY);
        offset += HMC_MOTOR_PROGRAM_WORDS;
    }
    return(HMC_MOTOR_OK);
}

static HMC48200T_MotorResult HMC48200T_motorFlashErase(uint32_t address)
{
    Fapi_StatusType status = Fapi_issueAsyncCommandWithAddress(
            Fapi_EraseSector, (uint32_t *)address);
    if((status != Fapi_Status_Success) || !HMC48200T_motorFlashWait())
        return(HMC_MOTOR_FLASH_ERASE);
    return(HMC_MOTOR_OK);
}

static bool HMC48200T_motorReadProfile(uint32_t address,
                                      uint16_t profileIndex)
{
    const volatile HMC48200T_MotorFlashRecord *stored =
            (const volatile HMC48200T_MotorFlashRecord *)address;
    const volatile uint32_t *commit = (const volatile uint32_t *)(
            address + HMC_MOTOR_COMMIT_OFFSET_WORDS);
    if((stored->magic != HMC_MOTOR_MAGIC) ||
       (stored->schema != HMC48200T_MOTOR_SCHEMA_VERSION) ||
       (stored->payloadWords != sizeof(HMC48200T_MotorProfile)) ||
       (*commit != HMC_MOTOR_COMMIT)) return(false);
    memcpy(&hmcMotorFlashScratch, (const void *)stored,
           sizeof(hmcMotorFlashScratch));
    return((hmcMotorFlashScratch.payloadCrc ==
            HMC48200T_motorProfileCrc32(&hmcMotorFlashScratch.payload)) &&
           HMC48200T_motorProfileValidate(
                   &hmcMotorFlashScratch.payload, profileIndex));
}

static bool HMC48200T_motorReadCommittedHeader(
        uint32_t address, HMC48200T_MotorFlashHeader *header)
{
    const volatile HMC48200T_MotorFlashHeader *stored =
            (const volatile HMC48200T_MotorFlashHeader *)address;
    const volatile uint32_t *commit = (const volatile uint32_t *)(
            address + HMC_MOTOR_COMMIT_OFFSET_WORDS);

    if((stored->magic != HMC_MOTOR_MAGIC) ||
       (stored->payloadWords == 0U) ||
       (stored->payloadWords >= HMC_MOTOR_COMMIT_OFFSET_WORDS) ||
       (*commit != HMC_MOTOR_COMMIT))
        return(false);
    memcpy(header, (const void *)stored, sizeof(*header));
    return(true);
}

uint16_t HMC48200T_motorFlashStoredProfileSchema(uint16_t profileIndex,
                                                uint32_t *generation)
{
    HMC48200T_MotorFlashHeader a;
    HMC48200T_MotorFlashHeader b;
    const HMC48200T_MotorFlashHeader *selected;
    bool va;
    bool vb;

    if(profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT) return(0U);
    va = HMC48200T_motorReadCommittedHeader(
            HMC48200T_motorSlotAddress(profileIndex, 0U), &a);
    vb = HMC48200T_motorReadCommittedHeader(
            HMC48200T_motorSlotAddress(profileIndex, 1U), &b);
    if(!va && !vb) return(0U);
    selected = (!vb || (va && HMC48200T_motorGenerationNewer(
            a.generation, b.generation))) ? &a : &b;
    if(generation != (uint32_t *)0) *generation = selected->generation;
    return(selected->schema);
}

bool HMC48200T_motorFlashLoadProfile(uint16_t profileIndex,
                                    HMC48200T_MotorProfile *profile)
{
    bool va;
    bool vb;
    uint32_t generationA = 0UL;
    uint32_t generationB = 0UL;
    uint32_t selectedAddress;
    if((profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT) ||
       (profile == (HMC48200T_MotorProfile *)0)) return(false);
    va = HMC48200T_motorReadProfile(HMC48200T_motorSlotAddress(profileIndex, 0U),
                                   profileIndex);
    if(va) generationA = hmcMotorFlashScratch.generation;
    vb = HMC48200T_motorReadProfile(HMC48200T_motorSlotAddress(profileIndex, 1U),
                                   profileIndex);
    if(vb) generationB = hmcMotorFlashScratch.generation;
    if(!va && !vb) return(false);
    selectedAddress = (!vb || (va && HMC48200T_motorGenerationNewer(
            generationA, generationB))) ?
            HMC48200T_motorSlotAddress(profileIndex, 0U) :
            HMC48200T_motorSlotAddress(profileIndex, 1U);
    if(!HMC48200T_motorReadProfile(selectedAddress, profileIndex))
        return(false);
    *profile = hmcMotorFlashScratch.payload;
    return(true);
}

HMC48200T_MotorResult HMC48200T_motorFlashSaveProfile(
        uint16_t profileIndex, const HMC48200T_MotorProfile *profile)
{
#if !defined(HMC_BUILD_LEVEL_5_V2)
    (void)profileIndex;
    (void)profile;
    return(HMC_MOTOR_UNSUPPORTED_BUILD);
#else
    uint16_t commit[HMC_MOTOR_PROGRAM_WORDS];
    uint16_t index;
    uint16_t *words = (uint16_t *)&hmcMotorFlashScratch;
    uint32_t destination;
    uint32_t generationA = 0UL;
    uint32_t generationB = 0UL;
    bool va;
    bool vb;
    bool interruptsWereDisabled;
    HMC48200T_MotorResult result;
    if((profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT) ||
       !HMC48200T_motorProfileValidate(profile, profileIndex))
        return(HMC_MOTOR_PROFILE_INVALID);
    va = HMC48200T_motorReadProfile(HMC48200T_motorSlotAddress(profileIndex, 0U),
                                   profileIndex);
    if(va) generationA = hmcMotorFlashScratch.generation;
    vb = HMC48200T_motorReadProfile(HMC48200T_motorSlotAddress(profileIndex, 1U),
                                   profileIndex);
    if(vb) generationB = hmcMotorFlashScratch.generation;
    destination = !va ? HMC48200T_motorSlotAddress(profileIndex, 0U) :
            (!vb ? HMC48200T_motorSlotAddress(profileIndex, 1U) :
             (HMC48200T_motorGenerationNewer(generationA, generationB) ?
              HMC48200T_motorSlotAddress(profileIndex, 1U) :
              HMC48200T_motorSlotAddress(profileIndex, 0U)));
    for(index = 0U; index < sizeof(hmcMotorFlashScratch); index++)
        words[index] = 0xFFFFU;
    hmcMotorFlashScratch.magic = HMC_MOTOR_MAGIC;
    hmcMotorFlashScratch.schema = HMC48200T_MOTOR_SCHEMA_VERSION;
    hmcMotorFlashScratch.payloadWords = sizeof(HMC48200T_MotorProfile);
    hmcMotorFlashScratch.generation = profile->generation;
    hmcMotorFlashScratch.payloadCrc = HMC48200T_motorProfileCrc32(profile);
    hmcMotorFlashScratch.payload = *profile;
    for(index = 0U; index < HMC_MOTOR_PROGRAM_WORDS; index++) commit[index] = 0xFFFFU;
    ((uint32_t *)commit)[0] = HMC_MOTOR_COMMIT;
    interruptsWereDisabled = Interrupt_disableGlobal();
    if(HMC48200T_motorFlashSelectBank() != Fapi_Status_Success)
    {
        result = HMC_MOTOR_FLASH_PROGRAM;
        goto done;
    }
    result = HMC48200T_motorFlashErase(destination);
    if(result != HMC_MOTOR_OK) goto done;
    result = HMC48200T_motorFlashProgram(destination,
            (const uint16_t *)&hmcMotorFlashScratch,
            sizeof(hmcMotorFlashScratch));
    if(result != HMC_MOTOR_OK) goto done;
    result = HMC48200T_motorFlashProgram(destination +
            HMC_MOTOR_COMMIT_OFFSET_WORDS, commit, HMC_MOTOR_PROGRAM_WORDS);
done:
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(result);
#endif
}

HMC48200T_MotorResult HMC48200T_motorFlashEraseProfile(uint16_t profileIndex)
{
#if !defined(HMC_BUILD_LEVEL_5_V2)
    (void)profileIndex;
    return(HMC_MOTOR_UNSUPPORTED_BUILD);
#else
    bool interruptsWereDisabled;
    HMC48200T_MotorResult result;
    if(profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT)
        return(HMC_MOTOR_BAD_ARGUMENT);
    interruptsWereDisabled = Interrupt_disableGlobal();
    if(HMC48200T_motorFlashSelectBank() != Fapi_Status_Success)
    {
        result = HMC_MOTOR_FLASH_PROGRAM;
        goto done;
    }
    result = HMC48200T_motorFlashErase(
            HMC48200T_motorSlotAddress(profileIndex, 0U));
    if(result == HMC_MOTOR_OK) result = HMC48200T_motorFlashErase(
            HMC48200T_motorSlotAddress(profileIndex, 1U));
done:
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(result);
#endif
}

static uint32_t HMC48200T_motorActiveCrc(const HMC48200T_MotorActiveRecord *r)
{
    return(r->magic ^ (uint32_t)r->schema ^ (uint32_t)r->profileIndex ^
           r->generation ^ 0xA5A55A5AUL);
}

static bool HMC48200T_motorReadActive(uint32_t address,
                                     HMC48200T_MotorActiveRecord *record)
{
    const volatile HMC48200T_MotorActiveRecord *stored =
            (const volatile HMC48200T_MotorActiveRecord *)address;
    const volatile uint32_t *commit = (const volatile uint32_t *)(
            address + HMC_MOTOR_COMMIT_OFFSET_WORDS);
    if((stored->magic != HMC_MOTOR_ACTIVE_MAGIC) ||
       (stored->schema != HMC48200T_MOTOR_SCHEMA_VERSION) ||
       (stored->profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT) ||
       (*commit != HMC_MOTOR_COMMIT)) return(false);
    memcpy(record, (const void *)stored, sizeof(*record));
    return(record->crc == HMC48200T_motorActiveCrc(record));
}

bool HMC48200T_motorFlashLoadActive(uint16_t *profileIndex,
                                   uint32_t *generation)
{
    HMC48200T_MotorActiveRecord a;
    HMC48200T_MotorActiveRecord b;
    bool va = HMC48200T_motorReadActive(HMC_MOTOR_ACTIVE_A, &a);
    bool vb = HMC48200T_motorReadActive(HMC_MOTOR_ACTIVE_B, &b);
    const HMC48200T_MotorActiveRecord *selected;
    if((profileIndex == (uint16_t *)0) || (generation == (uint32_t *)0) ||
       (!va && !vb)) return(false);
    selected = (!vb || (va && HMC48200T_motorGenerationNewer(
            a.generation, b.generation))) ? &a : &b;
    *profileIndex = selected->profileIndex;
    *generation = selected->generation;
    return(true);
}

HMC48200T_MotorResult HMC48200T_motorFlashSaveActive(uint16_t profileIndex,
                                                    uint32_t generation)
{
#if !defined(HMC_BUILD_LEVEL_5_V2)
    (void)profileIndex;
    (void)generation;
    return(HMC_MOTOR_UNSUPPORTED_BUILD);
#else
    HMC48200T_MotorActiveRecord a;
    HMC48200T_MotorActiveRecord b;
    HMC48200T_MotorActiveRecord record;
    uint16_t commit[HMC_MOTOR_PROGRAM_WORDS];
    uint32_t destination;
    bool va = HMC48200T_motorReadActive(HMC_MOTOR_ACTIVE_A, &a);
    bool vb = HMC48200T_motorReadActive(HMC_MOTOR_ACTIVE_B, &b);
    bool interruptsWereDisabled;
    uint16_t index;
    HMC48200T_MotorResult result;
    if(profileIndex >= HMC48200T_MOTOR_PROFILE_COUNT)
        return(HMC_MOTOR_BAD_ARGUMENT);
    destination = !va ? HMC_MOTOR_ACTIVE_A : (!vb ? HMC_MOTOR_ACTIVE_B :
            (HMC48200T_motorGenerationNewer(a.generation, b.generation) ?
             HMC_MOTOR_ACTIVE_B : HMC_MOTOR_ACTIVE_A));
    record.magic = HMC_MOTOR_ACTIVE_MAGIC;
    record.schema = HMC48200T_MOTOR_SCHEMA_VERSION;
    record.profileIndex = profileIndex;
    record.generation = generation;
    record.crc = HMC48200T_motorActiveCrc(&record);
    for(index = 0U; index < HMC_MOTOR_PROGRAM_WORDS; index++) commit[index] = 0xFFFFU;
    ((uint32_t *)commit)[0] = HMC_MOTOR_COMMIT;
    interruptsWereDisabled = Interrupt_disableGlobal();
    if(HMC48200T_motorFlashSelectBank() != Fapi_Status_Success)
    {
        result = HMC_MOTOR_FLASH_PROGRAM;
        goto done;
    }
    result = HMC48200T_motorFlashErase(destination);
    if(result == HMC_MOTOR_OK) result = HMC48200T_motorFlashProgram(
            destination, (const uint16_t *)&record, sizeof(record));
    if(result == HMC_MOTOR_OK) result = HMC48200T_motorFlashProgram(
            destination + HMC_MOTOR_COMMIT_OFFSET_WORDS, commit,
            HMC_MOTOR_PROGRAM_WORDS);
done:
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(result);
#endif
}

#endif  // HMC_BUILD_LEVEL_5_V2
