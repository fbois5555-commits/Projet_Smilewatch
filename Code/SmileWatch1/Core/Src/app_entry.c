/**
  ******************************************************************************
  * @file    app_entry.c
  * @brief   STM32_WPAN CPU1/CPU2 Transport Layer & BLE Init for SmileWatch1
  ******************************************************************************
  */

#include "app_common.h"
#include "main.h"
#include "app_entry.h"
#include "app_ble.h"
#include "hw_conf.h"
#include "stm32_seq.h"
#include "shci_tl.h"
#include "shci.h"

#define POOL_SIZE (CFG_TLBLE_EVT_QUEUE_LENGTH * 4U * DIVC((sizeof(TL_PacketHeader_t) + TL_BLE_EVENT_FRAME_SIZE), 4U))

PLACE_IN_SECTION("MB_MEM2") ALIGN(4) static uint8_t EvtPool[POOL_SIZE];
PLACE_IN_SECTION("MB_MEM2") ALIGN(4) static TL_CmdPacket_t SystemCmdBuffer;
PLACE_IN_SECTION("MB_MEM2") ALIGN(4) static uint8_t SystemSpareEvtBuffer[sizeof(TL_PacketHeader_t) + TL_EVT_HDR_SIZE + 255U];
PLACE_IN_SECTION("MB_MEM2") ALIGN(4) static uint8_t BleSpareEvtBuffer[sizeof(TL_PacketHeader_t) + TL_EVT_HDR_SIZE + 255U];

static void APPE_SysUserEvtRx(void *pPayload);
static void APPE_SysStatusNot(SHCI_TL_CmdStatus_t status);

void APPE_Init(void)
{
    TL_MM_Config_t tl_mm_config;
    SHCI_TL_HciInitConf_t shci_init_conf;

    /* Clear CPU2 shutdown flag and reset IPCC */
    LL_C2_PWR_SetPowerMode(LL_PWR_MODE_SHUTDOWN);

    TL_Init();

    UTIL_SEQ_RegTask(1U << CFG_TASK_SYSTEM_HCI_ASYNCH_EVT_ID, UTIL_SEQ_RFU, shci_user_evt_proc);
    shci_init_conf.p_cmdbuffer = (uint8_t *)&SystemCmdBuffer;
    shci_init_conf.StatusNotCallBack = APPE_SysStatusNot;
    shci_init(APPE_SysUserEvtRx, (void *)&shci_init_conf);

    tl_mm_config.p_BleSpareEvtBuffer = BleSpareEvtBuffer;
    tl_mm_config.p_SystemSpareEvtBuffer = SystemSpareEvtBuffer;
    tl_mm_config.p_AsynchEvtPool = EvtPool;
    tl_mm_config.AsynchEvtPoolSize = POOL_SIZE;
    TL_MM_Init(&tl_mm_config);

    TL_Enable();

    /* Boot CPU2 wireless stack */
    LL_C2_PWR_SetPowerMode(LL_PWR_MODE_SHUTDOWN);
    __HAL_RCC_HSEM_CLK_ENABLE();
    LL_HSEM_ClearFlag_C1ICR(HSEM, 0xFFFFFFFFUL);
    LL_PWR_EnableBootC2();
}

static void APPE_SysStatusNot(SHCI_TL_CmdStatus_t status)
{
    (void)status;
}

static void APPE_SysUserEvtRx(void *pPayload)
{
    TL_AsynchEvt_t *p_sys_event =
        (TL_AsynchEvt_t *)(((tSHCI_UserEvtRxParam *)pPayload)->pckt->evtserial.evt.payload);

    if (p_sys_event->subevtcode == SHCI_SUB_EVT_CODE_READY) {
        SHCI_C2_Ready_Evt_t *p_ready = (SHCI_C2_Ready_Evt_t *)p_sys_event->payload;
        if (p_ready->sysevt_ready_rsp == WIRELESS_FW_RUNNING) {
            LL_C2_AHB1_GRP1_DisableClock(LL_C2_AHB1_GRP1_PERIPH_CRC);
            (void)SHCI_C2_SetFlashActivityControl(FLASH_ACTIVITY_CONTROL_SEM7);
            APP_BLE_Init();
        }
    }
}

void UTIL_SEQ_Idle(void)
{
    /* Return immediately to SmileWatch main loop */
}

void shci_notify_asynch_evt(void *pdata)
{
    (void)pdata;
    UTIL_SEQ_SetTask(1U << CFG_TASK_SYSTEM_HCI_ASYNCH_EVT_ID, CFG_SCH_PRIO_0);
}

void shci_cmd_resp_release(uint32_t flag)
{
    (void)flag;
    UTIL_SEQ_SetEvt(1U << CFG_IDLEEVT_SYSTEM_HCI_CMD_EVT_RSP_ID);
}

void shci_cmd_resp_wait(uint32_t timeout)
{
    (void)timeout;
    UTIL_SEQ_WaitEvt(1U << CFG_IDLEEVT_SYSTEM_HCI_CMD_EVT_RSP_ID);
}
