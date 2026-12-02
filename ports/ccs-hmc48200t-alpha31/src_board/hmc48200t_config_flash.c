#include "hmc48200t_config_flash.h"

#include <string.h>

#if defined(_FLASH) || defined(HMC_POWER_OUTPUT_ALLOWED)
#include "driverlib.h"
#include "device.h"
#include "F021_F28003x_C28x.h"
#endif

#define HMC_CONFIG_SLOT_A_ADDRESS        (0x09E000UL)
#define HMC_CONFIG_SLOT_B_ADDRESS        (0x09F000UL)
#define HMC_CONFIG_SLOT_LENGTH_WORDS     (0x1000UL)
#define HMC_CONFIG_COMMIT_OFFSET_WORDS   (0x0100UL)
#define HMC_CONFIG_MAGIC                 (0x484D4346UL)
#define HMC_CONFIG_COMMIT                (0x434F4D4DUL)
#define HMC_CONFIG_PROGRAM_WORDS         (8U)

typedef struct
{
    uint32_t magic;
    uint16_t schemaVersion;
    uint16_t payloadWords;
    uint32_t generation;
    uint32_t payloadCrc;
    HMC48200T_ProtectionConfig payload;
} HMC48200T_FlashRecord;

typedef char HMC48200T_RecordMustPrecedeCommit[
        (sizeof(HMC48200T_FlashRecord) <= HMC_CONFIG_COMMIT_OFFSET_WORDS) ?
        1 : -1];
typedef char HMC48200T_CommitMustFitSlot[
        ((HMC_CONFIG_COMMIT_OFFSET_WORDS + HMC_CONFIG_PROGRAM_WORDS) <=
         HMC_CONFIG_SLOT_LENGTH_WORDS) ? 1 : -1];

#if defined(_FLASH)
#pragma CODE_SECTION(HMC48200T_configFlashSave, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_configFlashWait, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_configFlashProgram, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_configFlashVerifyWords, ".TI.ramfunc");
#pragma CODE_SECTION(HMC48200T_configFlashSelectBank, ".TI.ramfunc");
#endif

#if defined(_FLASH) || defined(HMC_POWER_OUTPUT_ALLOWED)
static Fapi_StatusType HMC48200T_configFlashSelectBank(void)
{
    Fapi_StatusType status = Fapi_initializeAPI(F021_CPU0_BASE_ADDRESS,
            DEVICE_SYSCLK_FREQ / 1000000UL);

    if(status != Fapi_Status_Success)
    {
        return(status);
    }

    // F28003x advisory: prefetch must be disabled, with a pipeline flush,
    // while Fapi_setActiveFlashBank changes Flash wait-state configuration.
    Flash_disablePrefetch(FLASH0CTRL_BASE);
    FLASH_DELAY_CONFIG;
    status = Fapi_setActiveFlashBank(Fapi_FlashBank1);
    Flash_enablePrefetch(FLASH0CTRL_BASE);
    FLASH_DELAY_CONFIG;

    return(status);
}

static bool HMC48200T_configFlashWait(void)
{
    while(Fapi_checkFsmForReady() == Fapi_Status_FsmBusy)
    {
        SysCtl_serviceWatchdog();
    }
    return(Fapi_getFsmStatus() == 0U);
}

static bool HMC48200T_configFlashVerifyWords(uint32_t address,
                                             const uint16_t *expected,
                                             uint16_t wordCount)
{
    const volatile uint16_t *actual = (const volatile uint16_t *)address;
    uint16_t index;
    for(index = 0U; index < wordCount; index++)
    {
        if(actual[index] != expected[index]) return(false);
    }
    return(true);
}

static HMC48200T_ConfigResult HMC48200T_configFlashProgram(
        uint32_t address, const uint16_t *data, uint16_t wordCount)
{
    uint16_t offset = 0U;
    uint16_t block[HMC_CONFIG_PROGRAM_WORDS];
    uint16_t count;
    uint16_t index;
    Fapi_StatusType status;

    while(offset < wordCount)
    {
        count = (uint16_t)(wordCount - offset);
        if(count > HMC_CONFIG_PROGRAM_WORDS) count = HMC_CONFIG_PROGRAM_WORDS;
        for(index = 0U; index < HMC_CONFIG_PROGRAM_WORDS; index++)
            block[index] = (index < count) ? data[offset + index] : 0xFFFFU;
        status = Fapi_issueProgrammingCommand((uint32_t *)(address + offset),
                block, HMC_CONFIG_PROGRAM_WORDS, 0, 0,
                Fapi_AutoEccGeneration);
        if(status != Fapi_Status_Success) return(HMC_CONFIG_FLASH_PROGRAM);
        if(!HMC48200T_configFlashWait()) return(HMC_CONFIG_FLASH_PROGRAM);
        if(!HMC48200T_configFlashVerifyWords(address + offset, block,
                                              HMC_CONFIG_PROGRAM_WORDS))
            return(HMC_CONFIG_FLASH_VERIFY);
        offset = (uint16_t)(offset + HMC_CONFIG_PROGRAM_WORDS);
    }
    return(HMC_CONFIG_OK);
}
#endif

static bool HMC48200T_configFlashReadSlot(uint32_t address,
                                          HMC48200T_FlashRecord *record)
{
    const volatile HMC48200T_FlashRecord *stored =
            (const volatile HMC48200T_FlashRecord *)address;
    const volatile uint32_t *commit = (const volatile uint32_t *)(
            address + HMC_CONFIG_COMMIT_OFFSET_WORDS);

    if((stored->magic != HMC_CONFIG_MAGIC) ||
       (stored->schemaVersion != HMC48200T_CONFIG_SCHEMA_VERSION) ||
       (stored->payloadWords != sizeof(HMC48200T_ProtectionConfig)) ||
       (*commit != HMC_CONFIG_COMMIT))
        return(false);
    memcpy(record, (const void *)stored, sizeof(*record));
    if(record->payloadCrc != HMC48200T_configCrc32(&record->payload))
        return(false);
    return(HMC48200T_configValidate(&record->payload) == HMC_CONFIG_OK);
}

static bool HMC48200T_configGenerationNewer(uint32_t left, uint32_t right)
{
    return((int32_t)(left - right) > 0L);
}

bool HMC48200T_configFlashLoad(HMC48200T_ProtectionConfig *config,
                               uint32_t *generation)
{
    HMC48200T_FlashRecord slotA;
    HMC48200T_FlashRecord slotB;
    bool validA;
    bool validB;
    const HMC48200T_FlashRecord *selected;

    if((config == (HMC48200T_ProtectionConfig *)0) ||
       (generation == (uint32_t *)0)) return(false);
    validA = HMC48200T_configFlashReadSlot(HMC_CONFIG_SLOT_A_ADDRESS, &slotA);
    validB = HMC48200T_configFlashReadSlot(HMC_CONFIG_SLOT_B_ADDRESS, &slotB);
    if(!validA && !validB) return(false);
    selected = (!validB || (validA && HMC48200T_configGenerationNewer(
            slotA.generation, slotB.generation))) ? &slotA : &slotB;
    *config = selected->payload;
    *generation = selected->generation;
    return(true);
}

HMC48200T_ConfigResult HMC48200T_configFlashSave(
        const HMC48200T_ProtectionConfig *config, uint32_t generation)
{
#if !defined(_FLASH) && !defined(HMC_POWER_OUTPUT_ALLOWED)
    (void)config;
    (void)generation;
    return(HMC_CONFIG_UNSUPPORTED_BUILD);
#else
    HMC48200T_FlashRecord record;
    HMC48200T_FlashRecord slotA;
    HMC48200T_FlashRecord slotB;
    uint32_t destination;
    uint16_t commitBlock[HMC_CONFIG_PROGRAM_WORDS];
    bool validA;
    bool validB;
    bool interruptsWereDisabled;
    Fapi_StatusType status;
    HMC48200T_ConfigResult result;
    uint16_t index;
    uint16_t *recordWords = (uint16_t *)&record;

    if(config == (const HMC48200T_ProtectionConfig *)0)
        return(HMC_CONFIG_BAD_ARGUMENT);
    validA = HMC48200T_configFlashReadSlot(HMC_CONFIG_SLOT_A_ADDRESS, &slotA);
    validB = HMC48200T_configFlashReadSlot(HMC_CONFIG_SLOT_B_ADDRESS, &slotB);
    if(!validA) destination = HMC_CONFIG_SLOT_A_ADDRESS;
    else if(!validB) destination = HMC_CONFIG_SLOT_B_ADDRESS;
    else destination = HMC48200T_configGenerationNewer(slotA.generation,
                                                       slotB.generation) ?
            HMC_CONFIG_SLOT_B_ADDRESS : HMC_CONFIG_SLOT_A_ADDRESS;

    // C28x addresses 16-bit words; byte-oriented memset(0xFF) is ambiguous.
    for(index = 0U; index < sizeof(record); index++)
        recordWords[index] = 0xFFFFU;
    record.magic = HMC_CONFIG_MAGIC;
    record.schemaVersion = HMC48200T_CONFIG_SCHEMA_VERSION;
    record.payloadWords = sizeof(HMC48200T_ProtectionConfig);
    record.generation = generation;
    record.payloadCrc = HMC48200T_configCrc32(config);
    record.payload = *config;
    for(index = 0U; index < HMC_CONFIG_PROGRAM_WORDS; index++)
        commitBlock[index] = 0xFFFFU;
    ((uint32_t *)commitBlock)[0] = HMC_CONFIG_COMMIT;

    interruptsWereDisabled = Interrupt_disableGlobal();
    SysCtl_serviceWatchdog();
    status = HMC48200T_configFlashSelectBank();
    if(status != Fapi_Status_Success)
    {
        result = HMC_CONFIG_FLASH_PROGRAM;
        goto done;
    }
    status = Fapi_issueAsyncCommandWithAddress(Fapi_EraseSector,
                                                (uint32_t *)destination);
    if((status != Fapi_Status_Success) || !HMC48200T_configFlashWait())
    {
        result = HMC_CONFIG_FLASH_ERASE;
        goto done;
    }
    result = HMC48200T_configFlashProgram(destination,
            (const uint16_t *)&record, sizeof(record));
    if(result != HMC_CONFIG_OK) goto done;
    result = HMC48200T_configFlashProgram(
            destination + HMC_CONFIG_COMMIT_OFFSET_WORDS,
            commitBlock, HMC_CONFIG_PROGRAM_WORDS);
    if(result != HMC_CONFIG_OK) goto done;
    if(!HMC48200T_configFlashReadSlot(destination, &slotA) ||
       (slotA.generation != generation))
        result = HMC_CONFIG_FLASH_VERIFY;

done:
    SysCtl_serviceWatchdog();
    if(interruptsWereDisabled == false) Interrupt_enableGlobal();
    return(result);
#endif
}
