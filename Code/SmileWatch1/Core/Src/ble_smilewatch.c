/**
  ******************************************************************************
  * @file           : ble_smilewatch.c
  * @brief          : SmileWatch GATT Handlers for STM32WB55 STM32_WPAN Stack
  ******************************************************************************
  */

#include "app_common.h"
#include "ble_smilewatch.h"
#include "flash_storage.h"
#include "common_blesvc.h"
#include "main.h"
#include <string.h>

static uint16_t s_svc_handle      = 0U;
static uint16_t s_telem_handle    = 0U;
static uint16_t s_time_handle     = 0U;
static uint16_t s_cmd_handle      = 0U;

static uint16_t s_bas_svc         = 0U;
static uint16_t s_bas_lvl_char    = 0U;
static uint16_t s_dis_svc         = 0U;
static uint16_t s_hrs_svc         = 0U;
static uint16_t s_hrs_meas_char   = 0U;
static uint16_t s_cts_svc         = 0U;
static uint16_t s_cts_time_char   = 0U;
static uint16_t s_hid_svc         = 0U;
static uint16_t s_hid_report_char = 0U;

/* Consumer Control HID Report Map: bit0=Play/Pause, bit1=Next, bit2=Prev, bit3=Vol+ (Camera) */
static const uint8_t k_hid_report_map[] = {
    0x05, 0x0C, /* Usage Page (Consumer) */
    0x09, 0x01, /* Usage (Consumer Control) */
    0xA1, 0x01, /* Collection (Application) */
    0x85, 0x01, /*   Report ID (1) */
    0x15, 0x00, /*   Logical Minimum (0) */
    0x25, 0x01, /*   Logical Maximum (1) */
    0x75, 0x01, /*   Report Size (1) */
    0x95, 0x04, /*   Report Count (4) */
    0x09, 0xCD, /*   Usage (Play/Pause) */
    0x09, 0xB5, /*   Usage (Scan Next Track) */
    0x09, 0xB6, /*   Usage (Scan Previous Track) */
    0x09, 0xE9, /*   Usage (Volume Increment -> Camera Shutter) */
    0x81, 0x02, /*   Input (Data,Var,Abs) */
    0x75, 0x04, /*   Report Size (4) */
    0x95, 0x01, /*   Report Count (1) */
    0x81, 0x03, /*   Input (Const) */
    0xC0        /* End Collection */
};

static bool     s_ble_ready       = false;
static bool     s_ble_connected   = false;
static uint32_t s_last_notify_ms  = 0U;

static void BLE_SmileWatch_PackTelemetry(uint8_t out[20])
{
    const SW_SystemState_t *st = SmileWatch_GetState();
    memset(out, 0, 20U);
    if (st == NULL) return;

    uint32_t steps = st->steps_count;
    out[0] = (uint8_t)(steps & 0xFFU);
    out[1] = (uint8_t)((steps >> 8U) & 0xFFU);
    out[2] = (uint8_t)((steps >> 16U) & 0xFFU);
    out[3] = (uint8_t)((steps >> 24U) & 0xFFU);

    out[4] = (uint8_t)(st->battery_mv & 0xFFU);
    out[5] = (uint8_t)((st->battery_mv >> 8U) & 0xFFU);
    out[6] = st->battery_pct;
    out[7] = st->heart_bpm;
    out[8] = st->spo2_pct;

    uint16_t t_raw = (uint16_t)st->temp_deci_c;
    out[9]  = (uint8_t)(t_raw & 0xFFU);
    out[10] = (uint8_t)((t_raw >> 8U) & 0xFFU);

    out[11] = (uint8_t)(st->ambient_lux & 0xFFU);
    out[12] = (uint8_t)((st->ambient_lux >> 8U) & 0xFFU);

    uint8_t hw = 0U;
    if (st->hw_imu_ok)   hw |= (1U << 0);
    if (st->hw_temp_ok)  hw |= (1U << 1);
    if (st->hw_als_ok)   hw |= (1U << 2);
    if (st->hw_hr_ok)    hw |= (1U << 3);
    if (st->hw_drv_ok)   hw |= (1U << 4);
    if (st->hw_flash_ok) hw |= (1U << 5);
    out[13] = hw;

    uint8_t cfg = 0U;
    if (st->wrist_nav_enabled)       cfg |= (1U << 0);
    if (st->fall_sos_enabled)        cfg |= (1U << 1);
    if (st->smart_wake_enabled)      cfg |= (1U << 2);
    if (st->night_mode_enabled)      cfg |= (1U << 3);
    if (st->pill_hand_pause_enabled) cfg |= (1U << 4);
    if (st->sedentary_alert_enabled) cfg |= (1U << 5);
    if (st->cinema_mode_enabled)     cfg |= (1U << 6);
    if (st->auto_brightness_enabled) cfg |= (1U << 7);
    out[14] = cfg;

    out[15] = (uint8_t)((st->home_s2_long_sport << 7U) | (st->nav_hub & 0x7FU));
    out[16] = st->hours;
    out[17] = st->minutes;
    out[18] = st->seconds;
    out[19] = st->day;
}

static void BLE_SmileWatch_HandleCommand(const uint8_t *data, uint16_t len, uint32_t now_ms)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    Miyota_Handle_t  *mi = SmileWatch_GetMiyota();
    if ((st == NULL) || (data == NULL) || (len < 1U)) return;

    switch (data[0]) {
        case 0x01U: /* Set config flags bitmask */
            if (len >= 2U) {
                uint8_t f = data[1];
                st->wrist_nav_enabled       = ((f & (1U << 0)) != 0U);
                st->fall_sos_enabled        = ((f & (1U << 1)) != 0U);
                st->smart_wake_enabled      = ((f & (1U << 2)) != 0U);
                st->night_mode_enabled      = ((f & (1U << 3)) != 0U);
                st->pill_hand_pause_enabled = ((f & (1U << 4)) != 0U);
                st->sedentary_alert_enabled = ((f & (1U << 5)) != 0U);
                st->auto_brightness_enabled = ((f & (1U << 7)) != 0U);
                SmileWatch_SetCinemaMode(((f & (1U << 6)) != 0U), 120U, now_ms);
                if (mi != NULL) {
                    st->hw_flash_ok = FlashStorage_Save(st, mi);
                }
                SmileWatch_RenderCurrentScreen();
                s_last_notify_ms = 0U;
            }
            break;

        case 0x02U: /* Trigger haptic pulse (ms) */
        {
            uint16_t ms = (len >= 2U && data[1] > 0U) ? (uint16_t)data[1] : 50U;
            SmileWatch_TriggerHaptic(now_ms, ms);
            break;
        }

        case 0x03U: /* Jump to 6-Hub screen (0..5) */
            if (len >= 2U) {
                SmileWatch_JumpToHub(data[1] % 6U, 0U, 0U);
                st->last_activity_ms = now_ms;
                SmileWatch_RenderCurrentScreen();
                s_last_notify_ms = 0U;
            }
            break;

        case 0x04U: /* Enter STM_OTA bootloader */
            SmileWatch_EnterOtaMode();
            break;

        case 0x05U: /* Reset step counter */
            st->steps_count = 0UL;
            st->steps_at_last_calib = 0UL;
            SmileWatch_RenderCurrentScreen();
            s_last_notify_ms = 0U;
            break;

        case 0x06U: /* Set 19-sport order (payload: [0x06, s0..s18] = 20 bytes) */
            if (len >= (1U + SW_SPORT_COUNT)) {
                uint32_t seen = 0UL;
                bool ok = true;
                for (uint8_t i = 0U; i < SW_SPORT_COUNT; i++) {
                    uint8_t sp = data[1U + i];
                    if ((sp >= SW_SPORT_COUNT) || ((seen & (1UL << sp)) != 0UL)) {
                        ok = false;
                        break;
                    }
                    seen |= (1UL << sp);
                }
                if (ok) {
                    memcpy(st->sport_order, &data[1], SW_SPORT_COUNT);
                    if (mi != NULL) {
                        st->hw_flash_ok = FlashStorage_Save(st, mi);
                    }
                    SmileWatch_RenderCurrentScreen();
                }
            }
            break;

        case 0x07U: /* Set Home S2-Long shortcut (0=Chrono, 1=Favorite Sport #1) */
            if (len >= 2U) {
                st->home_s2_long_sport = (data[1] != 0U) ? 1U : 0U;
                if (mi != NULL) {
                    st->hw_flash_ok = FlashStorage_Save(st, mi);
                }
                s_last_notify_ms = 0U;
            }
            break;

        case 0x08U: /* Launch sport directly from Studio */
            if ((len >= 2U) && (data[1] < SW_SPORT_COUNT)) {
                st->sport_type = data[1];
                st->sport_sec = 0U;
                st->sport_active = true;
                SmileWatch_JumpToHub(2U, 2U, 0U);
                st->nav_sub_idx = 1U;
                st->last_activity_ms = now_ms;
                SmileWatch_TriggerHaptic(now_ms, 50U);
                SmileWatch_RenderCurrentScreen();
                s_last_notify_ms = 0U;
            }
            break;

        default:
            break;
    }
}

static SVCCTL_EvtAckStatus_t BLE_SmileWatch_EventHandler(void *pckt)
{
    hci_event_pckt *event_pckt = (hci_event_pckt *)(((hci_uart_pckt *)pckt)->data);
    if (event_pckt->evt != HCI_VENDOR_SPECIFIC_DEBUG_EVT_CODE) {
        return SVCCTL_EvtNotAck;
    }

    evt_blecore_aci *blecore_evt = (evt_blecore_aci *)event_pckt->data;
    if (blecore_evt->ecode != ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE) {
        return SVCCTL_EvtNotAck;
    }

    aci_gatt_attribute_modified_event_rp0 *attr_mod =
        (aci_gatt_attribute_modified_event_rp0 *)blecore_evt->data;

    if (attr_mod->Attr_Handle == (uint16_t)(s_time_handle + 1U)) {
        if (attr_mod->Attr_Data_Length >= 6U) {
            const uint8_t *d = attr_mod->Attr_Data;
            BLE_SmileWatch_OnCtsTimeUpdate(d[0], d[1], d[2], d[3], d[4], (int8_t)d[5]);
        }
        return SVCCTL_EvtAckFlowEnable;
    }

    if (attr_mod->Attr_Handle == (uint16_t)(s_cmd_handle + 1U)) {
        BLE_SmileWatch_HandleCommand(attr_mod->Attr_Data, attr_mod->Attr_Data_Length, HAL_GetTick());
        return SVCCTL_EvtAckFlowEnable;
    }

    if ((s_cts_time_char != 0U) && (attr_mod->Attr_Handle == (uint16_t)(s_cts_time_char + 1U))) {
        if (attr_mod->Attr_Data_Length >= 7U) {
            const uint8_t *d = attr_mod->Attr_Data;
            /* SIG Current Time (0x2A2B): [0..1]=year, [2]=month, [3]=day, [4]=hour, [5]=min, [6]=sec */
            BLE_SmileWatch_OnCtsTimeUpdate(d[4], d[5], d[6], d[3], d[2], 2);
        }
        return SVCCTL_EvtAckFlowEnable;
    }

    return SVCCTL_EvtNotAck;
}

void BLE_SmileWatch_Init(void)
{
    const Service_UUID_t svc_uuid = {
        .Service_UUID_128 = SW_BLE_SVC_UUID_BASE
    };
    const Char_UUID_t telem_uuid = {
        .Char_UUID_128 = {0xFB,0x34,0x9B,0x5F,0x80,0x00,0x00,0x80,0x45,0x4C,0x01,0x00,0x31,0x57,0x4D,0x53}
    };
    const Char_UUID_t time_uuid = {
        .Char_UUID_128 = {0xFB,0x34,0x9B,0x5F,0x80,0x00,0x00,0x80,0x45,0x4C,0x01,0x00,0x32,0x57,0x4D,0x53}
    };
    const Char_UUID_t cmd_uuid = {
        .Char_UUID_128 = {0xFB,0x34,0x9B,0x5F,0x80,0x00,0x00,0x80,0x45,0x4C,0x01,0x00,0x33,0x57,0x4D,0x53}
    };

    SVCCTL_RegisterSvcHandler(BLE_SmileWatch_EventHandler);

    if (aci_gatt_add_service(UUID_TYPE_128, &svc_uuid, PRIMARY_SERVICE, 12U, &s_svc_handle) != BLE_STATUS_SUCCESS) {
        return;
    }

    (void)aci_gatt_add_char(s_svc_handle, UUID_TYPE_128, &telem_uuid, 20U,
                            CHAR_PROP_READ | CHAR_PROP_NOTIFY,
                            ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS,
                            10U, 0U, &s_telem_handle);

    (void)aci_gatt_add_char(s_svc_handle, UUID_TYPE_128, &time_uuid, 6U,
                            CHAR_PROP_WRITE | CHAR_PROP_WRITE_WITHOUT_RESP,
                            ATTR_PERMISSION_NONE, GATT_NOTIFY_ATTRIBUTE_WRITE,
                            10U, 1U, &s_time_handle);

    (void)aci_gatt_add_char(s_svc_handle, UUID_TYPE_128, &cmd_uuid, 20U,
                            CHAR_PROP_WRITE | CHAR_PROP_WRITE_WITHOUT_RESP,
                            ATTR_PERMISSION_NONE, GATT_NOTIFY_ATTRIBUTE_WRITE,
                            10U, 1U, &s_cmd_handle);

    uint8_t init_telem[20];
    BLE_SmileWatch_PackTelemetry(init_telem);
    (void)aci_gatt_update_char_value(s_svc_handle, s_telem_handle, 0U, 20U, init_telem);

    /* Standard BLE SIG Services for iOS/Android native compatibility */
    /* 1. BAS (0x180F): Battery Level (0x2A19) */
    Service_UUID_t bas_uuid = { .Service_UUID_16 = 0x180FU };
    if (aci_gatt_add_service(UUID_TYPE_16, &bas_uuid, PRIMARY_SERVICE, 4U, &s_bas_svc) == BLE_STATUS_SUCCESS) {
        Char_UUID_t bat_uuid = { .Char_UUID_16 = 0x2A19U };
        (void)aci_gatt_add_char(s_bas_svc, UUID_TYPE_16, &bat_uuid, 1U,
                                CHAR_PROP_READ | CHAR_PROP_NOTIFY,
                                ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS,
                                10U, 0U, &s_bas_lvl_char);
    }

    /* 2. DIS (0x180A): Device Information Service */
    Service_UUID_t dis_uuid = { .Service_UUID_16 = 0x180AU };
    if (aci_gatt_add_service(UUID_TYPE_16, &dis_uuid, PRIMARY_SERVICE, 7U, &s_dis_svc) == BLE_STATUS_SUCCESS) {
        uint16_t ch = 0U;
        Char_UUID_t mfg_uuid = { .Char_UUID_16 = 0x2A29U };
        Char_UUID_t mod_uuid = { .Char_UUID_16 = 0x2A24U };
        Char_UUID_t fw_uuid  = { .Char_UUID_16 = 0x2A26U };
        if (aci_gatt_add_char(s_dis_svc, UUID_TYPE_16, &mfg_uuid, 10U, CHAR_PROP_READ, ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_update_char_value(s_dis_svc, ch, 0U, 10U, (const uint8_t *)"SmileWatch");
        }
        if (aci_gatt_add_char(s_dis_svc, UUID_TYPE_16, &mod_uuid, 5U, CHAR_PROP_READ, ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_update_char_value(s_dis_svc, ch, 0U, 5U, (const uint8_t *)"SW-V2");
        }
        if (aci_gatt_add_char(s_dis_svc, UUID_TYPE_16, &fw_uuid, 5U, CHAR_PROP_READ, ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_update_char_value(s_dis_svc, ch, 0U, 5U, (const uint8_t *)"2.1.0");
        }
    }

    /* 3. HRS (0x180D): Heart Rate Service */
    Service_UUID_t hrs_uuid = { .Service_UUID_16 = 0x180DU };
    if (aci_gatt_add_service(UUID_TYPE_16, &hrs_uuid, PRIMARY_SERVICE, 4U, &s_hrs_svc) == BLE_STATUS_SUCCESS) {
        Char_UUID_t hrm_uuid = { .Char_UUID_16 = 0x2A37U };
        (void)aci_gatt_add_char(s_hrs_svc, UUID_TYPE_16, &hrm_uuid, 2U,
                                CHAR_PROP_NOTIFY,
                                ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS,
                                10U, 0U, &s_hrs_meas_char);
    }

    /* 4. CTS (0x1805): Current Time Service */
    Service_UUID_t cts_uuid = { .Service_UUID_16 = 0x1805U };
    if (aci_gatt_add_service(UUID_TYPE_16, &cts_uuid, PRIMARY_SERVICE, 4U, &s_cts_svc) == BLE_STATUS_SUCCESS) {
        Char_UUID_t ct_uuid = { .Char_UUID_16 = 0x2A2BU };
        (void)aci_gatt_add_char(s_cts_svc, UUID_TYPE_16, &ct_uuid, 10U,
                                CHAR_PROP_READ | CHAR_PROP_WRITE | CHAR_PROP_NOTIFY,
                                ATTR_PERMISSION_NONE, GATT_NOTIFY_ATTRIBUTE_WRITE,
                                10U, 1U, &s_cts_time_char);
    }

    /* 5. HID (0x1812): Human Interface Device (Media + Camera Shutter, triggers iOS Bonding) */
    Service_UUID_t hid_uuid = { .Service_UUID_16 = 0x1812U };
    if (aci_gatt_add_service(UUID_TYPE_16, &hid_uuid, PRIMARY_SERVICE, 14U, &s_hid_svc) == BLE_STATUS_SUCCESS) {
        uint16_t ch = 0U, desc = 0U;
        Char_UUID_t info_uuid  = { .Char_UUID_16 = 0x2A4AU };
        Char_UUID_t map_uuid   = { .Char_UUID_16 = 0x2A4BU };
        Char_UUID_t ctrl_uuid  = { .Char_UUID_16 = 0x2A4CU };
        Char_UUID_t rep_uuid   = { .Char_UUID_16 = 0x2A4DU };
        Char_UUID_t mode_uuid  = { .Char_UUID_16 = 0x2A4EU };
        Char_Desc_Uuid_t ref_uuid = { .Char_UUID_16 = 0x2908U };
        const uint8_t hid_info[4] = { 0x11U, 0x01U, 0x00U, 0x03U };
        const uint8_t pmode = 0x01U;
        const uint8_t rep_ref[2] = { 0x01U, 0x01U }; /* Report ID 1, Input */

        if (aci_gatt_add_char(s_hid_svc, UUID_TYPE_16, &info_uuid, 4U, CHAR_PROP_READ, ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_update_char_value(s_hid_svc, ch, 0U, 4U, hid_info);
        }
        if (aci_gatt_add_char(s_hid_svc, UUID_TYPE_16, &map_uuid, sizeof(k_hid_report_map), CHAR_PROP_READ, ATTR_PERMISSION_ENCRY_READ, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_update_char_value(s_hid_svc, ch, 0U, sizeof(k_hid_report_map), k_hid_report_map);
        }
        (void)aci_gatt_add_char(s_hid_svc, UUID_TYPE_16, &ctrl_uuid, 1U, CHAR_PROP_WRITE_WITHOUT_RESP, ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch);
        if (aci_gatt_add_char(s_hid_svc, UUID_TYPE_16, &mode_uuid, 1U, CHAR_PROP_READ | CHAR_PROP_WRITE_WITHOUT_RESP, ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &ch) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_update_char_value(s_hid_svc, ch, 0U, 1U, &pmode);
        }
        if (aci_gatt_add_char(s_hid_svc, UUID_TYPE_16, &rep_uuid, 1U, CHAR_PROP_READ | CHAR_PROP_NOTIFY, ATTR_PERMISSION_ENCRY_READ, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &s_hid_report_char) == BLE_STATUS_SUCCESS) {
            (void)aci_gatt_add_char_desc(s_hid_svc, s_hid_report_char, UUID_TYPE_16, &ref_uuid, 2U, 2U, rep_ref, ATTR_PERMISSION_NONE, ATTR_ACCESS_READ_ONLY, GATT_DONT_NOTIFY_EVENTS, 10U, 0U, &desc);
        }
    }

    s_ble_ready = true;
}

void BLE_SmileWatch_SetConnected(bool connected)
{
    s_ble_connected = connected;
    SW_SystemState_t *st = SmileWatch_GetState();
    if (st != NULL) {
        st->ble_connected = connected;
    }
}

void BLE_SmileWatch_SendHidMedia(uint8_t key_mask)
{
    if (!s_ble_ready || !s_ble_connected || (s_hid_svc == 0U) || (s_hid_report_char == 0U)) return;
    uint8_t zero = 0x00U;
    (void)aci_gatt_update_char_value(s_hid_svc, s_hid_report_char, 0U, 1U, &key_mask);
    (void)aci_gatt_update_char_value(s_hid_svc, s_hid_report_char, 0U, 1U, &zero);
}

void BLE_SmileWatch_Poll(uint32_t now_ms)
{
    if (!s_ble_ready) return;
    if ((now_ms - s_last_notify_ms) < 500UL) return;
    s_last_notify_ms = now_ms;

    uint8_t pkt[20];
    BLE_SmileWatch_PackTelemetry(pkt);
    (void)aci_gatt_update_char_value(s_svc_handle, s_telem_handle, 0U, 20U, pkt);

    const SW_SystemState_t *st = SmileWatch_GetState();
    if (st != NULL) {
        if ((s_bas_svc != 0U) && (s_bas_lvl_char != 0U)) {
            uint8_t bat = st->battery_pct;
            (void)aci_gatt_update_char_value(s_bas_svc, s_bas_lvl_char, 0U, 1U, &bat);
        }
        if ((s_hrs_svc != 0U) && (s_hrs_meas_char != 0U)) {
            uint8_t hrm[2] = { 0x00U, st->heart_bpm };
            (void)aci_gatt_update_char_value(s_hrs_svc, s_hrs_meas_char, 0U, 2U, hrm);
        }
    }
}

void BLE_SmileWatch_OnCtsTimeUpdate(uint8_t hours, uint8_t minutes, uint8_t seconds,
                                    uint8_t day, uint8_t month, int8_t tz_half_h)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    if (st == NULL) return;
    st->hours             = (uint8_t)(hours % 24U);
    st->minutes           = (uint8_t)(minutes % 60U);
    st->seconds           = (uint8_t)(seconds % 60U);
    st->day               = (day >= 1U && day <= 31U) ? day : st->day;
    st->month             = (month >= 1U && month <= 12U) ? month : st->month;
    st->tz2_offset_half_h = tz_half_h;
    st->ble_connected     = true;
    SmileWatch_RenderCurrentScreen();
    s_last_notify_ms      = 0U;
}

void BLE_SmileWatch_OnConfigWrite(const uint8_t *data, uint16_t len, uint32_t now_ms)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    if ((st == NULL) || (data == NULL) || (len < 4U)) return;
    st->night_mode_enabled      = (data[0] != 0U);
    st->sedentary_alert_enabled = (data[1] != 0U);
    st->look_to_wake_enabled    = (data[2] != 0U);
    SmileWatch_SetCinemaMode((data[3] != 0U), 120U, now_ms);
}

void BLE_SmileWatch_OnSyncAck(void)
{
    SmileWatch_MarkWebSynced();
}

uint16_t BLE_SmileWatch_BuildHistoryPacket(uint8_t *out_buf, uint16_t max_len)
{
    const SW_SystemState_t *st = SmileWatch_GetState();
    if ((st == NULL) || (out_buf == NULL) || (max_len < 6U)) return 0U;
    out_buf[0] = (uint8_t)(st->daily_unsynced_count & 0xFFU);
    out_buf[1] = (uint8_t)((st->daily_unsynced_count >> 8U) & 0xFFU);
    out_buf[2] = st->last_sync_day;
    out_buf[3] = st->last_sync_month;
    out_buf[4] = st->last_sync_hour;
    out_buf[5] = st->last_sync_min;
    return 6U;
}
