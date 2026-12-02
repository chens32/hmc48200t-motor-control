#include "hmc48200t_comm_test.h"

#include <string.h>

#include "device.h"
#include "driverlib.h"
#include "hmc48200t_safety.h"

#define HMC_COMM_TIMEOUT_LOOPS    (100000UL)
#define HMC_CAN_MESSAGE_ID        (0x482U)

bool HMC48200T_testCanInternalLoopback(void)
{
    uint16_t txData[2] = {0x48U, 0x20U};
    uint16_t rxData[2] = {0U, 0U};
    uint32_t timeout = HMC_COMM_TIMEOUT_LOOPS;
    bool received = false;

    if(HMC48200T_isArmed())
    {
        return(false);
    }

    GPIO_writePin(11U, 1U);
    CAN_initModule(CANA_BASE);
    CAN_setBitRate(CANA_BASE, DEVICE_SYSCLK_FREQ, 500000U, 20U);
    CAN_enableTestMode(CANA_BASE, CAN_TEST_LBACK);
    CAN_setupMessageObject(CANA_BASE, 1U, HMC_CAN_MESSAGE_ID,
            CAN_MSG_FRAME_STD, CAN_MSG_OBJ_TYPE_TX, 0U,
            CAN_MSG_OBJ_NO_FLAGS, 2U);
    CAN_setupMessageObject(CANA_BASE, 2U, HMC_CAN_MESSAGE_ID,
            CAN_MSG_FRAME_STD, CAN_MSG_OBJ_TYPE_RX, 0U,
            CAN_MSG_OBJ_NO_FLAGS, 2U);
    CAN_startModule(CANA_BASE);
    CAN_sendMessage(CANA_BASE, 1U, 2U, txData);

    while((timeout > 0UL) && (received == false))
    {
        received = CAN_readMessage(CANA_BASE, 2U, rxData);
        timeout--;
    }

    CAN_disableTestMode(CANA_BASE);
    CAN_disableController(CANA_BASE);
    GPIO_writePin(11U, 1U);

    return(received && (rxData[0] == txData[0]) &&
           (rxData[1] == txData[1]));
}

bool HMC48200T_testCanFdInternalLoopback(void)
{
    MCAN_InitParams initParams;
    MCAN_ConfigParams configParams;
    MCAN_MsgRAMConfigParams ramParams;
    MCAN_StdMsgIDFilterElement filter;
    MCAN_BitTimingParams bitTimes;
    MCAN_TxBufElement txMsg;
    MCAN_RxBufElement rxMsg;
    MCAN_RxNewDataStatus newData;
    uint32_t timeout = HMC_COMM_TIMEOUT_LOOPS;
    uint32_t rxStart;
    uint32_t txStart;
    bool passed = false;

    if(HMC48200T_isArmed())
    {
        return(false);
    }

    GPIO_writePin(33U, 1U);
    SysCtl_setMCANClk(SYSCTL_MCANCLK_DIV_3);
    while((MCAN_isMemInitDone(MCANA_DRIVER_BASE) == false) &&
          (timeout > 0UL))
    {
        timeout--;
    }
    if(timeout == 0UL)
    {
        return(false);
    }

    memset(&initParams, 0, sizeof(initParams));
    memset(&configParams, 0, sizeof(configParams));
    memset(&ramParams, 0, sizeof(ramParams));
    memset(&filter, 0, sizeof(filter));
    memset(&bitTimes, 0, sizeof(bitTimes));
    memset(&txMsg, 0, sizeof(txMsg));
    memset(&rxMsg, 0, sizeof(rxMsg));
    memset(&newData, 0, sizeof(newData));

    initParams.fdMode = 1U;
    initParams.brsEnable = 1U;
    initParams.pxhddisable = 0U;
    initParams.darEnable = 1U;
    initParams.wdcPreload = 0xFFU;

    configParams.filterConfig.rrfs = 1U;
    configParams.filterConfig.rrfe = 1U;
    configParams.filterConfig.anfs = 2U;
    configParams.filterConfig.anfe = 2U;

    bitTimes.nomRatePrescalar = 3U;
    bitTimes.nomTimeSeg1 = 9U;
    bitTimes.nomTimeSeg2 = 8U;
    bitTimes.nomSynchJumpWidth = 8U;
    bitTimes.dataRatePrescalar = 1U;
    bitTimes.dataTimeSeg1 = 9U;
    bitTimes.dataTimeSeg2 = 8U;
    bitTimes.dataSynchJumpWidth = 8U;

    rxStart = MCANSS_STD_ID_FILTER_SIZE_WORDS * 4U;
    txStart = rxStart + MCAN_getMsgObjSize(MCAN_ELEM_SIZE_8BYTES) * 4U;
    ramParams.flssa = 0U;
    ramParams.lss = 1U;
    ramParams.flesa = rxStart;
    ramParams.lse = 0U;
    ramParams.rxBufStartAddr = rxStart;
    ramParams.rxBufElemSize = MCAN_ELEM_SIZE_8BYTES;
    ramParams.txStartAddr = txStart;
    ramParams.txBufNum = 2U;
    ramParams.txBufElemSize = MCAN_ELEM_SIZE_8BYTES;

    filter.sfid1 = HMC_CAN_MESSAGE_ID;
    filter.sfid2 = 0U;
    filter.sfec = 7U;
    filter.sft = 0U;

    timeout = HMC_COMM_TIMEOUT_LOOPS;
    MCAN_setOpMode(MCANA_DRIVER_BASE, MCAN_OPERATION_MODE_SW_INIT);
    while((MCAN_getOpMode(MCANA_DRIVER_BASE) != MCAN_OPERATION_MODE_SW_INIT) &&
          (timeout > 0UL))
    {
        timeout--;
    }
    if(timeout == 0UL)
    {
        return(false);
    }

    MCAN_init(MCANA_DRIVER_BASE, &initParams);
    MCAN_config(MCANA_DRIVER_BASE, &configParams);
    MCAN_setBitTime(MCANA_DRIVER_BASE, &bitTimes);
    MCAN_msgRAMConfig(MCANA_DRIVER_BASE, &ramParams);
    MCAN_addStdMsgIDFilter(MCANA_DRIVER_BASE, 0U, &filter);
    MCAN_lpbkModeEnable(MCANA_DRIVER_BASE, MCAN_LPBK_MODE_INTERNAL, true);

    txMsg.id = ((uint32_t)HMC_CAN_MESSAGE_ID) << 18U;
    txMsg.dlc = 4U;
    txMsg.brs = 1U;
    txMsg.fdf = 1U;
    txMsg.data[0] = 0x48U;
    txMsg.data[1] = 0x20U;
    txMsg.data[2] = 0x0AU;
    txMsg.data[3] = 0x5AU;

    MCAN_setOpMode(MCANA_DRIVER_BASE, MCAN_OPERATION_MODE_NORMAL);
    timeout = HMC_COMM_TIMEOUT_LOOPS;
    while((MCAN_getOpMode(MCANA_DRIVER_BASE) != MCAN_OPERATION_MODE_NORMAL) &&
          (timeout > 0UL))
    {
        timeout--;
    }

    if(timeout > 0UL)
    {
        MCAN_writeMsgRam(MCANA_DRIVER_BASE, MCAN_MEM_TYPE_BUF, 1U, &txMsg);
        MCAN_txBufAddReq(MCANA_DRIVER_BASE, 1U);
        do
        {
            MCAN_getNewDataStatus(MCANA_DRIVER_BASE, &newData);
            timeout--;
        }
        while(((newData.statusLow & 1UL) == 0UL) && (timeout > 0UL));

        if((newData.statusLow & 1UL) != 0UL)
        {
            MCAN_readMsgRam(MCANA_DRIVER_BASE, MCAN_MEM_TYPE_BUF, 0U,
                    MCAN_RX_FIFO_NUM_0, &rxMsg);
            MCAN_clearNewDataStatus(MCANA_DRIVER_BASE, &newData);
            passed = (rxMsg.data[0] == txMsg.data[0]) &&
                     (rxMsg.data[1] == txMsg.data[1]) &&
                     (rxMsg.data[2] == txMsg.data[2]) &&
                     (rxMsg.data[3] == txMsg.data[3]);
        }
    }

    MCAN_setOpMode(MCANA_DRIVER_BASE, MCAN_OPERATION_MODE_SW_INIT);
    timeout = HMC_COMM_TIMEOUT_LOOPS;
    while((MCAN_getOpMode(MCANA_DRIVER_BASE) != MCAN_OPERATION_MODE_SW_INIT) &&
          (timeout > 0UL))
    {
        timeout--;
    }
    if(timeout > 0UL)
    {
        MCAN_lpbkModeEnable(MCANA_DRIVER_BASE,
                MCAN_LPBK_MODE_INTERNAL, false);
    }
    GPIO_writePin(33U, 1U);
    return(passed);
}

bool HMC48200T_testRs485UartInternalLoopback(void)
{
    uint32_t timeout = HMC_COMM_TIMEOUT_LOOPS;
    uint16_t value = 0U;

    if(HMC48200T_isArmed())
    {
        return(false);
    }

    GPIO_writePin(58U, 0U);
    SCI_disableModule(SCIB_BASE);
    SCI_setConfig(SCIB_BASE, DEVICE_LSPCLK_FREQ, 115200U,
            SCI_CONFIG_WLEN_8 | SCI_CONFIG_STOP_ONE | SCI_CONFIG_PAR_NONE);
    SCI_resetChannels(SCIB_BASE);
    SCI_resetRxFIFO(SCIB_BASE);
    SCI_resetTxFIFO(SCIB_BASE);
    SCI_enableFIFO(SCIB_BASE);
    SCI_enableLoopback(SCIB_BASE);
    SCI_enableModule(SCIB_BASE);
    SCI_performSoftwareReset(SCIB_BASE);
    SCI_writeCharNonBlocking(SCIB_BASE, 0xA5U);

    while((SCI_getRxFIFOStatus(SCIB_BASE) == SCI_FIFO_RX0) &&
          (timeout > 0UL))
    {
        timeout--;
    }
    if(timeout > 0UL)
    {
        value = SCI_readCharNonBlocking(SCIB_BASE) & 0x00FFU;
    }

    SCI_disableLoopback(SCIB_BASE);
    SCI_disableModule(SCIB_BASE);
    GPIO_writePin(58U, 0U);
    return((timeout > 0UL) && (value == 0xA5U));
}
