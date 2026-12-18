/**
  ******************************************************************************
  * @file    app_ble.c
  * @brief   BLE Application Init & Advertising ("SmileWatch")
  ******************************************************************************
  */

#include "main.h"
#include "app_common.h"
#include "app_ble.h"
#include "ble.h"
#include "tl.h"
#include "stm32_seq.h"
#include "shci.h"
#include "svc_ctl.h"
#include "ble_smilewatch.h"
#include "otp.h"

PLACE_IN_SECTION("MB_MEM1") ALIGN(4) static TL_CmdPacket_t BleCmdBuffer;

static uint16_t s_conn_handle = 0xFFFFU;
static uint8_t  s_bd_addr[6]  = {0};

static const uint8_t k_local_name[] = {
    AD_TYPE_COMPLETE_LOCAL_NAME,
    'B','a','n','g','l','e','.','j','s',' ','S','W'
};

static const uint8_t k_svc_uuids[] = {
    AD_TYPE_16_BIT_SERV_UUID_CMPLT_LIST,
    0x12U, 0x18U, /* HID Service (0x1812) - enables iOS/Android native Settings pairing */
    0x0FU, 0x18U  /* Battery Service (0x180F) */
};

static void Ble_Hci_Gap_Gatt_Init(void);
static void Adv_Request(void);
static void Ble_Tl_Init(void);
static const uint8_t* BleGetBdAddress(void);

void APP_BLE_Init(void)
{
    SHCI_C2_Ble_Init_Cmd_Packet_t ble_init_cmd = {
        {{0, 0, 0}},
        {0, 0,
         CFG_BLE_NUM_GATT_ATTRIBUTES,
         CFG_BLE_NUM_GATT_SERVICES,
         CFG_BLE_ATT_VALUE_ARRAY_SIZE,
         CFG_BLE_NUM_LINK,
         CFG_BLE_DATA_LENGTH_EXTENSION,
         CFG_BLE_PREPARE_WRITE_LIST_SIZE,
         CFG_BLE_MBLOCK_COUNT,
         CFG_BLE_MAX_ATT_MTU,
         CFG_BLE_PERIPHERAL_SCA,
         CFG_BLE_CENTRAL_SCA,
         CFG_BLE_LS_SOURCE,
         CFG_BLE_MAX_CONN_EVENT_LENGTH,
         CFG_BLE_HSE_STARTUP_TIME,
         CFG_BLE_VITERBI_MODE,
         CFG_BLE_OPTIONS,
         0,
         CFG_BLE_MAX_COC_INITIATOR_NBR,
         CFG_BLE_MIN_TX_POWER,
         CFG_BLE_MAX_TX_POWER,
         CFG_BLE_RX_MODEL_CONFIG,
         CFG_BLE_MAX_ADV_SET_NBR,
         CFG_BLE_MAX_ADV_DATA_LEN,
         CFG_BLE_TX_PATH_COMPENS,
         CFG_BLE_RX_PATH_COMPENS,
         CFG_BLE_CORE_VERSION,
         CFG_BLE_OPTIONS_EXT,
         CFG_BLE_MAX_ADD_EATT_BEARERS}
    };

    Ble_Tl_Init();
    UTIL_SEQ_RegTask(1U << CFG_TASK_HCI_ASYNCH_EVT_ID, UTIL_SEQ_RFU, hci_user_evt_proc);

    if (SHCI_C2_BLE_Init(&ble_init_cmd) != SHCI_Success) {
        return;
    }

    Ble_Hci_Gap_Gatt_Init();
    SVCCTL_Init();
    BLE_SmileWatch_Init();
    Adv_Request();
}

static void Ble_UserEvtRx(void *p)
{
    tHCI_UserEvtRxParam *p_param = (tHCI_UserEvtRxParam *)p;
    SVCCTL_UserEvtFlowStatus_t st = SVCCTL_UserEvtRx((void *)&(p_param->pckt->evtserial));
    p_param->status = (st != SVCCTL_UserEvtFlowDisable)
                          ? HCI_TL_UserEventFlow_Enable
                          : HCI_TL_UserEventFlow_Disable;
}

static void Ble_Tl_Init(void)
{
    HCI_TL_HciInitConf_t hci_conf;
    hci_conf.p_cmdbuffer = (uint8_t *)&BleCmdBuffer;
    hci_conf.StatusNotCallBack = NULL;
    hci_init(Ble_UserEvtRx, (void *)&hci_conf);
}

static const uint8_t* BleGetBdAddress(void)
{
    uint32_t udn = LL_FLASH_GetUDN();
    if (udn != 0xFFFFFFFFUL) {
        uint32_t comp_id = LL_FLASH_GetSTCompanyID();
        uint32_t dev_id  = LL_FLASH_GetDeviceID();
        s_bd_addr[0] = (uint8_t)(udn & 0xFFU);
        s_bd_addr[1] = (uint8_t)((udn >> 8U) & 0xFFU);
        s_bd_addr[2] = (uint8_t)((udn >> 16U) & 0xFFU);
        s_bd_addr[3] = (uint8_t)(dev_id & 0xFFU);
        s_bd_addr[4] = (uint8_t)(comp_id & 0xFFU);
        s_bd_addr[5] = (uint8_t)((comp_id >> 8U) & 0xFFU);
    } else {
        s_bd_addr[0] = (uint8_t)(CFG_ADV_BD_ADDRESS & 0xFFU);
        s_bd_addr[1] = (uint8_t)((CFG_ADV_BD_ADDRESS >> 8U) & 0xFFU);
        s_bd_addr[2] = (uint8_t)((CFG_ADV_BD_ADDRESS >> 16U) & 0xFFU);
        s_bd_addr[3] = (uint8_t)((CFG_ADV_BD_ADDRESS >> 24U) & 0xFFU);
        s_bd_addr[4] = (uint8_t)((CFG_ADV_BD_ADDRESS >> 32U) & 0xFFU);
        s_bd_addr[5] = (uint8_t)((CFG_ADV_BD_ADDRESS >> 40U) & 0xFFU);
    }
    return s_bd_addr;
}

static void Ble_Hci_Gap_Gatt_Init(void)
{
    uint16_t gap_svc_handle = 0U, dev_name_handle = 0U, appearance_handle = 0U;
    const uint8_t *p_bd = BleGetBdAddress();
    const uint8_t irk[16] = CFG_BLE_IR;
    const uint8_t erk[16] = CFG_BLE_ER;
    const uint8_t dev_name[] = "Bangle.js SW";
    uint16_t appearance = 0x00C0U; /* Generic Watch */

    (void)hci_reset();
    (void)aci_hal_write_config_data(CONFIG_DATA_PUBLIC_ADDRESS_OFFSET, CONFIG_DATA_PUBLIC_ADDRESS_LEN, (uint8_t *)p_bd);
    (void)aci_hal_write_config_data(CONFIG_DATA_IR_OFFSET, CONFIG_DATA_IR_LEN, (uint8_t *)irk);
    (void)aci_hal_write_config_data(CONFIG_DATA_ER_OFFSET, CONFIG_DATA_ER_LEN, (uint8_t *)erk);
    (void)aci_hal_set_tx_power_level(1U, CFG_TX_POWER);

    (void)aci_gatt_init();
    (void)aci_gap_init(GAP_PERIPHERAL_ROLE, 0U, sizeof(dev_name) - 1U,
                       &gap_svc_handle, &dev_name_handle, &appearance_handle);
    (void)aci_gatt_update_char_value(gap_svc_handle, dev_name_handle, 0U, sizeof(dev_name) - 1U, dev_name);
    (void)aci_gatt_update_char_value(gap_svc_handle, appearance_handle, 0U, 2U, (uint8_t *)&appearance);

    /* Enable Just-Works BLE Bonding so iPhone & Android remember SmileWatch */
    (void)aci_gap_set_io_capability(IO_CAP_NO_INPUT_NO_OUTPUT);
    (void)aci_gap_set_authentication_requirement(BONDING,
                                                 MITM_PROTECTION_NOT_REQUIRED,
                                                 0x01U, /* LE Secure Connections supported */
                                                 KEYPRESS_NOT_SUPPORTED,
                                                 7U, 16U,
                                                 USE_FIXED_PIN_FOR_PAIRING_FORBIDDEN,
                                                 111111UL,
                                                 GAP_PUBLIC_ADDR);
}

static void Adv_Request(void)
{
    (void)aci_gap_set_discoverable(ADV_IND,
                                   CFG_FAST_CONN_ADV_INTERVAL_MIN,
                                   CFG_FAST_CONN_ADV_INTERVAL_MAX,
                                   CFG_BLE_ADDRESS_TYPE,
                                   NO_WHITE_LIST_USE,
                                   sizeof(k_local_name),
                                   k_local_name,
                                   sizeof(k_svc_uuids),
                                   k_svc_uuids,
                                   0U, 0U);
}

SVCCTL_UserEvtFlowStatus_t SVCCTL_App_Notification(void *p_Pckt)
{
    hci_event_pckt *p_evt = (hci_event_pckt *)(((hci_uart_pckt *)p_Pckt)->data);

    switch (p_evt->evt) {
        case HCI_DISCONNECTION_COMPLETE_EVT_CODE:
            s_conn_handle = 0xFFFFU;
            BLE_SmileWatch_OnConnChanged(false, 0xFFFFU);
            Adv_Request();
            break;

        case HCI_LE_META_EVT_CODE:
        {
            evt_le_meta_event *p_meta = (evt_le_meta_event *)p_evt->data;
            if (p_meta->subevent == HCI_LE_CONNECTION_COMPLETE_SUBEVT_CODE) {
                hci_le_connection_complete_event_rp0 *p_conn =
                    (hci_le_connection_complete_event_rp0 *)p_meta->data;
                s_conn_handle = p_conn->Connection_Handle;
                BLE_SmileWatch_OnConnChanged(true, s_conn_handle);
            }
            break;
        }

        case HCI_VENDOR_SPECIFIC_DEBUG_EVT_CODE:
        {
            evt_blecore_aci *p_aci = (evt_blecore_aci *)p_evt->data;
            if (p_aci->ecode == ACI_GAP_PAIRING_COMPLETE_VSEVT_CODE) {
                BLE_SmileWatch_OnPaired();
            }
            break;
        }

        default:
            break;
    }

    return SVCCTL_EvtAckFlowEnable;
}

void hci_notify_asynch_evt(void *pdata)
{
    (void)pdata;
    UTIL_SEQ_SetTask(1U << CFG_TASK_HCI_ASYNCH_EVT_ID, CFG_SCH_PRIO_0);
}

void hci_cmd_resp_release(uint32_t flag)
{
    (void)flag;
    UTIL_SEQ_SetEvt(1U << CFG_IDLEEVT_HCI_CMD_EVT_RSP_ID);
}

void hci_cmd_resp_wait(uint32_t timeout)
{
    (void)timeout;
    UTIL_SEQ_WaitEvt(1U << CFG_IDLEEVT_HCI_CMD_EVT_RSP_ID);
}

void SVCCTL_ResumeUserEventFlow(void)
{
    hci_resume_flow();
}
