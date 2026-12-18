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
#include <stdio.h>
#include <stdlib.h>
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
static uint16_t s_nus_svc         = 0U;
static uint16_t s_nus_rx_char     = 0U;
static uint16_t s_nus_tx_char     = 0U;
static char     s_nus_buf[192];
static uint16_t s_nus_len         = 0U;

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
static uint16_t s_conn_handle     = 0xFFFFU;
static uint32_t s_conn_ms         = 0U;
static uint32_t s_last_notify_ms  = 0U;

typedef enum {
    CLI_IDLE = 0,
    CLI_WAIT_START,
    CLI_DISC_CTS_SVC,
    CLI_DISC_CTS_CHAR,
    CLI_READ_CTS,
    CLI_DISC_ANCS_SVC,
    CLI_DISC_ANCS_CHARS,
    CLI_SUB_ANCS_DS,
    CLI_SUB_ANCS_NS,
    CLI_READY
} SW_BleClientState_t;

static SW_BleClientState_t s_cli_state = CLI_IDLE;
static uint16_t s_cts_s = 0U, s_cts_e = 0U, s_cts_val = 0U;
static uint16_t s_ancs_s = 0U, s_ancs_e = 0U;
static uint16_t s_ancs_ns = 0U, s_ancs_cp = 0U, s_ancs_ds = 0U;

static const uint8_t k_ancs_svc_uuid[16] = {0xD0,0x00,0x2D,0x12,0x1E,0x4B,0x0F,0xA4,0x99,0x4E,0xCE,0xB5,0x31,0xF4,0x05,0x79};
static const uint8_t k_ancs_ns_uuid[16]  = {0xBD,0x1D,0xA2,0x99,0xE6,0x25,0x58,0x8C,0xD9,0x42,0x01,0x63,0x0D,0x12,0xBF,0x9F};
static const uint8_t k_ancs_cp_uuid[16]  = {0xD9,0xD9,0xAA,0xFD,0xBD,0x9B,0x21,0x98,0xA8,0x49,0xE1,0x45,0xF3,0xD8,0xD1,0x69};
static const uint8_t k_ancs_ds_uuid[16]  = {0xFB,0x7B,0x7C,0xCE,0x6A,0xB3,0x44,0xBE,0xB5,0x4B,0xD6,0x24,0xE9,0xC6,0xEA,0x22};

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

static void BLE_SmileWatch_ClientStep(void)
{
    if (!s_ble_connected || (s_conn_handle == 0xFFFFU)) {
        s_cli_state = CLI_IDLE;
        return;
    }
    switch (s_cli_state) {
        case CLI_DISC_CTS_SVC: {
            UUID_t u = { .UUID_16 = 0x1805U };
            s_cts_s = 0U; s_cts_e = 0U; s_cts_val = 0U;
            if (aci_gatt_disc_primary_service_by_uuid(s_conn_handle, UUID_TYPE_16, &u) != BLE_STATUS_SUCCESS) {
                s_cli_state = CLI_DISC_ANCS_SVC;
                BLE_SmileWatch_ClientStep();
            }
            break;
        }
        case CLI_DISC_CTS_CHAR: {
            UUID_t u = { .UUID_16 = 0x2A2BU };
            if (aci_gatt_disc_char_by_uuid(s_conn_handle, s_cts_s, s_cts_e, UUID_TYPE_16, &u) != BLE_STATUS_SUCCESS) {
                s_cli_state = CLI_DISC_ANCS_SVC;
                BLE_SmileWatch_ClientStep();
            }
            break;
        }
        case CLI_READ_CTS:
            if (aci_gatt_read_char_value(s_conn_handle, s_cts_val) != BLE_STATUS_SUCCESS) {
                s_cli_state = CLI_DISC_ANCS_SVC;
                BLE_SmileWatch_ClientStep();
            }
            break;
        case CLI_DISC_ANCS_SVC: {
            UUID_t u;
            memcpy(u.UUID_128, k_ancs_svc_uuid, 16U);
            s_ancs_s = 0U; s_ancs_e = 0U;
            s_ancs_ns = 0U; s_ancs_cp = 0U; s_ancs_ds = 0U;
            if (aci_gatt_disc_primary_service_by_uuid(s_conn_handle, UUID_TYPE_128, &u) != BLE_STATUS_SUCCESS) {
                s_cli_state = CLI_READY;
            }
            break;
        }
        case CLI_DISC_ANCS_CHARS:
            if (aci_gatt_disc_all_char_of_service(s_conn_handle, s_ancs_s, s_ancs_e) != BLE_STATUS_SUCCESS) {
                s_cli_state = CLI_READY;
            }
            break;
        case CLI_SUB_ANCS_DS: {
            const uint8_t en[2] = {0x01U, 0x00U};
            if ((s_ancs_ds == 0U) || (aci_gatt_write_char_desc(s_conn_handle, (uint16_t)(s_ancs_ds + 1U), 2U, en) != BLE_STATUS_SUCCESS)) {
                s_cli_state = CLI_SUB_ANCS_NS;
                BLE_SmileWatch_ClientStep();
            }
            break;
        }
        case CLI_SUB_ANCS_NS: {
            const uint8_t en[2] = {0x01U, 0x00U};
            if ((s_ancs_ns == 0U) || (aci_gatt_write_char_desc(s_conn_handle, (uint16_t)(s_ancs_ns + 1U), 2U, en) != BLE_STATUS_SUCCESS)) {
                s_cli_state = CLI_READY;
            }
            break;
        }
        default:
            break;
    }
}

static bool Gb_ExtractStr(const char *json, const char *key, char *out, uint16_t max_len)
{
    char pat[20];
    (void)snprintf(pat, sizeof(pat), "\"%s\":\"", key);
    const char *p = strstr(json, pat);
    if (p == NULL) return false;
    p += strlen(pat);
    uint16_t i = 0U;
    while ((*p != '\0') && (*p != '"') && (i < (max_len - 1U))) {
        if ((*p == '\\') && (*(p + 1) != '\0')) p++;
        out[i++] = *p++;
    }
    out[i] = '\0';
    return true;
}

static bool Gb_ExtractInt(const char *json, const char *key, long *out)
{
    char pat[20];
    (void)snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (p == NULL) return false;
    p += strlen(pat);
    *out = strtol(p, NULL, 10);
    return true;
}

static void BLE_SmileWatch_EpochToTime(uint32_t epoch_s)
{
    static const uint8_t k_mdays[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    uint32_t local_s = epoch_s + 3600UL; /* UTC+1 winter FR */
    uint32_t days = local_s / 86400UL;
    uint32_t rem  = local_s % 86400UL;
    uint8_t hh = (uint8_t)(rem / 3600UL);
    uint8_t mm = (uint8_t)((rem % 3600UL) / 60UL);
    uint8_t ss = (uint8_t)(rem % 60UL);
    uint16_t yr = 1970U;
    while (1) {
        uint16_t dy = ((yr % 4U) == 0U && (((yr % 100U) != 0U) || ((yr % 400U) == 0U))) ? 366U : 365U;
        if (days < dy) break;
        days -= dy;
        yr++;
    }
    uint8_t mo = 1U;
    for (uint8_t m = 0U; m < 12U; m++) {
        uint8_t dm = k_mdays[m];
        if ((m == 1U) && ((yr % 4U) == 0U)) dm = 29U;
        if (days < dm) { mo = (uint8_t)(m + 1U); break; }
        days -= dm;
    }
    uint8_t dd = (uint8_t)(days + 1U);
    BLE_SmileWatch_OnCtsTimeUpdate(hh, mm, ss, dd, mo, 2);
}

static void BLE_SmileWatch_ProcessNusLine(const char *line)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    if ((st == NULL) || (line == NULL)) return;

    const char *ts = strstr(line, "setTime(");
    if (ts != NULL) {
        uint32_t ep = (uint32_t)strtoul(ts + 8, NULL, 10);
        if (ep > 1700000000UL) {
            BLE_SmileWatch_EpochToTime(ep);
        }
    }

    const char *gb = strstr(line, "GB(");
    if (gb == NULL) gb = strchr(line, '{');
    if (gb == NULL) return;

    char typ[16] = "";
    if (!Gb_ExtractStr(gb, "t", typ, sizeof(typ))) return;

    if ((strcmp(typ, "notify") == 0) || (strcmp(typ, "call") == 0)) {
        char title[18] = "ANDROID";
        char body[42]  = "";
        (void)Gb_ExtractStr(gb, "title", title, sizeof(title));
        if (!Gb_ExtractStr(gb, "name", title, sizeof(title))) { /* keep title */ }
        if (!Gb_ExtractStr(gb, "body", body, sizeof(body))) {
            (void)Gb_ExtractStr(gb, "number", body, sizeof(body));
        }
        SmileWatch_PushNotification(title, body[0] ? body : title, HAL_GetTick());
    } else if (strcmp(typ, "weather") == 0) {
        long temp_k = 292L, hum = 50L;
        if (Gb_ExtractInt(gb, "temp", &temp_k)) {
            st->weather_temp_c = (int8_t)((temp_k > 150L) ? (temp_k - 273L) : temp_k);
        }
        if (Gb_ExtractInt(gb, "hum", &hum)) {
            st->weather_rain_pct = (uint8_t)((hum > 100L) ? 100L : hum);
        }
        (void)Gb_ExtractStr(gb, "txt", st->weather_desc, sizeof(st->weather_desc));
        SmileWatch_RenderCurrentScreen();
    } else if (strcmp(typ, "musicinfo") == 0) {
        char trk[18] = "";
        if (Gb_ExtractStr(gb, "track", trk, sizeof(trk))) {
            strncpy(st->media_track, trk, sizeof(st->media_track) - 1U);
            st->media_track[sizeof(st->media_track) - 1U] = '\0';
            SmileWatch_RenderCurrentScreen();
        }
    } else if (strcmp(typ, "musicstate") == 0) {
        char mst[10] = "";
        if (Gb_ExtractStr(gb, "state", mst, sizeof(mst))) {
            st->media_playing = (strcmp(mst, "play") == 0);
            SmileWatch_RenderCurrentScreen();
        }
    } else if (strcmp(typ, "find") == 0) {
        SmileWatch_TriggerHaptic(HAL_GetTick(), 220U);
    }
}

static void BLE_SmileWatch_ParseAncsData(const uint8_t *d, uint16_t len)
{
    /* Data Source response: [0]=0x00, [1..4]=UID, then [attr_id, len_lo, len_hi, bytes...] */
    if ((len < 8U) || (d[0] != 0x00U)) return;
    char title[16] = "NOTIF";
    char body[42]  = "";
    uint16_t pos = 5U;
    while ((pos + 3U) <= len) {
        uint8_t aid = d[pos];
        uint16_t alen = (uint16_t)d[pos + 1U] | ((uint16_t)d[pos + 2U] << 8U);
        pos += 3U;
        if ((pos + alen) > len) break;
        if (aid == 0x01U) {
            uint16_t cp = (alen < sizeof(title) - 1U) ? alen : (uint16_t)(sizeof(title) - 1U);
            memcpy(title, &d[pos], cp);
            title[cp] = '\0';
        } else if (aid == 0x03U) {
            uint16_t cp = (alen < sizeof(body) - 1U) ? alen : (uint16_t)(sizeof(body) - 1U);
            memcpy(body, &d[pos], cp);
            body[cp] = '\0';
        }
        pos += alen;
    }
    SmileWatch_PushNotification(title, body[0] ? body : title, HAL_GetTick());
}

static SVCCTL_EvtAckStatus_t BLE_SmileWatch_EventHandler(void *pckt)
{
    hci_event_pckt *event_pckt = (hci_event_pckt *)(((hci_uart_pckt *)pckt)->data);
    if (event_pckt->evt != HCI_VENDOR_SPECIFIC_DEBUG_EVT_CODE) {
        return SVCCTL_EvtNotAck;
    }

    evt_blecore_aci *blecore_evt = (evt_blecore_aci *)event_pckt->data;

    /* 1. Local GATT Server writes */
    if (blecore_evt->ecode == ACI_GATT_ATTRIBUTE_MODIFIED_VSEVT_CODE) {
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
                BLE_SmileWatch_OnCtsTimeUpdate(d[4], d[5], d[6], d[3], d[2], 2);
            }
            return SVCCTL_EvtAckFlowEnable;
        }
        if ((s_nus_rx_char != 0U) && (attr_mod->Attr_Handle == (uint16_t)(s_nus_rx_char + 1U))) {
            for (uint16_t i = 0U; i < attr_mod->Attr_Data_Length; i++) {
                char c = (char)attr_mod->Attr_Data[i];
                if ((c == '\n') || (c == '\r')) {
                    if (s_nus_len > 0U) {
                        s_nus_buf[s_nus_len] = '\0';
                        BLE_SmileWatch_ProcessNusLine(s_nus_buf);
                        s_nus_len = 0U;
                    }
                } else if (s_nus_len < (sizeof(s_nus_buf) - 1U)) {
                    s_nus_buf[s_nus_len++] = c;
                }
            }
            return SVCCTL_EvtAckFlowEnable;
        }
        return SVCCTL_EvtNotAck;
    }

    /* 2. Remote Phone GATT Client responses (CTS + ANCS) */
    if (s_cli_state == CLI_IDLE) return SVCCTL_EvtNotAck;

    switch (blecore_evt->ecode) {
        case ACI_ATT_FIND_BY_TYPE_VALUE_RESP_VSEVT_CODE: {
            aci_att_find_by_type_value_resp_event_rp0 *r =
                (aci_att_find_by_type_value_resp_event_rp0 *)blecore_evt->data;
            if (r->Num_of_Handle_Pair > 0U) {
                if (s_cli_state == CLI_DISC_CTS_SVC) {
                    s_cts_s = r->Attribute_Group_Handle_Pair[0].Found_Attribute_Handle;
                    s_cts_e = r->Attribute_Group_Handle_Pair[0].Group_End_Handle;
                } else if (s_cli_state == CLI_DISC_ANCS_SVC) {
                    s_ancs_s = r->Attribute_Group_Handle_Pair[0].Found_Attribute_Handle;
                    s_ancs_e = r->Attribute_Group_Handle_Pair[0].Group_End_Handle;
                }
            }
            return SVCCTL_EvtAckFlowEnable;
        }

        case ACI_ATT_READ_BY_TYPE_RESP_VSEVT_CODE: {
            aci_att_read_by_type_resp_event_rp0 *r =
                (aci_att_read_by_type_resp_event_rp0 *)blecore_evt->data;
            uint8_t plen = r->Handle_Value_Pair_Length;
            if (plen >= 7U) {
                for (uint16_t off = 0U; (off + plen) <= r->Data_Length; off += plen) {
                    const uint8_t *p = &r->Handle_Value_Pair_Data[off];
                    uint16_t val_h = (uint16_t)p[3] | ((uint16_t)p[4] << 8U);
                    if (s_cli_state == CLI_DISC_CTS_CHAR) {
                        s_cts_val = val_h;
                    } else if ((s_cli_state == CLI_DISC_ANCS_CHARS) && (plen >= 21U)) {
                        if (memcmp(&p[5], k_ancs_ns_uuid, 16U) == 0) s_ancs_ns = val_h;
                        else if (memcmp(&p[5], k_ancs_cp_uuid, 16U) == 0) s_ancs_cp = val_h;
                        else if (memcmp(&p[5], k_ancs_ds_uuid, 16U) == 0) s_ancs_ds = val_h;
                    }
                }
            }
            return SVCCTL_EvtAckFlowEnable;
        }

        case ACI_ATT_READ_RESP_VSEVT_CODE: {
            aci_att_read_resp_event_rp0 *r = (aci_att_read_resp_event_rp0 *)blecore_evt->data;
            if ((s_cli_state == CLI_READ_CTS) && (r->Event_Data_Length >= 7U)) {
                const uint8_t *d = r->Attribute_Value;
                BLE_SmileWatch_OnCtsTimeUpdate(d[4], d[5], d[6], d[3], d[2], 2);
            }
            return SVCCTL_EvtAckFlowEnable;
        }

        case ACI_GATT_PROC_COMPLETE_VSEVT_CODE: {
            if (s_cli_state == CLI_DISC_CTS_SVC) {
                s_cli_state = (s_cts_s != 0U) ? CLI_DISC_CTS_CHAR : CLI_DISC_ANCS_SVC;
            } else if (s_cli_state == CLI_DISC_CTS_CHAR) {
                s_cli_state = (s_cts_val != 0U) ? CLI_READ_CTS : CLI_DISC_ANCS_SVC;
            } else if (s_cli_state == CLI_READ_CTS) {
                s_cli_state = CLI_DISC_ANCS_SVC;
            } else if (s_cli_state == CLI_DISC_ANCS_SVC) {
                s_cli_state = (s_ancs_s != 0U) ? CLI_DISC_ANCS_CHARS : CLI_READY;
            } else if (s_cli_state == CLI_DISC_ANCS_CHARS) {
                s_cli_state = (s_ancs_ns != 0U) ? CLI_SUB_ANCS_DS : CLI_READY;
            } else if (s_cli_state == CLI_SUB_ANCS_DS) {
                s_cli_state = CLI_SUB_ANCS_NS;
            } else if (s_cli_state == CLI_SUB_ANCS_NS) {
                s_cli_state = CLI_READY;
            }
            BLE_SmileWatch_ClientStep();
            return SVCCTL_EvtAckFlowEnable;
        }

        case ACI_GATT_NOTIFICATION_VSEVT_CODE: {
            aci_gatt_notification_event_rp0 *n = (aci_gatt_notification_event_rp0 *)blecore_evt->data;
            if ((n->Attribute_Handle == s_ancs_ns) && (n->Attribute_Value_Length >= 8U)) {
                /* EventID == 0 (Added) -> GetNotificationAttributes (Title + Message) */
                if ((n->Attribute_Value[0] == 0x00U) && (s_ancs_cp != 0U)) {
                    uint8_t req[10] = {
                        0x00U,
                        n->Attribute_Value[4], n->Attribute_Value[5],
                        n->Attribute_Value[6], n->Attribute_Value[7],
                        0x01U, 16U, 0x00U, /* Title max 16 */
                        0x03U, 40U         /* Message max 40 (note: 11 bytes total if len_hi included) */
                    };
                    uint8_t req11[11];
                    memcpy(req11, req, 10U);
                    req11[10] = 0x00U;
                    (void)aci_gatt_write_char_value(s_conn_handle, s_ancs_cp, 11U, req11);
                }
            } else if (n->Attribute_Handle == s_ancs_ds) {
                BLE_SmileWatch_ParseAncsData(n->Attribute_Value, n->Attribute_Value_Length);
            }
            return SVCCTL_EvtAckFlowEnable;
        }

        default:
            break;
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

    /* 6. Nordic UART Service (NUS) for Android Gadgetbridge (Time, Notifs, Weather, Music) */
    const Service_UUID_t nus_uuid = {
        .Service_UUID_128 = {0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,0x93,0xF3,0xA3,0xB5,0x01,0x00,0x40,0x6E}
    };
    const Char_UUID_t nus_rx_uuid = {
        .Char_UUID_128 = {0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,0x93,0xF3,0xA3,0xB5,0x02,0x00,0x40,0x6E}
    };
    const Char_UUID_t nus_tx_uuid = {
        .Char_UUID_128 = {0x9E,0xCA,0xDC,0x24,0x0E,0xE5,0xA9,0xE0,0x93,0xF3,0xA3,0xB5,0x03,0x00,0x40,0x6E}
    };
    if (aci_gatt_add_service(UUID_TYPE_128, &nus_uuid, PRIMARY_SERVICE, 8U, &s_nus_svc) == BLE_STATUS_SUCCESS) {
        (void)aci_gatt_add_char(s_nus_svc, UUID_TYPE_128, &nus_rx_uuid, 20U,
                                CHAR_PROP_WRITE | CHAR_PROP_WRITE_WITHOUT_RESP,
                                ATTR_PERMISSION_NONE, GATT_NOTIFY_ATTRIBUTE_WRITE,
                                10U, 1U, &s_nus_rx_char);
        (void)aci_gatt_add_char(s_nus_svc, UUID_TYPE_128, &nus_tx_uuid, 20U,
                                CHAR_PROP_NOTIFY,
                                ATTR_PERMISSION_NONE, GATT_DONT_NOTIFY_EVENTS,
                                10U, 1U, &s_nus_tx_char);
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

void BLE_SmileWatch_OnConnChanged(bool connected, uint16_t conn_handle)
{
    s_conn_handle = connected ? conn_handle : 0xFFFFU;
    s_conn_ms = HAL_GetTick();
    s_cli_state = connected ? CLI_WAIT_START : CLI_IDLE;
    BLE_SmileWatch_SetConnected(connected);
}

void BLE_SmileWatch_OnPaired(void)
{
    if (s_ble_connected && (s_conn_handle != 0xFFFFU)) {
        s_cli_state = CLI_DISC_CTS_SVC;
        BLE_SmileWatch_ClientStep();
    }
}

void BLE_SmileWatch_SendHidMedia(uint8_t key_mask)
{
    if (!s_ble_ready || !s_ble_connected || (s_hid_svc == 0U) || (s_hid_report_char == 0U)) return;
    uint8_t zero = 0x00U;
    (void)aci_gatt_update_char_value(s_hid_svc, s_hid_report_char, 0U, 1U, &key_mask);
    (void)aci_gatt_update_char_value(s_hid_svc, s_hid_report_char, 0U, 1U, &zero);
}

void BLE_SmileWatch_SendNus(const char *json_line)
{
    if (!s_ble_ready || !s_ble_connected || (s_nus_svc == 0U) || (s_nus_tx_char == 0U) || (json_line == NULL)) return;
    uint16_t total = (uint16_t)strlen(json_line);
    for (uint16_t off = 0U; off < total; off += 20U) {
        uint8_t chunk = (uint8_t)(((total - off) > 20U) ? 20U : (total - off));
        (void)aci_gatt_update_char_value(s_nus_svc, s_nus_tx_char, 0U, chunk, (const uint8_t *)&json_line[off]);
    }
}

void BLE_SmileWatch_Poll(uint32_t now_ms)
{
    if (!s_ble_ready) return;
    if ((s_cli_state == CLI_WAIT_START) && ((now_ms - s_conn_ms) >= 1500UL)) {
        s_cli_state = CLI_DISC_CTS_SVC;
        BLE_SmileWatch_ClientStep();
    }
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
