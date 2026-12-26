#include "trace37.h"
#include "hmc48200t_diag.h"

#include <string.h>

#include "driverlib.h"
#include "hal.h"
#include "hmc48200t_comm_test.h"
#include "hmc48200t_safety.h"
#include "hmc48200t_version.h"
#if defined(HMC_BUILD_LEVEL_5_V2)
#include "hmc48200t_motor.h"
#include "hmc48200t_motor_flash.h"
#include "hmc48200t_hfi.h"
#include "hmc48200t_run.h"
#include "motor1_drive.h"
#endif

#define HMC_DIAG_LINE_LENGTH       (128U)
#if defined(HMC_BUILD_LEVEL_5_V2)
#define HMC_DIAG_PROTOCOL_VERSION  (7U)
#define HMC_DIAG_TX_LENGTH         (896U)
#else
#define HMC_DIAG_PROTOCOL_VERSION  (7U)
#define HMC_DIAG_TX_LENGTH         (512U)
#endif

static char hmcDiagLine[HMC_DIAG_LINE_LENGTH];
static uint16_t hmcDiagLength;
static bool hmcDiagDiscardLine;
static bool hmcWaitDelimiter;
static uint16_t hmcRxRecoveries;
static uint16_t hmcRxLast;
static char hmcDiagTx[HMC_DIAG_TX_LENGTH];
#if defined(HMC_BUILD_LEVEL_5_V2)
#pragma DATA_SECTION(hmcDiagTx, "datalog_data");
#endif
static uint16_t hmcDiagTxHead;
static uint16_t hmcDiagTxTail;

// The C28x compiler does not coalesce identical string literals. These common
// protocol errors are named once so the v7 command surface does not consume a
// separate Flash copy at every call site.
static const char hmcDiagErrBadArgument[] = "bad_argument";
static const char hmcDiagErrArmed[] = "armed";
#if defined(HMC_BUILD_LEVEL_5_V2)
static const char hmcDiagErrConstraint[] = "constraint";
static const char hmcDiagErrOutOfRange[] = "out_of_range";
#endif

// C28x char objects occupy one 16-bit word. Pack output-only response text two
// bytes per word; command strings remain ordinary C strings for safe parsing.
#if defined(HMC_BUILD_LEVEL_5_V2)
// " fast_id=0 hfi=0 profiles=4 pwm_hz=20000 motor_id_limits=3 motor_id_snapshot=1 autoscale_host=1 run_control=1 low_saliency_start=1 recovery_open_loop=1 profile_schema=4"
static const uint16_t hmcDiagPackedHelloCaps[] = {
    0x6620U, 0x7361U, 0x5F74U, 0x6469U, 0x303DU, 0x6820U, 0x6966U, 0x303DU,
    0x7020U, 0x6F72U, 0x6966U, 0x656CU, 0x3D73U, 0x2034U, 0x7770U, 0x5F6DU,
    0x7A68U, 0x323DU, 0x3030U, 0x3030U, 0x6D20U, 0x746FU, 0x726FU, 0x695FU,
    0x5F64U, 0x696CU, 0x696DU, 0x7374U, 0x333DU, 0x6D20U, 0x746FU, 0x726FU,
    0x695FU, 0x5F64U, 0x6E73U, 0x7061U, 0x6873U, 0x746FU, 0x313DU, 0x6120U,
    0x7475U, 0x736FU, 0x6163U, 0x656CU, 0x685FU, 0x736FU, 0x3D74U, 0x2031U,
    0x7572U, 0x5F6EU, 0x6F63U, 0x746EU, 0x6F72U, 0x3D6CU, 0x2031U, 0x6F6CU,
    0x5F77U, 0x6173U, 0x696CU, 0x6E65U, 0x7963U, 0x735FU, 0x6174U, 0x7472U,
    0x313DU, 0x7220U, 0x6365U, 0x766FU, 0x7265U, 0x5F79U, 0x706FU, 0x6E65U,
    0x6C5FU, 0x6F6FU, 0x3D70U, 0x2031U, 0x7270U, 0x666FU, 0x6C69U, 0x5F65U,
    0x6373U, 0x6568U, 0x616DU, 0x343DU, 0x0000U,
};
#endif

// "OK cmd=selftest interface=rs485_uart scope=internal\r\n"
static const uint16_t hmcDiagPackedRs485SelfTest[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x733DU, 0x6C65U, 0x7466U, 0x7365U, 0x2074U,
    0x6E69U, 0x6574U, 0x6672U, 0x6361U, 0x3D65U, 0x7372U, 0x3834U, 0x5F35U,
    0x6175U, 0x7472U, 0x7320U, 0x6F63U, 0x6570U, 0x693DU, 0x746EU, 0x7265U,
    0x616EU, 0x0D6CU, 0x000AU, 0x0000U,
};

// "OK cmd=selftest interface=canfd scope=internal\r\n"
static const uint16_t hmcDiagPackedCanFdSelfTest[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x733DU, 0x6C65U, 0x7466U, 0x7365U, 0x2074U,
    0x6E69U, 0x6574U, 0x6672U, 0x6361U, 0x3D65U, 0x6163U, 0x666EU, 0x2064U,
    0x6373U, 0x706FU, 0x3D65U, 0x6E69U, 0x6574U, 0x6E72U, 0x6C61U, 0x0A0DU,
    0x0000U,
};

// "OK cmd=selftest interface=can scope=internal\r\n"
static const uint16_t hmcDiagPackedCanSelfTest[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x733DU, 0x6C65U, 0x7466U, 0x7365U, 0x2074U,
    0x6E69U, 0x6574U, 0x6672U, 0x6361U, 0x3D65U, 0x6163U, 0x206EU, 0x6373U,
    0x706FU, 0x3D65U, 0x6E69U, 0x6574U, 0x6E72U, 0x6C61U, 0x0A0DU, 0x0000U,
};

// "OK cmd=arm current_protection=hardware_only\r\n"
static const uint16_t hmcDiagPackedArmHardwareOnly[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x613DU, 0x6D72U, 0x6320U, 0x7275U, 0x6572U,
    0x746EU, 0x705FU, 0x6F72U, 0x6574U, 0x7463U, 0x6F69U, 0x3D6EU, 0x6168U,
    0x6472U, 0x6177U, 0x6572U, 0x6F5FU, 0x6C6EU, 0x0D79U, 0x000AU, 0x0000U,
};

// "OK cmd=arm current_protection=software\r\n"
static const uint16_t hmcDiagPackedArmSoftware[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x613DU, 0x6D72U, 0x6320U, 0x7275U, 0x6572U,
    0x746EU, 0x705FU, 0x6F72U, 0x6574U, 0x7463U, 0x6F69U, 0x3D6EU, 0x6F73U,
    0x7466U, 0x6177U, 0x6572U, 0x0A0DU, 0x0000U,
};

#if defined(HMC_BUILD_LEVEL_5_V2)
// "OK cmd=motor_id_start warning=rotation_possible\r\n"
static const uint16_t hmcDiagPackedMotorIdStart[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x6D3DU, 0x746FU, 0x726FU, 0x695FU, 0x5F64U,
    0x7473U, 0x7261U, 0x2074U, 0x6177U, 0x6E72U, 0x6E69U, 0x3D67U, 0x6F72U,
    0x6174U, 0x6974U, 0x6E6FU, 0x705FU, 0x736FU, 0x6973U, 0x6C62U, 0x0D65U,
    0x000AU, 0x0000U,
};

// "OK cmd=run_start warning=rotation_possible\r\n"
static const uint16_t hmcDiagPackedRunStart[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x723DU, 0x6E75U, 0x735FU, 0x6174U, 0x7472U,
    0x7720U, 0x7261U, 0x696EU, 0x676EU, 0x723DU, 0x746FU, 0x7461U, 0x6F69U,
    0x5F6EU, 0x6F70U, 0x7373U, 0x6269U, 0x656CU, 0x0A0DU, 0x0000U,
};
#endif

// "OK cmd=boot board=HMC48200T rev=A\r\n"
static const uint16_t hmcDiagPackedBoot[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x623DU, 0x6F6FU, 0x2074U, 0x6F62U, 0x7261U,
    0x3D64U, 0x4D48U, 0x3443U, 0x3238U, 0x3030U, 0x2054U, 0x6572U, 0x3D76U,
    0x0D41U, 0x000AU, 0x0000U,
};

// "OK cmd=cfg_get group=software"
static const uint16_t hmcDiagPackedCfgSoftware[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x675FU, 0x7465U, 0x6720U,
    0x6F72U, 0x7075U, 0x733DU, 0x666FU, 0x7774U, 0x7261U, 0x0065U, 0x0000U,
};

// "OK cmd=cfg_get group=cmpss"
static const uint16_t hmcDiagPackedCfgCmpss[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x675FU, 0x7465U, 0x6720U,
    0x6F72U, 0x7075U, 0x633DU, 0x706DU, 0x7373U, 0x0000U,
};

// "OK cmd=cfg_get group=drv"
static const uint16_t hmcDiagPackedCfgDrv[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x675FU, 0x7465U, 0x6720U,
    0x6F72U, 0x7075U, 0x643DU, 0x7672U, 0x0000U,
};

// "OK cmd=cfg_defaults pending_crc="
static const uint16_t hmcDiagPackedCfgDefaults[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x645FU, 0x6665U, 0x7561U,
    0x746CU, 0x2073U, 0x6570U, 0x646EU, 0x6E69U, 0x5F67U, 0x7263U, 0x3D63U,
    0x0000U,
};

// "OK cmd=cfg_validate pending_crc="
static const uint16_t hmcDiagPackedCfgValidate[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x765FU, 0x6C61U, 0x6469U,
    0x7461U, 0x2065U, 0x6570U, 0x646EU, 0x6E69U, 0x5F67U, 0x7263U, 0x3D63U,
    0x0000U,
};

// "OK cmd=cfg_apply active_crc="
static const uint16_t hmcDiagPackedCfgApply[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x615FU, 0x7070U, 0x796CU,
    0x6120U, 0x7463U, 0x7669U, 0x5F65U, 0x7263U, 0x3D63U, 0x0000U,
};

// "OK cmd=cfg_save generation="
static const uint16_t hmcDiagPackedCfgSave[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x633DU, 0x6766U, 0x735FU, 0x7661U, 0x2065U,
    0x6567U, 0x656EU, 0x6172U, 0x6974U, 0x6E6FU, 0x003DU, 0x0000U,
};

// "ERR code=control_busy owner="
static const uint16_t hmcDiagPackedControlBusy[] = {
    0x5245U, 0x2052U, 0x6F63U, 0x6564U, 0x633DU, 0x6E6FU, 0x7274U, 0x6C6FU,
    0x625FU, 0x7375U, 0x2079U, 0x776FU, 0x656EU, 0x3D72U, 0x0000U,
};

// "OK cmd=set_current value_mA="
static const uint16_t hmcDiagPackedSetCurrent[] = {
    0x4B4FU, 0x6320U, 0x646DU, 0x733DU, 0x7465U, 0x635FU, 0x7275U, 0x6572U,
    0x746EU, 0x7620U, 0x6C61U, 0x6575U, 0x6D5FU, 0x3D41U, 0x0000U,
};

// SCIA command parsing and formatting run outside the motor-control ISR.
// Prefer code density for these cold paths while retaining the project's
// speed-optimized settings for control, protection and shutdown functions.
#pragma FUNCTION_OPTIONS(HMC48200T_diagPrintTelemetry, "--opt_for_space")
#if defined(HMC_BUILD_LEVEL_5_V2)
#pragma FUNCTION_OPTIONS(HMC48200T_diagPrintMotorIdStatus, "--opt_for_space")
#pragma FUNCTION_OPTIONS(HMC48200T_diagPrintMotorIdFailure, "--opt_for_space")
#pragma FUNCTION_OPTIONS(HMC48200T_diagPrintRunConfig, "--opt_for_space")
#pragma FUNCTION_OPTIONS(HMC48200T_diagPrintRunStatus, "--opt_for_space")
#pragma FUNCTION_OPTIONS(HMC48200T_diagPrintRunFailure, "--opt_for_space")
#pragma FUNCTION_OPTIONS(HMC48200T_diagExecuteV4, "--opt_for_space")
#endif
#pragma FUNCTION_OPTIONS(HMC48200T_diagExecute, "--opt_for_space")

static void HMC48200T_diagPutChar(char value)
{
    uint16_t next = hmcDiagTxHead + 1U;

    if(next >= HMC_DIAG_TX_LENGTH)
    {
        next = 0U;
    }
    if(next != hmcDiagTxTail)
    {
        hmcDiagTx[hmcDiagTxHead] = value;
        hmcDiagTxHead = next;
    }
}

static void HMC48200T_diagServiceTx(void)
{
    while((hmcDiagTxTail != hmcDiagTxHead) &&
          (SCI_getTxFIFOStatus(SCIA_BASE) != SCI_FIFO_TX16))
    {
        SCI_writeCharNonBlocking(SCIA_BASE,
                (uint16_t)hmcDiagTx[hmcDiagTxTail]);
        hmcDiagTxTail++;
        if(hmcDiagTxTail >= HMC_DIAG_TX_LENGTH)
        {
            hmcDiagTxTail = 0U;
        }
    }
}

static void HMC48200T_diagPutString(const char *text)
{
    while(*text != '\0')
    {
        HMC48200T_diagPutChar(*text++);
    }
}

static void HMC48200T_diagPutPacked(const uint16_t *text)
{
    uint16_t packed;
    while((packed = *text++) != 0U)
    {
        HMC48200T_diagPutChar((char)(packed & 0x00FFU));
        packed >>= 8;
        if(packed == 0U) return;
        HMC48200T_diagPutChar((char)packed);
    }
}

static void HMC48200T_diagOkStart(const char *command)
{
    HMC48200T_diagPutString("OK cmd=");
    HMC48200T_diagPutString(command);
}

static void HMC48200T_diagEnd(void)
{
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagOk(const char *command)
{
    HMC48200T_diagOkStart(command);
    HMC48200T_diagEnd();
}

static void HMC48200T_diagPutHex32(uint32_t value)
{
    int16_t shift;
    uint16_t digit;

    HMC48200T_diagPutString("0x");
    for(shift = 28; shift >= 0; shift -= 4)
    {
        digit = (uint16_t)((value >> shift) & 0x0FUL);
        HMC48200T_diagPutChar((char)((digit < 10U) ?
                ('0' + digit) : ('A' + digit - 10U)));
    }
}

#if defined(HMC_BUILD_LEVEL_5_V2)
static void HMC48200T_diagPutHex16(uint16_t value)
{
    int16_t shift;
    uint16_t digit;
    for(shift = 12; shift >= 0; shift -= 4)
    {
        digit = (uint16_t)((value >> shift) & 0x000FU);
        HMC48200T_diagPutChar((char)((digit < 10U) ?
                ('0' + digit) : ('A' + digit - 10U)));
    }
}
#endif

static void HMC48200T_diagPutSigned(int32_t value)
{
    char digits[12];
    uint16_t length = 0U;
    uint32_t magnitude;

    if(value < 0L)
    {
        HMC48200T_diagPutChar('-');
        magnitude = (uint32_t)(-(value + 1L)) + 1UL;
    }
    else
    {
        magnitude = (uint32_t)value;
    }

    do
    {
        digits[length++] = (char)('0' + (magnitude % 10UL));
        magnitude /= 10UL;
    }
    while((magnitude != 0UL) && (length < (uint16_t)sizeof(digits)));

    while(length > 0U)
    {
        HMC48200T_diagPutChar(digits[--length]);
    }
}

static void HMC48200T_diagPutUnsigned(uint32_t value)
{
    char digits[10];
    uint16_t length = 0U;

    do
    {
        digits[length++] = (char)('0' + (value % 10UL));
        value /= 10UL;
    }
    while((value != 0UL) && (length < (uint16_t)sizeof(digits)));

    while(length > 0U)
    {
        HMC48200T_diagPutChar(digits[--length]);
    }
}

static void HMC48200T_diagPutKeySigned(const char *key, int32_t value)
{
    HMC48200T_diagPutChar(' ');
    HMC48200T_diagPutString(key);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutSigned(value);
}

static void HMC48200T_diagPutKeyHex(const char *key, uint32_t value)
{
    HMC48200T_diagPutChar(' ');
    HMC48200T_diagPutString(key);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutHex32(value);
}

static void HMC48200T_diagPutKeyUnsigned(const char *key, uint32_t value)
{
    HMC48200T_diagPutChar(' ');
    HMC48200T_diagPutString(key);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutUnsigned(value);
}

static const char *HMC48200T_diagBuildName(void)
{
#if defined(HMC_BUILD_LEVEL_5_V2)
    return("BL5_V2_FLASH");
#elif defined(HMC_BUILD_LEVEL_5)
    return("BL5_RAM");
#elif defined(HMC_BUILD_LEVEL_4)
    return("BL4_RAM");
#elif defined(HMC_BUILD_LEVEL_3)
    return("BL3_RAM");
#elif defined(HMC_BUILD_LEVEL_2)
    return("BL2_RAM");
#elif defined(HMC_POWER_OUTPUT_ALLOWED)
    return("BL1_RAM");
#elif defined(_FLASH)
    return("DIAG_FLASH");
#else
    return("DIAG_RAM");
#endif
}

static bool HMC48200T_diagParseMagnitude(const char *text, uint32_t limit,
                                         uint32_t *value)
{
    uint32_t parsed = 0UL;
    uint32_t digit;

    if((text == (const char *)0) || (*text == '\0')) return(false);
    while(*text != '\0')
    {
        if((*text < '0') || (*text > '9')) return(false);
        digit = (uint32_t)(*text++ - '0');
        if(parsed > ((limit - digit) / 10UL)) return(false);
        parsed = (parsed * 10UL) + digit;
    }
    *value = parsed;
    return(true);
}

#if defined(HMC_BUILD_LEVEL_5_V2)
static bool HMC48200T_diagParseUint32(const char *text, uint32_t *value)
{
    if((text != (const char *)0) && (*text == '+')) text++;
    return(HMC48200T_diagParseMagnitude(text, 0xFFFFFFFFUL, value));
}
#endif

static bool HMC48200T_diagParseInt32(const char *text, int32_t *value)
{
    uint32_t magnitude;
    bool negative = false;

    if(text == (const char *)0) return(false);
    if((*text == '-') || (*text == '+'))
    {
        negative = (*text == '-');
        text++;
    }
    if(!HMC48200T_diagParseMagnitude(text,
            negative ? 0x80000000UL : 0x7FFFFFFFUL, &magnitude)) return(false);
    if(negative)
        *value = (magnitude == 0x80000000UL) ?
                (int32_t)0x80000000UL : -(int32_t)magnitude;
    else *value = (int32_t)magnitude;
    return(true);
}

static void HMC48200T_diagPrintHello(void)
{
    HMC48200T_diagPutString("OK cmd=hello proto=");
    HMC48200T_diagPutSigned(HMC_DIAG_PROTOCOL_VERSION);
    HMC48200T_diagPutString(" board=HMC48200T rev=A build=");
    HMC48200T_diagPutString(HMC48200T_diagBuildName());
    HMC48200T_diagPutString(" fw=");
    HMC48200T_diagPutString(HMC48200T_FIRMWARE_VERSION);
#if defined(_FLASH)
    HMC48200T_diagPutString(" storage=flash");
#else
    HMC48200T_diagPutString(" storage=ram");
#endif
    HMC48200T_diagPutString(" power=");
#if defined(HMC_POWER_OUTPUT_ALLOWED)
    HMC48200T_diagPutChar('1');
#else
    HMC48200T_diagPutChar('0');
#endif
    HMC48200T_diagPutString(" arm_key=0 hardware_only_current=0 ibus_snapshot=1 manual=1 bench4=1 sync38=1 guard386=1 cfg386=1 peak_codes=64 rs_model=354379 ls_model=530098 ol1=1 olmin=12 olmax=15 olms=6000 olrev=2");
    HMC48200T_diagPutKeyUnsigned("rx_recoveries", hmcRxRecoveries);
    HMC48200T_diagPutKeyHex("rx_last", hmcRxLast);
    HMC48200T_diagPutKeyHex("reset_cause",
            hmc48200tSafety.bootResetCause);
#if defined(HMC_BUILD_LEVEL_5_V2)
    HMC48200T_diagPutPacked(hmcDiagPackedHelloCaps);
#else
    HMC48200T_diagPutString(
            " fast_id=0 hfi=0 profiles=0 pwm_hz=10000");
#endif
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagError(const char *code);

/* A disarmed-only, bounded response. No lease refresh and no mutation. */
static void HMC48200T_diagPrintIbusFault(void)
{
    const volatile HMC48200T_IbusSnapshot *f = &hmc48200tSafety.ibusFault;
    if(HMC48200T_isArmed())
    {
        HMC48200T_diagError(hmcDiagErrArmed);
        return;
    }
    HMC48200T_diagPutString("OK cmd=fault_ibus");
    HMC48200T_diagPutKeyUnsigned("valid", f->valid);
    if(f->valid)
    {
        HMC48200T_diagPutKeyUnsigned("src", f->source);
        HMC48200T_diagPutKeyUnsigned("seq", f->sequence);
        HMC48200T_diagPutKeyUnsigned("raw", f->raw);
        HMC48200T_diagPutKeyHex("off_f32", f->offset_f32);
        HMC48200T_diagPutKeyHex("sf_f32", f->scale_f32);
        HMC48200T_diagPutKeyHex("i_f32", f->current_f32);
        HMC48200T_diagPutKeyUnsigned("limit_ma", f->limit_mA);
    }
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintStatus(const char *command)
{
    HMC48200T_diagPutString("OK cmd=");
    HMC48200T_diagPutString(command);
    HMC48200T_diagPutKeySigned("state", (int32_t)hmc48200tSafety.state);
    HMC48200T_diagPutKeyHex("faults", hmc48200tSafety.activeFaults);
    HMC48200T_diagPutKeyHex("latched", hmc48200tSafety.latchedFaults);
    HMC48200T_diagPutKeyHex("cause", hmc48200tSafety.faultCauseMask);
    HMC48200T_diagPutKeySigned("arm", hmc48200tPowerArmAuthorized ? 1L : 0L);
    HMC48200T_diagPutKeySigned("current_protection",
            (int32_t)hmc48200tSafety.currentProtectionMode);
    HMC48200T_diagPutKeySigned("lease_ms", hmc48200tSafety.armLeaseMs);
    HMC48200T_diagPutKeySigned("disarm_reason",
            (int32_t)hmc48200tSafety.lastDisarmReason);
    HMC48200T_diagPutKeySigned("i_valid",
            hmc48200tSafety.phaseCurrentValid ? 1L : 0L);
    HMC48200T_diagPutKeySigned("gate_live",
            HMC48200T_getGateEnableLive() ? 1L : 0L);
    HMC48200T_diagPutKeySigned("pwm_enable",
            HMC48200T_getPwmEnabledLive() ? 1L : 0L);
    HMC48200T_diagPutKeyHex("tz_u", HMC48200T_getTripFlagLive(0U));
    HMC48200T_diagPutKeyHex("tz_v", HMC48200T_getTripFlagLive(1U));
    HMC48200T_diagPutKeyHex("tz_w", HMC48200T_getTripFlagLive(2U));
    HMC48200T_diagPutKeySigned("cal_src",
            (int32_t)hmc48200tSafety.vbusCalibrationSource);
    HMC48200T_diagPutKeyUnsigned("vbus_adc", hmc48200tSafety.vbusAdc);
    HMC48200T_diagPutKeyUnsigned("ibus_adc", hmc48200tSafety.ibusAdc);
    HMC48200T_diagPutKeyUnsigned("phase_design_mA",
            HMC48200T_PHASE_DESIGN_LIMIT_MA);
    HMC48200T_diagPutKeyUnsigned("ibus_design_mA",
            HMC48200T_IBUS_DESIGN_LIMIT_MA);
    HMC48200T_diagPutKeyHex("trip_u", hmc48200tSafety.tripFlags[0]);
    HMC48200T_diagPutKeyHex("trip_v", hmc48200tSafety.tripFlags[1]);
    HMC48200T_diagPutKeyHex("trip_w", hmc48200tSafety.tripFlags[2]);
    HMC48200T_diagPutKeySigned("prot_valid",
            hmc48200tSafety.protectionSnapshotValid ? 1L : 0L);
    HMC48200T_diagPutKeyHex("cmp1", hmc48200tSafety.cmpss1Status);
    HMC48200T_diagPutKeyHex("cmp3", hmc48200tSafety.cmpss3Status);
    HMC48200T_diagPutKeyUnsigned("cmp_ul", hmc48200tSafety.cmpUlow);
    HMC48200T_diagPutKeyUnsigned("cmp_vl", hmc48200tSafety.cmpVlow);
    HMC48200T_diagPutKeyUnsigned("cmp_vh", hmc48200tSafety.cmpVhigh);
    HMC48200T_diagPutKeyUnsigned("cmp_wh", hmc48200tSafety.cmpWhigh);
    HMC48200T_diagPutKeyUnsigned("prot_iu", hmc48200tSafety.protectionAdc[0]);
    HMC48200T_diagPutKeyUnsigned("prot_iv", hmc48200tSafety.protectionAdc[1]);
    HMC48200T_diagPutKeyUnsigned("prot_iw", hmc48200tSafety.protectionAdc[2]);
    HMC48200T_diagPutKeyUnsigned("prot_en",
            hmc48200tSafety.protectionGateEnable);
    HMC48200T_diagPutKeyUnsigned("prot_nfault",
            hmc48200tSafety.protectionNfault);
    HMC48200T_diagPutKeyUnsigned("prot_pgd",
            hmc48200tSafety.protectionPgd);
    HMC48200T_diagPutString("\r\n");
}

static const char *HMC48200T_diagLatchMode(uint16_t mode)
{
    return(mode == HMC_LATCH_AUTO_RECOVERABLE ? "auto_recoverable" : "manual");
}

static const char *HMC48200T_diagOcpMode(uint16_t mode)
{
    return(mode == HMC_DRV_OCP_RETRY ? "retry" : "latched");
}

static void HMC48200T_diagConfigPair(const char *name, uint32_t active,
                                    uint32_t pending)
{
    HMC48200T_diagPutString(" a_");
    HMC48200T_diagPutString(name);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutUnsigned(active);
    HMC48200T_diagPutString(" p_");
    HMC48200T_diagPutString(name);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutUnsigned(pending);
}

static void HMC48200T_diagPrintConfigStatus(void)
{
    HMC48200T_diagPutString("OK cmd=cfg_status");
    HMC48200T_diagPutKeyUnsigned("schema", HMC48200T_CONFIG_SCHEMA_VERSION);
    HMC48200T_diagPutKeyUnsigned("generation", hmc48200tConfig.generation);
    HMC48200T_diagPutKeyUnsigned("source", hmc48200tConfig.source);
    HMC48200T_diagPutKeyHex("active_crc", hmc48200tConfig.activeCrc);
    HMC48200T_diagPutKeyHex("pending_crc", hmc48200tConfig.pendingCrc);
    HMC48200T_diagPutKeyUnsigned("dirty", hmc48200tConfig.pendingDirty ? 1U : 0U);
    HMC48200T_diagPutString(" latch=");
    HMC48200T_diagPutString(HMC48200T_diagLatchMode(
            hmc48200tConfig.active.latchMode));
    HMC48200T_diagPutKeyUnsigned("auto_eligible",
            hmc48200tSafety.autoClearEligible ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("auto_clear_ms",
            hmc48200tSafety.autoClearRemainingMs);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintConfigSoftware(void)
{
    const HMC48200T_ProtectionConfig *a = &hmc48200tConfig.active;
    const HMC48200T_ProtectionConfig *p = &hmc48200tConfig.pending;
    HMC48200T_diagPutPacked(hmcDiagPackedCfgSoftware);
    HMC48200T_diagConfigPair("vmin", a->vbusMin_mV, p->vbusMin_mV);
    HMC48200T_diagConfigPair("vmax", a->vbusMax_mV, p->vbusMax_mV);
    HMC48200T_diagConfigPair("pre", a->phasePrearm_mA, p->phasePrearm_mA);
    HMC48200T_diagConfigPair("fast", a->phaseFast_mA, p->phaseFast_mA);
    HMC48200T_diagConfigPair("fastn", a->phaseFastSamples, p->phaseFastSamples);
    HMC48200T_diagConfigPair("run", a->phaseRun_mA, p->phaseRun_mA);
    HMC48200T_diagConfigPair("runms", a->phaseRun_ms, p->phaseRun_ms);
    HMC48200T_diagConfigPair("cmdmax", a->phaseCommandMax_mA,
                            p->phaseCommandMax_mA);
    HMC48200T_diagConfigPair("ibus", a->ibusStop_mA, p->ibusStop_mA);
    HMC48200T_diagConfigPair("t0", (uint32_t)a->ntc0Max_cC, (uint32_t)p->ntc0Max_cC);
    HMC48200T_diagConfigPair("t1", (uint32_t)a->ntc1Max_cC, (uint32_t)p->ntc1Max_cC);
    HMC48200T_diagConfigPair("lease_ms", a->lease_ms, p->lease_ms);
    HMC48200T_diagConfigPair("dwell", a->autoClearDwell_ms, p->autoClearDwell_ms);
    HMC48200T_diagPutString(" a_latch_mode=");
    HMC48200T_diagPutString(HMC48200T_diagLatchMode(a->latchMode));
    HMC48200T_diagPutString(" p_latch_mode=");
    HMC48200T_diagPutString(HMC48200T_diagLatchMode(p->latchMode));
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintConfigCmpss(void)
{
    HMC48200T_diagPutPacked(hmcDiagPackedCfgCmpss);
    HMC48200T_diagConfigPair("trip",
            hmc48200tConfig.active.cmpssTrip_mA,
            hmc48200tConfig.pending.cmpssTrip_mA);
    HMC48200T_diagPutString(" filter=32/32/30\r\n");
}

static void HMC48200T_diagPrintConfigDrv(void)
{
    const HMC48200T_ProtectionConfig *a = &hmc48200tConfig.active;
    const HMC48200T_ProtectionConfig *p = &hmc48200tConfig.pending;
    HMC48200T_diagPutPacked(hmcDiagPackedCfgDrv);
    HMC48200T_diagConfigPair("src", a->gateSource_mA, p->gateSource_mA);
    HMC48200T_diagConfigPair("sink", a->gateSink_mA, p->gateSink_mA);
    HMC48200T_diagConfigPair("tdrive", a->tdrive_ns, p->tdrive_ns);
    HMC48200T_diagConfigPair("dead", a->deadtime_ns, p->deadtime_ns);
    HMC48200T_diagConfigPair("vds", a->vds_mV, p->vds_mV);
    HMC48200T_diagConfigPair("deg", a->ocpDeg_us, p->ocpDeg_us);
    HMC48200T_diagConfigPair("sen", a->sen_mV, p->sen_mV);
    HMC48200T_diagConfigPair("retry", a->retry_us, p->retry_us);
    HMC48200T_diagPutString(" a_ocp_mode=");
    HMC48200T_diagPutString(HMC48200T_diagOcpMode(a->ocpMode));
    HMC48200T_diagPutString(" p_ocp_mode=");
    HMC48200T_diagPutString(HMC48200T_diagOcpMode(p->ocpMode));
    HMC48200T_diagPutString(" pwm=6 csa_gain=20 cbc=0\r\n");
}

static void HMC48200T_diagPrintArmTrace(void)
{
    HMC48200T_diagPutString("OK cmd=armtrace");
    HMC48200T_diagPutKeyUnsigned("stage", hmc48200tSafety.armTraceStage);
    HMC48200T_diagPutKeyUnsigned("en_pre",
            hmc48200tSafety.armGateBeforeEnable);
    HMC48200T_diagPutKeyUnsigned("en_post",
            hmc48200tSafety.armGateAfterEnable);
    HMC48200T_diagPutKeyUnsigned("en_5us",
            hmc48200tSafety.armGateAfterDelay);
    HMC48200T_diagPutKeyUnsigned("auth_post",
            hmc48200tSafety.armAuthAfterEnable);
    HMC48200T_diagPutKeyUnsigned("auth_5us",
            hmc48200tSafety.armAuthAfterDelay);
    HMC48200T_diagPutKeyHex("trip_u",
            hmc48200tSafety.armTripAfterEnable[0]);
    HMC48200T_diagPutKeyHex("trip_v",
            hmc48200tSafety.armTripAfterEnable[1]);
    HMC48200T_diagPutKeyHex("trip_w",
            hmc48200tSafety.armTripAfterEnable[2]);
    HMC48200T_diagPutKeyUnsigned("cmp_u",
            hmc48200tSafety.protectionPwmCmpA[0]);
    HMC48200T_diagPutKeyUnsigned("cmp_v",
            hmc48200tSafety.protectionPwmCmpA[1]);
    HMC48200T_diagPutKeyUnsigned("cmp_w",
            hmc48200tSafety.protectionPwmCmpA[2]);
    HMC48200T_diagPutKeyUnsigned("ctr_u",
            hmc48200tSafety.protectionPwmCounter[0]);
    HMC48200T_diagPutKeyUnsigned("ctr_v",
            hmc48200tSafety.protectionPwmCounter[1]);
    HMC48200T_diagPutKeyUnsigned("ctr_w",
            hmc48200tSafety.protectionPwmCounter[2]);
    HMC48200T_diagPutKeyUnsigned("fast_n",
            hmc48200tSafety.protectionFastOverCurrentSamples);
    HMC48200T_diagPutKeySigned("prot_iu_mA",
            hmc48200tSafety.protectionPhaseCurrent_mA[0]);
    HMC48200T_diagPutKeySigned("prot_iv_mA",
            hmc48200tSafety.protectionPhaseCurrent_mA[1]);
    HMC48200T_diagPutKeySigned("prot_iw_mA",
            hmc48200tSafety.protectionPhaseCurrent_mA[2]);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintAdc(void)
{
    HMC48200T_diagPutString("OK cmd=adc");
    HMC48200T_diagPutKeySigned("vraw_mV",
            (int32_t)(hmc48200tSafety.vbusRaw_V * 1000.0f));
    HMC48200T_diagPutKeySigned("vbus_mV",
            (int32_t)(hmc48200tSafety.vbusCalibrated_V * 1000.0f));
    HMC48200T_diagPutKeyUnsigned("vbus_adc", hmc48200tSafety.vbusAdc);
    HMC48200T_diagPutKeyUnsigned("vbus_a3_adc", hmc48200tSafety.vbusAdcA3);
    HMC48200T_diagPutKeyUnsigned("vbus_b9_adc", hmc48200tSafety.vbusAdcB9);
    HMC48200T_diagPutKeyUnsigned("ibus_adc", hmc48200tSafety.ibusAdc);
    HMC48200T_diagPutKeyUnsigned("iu_adc", hmc48200tSafety.phaseAdc[0]);
    HMC48200T_diagPutKeyUnsigned("iv_adc", hmc48200tSafety.phaseAdc[1]);
    HMC48200T_diagPutKeyUnsigned("iw_adc", hmc48200tSafety.phaseAdc[2]);
    HMC48200T_diagPutKeySigned("iu_off",
            (int32_t)hmc48200tSafety.phaseOffset_ad[0]);
    HMC48200T_diagPutKeySigned("iv_off",
            (int32_t)hmc48200tSafety.phaseOffset_ad[1]);
    HMC48200T_diagPutKeySigned("iw_off",
            (int32_t)hmc48200tSafety.phaseOffset_ad[2]);
    HMC48200T_diagPutKeySigned("ibus_off",
            (int32_t)hmc48200tSafety.ibusOffset_ad);
    HMC48200T_diagPutKeySigned("i_valid",
            hmc48200tSafety.phaseCurrentValid ? 1L : 0L);
    HMC48200T_diagPutKeySigned("ibus_mA",
            (int32_t)(hmc48200tSafety.ibus_A * 1000.0f));
    HMC48200T_diagPutKeySigned("iu_mA",
            (int32_t)(hmc48200tSafety.phaseCurrent_A[0] * 1000.0f));
    HMC48200T_diagPutKeySigned("iv_mA",
            (int32_t)(hmc48200tSafety.phaseCurrent_A[1] * 1000.0f));
    HMC48200T_diagPutKeySigned("iw_mA",
            (int32_t)(hmc48200tSafety.phaseCurrent_A[2] * 1000.0f));
    HMC48200T_diagPutKeySigned("ntc0_adc", hmc48200tSafety.ntc0Adc);
    HMC48200T_diagPutKeySigned("ntc1_adc", hmc48200tSafety.ntc1Adc);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintDrv(void)
{
    uint16_t index;

    HMC48200T_diagPutString("OK cmd=drv");
    HMC48200T_diagPutKeySigned("verified",
            hmc48200tSafety.driverVerified ? 1L : 0L);
    HMC48200T_diagPutKeyHex("status0", drvicVars_M1.statReg00.all);
    HMC48200T_diagPutKeyHex("status1", drvicVars_M1.statReg01.all);
    HMC48200T_diagPutKeyUnsigned("rx_timeout",
            hmc48200tDrvSpiDiagnostics.rxTimeout ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("enable_timeout",
            hmc48200tDrvSpiDiagnostics.enableTimeout ? 1U : 0U);
    HMC48200T_diagPutKeyHex("mismatch",
            hmc48200tDrvSpiDiagnostics.mismatchMask);
    HMC48200T_diagPutKeyHex("pins_pre_en",
            hmc48200tDrvSpiDiagnostics.pinsBeforeEnable);
    HMC48200T_diagPutKeyHex("pins_post_en",
            hmc48200tDrvSpiDiagnostics.pinsAfterEnable);
    HMC48200T_diagPutKeyHex("pins_pre_rb",
            hmc48200tDrvSpiDiagnostics.pinsBeforeReadback);
    HMC48200T_diagPutKeyHex("pins_post_rb",
            hmc48200tDrvSpiDiagnostics.pinsAfterReadback);
    HMC48200T_diagPutKeyUnsigned("en_gpio",
            hmc48200tDrvSpiDiagnostics.enableGpioNumber);
    HMC48200T_diagPutKeyUnsigned("en_dir",
            hmc48200tDrvSpiDiagnostics.enableDirection);
    HMC48200T_diagPutKeyHex("en_pad",
            hmc48200tDrvSpiDiagnostics.enablePadConfig);
    HMC48200T_diagPutKeyUnsigned("en_latch",
            hmc48200tDrvSpiDiagnostics.enableLatchAfterEnable);
    HMC48200T_diagPutKeyUnsigned("en_pin",
            hmc48200tDrvSpiDiagnostics.enablePinAfterEnable);
    HMC48200T_diagPutKeyUnsigned("en_live",
            (uint16_t)GPIO_readPin(MTR1_GATE_EN_GPIO));
    HMC48200T_diagPutKeyHex("handle_pre",
            hmc48200tDrvSpiDiagnostics.driverHandleBeforeSetup);
    HMC48200T_diagPutKeyHex("handle_expected",
            hmc48200tDrvSpiDiagnostics.driverHandleExpected);
    HMC48200T_diagPutKeyHex("handle_post",
            hmc48200tDrvSpiDiagnostics.driverHandleAfterSetup);
    HMC48200T_diagPutKeyHex("spi_post",
            hmc48200tDrvSpiDiagnostics.spiHandleAfterSetup);
    HMC48200T_diagPutKeyUnsigned("cs_post",
            hmc48200tDrvSpiDiagnostics.csGpioAfterSetup);
    HMC48200T_diagPutKeyUnsigned("en_pre_setup",
            hmc48200tDrvSpiDiagnostics.enableGpioBeforeSetup);
    HMC48200T_diagPutKeyUnsigned("en_post_setup",
            hmc48200tDrvSpiDiagnostics.enableGpioAfterSetup);
    for(index = 0U; index < 6U; index++)
    {
        HMC48200T_diagPutString(" exp");
        HMC48200T_diagPutUnsigned((uint32_t)index + 2UL);
        HMC48200T_diagPutChar('=');
        HMC48200T_diagPutHex32(
                hmc48200tDrvSpiDiagnostics.expectedCtrl[index]);
        HMC48200T_diagPutString(" act");
        HMC48200T_diagPutUnsigned((uint32_t)index + 2UL);
        HMC48200T_diagPutChar('=');
        HMC48200T_diagPutHex32(
                hmc48200tDrvSpiDiagnostics.actualCtrl[index]);
    }
    HMC48200T_diagPutString("\r\n");
}

#if defined(HMC_POWER_OUTPUT_ALLOWED)
static const char *HMC48200T_diagFaultClearError(void)
{
    switch(hmc48200tSafety.lastFaultClearResult)
    {
        case HMC_FAULT_CLEAR_PGD: return("pgd");
        case HMC_FAULT_CLEAR_DRV_READBACK: return("drv_readback");
        case HMC_FAULT_CLEAR_NFAULT: return("nfault");
        case HMC_FAULT_CLEAR_PHASE_OFFSET: return("phase_offset");
        case HMC_FAULT_CLEAR_ACTIVE: return("fault_active");
        case HMC_FAULT_CLEAR_PRECONDITION: return("bad_state");
        default: return("fault_active");
    }
}
#endif

#if defined(HMC_BUILD_LEVEL_5_V2)
#define HMC_TEL_STATE_KEY       "st"
#define HMC_TEL_FAULTS_KEY      "f"
#define HMC_TEL_LATCHED_KEY     "l"
#define HMC_TEL_CAUSE_KEY       "c"
#define HMC_TEL_ARM_KEY         "a"
#define HMC_TEL_DISARM_KEY      "dr"
#define HMC_TEL_PGD_KEY         "pg"
#define HMC_TEL_NFAULT_KEY      "nf"
#define HMC_TEL_DRV_KEY         "dv"
#define HMC_TEL_I_VALID_KEY     "ivd"
#define HMC_TEL_CAL_KEY         "vc"
#define HMC_TEL_VRAW_KEY        "vr"
#define HMC_TEL_VBUS_KEY        "vb"
#define HMC_TEL_IBUS_KEY        "ib"
#define HMC_TEL_IU_KEY          "iu"
#define HMC_TEL_IV_KEY          "iv"
#define HMC_TEL_IW_KEY          "iw"
#define HMC_TEL_NTC0_KEY        "t0"
#define HMC_TEL_NTC1_KEY        "t1"
#define HMC_TEL_FREQ_KEY        "fq"
#define HMC_TEL_VMAX_KEY        "vm"
#define HMC_TEL_ACCEL_KEY       "ac"
#define HMC_TEL_CURRENT_KEY     "ic"
#define HMC_TEL_RUN_KEY         "r"
#define HMC_TEL_CURRENT_MAX_KEY "im"
#define HMC_TEL_CURRENT_PROTECTION_KEY "cp"
#else
#define HMC_TEL_STATE_KEY       "state"
#define HMC_TEL_FAULTS_KEY      "faults"
#define HMC_TEL_LATCHED_KEY     "latched"
#define HMC_TEL_CAUSE_KEY       "cause"
#define HMC_TEL_ARM_KEY         "arm"
#define HMC_TEL_DISARM_KEY      "disarm_reason"
#define HMC_TEL_PGD_KEY         "pgd"
#define HMC_TEL_NFAULT_KEY      "nfault"
#define HMC_TEL_DRV_KEY         "drv"
#define HMC_TEL_I_VALID_KEY     "i_valid"
#define HMC_TEL_CAL_KEY         "cal"
#define HMC_TEL_VRAW_KEY        "vraw_mV"
#define HMC_TEL_VBUS_KEY        "vbus_mV"
#define HMC_TEL_IBUS_KEY        "ibus_mA"
#define HMC_TEL_IU_KEY          "iu_mA"
#define HMC_TEL_IV_KEY          "iv_mA"
#define HMC_TEL_IW_KEY          "iw_mA"
#define HMC_TEL_NTC0_KEY        "ntc0_cC"
#define HMC_TEL_NTC1_KEY        "ntc1_cC"
#define HMC_TEL_FREQ_KEY        "freq_mHz"
#define HMC_TEL_VMAX_KEY        "vmax_mV"
#define HMC_TEL_ACCEL_KEY       "accel_mHzps"
#define HMC_TEL_CURRENT_KEY     "current_cmd_mA"
#define HMC_TEL_RUN_KEY         "run"
#define HMC_TEL_CURRENT_MAX_KEY "current_max_mA"
#define HMC_TEL_CURRENT_PROTECTION_KEY "current_protection"
#endif

static void HMC48200T_diagPrintTelemetry(void)
{
    int16_t counts38[3];
    float32_t sf38;
    bool lock38=Interrupt_disableGlobal();
    counts38[0]=ppb37[0];counts38[1]=ppb37[1];counts38[2]=ppb37[2];
    sf38=hmc48200tSafety.phaseCurrentValid ?
       scale38*1000.f:0.f;
    if(!lock38)Interrupt_enableGlobal();
    HMC48200T_diagPutString("OK cmd=telemetry");
    HMC48200T_diagPutKeyUnsigned("seq", hmc48200tSafety.telemetrySequence);
    HMC48200T_diagPutKeySigned(HMC_TEL_STATE_KEY,
            (int32_t)hmc48200tSafety.state);
    HMC48200T_diagPutKeyHex(HMC_TEL_FAULTS_KEY,
            hmc48200tSafety.activeFaults);
    HMC48200T_diagPutKeyHex(HMC_TEL_LATCHED_KEY,
            hmc48200tSafety.latchedFaults);
    HMC48200T_diagPutKeyHex(HMC_TEL_CAUSE_KEY,
            hmc48200tSafety.faultCauseMask);
    HMC48200T_diagPutKeySigned(HMC_TEL_ARM_KEY,
            hmc48200tPowerArmAuthorized ? 1L : 0L);
    HMC48200T_diagPutKeySigned(HMC_TEL_CURRENT_PROTECTION_KEY,
            (int32_t)hmc48200tSafety.currentProtectionMode);
    HMC48200T_diagPutKeySigned(HMC_TEL_DISARM_KEY,
            (int32_t)hmc48200tSafety.lastDisarmReason);
    HMC48200T_diagPutKeySigned(HMC_TEL_PGD_KEY,
            GPIO_readPin(54U) ? 1L : 0L);
    HMC48200T_diagPutKeySigned(HMC_TEL_NFAULT_KEY,
            GPIO_readPin(MTR1_PM_nFAULT_GPIO) ? 1L : 0L);
    HMC48200T_diagPutKeySigned(HMC_TEL_DRV_KEY,
            hmc48200tSafety.driverVerified ? 1L : 0L);
    HMC48200T_diagPutKeySigned(HMC_TEL_I_VALID_KEY,
            hmc48200tSafety.phaseCurrentValid ? 1L : 0L);
    HMC48200T_diagPutKeySigned(HMC_TEL_CAL_KEY,
            hmc48200tSafety.vbusCalibrationVerified ? 1L : 0L);
    HMC48200T_diagPutKeySigned(HMC_TEL_VRAW_KEY,
            (int32_t)(hmc48200tSafety.vbusRaw_V * 1000.0f));
    HMC48200T_diagPutKeySigned(HMC_TEL_VBUS_KEY,
            (int32_t)(hmc48200tSafety.vbusCalibrated_V * 1000.0f));
    HMC48200T_diagPutKeySigned(HMC_TEL_IBUS_KEY,
            (int32_t)(hmc48200tSafety.ibus_A * 1000.0f));
    HMC48200T_diagPutKeySigned(HMC_TEL_IU_KEY,
            (int32_t)(counts38[0] * sf38));
    HMC48200T_diagPutKeySigned(HMC_TEL_IV_KEY,
            (int32_t)(counts38[1] * sf38));
    HMC48200T_diagPutKeySigned(HMC_TEL_IW_KEY,
            (int32_t)(counts38[2] * sf38));
    HMC48200T_diagPutKeySigned(HMC_TEL_NTC0_KEY,
            (int32_t)(hmc48200tSafety.ntc0_C * 100.0f));
    HMC48200T_diagPutKeySigned(HMC_TEL_NTC1_KEY,
            (int32_t)(hmc48200tSafety.ntc1_C * 100.0f));
    HMC48200T_diagPutKeySigned(HMC_TEL_FREQ_KEY,
            hmc48200tSafety.bl2Frequency_mHz);
    HMC48200T_diagPutKeySigned(HMC_TEL_VMAX_KEY,
            hmc48200tSafety.bl2Voltage_mV);
    HMC48200T_diagPutKeySigned(HMC_TEL_ACCEL_KEY,
            hmc48200tSafety.bl2Accel_mHzps);
    HMC48200T_diagPutKeySigned(HMC_TEL_CURRENT_KEY,
            hmc48200tSafety.phaseCommand_mA);
    HMC48200T_diagPutKeySigned(HMC_TEL_RUN_KEY,
            hmc48200tSafety.runRequested ? 1L : 0L);
    HMC48200T_diagPutKeyUnsigned(HMC_TEL_CURRENT_MAX_KEY,
            HMC48200T_getCurrentCommandLimit_mA());
#if defined(HMC_BUILD_LEVEL_5_V2)
    HMC48200T_diagPutKeyUnsigned("op", hmc48200tMotorStatus.idState);
    HMC48200T_diagPutKeyUnsigned("est", hmc48200tMotorStatus.estState);
    HMC48200T_diagPutKeyUnsigned("idp",
            hmc48200tMotorStatus.progress_permille);
    HMC48200T_diagPutKeyUnsigned("pf",
            hmc48200tMotorStatus.activeProfile);
    HMC48200T_diagPutKeyUnsigned("hq",
            hmc48200tHfiStatus.qualified ? 1U : 0U);
    HMC48200T_diagPutKeySigned("ha",
            (int32_t)(hmc48200tHfiStatus.angle_rad * 1000.0f));
    HMC48200T_diagPutKeySigned("ea",
            (int32_t)(motorVars_M1.anglePLL_rad * 1000.0f));
    HMC48200T_diagPutKeySigned("hfa",
            (int32_t)(hmc48200tHfiStatus.blendedAngle_rad * 1000.0f));
    HMC48200T_diagPutKeyUnsigned("aq",
            hmc48200tHfiStatus.quality_permille);
    HMC48200T_diagPutKeyUnsigned("hf",
            hmc48200tHfiStatus.forced ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("isr",
            hmc48200tMotorStatus.isrUtil_permille);
    HMC48200T_diagPutKeyUnsigned("ito",
            hmc48200tMotorStatus.isrTimeouts);
    HMC48200T_diagPutKeyUnsigned("rs", hmc48200tRunStatus.state);
    HMC48200T_diagPutKeyUnsigned("rm", hmc48200tRunStatus.mode);
    HMC48200T_diagPutKeySigned("rt", hmc48200tRunCommand.targetSpeed_mHz);
    HMC48200T_diagPutKeySigned("rf", hmc48200tRunStatus.referenceSpeed_mHz);
    HMC48200T_diagPutKeyUnsigned("os", hmc48200tRunStatus.selectedStrategy);
    HMC48200T_diagPutKeySigned("re", hmc48200tRunStatus.estimatedSpeed_mHz);
    HMC48200T_diagPutKeySigned("oa", hmc48200tRunStatus.openLoopAngle_mrad);
    HMC48200T_diagPutKeySigned("fa", hmc48200tRunStatus.fusedAngle_mrad);
    HMC48200T_diagPutKeySigned("bv", hmc48200tRunStatus.bemf_mV);
    HMC48200T_diagPutKeyUnsigned("ov", hmc48200tRunStatus.observerValid ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("oq",
            hmc48200tRunStatus.observerQuality_permille);
    HMC48200T_diagPutKeyUnsigned("rr",
            hmc48200tRunStatus.recoveryAttempts);
#endif
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagError(const char *code)
{
    HMC48200T_diagPutString("ERR code=");
    HMC48200T_diagPutString(code);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagControlBusy(void)
{
    HMC48200T_diagPutPacked(hmcDiagPackedControlBusy);
#if defined(HMC_BUILD_LEVEL_5_V2)
    HMC48200T_diagPutString(HMC48200T_controlOwnerName(
            HMC48200T_getControlOwner()));
#else
    HMC48200T_diagPutUnsigned((uint32_t)HMC48200T_getControlOwner());
#endif
    HMC48200T_diagPutString("\r\n");
}

#if defined(HMC_BUILD_LEVEL_5_V2)
static void HMC48200T_diagPrintMotorConfig(void)
{
    const HMC48200T_MotorIdConfig *cfg =
            &hmc48200tMotorStatus.pendingConfig;
    HMC48200T_diagPutString("OK cmd=motor_cfg");
    HMC48200T_diagPutKeyUnsigned("pole_pairs", cfg->polePairs);
    HMC48200T_diagPutKeyUnsigned("rated_mv", cfg->ratedVoltage_mV);
    HMC48200T_diagPutKeyUnsigned("rated_ma", cfg->ratedCurrent_mA);
    HMC48200T_diagPutKeyUnsigned("max_freq_mhz", cfg->maxElectricalFreq_mHz);
    HMC48200T_diagPutKeyUnsigned("res_est_ma", cfg->resEstCurrent_mA);
    HMC48200T_diagPutKeyUnsigned("ind_est_ma", cfg->indEstCurrent_mA);
    HMC48200T_diagPutKeyUnsigned("speed_pi_max_ma",
            cfg->speedPiMaxCurrent_mA);
    HMC48200T_diagPutKeyUnsigned("flux_exc_mhz", cfg->fluxExcFreq_mHz);
    HMC48200T_diagPutKeyUnsigned("volrec_deadtime_ns", cfg->volrecDeadtime_ns);
    HMC48200T_diagPutKeyUnsigned("volrec_mos_drop_mv", cfg->volrecMosDrop_mV);
    HMC48200T_diagPutKeyUnsigned("volrec_duty_margin_permille",
            cfg->volrecDutyMargin_permille);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintMotorIdStatus(void)
{
    const HMC48200T_MotorProfile *p =
            &hmc48200tMotorStatus.workingProfile;
    bool estimatorEnabled = EST_isEnabled(motorVars_M1.estHandle);
    bool pwmEnabled = HAL_getPwmEnableStatus(motorVars_M1.halMtrHandle);
    HMC48200T_diagPutString("OK cmd=motor_id_status");
    HMC48200T_diagPutKeyUnsigned("state", hmc48200tMotorStatus.idState);
    HMC48200T_diagPutKeyUnsigned("pass", hmc48200tMotorStatus.idPass + 1U);
    HMC48200T_diagPutKeyUnsigned("est", hmc48200tMotorStatus.estState);
    HMC48200T_diagPutKeyUnsigned("phase",
            hmc48200tMotorStatus.projectPhase);
    HMC48200T_diagPutKeyUnsigned("est_error",
            hmc48200tMotorStatus.estErrorCode);
    HMC48200T_diagPutKeyUnsigned("traj_error",
            hmc48200tMotorStatus.trajectoryError ? 1U : 0U);
    HMC48200T_diagPutString(" owner=");
    HMC48200T_diagPutString(HMC48200T_controlOwnerName(
            HMC48200T_getControlOwner()));
    HMC48200T_diagPutKeyUnsigned("progress",
            hmc48200tMotorStatus.progress_permille);
    HMC48200T_diagPutKeyUnsigned("available",
            hmc48200tMotorStatus.resultAvailable ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("repeat",
            hmc48200tMotorStatus.repeatabilityPassed ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("accepted",
            hmc48200tMotorStatus.resultAccepted ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("quality", p->quality);
    HMC48200T_diagPutKeyUnsigned("rs0", p->pass[0].rs_uOhm);
    HMC48200T_diagPutKeyUnsigned("rs1", p->pass[1].rs_uOhm);
    HMC48200T_diagPutKeyUnsigned("ld0", p->pass[0].ld_nH);
    HMC48200T_diagPutKeyUnsigned("ld1", p->pass[1].ld_nH);
    HMC48200T_diagPutKeyUnsigned("lq0", p->pass[0].lq_nH);
    HMC48200T_diagPutKeyUnsigned("lq1", p->pass[1].lq_nH);
    HMC48200T_diagPutKeyUnsigned("flux0", p->pass[0].flux_uWb);
    HMC48200T_diagPutKeyUnsigned("flux1", p->pass[1].flux_uWb);
    HMC48200T_diagPutKeyHex("invalid0",
            hmc48200tMotorStatus.resultInvalidMask[0]);
    HMC48200T_diagPutKeyHex("invalid1",
            hmc48200tMotorStatus.resultInvalidMask[1]);
    HMC48200T_diagPutKeyUnsigned("flux_max",
            hmc48200tMotorStatus.resultFluxMax_uWb);
    HMC48200T_diagPutKeyUnsigned("res_adc_counts",
            hmc48200tMotorStatus.resEstCurrentAdcCounts);
    HMC48200T_diagPutKeyUnsigned("ind_adc_counts",
            hmc48200tMotorStatus.indEstCurrentAdcCounts);
    HMC48200T_diagPutKeyUnsigned("pi_adc_counts",
            hmc48200tMotorStatus.speedPiMaxCurrentAdcCounts);
    HMC48200T_diagPutKeyUnsigned("limited",
            hmc48200tMotorStatus.referenceLimited ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("limit_samples",
            hmc48200tMotorStatus.referenceLimitSamples);
    HMC48200T_diagPutKeyUnsigned("no_rot_grace_ms",
            hmc48200tMotorStatus.noRotationGraceRemaining_ms);
    HMC48200T_diagPutKeyUnsigned("no_rot_ms",
            hmc48200tMotorStatus.noRotationElapsed_ms);
    HMC48200T_diagPutKeyUnsigned("wait_ms",
            hmc48200tMotorStatus.passTransitionRemaining_ms);
    HMC48200T_diagPutKeyUnsigned("tracking",
            hmc48200tMotorStatus.speedTracking_permille);
    HMC48200T_diagPutKeyUnsigned("pi_sat",
            hmc48200tMotorStatus.speedPiSaturation_permille);
    HMC48200T_diagPutKeySigned("speed_mhz",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.speedEST_Hz * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("speed_ref_mhz",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.estInputData.speed_ref_Hz * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("id_in_ma",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.Idq_in_A.value[0] * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("iq_in_ma",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.Idq_in_A.value[1] * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("id_out_ma",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.Idq_out_A.value[0] * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("iq_out_ma",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.Idq_out_A.value[1] * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("vd_mv",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.Vdq_out_V.value[0] * 1000.0f) : 0L);
    HMC48200T_diagPutKeySigned("vq_mv",
            estimatorEnabled ?
            (int32_t)(motorVars_M1.Vdq_out_V.value[1] * 1000.0f) : 0L);
    HMC48200T_diagPutKeyUnsigned("run",
            hmc48200tSafety.runRequested ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("online",
            motorVars_M1.flagRunIdentAndOnLine ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("est_on",
            estimatorEnabled ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("pwm",
            pwmEnabled ? 1U : 0U);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintMotorIdFailure(void)
{
    const HMC48200T_MotorIdFailureSnapshot *f =
            &hmc48200tMotorStatus.failure;
    HMC48200T_diagPutString("OK cmd=motor_id_failure");
    HMC48200T_diagPutKeyUnsigned("valid", f->valid ? 1U : 0U);
    HMC48200T_diagPutString(" reason=");
    HMC48200T_diagPutString(HMC48200T_motorFailureReasonName(
            (HMC48200T_MotorIdFailureReason)f->reason));
    HMC48200T_diagPutKeyUnsigned("owner", f->controlOwner);
    HMC48200T_diagPutKeyUnsigned("state", f->idState);
    HMC48200T_diagPutKeyUnsigned("phase", f->projectPhase);
    HMC48200T_diagPutKeyUnsigned("est", f->estState);
    HMC48200T_diagPutKeyUnsigned("est_error", f->estErrorCode);
    HMC48200T_diagPutKeyUnsigned("traj_error", f->trajectoryError);
    HMC48200T_diagPutKeySigned("speed_ref_mhz", f->speedRef_mHz);
    HMC48200T_diagPutKeySigned("speed_mhz", f->speedEst_mHz);
    HMC48200T_diagPutKeySigned("pi_ma", f->speedPiOutput_mA);
    HMC48200T_diagPutKeySigned("id_ref_ma", f->idRef_mA);
    HMC48200T_diagPutKeySigned("iq_ref_ma", f->iqRef_mA);
    HMC48200T_diagPutKeySigned("id_in_ma", f->idMeasured_mA);
    HMC48200T_diagPutKeySigned("iq_in_ma", f->iqMeasured_mA);
    HMC48200T_diagPutKeySigned("iu_ma", f->phaseCurrent_mA[0]);
    HMC48200T_diagPutKeySigned("iv_ma", f->phaseCurrent_mA[1]);
    HMC48200T_diagPutKeySigned("iw_ma", f->phaseCurrent_mA[2]);
    HMC48200T_diagPutKeySigned("vbus_mv", f->vbus_mV);
    HMC48200T_diagPutKeySigned("ibus_ma", f->ibus_mA);
    HMC48200T_diagPutKeySigned("vd_mv", f->vd_mV);
    HMC48200T_diagPutKeySigned("vq_mv", f->vq_mV);
    HMC48200T_diagPutKeyUnsigned("pwm", f->pwmEnabled);
    HMC48200T_diagPutKeyUnsigned("max_ref_ma", f->maxReference_mA);
    HMC48200T_diagPutKeyUnsigned("max_i_ma", f->maxMeasuredCurrent_mA);
    HMC48200T_diagPutKeyUnsigned("min_vbus_mv", f->minVbus_mV);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintProfile(uint16_t index,
                                       const HMC48200T_MotorProfile *p)
{
    HMC48200T_diagPutString("OK cmd=motor_profile_get");
    HMC48200T_diagPutKeyUnsigned("slot", index);
    if(p->generation==0UL && p->quality==HMC_MOTOR_QUALITY_EXTERNAL_VERIFIED)
        HMC48200T_diagPutString(" source=aug13_ram");
    HMC48200T_diagPutKeyUnsigned("generation", p->generation);
    HMC48200T_diagPutKeyUnsigned("quality", p->quality);
    HMC48200T_diagPutKeyUnsigned("pole_pairs", p->input.polePairs);
    HMC48200T_diagPutKeyUnsigned("rs_uohm", p->average.rs_uOhm);
    HMC48200T_diagPutKeyUnsigned("ld_nh", p->average.ld_nH);
    HMC48200T_diagPutKeyUnsigned("lq_nh", p->average.lq_nH);
    HMC48200T_diagPutKeyUnsigned("flux_uwb", p->average.flux_uWb);
    HMC48200T_diagPutKeyUnsigned("saliency", p->hfiSaliency_permille);
    HMC48200T_diagPutKeyUnsigned("snr_mdb", p->hfiSnr_mdb);
    HMC48200T_diagPutKeyUnsigned("std_mdeg", p->hfiAngleStd_mdeg);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintHfiConfig(void)
{
    const HMC48200T_HfiConfig *a = &hmc48200tHfiConfig;
    const HMC48200T_HfiConfig *p = &hmc48200tHfiPending;
    HMC48200T_diagPutString("OK cmd=hfi_cfg");
    HMC48200T_diagConfigPair("injection_mv", a->injection_mV, p->injection_mV);
    HMC48200T_diagConfigPair("target_ma", a->injectionTarget_mA,
                            p->injectionTarget_mA);
    HMC48200T_diagConfigPair("limit_ma", a->injectionLimit_mA,
                            p->injectionLimit_mA);
    HMC48200T_diagConfigPair("saliency", a->saliencyMin_permille,
                            p->saliencyMin_permille);
    HMC48200T_diagConfigPair("snr", a->snrMin_mdb, p->snrMin_mdb);
    HMC48200T_diagConfigPair("std", a->angleStdMax_mdeg,
                            p->angleStdMax_mdeg);
    HMC48200T_diagConfigPair("rise_hfi", a->riseHfiEnd_mHz,
                            p->riseHfiEnd_mHz);
    HMC48200T_diagConfigPair("rise_esmo", a->riseEsmoStart_mHz,
                            p->riseEsmoStart_mHz);
    HMC48200T_diagConfigPair("fall_hfi", a->fallHfiStart_mHz,
                            p->fallHfiStart_mHz);
    HMC48200T_diagConfigPair("fall_esmo", a->fallEsmoEnd_mHz,
                            p->fallEsmoEnd_mHz);
    HMC48200T_diagPutKeySigned("a_polarity", a->demodPolarity);
    HMC48200T_diagPutKeySigned("p_polarity", p->demodPolarity);
    HMC48200T_diagPutKeyUnsigned("dirty",
            hmc48200tHfiPendingDirty ? 1U : 0U);
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintHfiStatus(const char *command)
{
    HMC48200T_diagPutString("OK cmd=");
    HMC48200T_diagPutString(command);
    HMC48200T_diagPutKeyUnsigned("state", hmc48200tHfiStatus.state);
    HMC48200T_diagPutKeyUnsigned("qualified",
            hmc48200tHfiStatus.qualified ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("forced",
            hmc48200tHfiStatus.forced ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("saliency",
            hmc48200tHfiStatus.saliency_permille);
    HMC48200T_diagPutKeyUnsigned("snr_mdb", hmc48200tHfiStatus.snr_mdb);
    HMC48200T_diagPutKeyUnsigned("std_mdeg",
            hmc48200tHfiStatus.angleStd_mdeg);
    HMC48200T_diagPutKeySigned("angle_mrad",
            (int32_t)(hmc48200tHfiStatus.angle_rad * 1000.0f));
    HMC48200T_diagPutKeySigned("speed_mhz",
            (int32_t)(hmc48200tHfiStatus.speed_Hz * 1000.0f));
    HMC48200T_diagPutKeySigned("inj_mv",
            (int32_t)(hmc48200tHfiStatus.injection_V * 1000.0f));
    HMC48200T_diagPutKeySigned("ihf_ma",
            (int32_t)(hmc48200tHfiStatus.hfCurrent_A * 1000.0f));
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagRunPair(const char *name, int32_t active,
                                  int32_t pending)
{
    HMC48200T_diagPutString(" a_");
    HMC48200T_diagPutString(name);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutSigned(active);
    HMC48200T_diagPutString(" p_");
    HMC48200T_diagPutString(name);
    HMC48200T_diagPutChar('=');
    HMC48200T_diagPutSigned(pending);
}

static void HMC48200T_diagPrintRunConfig(const char *group)
{
    const HMC48200T_RunConfig *a = &hmc48200tRunActive;
    const HMC48200T_RunConfig *p = &hmc48200tRunPending;
    HMC48200T_diagPutString("OK cmd=run_cfg_get group=");
    HMC48200T_diagPutString(group);
    if(strcmp(group, "startup") == 0)
    {
        HMC48200T_diagRunPair("strategy", a->strategy, p->strategy);
        HMC48200T_diagRunPair("flying_start", a->flyingStart, p->flyingStart);
        HMC48200T_diagRunPair("align_angle_mdeg", a->alignAngle_mdeg,
                              p->alignAngle_mdeg);
        HMC48200T_diagRunPair("align_ma", a->alignCurrent_mA, p->alignCurrent_mA);
        HMC48200T_diagRunPair("align_ms", a->alignTime_ms, p->alignTime_ms);
        HMC48200T_diagRunPair("open_start_mhz", a->openLoopStart_mHz,
                              p->openLoopStart_mHz);
        HMC48200T_diagRunPair("startup_id_ma", a->startupId_mA, p->startupId_mA);
        HMC48200T_diagRunPair("startup_iq_ma", a->startupIq_mA, p->startupIq_mA);
        HMC48200T_diagRunPair("startup_accel_mhzps", a->startupAccel_mHzps,
                              p->startupAccel_mHzps);
    }
    else if(strcmp(group, "observer") == 0)
    {
        HMC48200T_diagRunPair("blend_start_mhz", a->blendStart_mHz,
                              p->blendStart_mHz);
        HMC48200T_diagRunPair("blend_end_mhz", a->blendEnd_mHz,
                              p->blendEnd_mHz);
        HMC48200T_diagRunPair("bemf_min_mv", a->bemfMin_mV, p->bemfMin_mV);
        HMC48200T_diagRunPair("angle_error_max_mdeg", a->angleErrorMax_mdeg,
                              p->angleErrorMax_mdeg);
        HMC48200T_diagRunPair("speed_track_min_permille",
                              a->speedTrackMin_permille,
                              p->speedTrackMin_permille);
        HMC48200T_diagRunPair("qualify_ms", a->qualifyTime_ms,
                              p->qualifyTime_ms);
        HMC48200T_diagRunPair("kslide_min_permille", a->kslideMin_permille,
                              p->kslideMin_permille);
        HMC48200T_diagRunPair("kslide_max_permille", a->kslideMax_permille,
                              p->kslideMax_permille);
        HMC48200T_diagRunPair("pll_kp_min_permille", a->pllKpMin_permille,
                              p->pllKpMin_permille);
        HMC48200T_diagRunPair("pll_kp_max_permille", a->pllKpMax_permille,
                              p->pllKpMax_permille);
        HMC48200T_diagRunPair("pll_kp_sf_permille", a->pllKpSf_permille,
                              p->pllKpSf_permille);
        HMC48200T_diagRunPair("pll_ki_permille", a->pllKi_permille,
                              p->pllKi_permille);
        HMC48200T_diagRunPair("bemf_filter_permille", a->bemfFilter_permille,
                              p->bemfFilter_permille);
        HMC48200T_diagRunPair("esmo_angle_offset_mdeg", a->esmoAngleOffset_mdeg,
                              p->esmoAngleOffset_mdeg);
        HMC48200T_diagRunPair("speed_filter_mhz", a->speedFilter_mHz,
                              p->speedFilter_mHz);
    }
    else if(strcmp(group, "control") == 0)
    {
        HMC48200T_diagRunPair("speed_kp_permille", a->speedKp_permille,
                              p->speedKp_permille);
        HMC48200T_diagRunPair("speed_ki_permille", a->speedKi_permille,
                              p->speedKi_permille);
        HMC48200T_diagRunPair("id_kp_permille", a->idKp_permille,
                              p->idKp_permille);
        HMC48200T_diagRunPair("id_ki_permille", a->idKi_permille,
                              p->idKi_permille);
        HMC48200T_diagRunPair("iq_kp_permille", a->iqKp_permille,
                              p->iqKp_permille);
        HMC48200T_diagRunPair("iq_ki_permille", a->iqKi_permille,
                              p->iqKi_permille);
        HMC48200T_diagRunPair("modulation_permille", a->modulationMax_permille,
                              p->modulationMax_permille);
        HMC48200T_diagRunPair("regen_margin_mv", a->regenStartMargin_mV,
                              p->regenStartMargin_mV);
    }
    else if(strcmp(group, "recovery") == 0)
    {
        HMC48200T_diagRunPair("recovery_speed_mhz", a->recoverySpeed_mHz,
                              p->recoverySpeed_mHz);
        HMC48200T_diagRunPair("recovery_ma", a->recoveryCurrent_mA,
                              p->recoveryCurrent_mA);
        HMC48200T_diagRunPair("recovery_timeout_ms", a->recoveryTimeout_ms,
                              p->recoveryTimeout_ms);
    }
    else
    {
        HMC48200T_diagPutKeyUnsigned("schema", HMC48200T_RUN_CONFIG_SCHEMA);
        HMC48200T_diagPutKeyUnsigned("dirty",
                hmc48200tRunPendingDirty ? 1U : 0U);
        HMC48200T_diagPutKeyUnsigned("profile",
                hmc48200tMotorStatus.activeProfile);
        HMC48200T_diagPutKeyUnsigned("generation",
                hmc48200tMotorStatus.profileLoaded ?
                hmc48200tMotorStatus.workingProfile.generation : 0UL);
    }
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintRunStatus(void)
{
    HMC48200T_diagPutString("OK cmd=run_status");
    HMC48200T_diagPutKeyUnsigned("state", hmc48200tRunStatus.state);
    HMC48200T_diagPutKeyUnsigned("strategy", hmc48200tRunStatus.selectedStrategy);
    HMC48200T_diagPutKeyUnsigned("mode", hmc48200tRunStatus.mode);
    HMC48200T_diagPutKeyUnsigned("active", hmc48200tRunStatus.active ? 1U : 0U);
    HMC48200T_diagPutKeySigned("target_mhz", hmc48200tRunCommand.targetSpeed_mHz);
    HMC48200T_diagPutKeySigned("ref_mhz", hmc48200tRunStatus.referenceSpeed_mHz);
    HMC48200T_diagPutKeySigned("est_mhz", hmc48200tRunStatus.estimatedSpeed_mHz);
    HMC48200T_diagPutKeySigned("torque_ma", hmc48200tRunCommand.targetTorque_mA);
    HMC48200T_diagPutKeyUnsigned("torque_limit_ma",
            hmc48200tRunCommand.torqueLimit_mA);
    HMC48200T_diagPutKeyUnsigned("observer",
            hmc48200tRunStatus.observerValid ? 1U : 0U);
    HMC48200T_diagPutKeyUnsigned("quality",
            hmc48200tRunStatus.observerQuality_permille);
    HMC48200T_diagPutKeyUnsigned("qualify_ms",
            hmc48200tRunStatus.qualifyElapsed_ms);
    HMC48200T_diagPutKeyUnsigned("recovery_ms",
            hmc48200tRunStatus.recoveryElapsed_ms);
    HMC48200T_diagPutKeyUnsigned("recoveries",
            hmc48200tRunStatus.recoveryAttempts);
    HMC48200T_diagPutKeySigned("bemf_mv", hmc48200tRunStatus.bemf_mV);
    HMC48200T_diagPutKeyUnsigned("current_max_ma",
            HMC48200T_getCurrentCommandLimit_mA());
    HMC48200T_diagPutString("\r\n");
}

static void HMC48200T_diagPrintRunFailure(void)
{
    const volatile HMC48200T_RunFailureSnapshot *f =
            &hmc48200tRunStatus.failure;
    HMC48200T_diagPutString("OK cmd=run_failure");
    HMC48200T_diagPutKeyUnsigned("valid", f->valid ? 1U : 0U);
    HMC48200T_diagPutString(" reason=");
    HMC48200T_diagPutString(HMC48200T_runFailureName(
            (HMC48200T_RunFailureReason)f->reason));
    HMC48200T_diagPutKeyUnsigned("state", f->state);
    HMC48200T_diagPutKeyUnsigned("strategy", f->strategy);
    HMC48200T_diagPutKeyUnsigned("mode", f->mode);
    HMC48200T_diagPutKeyUnsigned("recoveries", f->recoveryAttempts);
    HMC48200T_diagPutKeySigned("target_mhz", f->targetSpeed_mHz);
    HMC48200T_diagPutKeySigned("ref_mhz", f->referenceSpeed_mHz);
    HMC48200T_diagPutKeySigned("est_mhz", f->estimatedSpeed_mHz);
    HMC48200T_diagPutKeySigned("open_mrad", f->openLoopAngle_mrad);
    HMC48200T_diagPutKeySigned("esmo_mrad", f->esmoAngle_mrad);
    HMC48200T_diagPutKeySigned("fused_mrad", f->fusedAngle_mrad);
    HMC48200T_diagPutKeySigned("bemf_mv", f->bemf_mV);
    HMC48200T_diagPutKeySigned("angle_err_mdeg", f->angleError_mdeg);
    HMC48200T_diagPutKeySigned("id_ref_ma", f->idRef_mA);
    HMC48200T_diagPutKeySigned("iq_ref_ma", f->iqRef_mA);
    HMC48200T_diagPutKeySigned("id_in_ma", f->idMeasured_mA);
    HMC48200T_diagPutKeySigned("iq_in_ma", f->iqMeasured_mA);
    HMC48200T_diagPutKeySigned("iu_ma", f->phaseCurrent_mA[0]);
    HMC48200T_diagPutKeySigned("iv_ma", f->phaseCurrent_mA[1]);
    HMC48200T_diagPutKeySigned("iw_ma", f->phaseCurrent_mA[2]);
    HMC48200T_diagPutKeySigned("vbus_mv", f->vbus_mV);
    HMC48200T_diagPutKeySigned("ibus_ma", f->ibus_mA);
    HMC48200T_diagPutKeySigned("vd_mv", f->vd_mV);
    HMC48200T_diagPutKeySigned("vq_mv", f->vq_mV);
    HMC48200T_diagPutKeyUnsigned("quality", f->observerQuality_permille);
    HMC48200T_diagPutKeyUnsigned("pwm", f->pwmEnabled);
    HMC48200T_diagPutString("\r\n");
}

static bool HMC48200T_diagExecuteV4(void)
{
    char *name;
    char *value;
    char *token;
    int32_t parsed;
    uint16_t index;
    uint16_t count;
    uint16_t storedSchema;
    uint32_t storedGeneration;
    HMC48200T_MotorProfile profile;
    HMC48200T_MotorResult result;

    if(strcmp(hmcDiagLine, "run cfg get") == 0)
        HMC48200T_diagPrintRunConfig("status");
    else if(strncmp(hmcDiagLine, "run cfg get ", 12U) == 0)
    {
        name = &hmcDiagLine[12];
        if((strcmp(name, "startup") == 0) ||
           (strcmp(name, "observer") == 0) ||
           (strcmp(name, "control") == 0) ||
           (strcmp(name, "recovery") == 0))
            HMC48200T_diagPrintRunConfig(name);
        else HMC48200T_diagError(hmcDiagErrBadArgument);
    }
    else if(strncmp(hmcDiagLine, "run cfg set ", 12U) == 0)
    {
        name = strtok(&hmcDiagLine[12], " ");
        value = strtok((char *)0, " ");
        token = strtok((char *)0, " ");
        if((name == (char *)0) || (value == (char *)0) ||
           (token != (char *)0) || !HMC48200T_diagParseInt32(value, &parsed))
            HMC48200T_diagError(hmcDiagErrBadArgument);
        else if(HMC48200T_runPendingSet(name, parsed))
            HMC48200T_diagOk("run_cfg_set");
        else HMC48200T_diagError(HMC48200T_isArmed() ? hmcDiagErrArmed :
                               hmcDiagErrBadArgument);
    }
    else if(strcmp(hmcDiagLine, "run cfg validate") == 0)
    {
        if(HMC48200T_runValidateConfig(&hmc48200tRunPending))
            HMC48200T_diagOk("run_cfg_validate");
        else HMC48200T_diagError(hmcDiagErrConstraint);
    }
    else if(strcmp(hmcDiagLine, "run cfg apply") == 0)
    {
        if(HMC48200T_runApplyPending())
            HMC48200T_diagOk("run_cfg_apply");
        else HMC48200T_diagError(HMC48200T_isArmed() ? hmcDiagErrArmed :
                               hmcDiagErrConstraint);
    }
    else if(strcmp(hmcDiagLine, "run cfg discard") == 0)
    {
        if(HMC48200T_isArmed()) HMC48200T_diagError(hmcDiagErrArmed);
        else
        {
            HMC48200T_runPendingDiscard();
            HMC48200T_diagOk("run_cfg_discard");
        }
    }
    else if(strcmp(hmcDiagLine, "run cfg defaults") == 0)
    {
        if(HMC48200T_isArmed()) HMC48200T_diagError(hmcDiagErrArmed);
        else
        {
            HMC48200T_runLoadDefaults(&hmc48200tRunPending);
            hmc48200tRunPendingDirty = true;
            HMC48200T_diagOk("run_cfg_defaults");
        }
    }
    else if(strcmp(hmcDiagLine, "run cfg save") == 0)
    {
        result = HMC48200T_motorProfileSaveRunConfig();
        if(result == HMC_MOTOR_OK)
            HMC48200T_diagOk("run_cfg_save");
        else HMC48200T_diagError(HMC48200T_motorResultCode(result));
    }
    else if(strncmp(hmcDiagLine,"ol1 hz ",7U)==0)
    {
        const char *f=&hmcDiagLine[7];
        int32_t sign=1L;
        int32_t hz=0L;
        if(*f=='-'){sign=-1L;f++;}
        if(f[0]=='1' && f[1]>='2' && f[1]<='5' && !f[2])
            hz=10L+(int32_t)(f[1]-'0');
        if(hz && HMC48200T_runSetSpeed(sign*hz*1000L,5000UL,5000UL)){
            HMC48200T_diagOkStart("ol_hz");
            HMC48200T_diagPutKeySigned("mhz",sign*hz*1000L);
            HMC48200T_diagEnd();
        }else HMC48200T_diagError(hmcDiagErrOutOfRange);
    }
    else if(strcmp(hmcDiagLine, "ol1 start") == 0)
    {
        if(HMC48200T_runStart())
            HMC48200T_diagPutPacked(hmcDiagPackedRunStart);
        else if((HMC48200T_getControlOwner() != HMC_CONTROL_SAFE) &&
                (HMC48200T_getControlOwner() != HMC_CONTROL_PROFILE_RUN))
            HMC48200T_diagControlBusy();
        else HMC48200T_diagError("run_denied");
    }
    else if(strcmp(hmcDiagLine, "run status") == 0)
        HMC48200T_diagPrintRunStatus();
    else if(strcmp(hmcDiagLine, "run stop") == 0)
    {
        HMC48200T_runRequestStop();
        HMC48200T_diagOkStart("run_stop");
        HMC48200T_diagPutString(" coast=1");
        HMC48200T_diagEnd();
    }
    else if(strcmp(hmcDiagLine, "run failure get") == 0)
        HMC48200T_diagPrintRunFailure();
    else if(strcmp(hmcDiagLine, "run failure clear") == 0)
    {
        if(HMC48200T_isArmed()) HMC48200T_diagError(hmcDiagErrArmed);
        else
        {
            HMC48200T_runFailureClear();
            HMC48200T_diagOk("run_failure_clear");
        }
    }
    else if(strcmp(hmcDiagLine, "motor cfg get") == 0)
        HMC48200T_diagPrintMotorConfig();
    else if(strncmp(hmcDiagLine, "motor cfg set ", 14U) == 0)
    {
        name = strtok(&hmcDiagLine[14], " ");
        value = strtok((char *)0, " ");
        token = strtok((char *)0, " ");
        if((name == (char *)0) || (value == (char *)0) ||
           (token != (char *)0) || !HMC48200T_diagParseInt32(value, &parsed))
            HMC48200T_diagError(hmcDiagErrBadArgument);
        else
        {
            result = HMC48200T_motorConfigSet(name, parsed);
            if(result == HMC_MOTOR_OK)
                HMC48200T_diagOk("motor_cfg_set");
            else HMC48200T_diagError(HMC48200T_motorResultCode(result));
        }
    }
    else if(strcmp(hmcDiagLine, "motor cfg validate") == 0)
    {
        result = HMC48200T_motorConfigValidate();
        if(result == HMC_MOTOR_OK)
            HMC48200T_diagOk("motor_cfg_validate");
        else HMC48200T_diagError(HMC48200T_motorResultCode(result));
    }
    else if(strcmp(hmcDiagLine, "motor id start 48200") == 0)
    {
        result = HMC48200T_motorIdStart(HMC48200T_MOTOR_ID_KEY);
        if(result == HMC_MOTOR_OK)
            HMC48200T_diagPutPacked(hmcDiagPackedMotorIdStart);
        else if(result == HMC_MOTOR_CONTROL_BUSY)
            HMC48200T_diagControlBusy();
        else HMC48200T_diagError(HMC48200T_motorResultCode(result));
    }
    else if(strcmp(hmcDiagLine, "motor id status") == 0)
        HMC48200T_diagPrintMotorIdStatus();
    else if(strcmp(hmcDiagLine, "motor id failure") == 0)
        HMC48200T_diagPrintMotorIdFailure();
    else if(strcmp(hmcDiagLine, "motor id failure clear") == 0)
    {
        result = HMC48200T_motorFailureClear();
        if(result == HMC_MOTOR_OK)
            HMC48200T_diagOk("motor_id_failure_clear");
        else HMC48200T_diagError(HMC48200T_motorResultCode(result));
    }
    else if(strcmp(hmcDiagLine, "motor id abort") == 0)
    {
        HMC48200T_motorIdAbort();
        HMC48200T_diagOk("motor_id_abort");
    }
    else if(strcmp(hmcDiagLine, "motor id accept") == 0)
    {
        result = HMC48200T_motorIdAccept();
        if(result == HMC_MOTOR_OK)
        {
            HMC48200T_diagPutString("OK cmd=motor_id_accept");
            HMC48200T_diagPutKeyUnsigned("accepted", 1U);
            HMC48200T_diagPutKeyUnsigned("quality",
                    hmc48200tMotorStatus.workingProfile.quality);
            HMC48200T_diagPutString("\r\n");
        }
        else HMC48200T_diagError(HMC48200T_motorResultCode(result));
    }
    else if(strcmp(hmcDiagLine, "motor id discard") == 0)
    {
        if(HMC48200T_isArmed()) HMC48200T_diagError(hmcDiagErrArmed);
        else
        {
            HMC48200T_motorIdDiscard();
            HMC48200T_diagOk("motor_id_discard");
        }
    }
    else if(strcmp(hmcDiagLine, "motor profile list") == 0)
    {
        HMC48200T_diagPutString("OK cmd=motor_profile_list");
        for(index = 0U; index < HMC48200T_MOTOR_PROFILE_COUNT; index++)
        {
            HMC48200T_diagPutString(" p");
            HMC48200T_diagPutUnsigned(index);
            HMC48200T_diagPutChar('=');
            if(HMC48200T_motorProfileGet(index, &profile))
            {
                HMC48200T_diagPutUnsigned(profile.quality);
                HMC48200T_diagPutChar(':');
                HMC48200T_diagPutUnsigned(profile.generation);
            }
            else
            {
                storedSchema = HMC48200T_motorFlashStoredProfileSchema(
                        index, &storedGeneration);
                if(storedSchema == 0U)
                {
                    HMC48200T_diagPutString("empty");
                }
                else
                {
                    HMC48200T_diagPutString(
                            (storedSchema < HMC48200T_MOTOR_SCHEMA_VERSION) ?
                            "legacy:" : "invalid:");
                    HMC48200T_diagPutUnsigned(storedSchema);
                    HMC48200T_diagPutChar(':');
                    HMC48200T_diagPutUnsigned(storedGeneration);
                }
            }
        }
        HMC48200T_diagPutKeyUnsigned("active",
                hmc48200tMotorStatus.activeProfile);
        HMC48200T_diagPutString("\r\n");
    }
    else if(strncmp(hmcDiagLine, "motor profile ", 14U) == 0)
    {
        name = strtok(&hmcDiagLine[14], " ");
        value = strtok((char *)0, " ");
        token = strtok((char *)0, " ");
        if((name == (char *)0) || (value == (char *)0) ||
           (token != (char *)0) || !HMC48200T_diagParseInt32(value, &parsed) ||
           (parsed < 0L) || (parsed >= HMC48200T_MOTOR_PROFILE_COUNT))
            HMC48200T_diagError(hmcDiagErrBadArgument);
        else if(strcmp(name, "get") == 0)
        {
            if(HMC48200T_motorProfileGet((uint16_t)parsed, &profile))
                HMC48200T_diagPrintProfile((uint16_t)parsed, &profile);
            else HMC48200T_diagError("profile_invalid");
        }
        else
        {
            if(strcmp(name, "save") == 0)
                result = HMC48200T_motorProfileSave((uint16_t)parsed);
            else if(strcmp(name, "select") == 0)
                result = HMC48200T_motorProfileSelect((uint16_t)parsed);
            else if(strcmp(name, "erase") == 0)
                result = HMC48200T_motorProfileErase((uint16_t)parsed);
            else
            {
                HMC48200T_diagError(hmcDiagErrBadArgument);
                goto handled;
            }
            if(result == HMC_MOTOR_OK)
            {
                HMC48200T_diagPutString("OK cmd=motor_profile_");
                HMC48200T_diagPutString(name);
                HMC48200T_diagPutString("\r\n");
            }
            else HMC48200T_diagError(HMC48200T_motorResultCode(result));
        }
    }
    else if(strcmp(hmcDiagLine, "hfi cfg get") == 0)
        HMC48200T_diagPrintHfiConfig();
    else if(strncmp(hmcDiagLine, "hfi cfg set ", 12U) == 0)
    {
        if(HMC48200T_isArmed())
        {
            HMC48200T_diagError(hmcDiagErrArmed);
            goto handled;
        }
        name = strtok(&hmcDiagLine[12], " ");
        value = strtok((char *)0, " ");
        token = strtok((char *)0, " ");
        if((name == (char *)0) || (value == (char *)0) ||
           (token != (char *)0) || !HMC48200T_diagParseInt32(value, &parsed) ||
           !HMC48200T_hfiPendingSet(name, parsed))
            HMC48200T_diagError(hmcDiagErrBadArgument);
        else HMC48200T_diagOk("hfi_cfg_set");
    }
    else if(strcmp(hmcDiagLine, "hfi cfg validate") == 0)
    {
        if(HMC48200T_hfiValidateConfig(&hmc48200tHfiPending))
            HMC48200T_diagOk("hfi_cfg_validate");
        else HMC48200T_diagError(hmcDiagErrConstraint);
    }
    else if(strcmp(hmcDiagLine, "hfi cfg apply") == 0)
    {
        if(HMC48200T_hfiApplyConfig(&hmc48200tHfiPending))
            HMC48200T_diagOk("hfi_cfg_apply");
        else HMC48200T_diagError(HMC48200T_isArmed() ? hmcDiagErrArmed :
                               hmcDiagErrConstraint);
    }
    else if(strcmp(hmcDiagLine, "hfi qualify start") == 0)
    {
        if((HMC48200T_getControlOwner() != HMC_CONTROL_SAFE) &&
           (HMC48200T_getControlOwner() != HMC_CONTROL_HFI_QUALIFY))
            HMC48200T_diagControlBusy();
        else if(HMC48200T_motorHfiQualificationReady() &&
           HMC48200T_hfiQualifyStart())
            HMC48200T_diagOk("hfi_qualify_start");
        else HMC48200T_diagError("not_ready");
    }
    else if(strcmp(hmcDiagLine, "hfi qualify status") == 0)
        HMC48200T_diagPrintHfiStatus("hfi_qualify_status");
    else if(strcmp(hmcDiagLine, "hfi qualify abort") == 0)
    {
        HMC48200T_hfiAbort();
        HMC48200T_disarm(HMC_DISARM_EXPLICIT);
        HMC48200T_diagOk("hfi_qualify_abort");
    }
    else if(strcmp(hmcDiagLine, "hfi force request") == 0)
    {
        HMC48200T_diagPutString("OK cmd=hfi_force_request challenge=");
        HMC48200T_diagPutUnsigned(HMC48200T_hfiForceRequest());
        HMC48200T_diagPutString("\r\n");
    }
    else if(strncmp(hmcDiagLine, "hfi force enable ", 17U) == 0)
    {
        name = strtok(&hmcDiagLine[17], " ");
        value = strtok((char *)0, " ");
        token = strtok((char *)0, " ");
        if((name == (char *)0) || (value == (char *)0) ||
           (token != (char *)0)) HMC48200T_diagError(hmcDiagErrBadArgument);
        else
        {
            uint32_t challenge;
            uint32_t key;
            if(!HMC48200T_diagParseUint32(name, &challenge) ||
               !HMC48200T_diagParseUint32(value, &key))
                HMC48200T_diagError(hmcDiagErrBadArgument);
            else if(HMC48200T_hfiForceEnable(challenge, key))
                HMC48200T_diagOk("hfi_force_enable");
            else HMC48200T_diagError("challenge");
        }
    }
    else if(strcmp(hmcDiagLine, "hfi force disable") == 0)
    {
        HMC48200T_hfiForceDisable();
        HMC48200T_diagOk("hfi_force_disable");
    }
    else if(strcmp(hmcDiagLine, "trace arm hfi") == 0)
    {
        HMC48200T_hfiTraceArm();
        HMC48200T_diagOkStart("trace_arm");
        HMC48200T_diagPutString(" type=hfi");
        HMC48200T_diagEnd();
    }
    else if(strcmp(hmcDiagLine, "trace arm startup") == 0)
    {
        HMC48200T_hfiTraceArmStartup();
        HMC48200T_diagOkStart("trace_arm");
        HMC48200T_diagPutString(" type=startup");
        HMC48200T_diagEnd();
    }
    else if(strcmp(hmcDiagLine, "trace status") == 0)
    {
        HMC48200T_diagPutString("OK cmd=trace_status");
        HMC48200T_diagPutKeyUnsigned("ready",
                hmc48200tHfiStatus.traceReady ? 1U : 0U);
        HMC48200T_diagPutKeyUnsigned("count", hmc48200tHfiStatus.traceCount);
        HMC48200T_diagPutKeyUnsigned("type", hmc48200tHfiStatus.traceType);
        HMC48200T_diagPutKeyUnsigned("sample_us",
                (hmc48200tHfiStatus.traceType == HMC_TRACE_STARTUP) ?
                20000U : 50U);
        HMC48200T_diagPutKeyUnsigned("records_per_sample",
                (hmc48200tHfiStatus.traceType == HMC_TRACE_STARTUP) ?
                2U : 1U);
        HMC48200T_diagPutString("\r\n");
    }
    else if(strncmp(hmcDiagLine, "trace get ", 10U) == 0)
    {
        if(!HMC48200T_diagParseInt32(&hmcDiagLine[10], &parsed) ||
           (parsed < 0L) ||
           (parsed >= (int32_t)hmc48200tHfiStatus.traceCount) ||
           !hmc48200tHfiStatus.traceReady) HMC48200T_diagError("not_ready");
        else
        {
            count = (uint16_t)(hmc48200tHfiStatus.traceCount - parsed);
            if(count > 4U) count = 4U;
            HMC48200T_diagPutString("OK cmd=trace_get offset=");
            HMC48200T_diagPutSigned(parsed);
            HMC48200T_diagPutString(" count=");
            HMC48200T_diagPutUnsigned(count);
            HMC48200T_diagPutString(" data=");
            for(index = 0U; index < count; index++)
            {
                const volatile uint16_t *words = (const volatile uint16_t *)
                        &hmc48200tHfiTrace[(uint16_t)parsed + index];
                uint16_t word;
                if(index != 0U) HMC48200T_diagPutChar(',');
                for(word = 0U; word < 6U; word++)
                    HMC48200T_diagPutHex16(words[word]);
            }
            HMC48200T_diagPutString("\r\n");
        }
    }
    else if(strcmp(hmcDiagLine, "trace clear") == 0)
    {
        HMC48200T_hfiTraceClear();
        HMC48200T_diagOk("trace_clear");
    }
    else return(false);

handled:
    // Only OL1 polling while running can renew the lease.
    return(true);
}
#endif

static void HMC48200T_diagExecute(void)
{
    char *token;
    char *name;
    char *value;
    int32_t values[4];
    uint16_t index;
    HMC48200T_ConfigResult configResult;

#if defined(HMC_BUILD_LEVEL_5_V2)
    if(!HMC48200T_isArmed()){
#include "diag37.inc"
        if(strcmp(hmcDiagLine,"ol1 check")==0){
            if(HMC48200T_staticCheck382())HMC48200T_diagOk("static_check");
            else HMC48200T_diagError("static_denied");
            return;
        }
        if(strcmp(hmcDiagLine,"drv")==0){
            HMC48200T_diagPrintDrv();return;
        }
        if(strcmp(hmcDiagLine,"static report")==0){
            HMC48200T_diagPutString("OK cmd=static_report");
#define P382(k,v) HMC48200T_diagPutKeySigned(k,static382.v)
            P382("tried",tried);P382("passed",ok);P382("spi",spi);P382("n",postN);
            P382("zu",zero[0]);P382("zv",zero[1]);P382("zw",zero[2]);
            P382("su",postSum[0]);P382("sv",postSum[1]);P382("sw",postSum[2]);
            P382("du",drift[0]);P382("dv",drift[1]);P382("dw",drift[2]);
            P382("pu",peak[0]);P382("pv",peak[1]);P382("pw",peak[2]);
            P382("xu",pre[0]);P382("xv",pre[1]);P382("xw",pre[2]);
#undef P382
            HMC48200T_diagPutString("\r\n");return;
        }

    }
    // Deny writes outside the explicit speed-only protocol, including persistence.
    if(strcmp(hmcDiagLine,"status") && strcmp(hmcDiagLine,"hello") &&
       strcmp(hmcDiagLine,"telemetry") && strcmp(hmcDiagLine,"adc") &&
       strcmp(hmcDiagLine,"fault ibus") && strcmp(hmcDiagLine,"motor profile list") &&
       strcmp(hmcDiagLine,"motor profile get 2") && strcmp(hmcDiagLine,"cfg status") &&
       strcmp(hmcDiagLine,"cfg get software") && strcmp(hmcDiagLine,"cfg get cmpss") &&
       strcmp(hmcDiagLine,"run cfg get") && strcmp(hmcDiagLine,"run cfg get startup") &&
       strcmp(hmcDiagLine,"run cfg get observer") && strcmp(hmcDiagLine,"run cfg get recovery") &&
       strcmp(hmcDiagLine,"ol1 start") &&
       strcmp(hmcDiagLine,"run stop") && strcmp(hmcDiagLine,"run status") &&
       strcmp(hmcDiagLine,"run failure get") && strcmp(hmcDiagLine,"ol1 poll") &&
       strcmp(hmcDiagLine,"ol1 arm") && strcmp(hmcDiagLine,"disarm") &&
       strcmp(hmcDiagLine,"stop") && strncmp(hmcDiagLine,"ol1 hz ",7U)){
        HMC48200T_diagError("ol_only");return;
    }
    if(strcmp(hmcDiagLine, "ol1 poll") == 0)
    {
        HMC48200T_diagPrintTelemetry();
        HMC48200T_refreshCommLease();
        return;
    }
    if(HMC48200T_diagExecuteV4()) return;
#endif

    if(strcmp(hmcDiagLine, "hello") == 0)
    {
        HMC48200T_diagPrintHello();
    }
    else if(strcmp(hmcDiagLine, "telemetry") == 0)
    {
        HMC48200T_diagPrintTelemetry();
    }
    else if(strcmp(hmcDiagLine, "status") == 0)
    {
        HMC48200T_diagPrintStatus("status");
    }
    else if(strcmp(hmcDiagLine, "adc") == 0)
    {
        HMC48200T_diagPrintAdc();
    }
    else if(strcmp(hmcDiagLine, "drv") == 0)
    {
        HMC48200T_diagPrintDrv();
    }
    else if(strcmp(hmcDiagLine, "faults") == 0)
    {
        HMC48200T_diagPrintStatus("faults");
    }
    else if(strcmp(hmcDiagLine, "armtrace") == 0)
    {
        HMC48200T_diagPrintArmTrace();
    }
    else if(strcmp(hmcDiagLine, "cfg status") == 0)
    {
        HMC48200T_diagPrintConfigStatus();
    }
    else if(strcmp(hmcDiagLine, "cfg get software") == 0)
    {
        HMC48200T_diagPrintConfigSoftware();
    }
    else if(strcmp(hmcDiagLine, "cfg get cmpss") == 0)
    {
        HMC48200T_diagPrintConfigCmpss();
    }
    else if(strcmp(hmcDiagLine, "cfg get drv") == 0)
    {
        HMC48200T_diagPrintConfigDrv();
    }
    else if(strncmp(hmcDiagLine, "cfg set ", 8U) == 0)
    {
        name = strtok(&hmcDiagLine[8], " ");
        value = strtok((char *)0, " ");
        token = strtok((char *)0, " ");
        if((name == (char *)0) || (value == (char *)0) ||
           (token != (char *)0))
        {
            HMC48200T_diagError(hmcDiagErrBadArgument);
            return;
        }
        configResult = HMC48200T_configSet(name, value);
        if(configResult == HMC_CONFIG_OK)
        {
            HMC48200T_diagPutString("OK cmd=cfg_set name=");
            HMC48200T_diagPutString(name);
            HMC48200T_diagPutString(" pending_crc=");
            HMC48200T_diagPutHex32(hmc48200tConfig.pendingCrc);
            HMC48200T_diagPutString("\r\n");
        }
        else HMC48200T_diagError(HMC48200T_configResultCode(configResult));
    }
    else if(strcmp(hmcDiagLine, "cfg validate") == 0)
    {
        configResult = HMC48200T_configValidate(&hmc48200tConfig.pending);
        if(configResult == HMC_CONFIG_OK)
        {
            HMC48200T_diagPutPacked(hmcDiagPackedCfgValidate);
            HMC48200T_diagPutHex32(hmc48200tConfig.pendingCrc);
            HMC48200T_diagPutString("\r\n");
        }
        else HMC48200T_diagError(HMC48200T_configResultCode(configResult));
    }
    else if(strcmp(hmcDiagLine, "cfg apply") == 0)
    {
        configResult = HMC48200T_configApply();
        if(configResult == HMC_CONFIG_OK)
        {
            HMC48200T_diagPutPacked(hmcDiagPackedCfgApply);
            HMC48200T_diagPutHex32(hmc48200tConfig.activeCrc);
            HMC48200T_diagPutString("\r\n");
        }
        else HMC48200T_diagError(HMC48200T_configResultCode(configResult));
    }
    else if(strcmp(hmcDiagLine, "cfg save") == 0)
    {
        configResult = HMC48200T_configSave();
        if(configResult == HMC_CONFIG_OK)
        {
            HMC48200T_diagPutPacked(hmcDiagPackedCfgSave);
            HMC48200T_diagPutUnsigned(hmc48200tConfig.generation);
            HMC48200T_diagPutString("\r\n");
        }
        else HMC48200T_diagError(HMC48200T_configResultCode(configResult));
    }
    else if(strcmp(hmcDiagLine, "cfg discard") == 0)
    {
        if(HMC48200T_isArmed()) HMC48200T_diagError(hmcDiagErrArmed);
        else
        {
            HMC48200T_configDiscard();
            HMC48200T_diagOk("cfg_discard");
        }
    }
    else if(strcmp(hmcDiagLine, "cfg defaults") == 0)
    {
        if(HMC48200T_isArmed()) HMC48200T_diagError(hmcDiagErrArmed);
        else
        {
            HMC48200T_configLoadDefaults();
            HMC48200T_diagPutPacked(hmcDiagPackedCfgDefaults);
            HMC48200T_diagPutHex32(hmc48200tConfig.pendingCrc);
            HMC48200T_diagPutString("\r\n");
        }
    }
    else if(strcmp(hmcDiagLine, "ol1 arm") == 0)
    {
        if(hmc48200tRunCommand.targetSpeed_mHz!=0L && !hmc48200tRunStatus.failure.valid &&
           hmc48200tRunActive.strategy==HMC_RUN_STRATEGY_OPEN_LOOP_COMMISSIONING &&
           HMC48200T_requestArm(HMC_CURRENT_PROTECTION_SOFTWARE))
        {
            HMC48200T_diagPutPacked(hmcDiagPackedArmSoftware);
            }
        else
        {
            HMC48200T_diagError("arm_denied");
        }
    }
    else if(strcmp(hmcDiagLine, "arm hardware_only") == 0)
    {
        if(HMC48200T_requestArm(HMC_CURRENT_PROTECTION_HARDWARE_ONLY))
        {
            HMC48200T_diagPutPacked(hmcDiagPackedArmHardwareOnly);
            }
        else
        {
            HMC48200T_diagError("arm_denied");
        }
    }
    else if(strcmp(hmcDiagLine, "arm 48200") == 0)
    {
        HMC48200T_diagError("deprecated_argument");
    }
    else if(strcmp(hmcDiagLine, "disarm") == 0)
    {
        HMC48200T_disarm(HMC_DISARM_EXPLICIT);
        HMC48200T_diagOk("disarm");
    }
    else if(strcmp(hmcDiagLine, "run") == 0)
    {
#if defined(HMC_BUILD_LEVEL_5_V2)
        if(HMC48200T_runStart())
        {
            HMC48200T_diagOk("run");
            }
        else if(HMC48200T_getControlOwner() != HMC_CONTROL_SAFE)
            HMC48200T_diagControlBusy();
        else HMC48200T_diagError("run_denied");
#elif defined(HMC_POWER_OUTPUT_ALLOWED) && \
      (defined(HMC_BUILD_LEVEL_3) || defined(HMC_BUILD_LEVEL_4) || \
       defined(HMC_BUILD_LEVEL_5))
        if(HMC48200T_requestRun())
        {
            HMC48200T_diagOk("run");
            }
        else HMC48200T_diagError("run_denied");
#else
        HMC48200T_diagError("unsupported_build");
#endif
    }
    else if(strcmp(hmcDiagLine, "stop") == 0)
    {
        HMC48200T_stop();
        HMC48200T_diagOk("stop");
    }
    else if(strncmp(hmcDiagLine, "set current ", 12U) == 0)
    {
        token = &hmcDiagLine[12];
        if((strchr(token, ' ') != (char *)0) ||
           !HMC48200T_diagParseInt32(token, &values[0]))
        {
            HMC48200T_diagError(hmcDiagErrBadArgument);
        }
        else if((HMC48200T_getControlOwner() != HMC_CONTROL_SAFE) &&
                (HMC48200T_getControlOwner() != HMC_CONTROL_HOST_CURRENT))
        {
            HMC48200T_diagControlBusy();
        }
        else if(HMC48200T_setCurrentCommand(values[0]))
        {
            HMC48200T_diagPutPacked(hmcDiagPackedSetCurrent);
            HMC48200T_diagPutSigned(values[0]);
            HMC48200T_diagPutString("\r\n");
            }
        else HMC48200T_diagError("range_or_build");
    }
    else if(strcmp(hmcDiagLine, "fault ibus") == 0)
    {
        HMC48200T_diagPrintIbusFault();
    }
    else if(strcmp(hmcDiagLine, "fault clear") == 0)
    {
#if !defined(HMC_POWER_OUTPUT_ALLOWED)
        HMC48200T_diagError("unsupported_build");
#else
        if(HMC48200T_clearFaults())
        {
            HMC48200T_diagOk("fault_clear");
            }
        else
        {
            HMC48200T_diagError(HMC48200T_diagFaultClearError());
        }
#endif
    }
    else if(strcmp(hmcDiagLine, "selftest can") == 0)
    {
        if(HMC48200T_isArmed())
        {
            HMC48200T_diagError(hmcDiagErrArmed);
        }
        else if(HMC48200T_testCanInternalLoopback())
        {
            HMC48200T_diagPutPacked(hmcDiagPackedCanSelfTest);
            }
        else
        {
            HMC48200T_diagError("selftest_can");
        }
    }
    else if(strcmp(hmcDiagLine, "selftest canfd") == 0)
    {
        if(HMC48200T_isArmed())
        {
            HMC48200T_diagError(hmcDiagErrArmed);
        }
        else if(HMC48200T_testCanFdInternalLoopback())
        {
            HMC48200T_diagPutPacked(hmcDiagPackedCanFdSelfTest);
            }
        else
        {
            HMC48200T_diagError("selftest_canfd");
        }
    }
    else if(strcmp(hmcDiagLine, "selftest rs485") == 0)
    {
        if(HMC48200T_isArmed())
        {
            HMC48200T_diagError(hmcDiagErrArmed);
        }
        else if(HMC48200T_testRs485UartInternalLoopback())
        {
            HMC48200T_diagPutPacked(hmcDiagPackedRs485SelfTest);
            }
        else
        {
            HMC48200T_diagError("selftest_rs485");
        }
    }
    else if(strncmp(hmcDiagLine, "set bl2 ", 8U) == 0)
    {
        token = strtok(&hmcDiagLine[8], " ");
        for(index = 0U; index < 3U; index++)
        {
            if((token == (char *)0) ||
               (HMC48200T_diagParseInt32(token, &values[index]) == false))
            {
                HMC48200T_diagError(hmcDiagErrBadArgument);
                return;
            }
            token = strtok((char *)0, " ");
        }
        if(token != (char *)0)
        {
            HMC48200T_diagError(hmcDiagErrBadArgument);
            return;
        }
        if(HMC48200T_setBl2Command(values[0], values[1], values[2]))
        {
            HMC48200T_diagOk("set_bl2");
            }
        else
        {
            HMC48200T_diagError("range_or_build");
        }
    }
    else if(strncmp(hmcDiagLine, "cal vbus ", 9U) == 0)
    {
        token = strtok(&hmcDiagLine[9], " ");
        for(index = 0U; index < 4U; index++)
        {
            if((token == (char *)0) ||
               (HMC48200T_diagParseInt32(token, &values[index]) == false))
            {
                HMC48200T_diagError(hmcDiagErrBadArgument);
                return;
            }
            token = strtok((char *)0, " ");
        }
        if(token != (char *)0)
        {
            HMC48200T_diagError(hmcDiagErrBadArgument);
            return;
        }
        if(HMC48200T_calibrateVbus(values[0], values[1], values[2], values[3]))
        {
            HMC48200T_diagOk("cal_vbus");
            }
        else
        {
            HMC48200T_diagError("cal_rejected");
        }
    }
    else
    {
        HMC48200T_diagError("command");
    }

}

// A BREAK can latch reception off indefinitely. Never complete a damaged
// line, resume motion or refresh the lease on a link error. No CPU reset.
static bool HMC48200T_recoverRx(void)
{
    uint16_t flags = SCI_getRxStatus(SCIA_BASE);
    if(SCI_getOverflowStatus(SCIA_BASE)) flags |= 0x8000U;
    if((flags & (SCI_RXSTATUS_ERROR | SCI_RXSTATUS_FRAMING |
                 SCI_RXSTATUS_BREAK | SCI_RXSTATUS_OVERRUN |
                 SCI_RXSTATUS_PARITY | 0x8000U)) == 0U) return(false);
    if(HMC48200T_isArmed())
        HMC48200T_reportControlFault(HMC_FAULT_COMM_TIMEOUT, HMC_DISARM_COMM_TIMEOUT);
    hmcRxLast = flags;
    if(hmcRxRecoveries != 65535U) hmcRxRecoveries++;
    hmcDiagLength = 0U;
    hmcDiagDiscardLine = false;
    hmcWaitDelimiter = true;
    hmcDiagTxHead = hmcDiagTxTail = 0U;
    SCI_performSoftwareReset(SCIA_BASE);
    SCI_resetRxFIFO(SCIA_BASE);
    SCI_resetTxFIFO(SCIA_BASE);
    SCI_clearOverflowStatus(SCIA_BASE);
    return(true);
}

void HMC48200T_diagInit(void)
{
    hmcDiagLength = 0U;
    hmcDiagDiscardLine = false;
    hmcDiagTxHead = 0U;
    hmcDiagTxTail = 0U;
    HMC48200T_diagPutPacked(hmcDiagPackedBoot);
}

void HMC48200T_diagService(void)
{
    uint16_t rxValue;
    char value;

    if(HMC48200T_recoverRx()) return;
    HMC48200T_diagServiceTx();

    // Keep at most one response in the software queue. The host is strictly
    // request/response, so delaying RX preserves framing without blocking the
    // 1 ms commissioning protection task on UART transmission time.
    if(hmcDiagTxTail != hmcDiagTxHead)
    {
        return;
    }

    while(SCI_getRxFIFOStatus(SCIA_BASE) != SCI_FIFO_RX0)
    {
        rxValue = SCI_readCharNonBlocking(SCIA_BASE);
        if(HMC48200T_recoverRx()) return;
        value = (char)(rxValue & 0x00FFU);
        if(hmcWaitDelimiter)
        {
            if((value == '\r') || (value == '\n')) hmcWaitDelimiter = false;
            continue;
        }
        if((value < ' ' && value != '\r' && value != '\n') || value > '~')
        {
            hmcDiagLength = 0U;
            hmcWaitDelimiter = true;
            continue;
        }

        if((value == '\r') || (value == '\n'))
        {
            if(hmcDiagDiscardLine)
            {
                hmcDiagDiscardLine = false;
                hmcDiagLength = 0U;
                HMC48200T_diagError("line_too_long");
                break;
            }
            else if(hmcDiagLength > 0U)
            {
                hmcDiagLine[hmcDiagLength] = '\0';
                HMC48200T_diagExecute();
                hmcDiagLength = 0U;
                break;
            }
        }
        else if(hmcDiagDiscardLine)
        {
            continue;
        }
        else if(hmcDiagLength < (HMC_DIAG_LINE_LENGTH - 1U))
        {
            hmcDiagLine[hmcDiagLength++] = value;
        }
        else
        {
            hmcDiagLength = 0U;
            hmcDiagDiscardLine = true;
        }
    }

    HMC48200T_diagServiceTx();
}
