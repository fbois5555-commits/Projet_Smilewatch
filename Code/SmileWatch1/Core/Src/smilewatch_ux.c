/**
  ******************************************************************************
  * @file           : smilewatch_ux.c
  * @brief          : SmileWatch V2 Ergonomic 6-Hub UI & 2-Button Chronograph UX
  *                   Full-width 88x48 OLED, 3-4 lines max, inverted 3-line menus
  ******************************************************************************
  */

#include "smilewatch_ui.h"
#include "ble_smilewatch.h"
#include "sensors_driver.h"
#include "flash_storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint8_t k_ppg_wave[22] = {
    4, 4, 5, 3, 2, 8, 15, 16, 11, 6, 4, 6, 8, 7, 5, 4, 4, 4, 4, 4, 4, 4
};

static const uint8_t k_hr_24h_history[44] = {
    54, 52, 51, 50, 49, 48, 50, 52, 56, 62, 74, 82, 88, 95, 86, 78,
    72, 70, 75, 84, 92, 118, 126, 110, 96, 85, 80, 76, 74, 78, 85, 92,
    88, 82, 76, 72, 68, 65, 62, 58, 56, 55, 54, 52
};

static const uint16_t k_week_steps[7] = {
    7850, 10420, 6200, 9350, 11800, 8400, 6420
};

static const uint8_t k_garmin_heart_10x9[18] = {
    0x38, 0x00, 0x7C, 0x00, 0xFE, 0x00, 0xFF, 0x00, 0xFF, 0x00,
    0x7E, 0x00, 0x3C, 0x00, 0x18, 0x00, 0x00, 0x00
};

static const uint8_t k_garmin_shoe_12x9[18] = {
    0x03, 0x00, 0x07, 0x80, 0x0F, 0xC0, 0x1F, 0xE0, 0x3F, 0xF0,
    0x7F, 0xF0, 0xFF, 0xF0, 0x7F, 0xE0, 0x00, 0x00
};

static const uint8_t k_nav_arrows_16x16[5][32] = {
    {0x01,0x80,0x03,0xC0,0x07,0xE0,0x0F,0xF0,0x1F,0xF8,0x3F,0xFC,0x03,0xC0,0x03,0xC0,
     0x03,0xC0,0x03,0xC0,0x03,0xC0,0x03,0xC0,0x03,0xC0,0x03,0xC0,0x03,0xC0,0x00,0x00},
    {0x00,0x00,0x00,0x60,0x00,0x70,0x00,0x78,0x1F,0xFC,0x3F,0xFE,0x3F,0xFC,0x3C,0x78,
     0x3C,0x70,0x3C,0x60,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x00,0x00},
    {0x00,0x00,0x06,0x00,0x0E,0x00,0x1E,0x00,0x3F,0xF8,0x7F,0xFC,0x3F,0xFC,0x1E,0x3C,
     0x0E,0x3C,0x06,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x3C,0x00,0x00},
    {0x01,0x80,0x03,0xC0,0x07,0xE0,0x01,0x80,0x0F,0xF0,0x1F,0xF8,0x38,0x1C,0x30,0x0C,
     0x30,0x0C,0x30,0x0C,0x38,0x1C,0x1F,0xF8,0x0F,0xF0,0x01,0x80,0x01,0x80,0x00,0x00},
    {0x00,0x00,0x3C,0xCC,0x3C,0xCC,0x33,0x33,0x33,0x33,0x3C,0xCC,0x3C,0xCC,0x33,0x33,
     0x33,0x33,0x30,0x00,0x30,0x00,0x30,0x00,0x30,0x00,0x30,0x00,0x78,0x00,0x00,0x00}
};

static const char * const k_sport_names[SW_SPORT_COUNT] = {
    "MUSCU", "COURSE", "NAGE 25M", "VELO", "HIIT",
    "RANDO", "TENNIS", "BOXE", "RAMEUR", "YOGA",
    "CORDE", "GRIMPE", "MARCHE", "TRAIL", "GAINAGE",
    "PADEL", "GOLF", "SKI", "COLLECTIF"
};

static const char * const k_sante_menu[7] = {
    "CARDIO", "OXYGENE", "TEMPERAT.", "BODY BAT.", "SOMMEIL", "RESPIRER", "<- RETOUR"
};

static const char * const k_sport_hub_menu[7] = {
    "SPORTS", "TRIATHLON", "BILAN PAS", "HISTO 7J", "PISTE 400", "SEANCES", "<- RETOUR"
};

static const char * const k_temps_menu[5] = {
    "CHRONO", "MINUTEUR", "POMODORO", "ALARMES", "<- RETOUR"
};

static const char * const k_outils_menu[8] = {
    "MESSAGES", "TORCHE", "MUSIQUE", "PHOTO BLE", "METEO/RDV", "GPS", "FUSEAU 2", "<- RETOUR"
};

static const char * const k_reglages_menu[14] = {
    "MODE NUIT", "LUM. AUTO", "PAUSE AIG", "POIGNET", "REGARD",
    "REV. DOUX", "SEDENTAR.", "CHUTE SOS", "SPORT AUT", "CINEMA",
    "CALIB 12H", "CAPTEURS", "MISE A JR", "<- RETOUR"
};

static void UX_SyncLegacyScreen(SW_SystemState_t *st)
{
    static const SW_ScreenId_t k_hub_map[6] = {
        SW_SCREEN_HOME, SW_SCREEN_HEART, SW_SCREEN_SPORT,
        SW_SCREEN_CHRONO, SW_SCREEN_NOTIF, SW_SCREEN_CONFIG
    };
    st->current_screen = k_hub_map[st->nav_hub % 6U];
    if ((st->nav_hub == 1U) && (st->nav_depth == 2U) && (st->nav_menu_idx == 5U)) {
        /* Enable 5s/5s coherence breathing timer tick in LoopTask */
        st->current_screen = SW_SCREEN_SPORT;
        st->sub_view = 1U;
        st->sport_type = 9U;
    }
}

void SmileWatch_JumpToHub(uint8_t hub, uint8_t depth, uint8_t menu_idx)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    if (st == NULL) return;
    st->nav_hub = (uint8_t)(hub % 6U);
    st->nav_depth = depth;
    st->nav_menu_idx = menu_idx;
    st->nav_sub_idx = 0U;
    UX_SyncLegacyScreen(st);
}

/* ============================================================================
 * REUSABLE HEADERS & 3-LINE INVERTED SCROLLABLE MENU (MAX 4 LINES TOTAL)
 * ==========================================================================*/
void SmileWatch_DrawHeader(const char *title, uint8_t sub_idx)
{
    (void)sub_idx;
    OLED_DrawStr(2, 2, title, 1, 1);
    OLED_DrawLine(2, 10, 85, 10, 1);
}

static void UX_DrawCarouselHeader(const char *title, uint8_t hub_idx)
{
    OLED_DrawStr(2, 2, title, 1, 1);
    for (uint8_t i = 0U; i < 6U; i++) {
        int16_t dx = (int16_t)(54 + i * 5);
        if (i == hub_idx) {
            OLED_FillRect(dx, 3, 4, 4, 1);
        } else {
            OLED_DrawPixel((int16_t)(dx + 1), 5, 1);
        }
    }
    OLED_DrawLine(2, 10, 85, 10, 1);
}

static void UX_DrawHeaderRight(const char *title, const char *right_txt)
{
    OLED_DrawStr(2, 2, title, 1, 1);
    if (right_txt != NULL) {
        int16_t rx = (int16_t)(86 - (int16_t)strlen(right_txt) * 6);
        if (rx < 44) rx = 44;
        OLED_DrawStr(rx, 2, right_txt, 1, 1);
    }
    OLED_DrawLine(2, 10, 85, 10, 1);
}

static void UX_DrawMenu3(const char *title,
                         const char * const *items,
                         const char * const *vals,
                         uint8_t count,
                         uint8_t sel)
{
    char idx_buf[10];
    if (count == 0U) return;
    sel = (uint8_t)(sel % count);
    uint8_t prev = (uint8_t)((sel + count - 1U) % count);
    uint8_t next = (uint8_t)((sel + 1U) % count);

    (void)snprintf(idx_buf, sizeof(idx_buf), "%u/%u", (unsigned)(sel + 1U), (unsigned)count);
    UX_DrawHeaderRight(title, idx_buf);

    /* Line 1 (prev): y = 13 */
    OLED_DrawStr(4, 13, items[prev], 1, 1);
    if ((vals != NULL) && (vals[prev] != NULL)) {
        int16_t vx = (int16_t)(80 - (int16_t)strlen(vals[prev]) * 6);
        OLED_DrawStr(vx, 13, vals[prev], 1, 1);
    }

    /* Line 2 (selected): inverted white rounded bar y = 22..33, black text y = 25 */
    OLED_FillRoundRect(1, 22, 81, 12, 2, 1);
    OLED_DrawStr(4, 25, items[sel], 1, 0);
    if ((vals != NULL) && (vals[sel] != NULL)) {
        int16_t vx = (int16_t)(80 - (int16_t)strlen(vals[sel]) * 6);
        OLED_DrawStr(vx, 25, vals[sel], 1, 0);
    }

    /* Line 3 (next): y = 37 */
    OLED_DrawStr(4, 37, items[next], 1, 1);
    if ((vals != NULL) && (vals[next] != NULL)) {
        int16_t vx = (int16_t)(80 - (int16_t)strlen(vals[next]) * 6);
        OLED_DrawStr(vx, 37, vals[next], 1, 1);
    }

    /* Right scrollbar x = 85 */
    OLED_DrawLine(85, 13, 85, 44, 1);
    int16_t th = (int16_t)(32 / count);
    if (th < 4) th = 4;
    int16_t ty = (count > 1U) ? (int16_t)(13 + (sel * (32 - th)) / (count - 1U)) : 13;
    OLED_FillRect(84, ty, 3, th, 1);
}

/* ============================================================================
 * HUB 0: ACCUEIL (Mixte 3 lignes : Date+Bat / Heure HH:MM / Pas + Jauge)
 * ==========================================================================*/
static void UX_RenderHome(const SW_SystemState_t *st)
{
    char buf[24];
    if (st->survival_mode) {
        UX_DrawHeaderRight("SURVIE", "BAT!");
        (void)snprintf(buf, sizeof(buf), "%u%%", st->battery_pct);
        OLED_DrawStr(22, 16, buf, 2, 1);
        OLED_DrawStr(8, 37, "AIGUILLES OK", 1, 1);
        return;
    }

    if (st->nav_depth == 0U) {
        /* Line 1 (y=2): Date + BLE + Battery mini gauge */
        (void)snprintf(buf, sizeof(buf), "%s %02u", st->weekday_str, st->day);
        OLED_DrawStr(2, 2, buf, 1, 1);
        if (st->ble_connected) {
            OLED_DrawIcon(42, 1, OLED_ICON_BLE, 1);
        }
        (void)snprintf(buf, sizeof(buf), "%u%%", st->battery_pct);
        int16_t bx = (int16_t)(75 - (int16_t)strlen(buf) * 6);
        OLED_DrawStr(bx, 2, buf, 1, 1);
        OLED_DrawRect(77, 3, 8, 5, 1);
        OLED_FillRect(85, 4, 2, 3, 1);
        OLED_FillRect(78, 4, (int16_t)((st->battery_pct * 6U) / 100U), 3, 1);

        /* Line 2 (y=15, scale=2): Digital clock HH:MM */
        (void)snprintf(buf, sizeof(buf), "%02u:%02u", st->hours, st->minutes);
        OLED_DrawStr(14, 15, buf, 2, 1);

        /* Line 3 (y=35): Steps + unread bell + thin bottom goal bar */
        OLED_DrawBitmap(3, 35, k_garmin_shoe_12x9, 12, 9, 1);
        (void)snprintf(buf, sizeof(buf), "%lu PAS", (unsigned long)st->steps_count);
        OLED_DrawStr(18, 36, buf, 1, 1);
        if (st->notif_unread > 0U) {
            OLED_DrawIcon(77, 35, OLED_ICON_BELL, 1);
        }
        OLED_DrawLine(4, 46, 83, 46, 1);
        uint32_t pct = (st->steps_goal > 0U) ? ((st->steps_count * 80UL) / st->steps_goal) : 0UL;
        if (pct > 80UL) pct = 80UL;
        if (pct > 0UL) {
            OLED_FillRect(4, 45, (int16_t)pct, 2, 1);
        }
        return;
    }

    /* Depth 1: Daily Summary (3 cards cycled by S1, max 3-4 lines) */
    uint8_t card = (uint8_t)(st->nav_sub_idx % 3U);
    if (card == 0U) {
        UX_DrawHeaderRight("RESUME", "1/3");
        (void)snprintf(buf, sizeof(buf), "%s %02u/%02u", st->weekday_str, st->day, st->month);
        OLED_DrawStr(4, 15, buf, 1, 1);
        int16_t tz_m = (int16_t)st->hours * 60 + (int16_t)st->minutes + (int16_t)st->tz2_offset_half_h * 30;
        while (tz_m < 0) tz_m += 1440;
        tz_m %= 1440;
        (void)snprintf(buf, sizeof(buf), "TZ2 %02d:%02d", (int)(tz_m / 60), (int)(tz_m % 60));
        OLED_DrawStr(4, 26, buf, 1, 1);
        (void)snprintf(buf, sizeof(buf), "BAT %u%%  %uJ", st->battery_pct,
                       (unsigned)(st->autonomy_days > 0U ? st->autonomy_days : 14U));
        OLED_DrawStr(4, 37, buf, 1, 1);
    } else if (card == 1U) {
        const char *rec = (st->coach_rec_code == 0U) ? "RECUP Z2" :
                          (st->coach_rec_code == 1U) ? "ENDUR Z3" :
                          (st->coach_rec_code == 2U) ? "SEUIL Z4" :
                          (st->coach_rec_code == 3U) ? "HIIT" : "REPOS";
        UX_DrawHeaderRight("FORME", "2/3");
        (void)snprintf(buf, sizeof(buf), "RHR %u  HRV %u", st->rhr_base_bpm, st->hrv_rmssd_ms);
        OLED_DrawStr(4, 15, buf, 1, 1);
        (void)snprintf(buf, sizeof(buf), "COACH: %s", rec);
        OLED_DrawStr(4, 26, buf, 1, 1);
        OLED_DrawStr(4, 37, st->pre_illness_alert ? "ALERTE TEMP!" : "SANTE: OK", 1, 1);
    } else {
        UX_DrawHeaderRight("CHARGE", "3/3");
        (void)snprintf(buf, sizeof(buf), "VO2MAX: %u", st->vo2_max);
        OLED_DrawStr(4, 15, buf, 1, 1);
        (void)snprintf(buf, sizeof(buf), "RECUP : %uH", st->recovery_hours);
        OLED_DrawStr(4, 26, buf, 1, 1);
        (void)snprintf(buf, sizeof(buf), "SEANCES: %u", st->sport_sessions_done);
        OLED_DrawStr(4, 37, buf, 1, 1);
    }
}

/* ============================================================================
 * HUB 1: SANTE (Cardio, SpO2, Temp, Body Battery, Sommeil, Respiration)
 * ==========================================================================*/
static void UX_RenderSante(const SW_SystemState_t *st)
{
    char buf[24];
    if (st->nav_depth == 0U) {
        UX_DrawCarouselHeader("SANTE", 1U);
        OLED_DrawBitmap(5, 18, k_garmin_heart_10x9, 10, 9, 1);
        (void)snprintf(buf, sizeof(buf), "%u", st->heart_bpm);
        OLED_DrawStr(20, 16, buf, 2, 1);
        OLED_DrawStr(58, 22, "BPM", 1, 1);
        (void)snprintf(buf, sizeof(buf), "O2:%u%%  %d.%dC",
                       st->spo2_pct, st->temp_deci_c / 10, abs(st->temp_deci_c % 10));
        OLED_DrawStr(4, 37, buf, 1, 1);
        return;
    }

    if (st->nav_depth == 1U) {
        UX_DrawMenu3("SANTE", k_sante_menu, NULL, 7U, st->nav_menu_idx);
        return;
    }

    switch (st->nav_menu_idx) {
        case 0U: { /* Cardio (3 sub-cards on S1: Live PPG, Min/Max, 24h Graph) */
            uint8_t sub = (uint8_t)(st->nav_sub_idx % 3U);
            if (sub == 0U) {
                UX_DrawHeaderRight("CARDIO", st->hr_measuring ? "ON" : "OFF");
                OLED_DrawBitmap(5, 17, k_garmin_heart_10x9, 10, 9, 1);
                (void)snprintf(buf, sizeof(buf), "%u", st->heart_bpm);
                OLED_DrawStr(20, 14, buf, 2, 1);
                OLED_DrawStr(58, 20, "BPM", 1, 1);
                int16_t py = 40;
                for (int16_t x = 8; x <= 79; x++) {
                    uint8_t idx = (uint8_t)((x + st->ppg_phase) % 22U);
                    int16_t y = (int16_t)(44 - (k_ppg_wave[idx] * 9) / 16);
                    if (x > 8) OLED_DrawLine((int16_t)(x - 1), py, x, y, 1);
                    py = y;
                }
            } else if (sub == 1U) {
                uint8_t z = (st->heart_bpm < 100U) ? 1U : (st->heart_bpm < 120U) ? 2U :
                            (st->heart_bpm < 140U) ? 3U : (st->heart_bpm < 160U) ? 4U : 5U;
                UX_DrawHeaderRight("ZONES FC", "2/3");
                (void)snprintf(buf, sizeof(buf), "MIN %u MAX %u", st->hr_min, st->hr_max);
                OLED_DrawStr(4, 17, buf, 1, 1);
                (void)snprintf(buf, sizeof(buf), "ZONE ACTU: Z%u", z);
                OLED_DrawStr(4, 33, buf, 1, 1);
            } else {
                UX_DrawHeaderRight("FC 24H", "3/3");
                int16_t py = 34;
                for (int16_t i = 0; i < 44; i++) {
                    int16_t h = (((int16_t)k_hr_24h_history[i] - 40) * 20) / 100;
                    if (h < 1) h = 1;
                    if (h > 20) h = 20;
                    int16_t y = (int16_t)(34 - h);
                    int16_t x = (int16_t)(8 + (i * 70) / 43);
                    int16_t px = (int16_t)(8 + ((i - 1) * 70) / 43);
                    if (i > 0) OLED_DrawLine(px, py, x, y, 1);
                    py = y;
                }
                OLED_DrawStr(8, 38, "0H   12H  24H", 1, 1);
            }
            break;
        }
        case 1U: /* SpO2 */
            UX_DrawHeaderRight("OXYGENE", st->hr_measuring ? "ON" : "OFF");
            (void)snprintf(buf, sizeof(buf), "%u%%", st->spo2_pct);
            OLED_DrawStr(20, 16, buf, 2, 1);
            OLED_DrawStr(8, 37, (st->spo2_pct >= 95U) ? "TAUX NORMAL" : "TAUX BAS", 1, 1);
            break;

        case 2U: { /* Temperature */
            int16_t dt = (int16_t)(st->temp_deci_c - st->temp_base_deci_c);
            UX_DrawHeaderRight("TEMP PEAU", st->hw_temp_ok ? "OK" : "SIM");
            (void)snprintf(buf, sizeof(buf), "%d.%dC", st->temp_deci_c / 10, abs(st->temp_deci_c % 10));
            OLED_DrawStr(12, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), "BASE %s%d.%dC", (dt >= 0) ? "+" : "-",
                           abs(dt) / 10, abs(dt) % 10);
            OLED_DrawStr(8, 37, buf, 1, 1);
            break;
        }
        case 3U: /* Body Battery & Stress */
            UX_DrawHeaderRight("ENERGIE", "HRV");
            (void)snprintf(buf, sizeof(buf), "%u%%", st->body_battery);
            OLED_DrawStr(20, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), "STRESS: %u/100", st->stress_score);
            OLED_DrawStr(4, 37, buf, 1, 1);
            break;

        case 4U: /* Sommeil & Sieste */
            UX_DrawHeaderRight("SOMMEIL", (st->nap_rem_sec > 0U) ? "SIESTE" : "NUIT");
            if (st->nap_rem_sec > 0U) {
                (void)snprintf(buf, sizeof(buf), "%02u:%02u", st->nap_rem_sec / 60U, st->nap_rem_sec % 60U);
                OLED_DrawStr(14, 16, buf, 2, 1);
                OLED_DrawStr(6, 37, "SIESTE EN CRS", 1, 1);
            } else {
                (void)snprintf(buf, sizeof(buf), "%uH%02u", st->sleep_min / 60U, st->sleep_min % 60U);
                OLED_DrawStr(14, 16, buf, 2, 1);
                (void)snprintf(buf, sizeof(buf), "SC %u  S1:20M", st->sleep_score);
                OLED_DrawStr(4, 37, buf, 1, 1);
            }
            break;

        case 5U: { /* Respiration / Coherence 5s/5s (5 min) */
            if (st->breath_rem_sec > 0U) {
                bool inh = (st->breath_phase_sec < 5U);
                uint8_t ph = (uint8_t)(st->breath_phase_sec % 5U);
                int16_t bw = inh ? (int16_t)(14 + ph * 15) : (int16_t)(74 - ph * 15);
                char rbuf[8];
                (void)snprintf(rbuf, sizeof(rbuf), "%02u:%02u",
                               st->breath_rem_sec / 60U, st->breath_rem_sec % 60U);
                UX_DrawHeaderRight("RESPIRER", rbuf);
                OLED_DrawStr(18, 16, inh ? "INSPIRER" : "EXPIRER ", 1, 1);
                OLED_DrawRoundRect(6, 26, 76, 6, 2, 1);
                OLED_FillRoundRect(7, 27, bw, 4, 1, 1);
                (void)snprintf(buf, sizeof(buf), "%uB  S1:STOP", st->heart_bpm);
                OLED_DrawStr(4, 37, buf, 1, 1);
            } else {
                UX_DrawHeaderRight("RESPIRER", "5 MIN");
                OLED_DrawStr(8, 17, "COHERENCE", 1, 1);
                OLED_DrawStr(16, 27, "5S / 5S", 1, 1);
                OLED_DrawStr(4, 37, "S1:LANCER 5M", 1, 1);
            }
            break;
        }
        default:
            break;
    }
}

/* ============================================================================
 * HUB 2: ACTIVITE & SPORT (19 Sports triables Studio, Triathlon, Pas, Piste)
 * ==========================================================================*/
static void UX_RenderSportHub(const SW_SystemState_t *st)
{
    char buf[24];
    uint32_t dist_hm = (st->steps_count * (uint32_t)st->stride_cm) / 10000UL;
    uint32_t kcal = st->steps_count / 22UL;

    if (st->nav_depth == 0U) {
        UX_DrawCarouselHeader("SPORT", 2U);
        if (st->sport_active || st->tri_active) {
            uint16_t sec = st->tri_active ? st->tri_total_sec : st->sport_sec;
            (void)snprintf(buf, sizeof(buf), "%02u:%02u", (sec / 60U) % 100U, sec % 60U);
            OLED_DrawStr(14, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), "%s %uB", k_sport_names[st->sport_type % SW_SPORT_COUNT], st->heart_bpm);
            buf[14] = '\0';
            OLED_DrawStr(4, 37, buf, 1, 1);
        } else {
            (void)snprintf(buf, sizeof(buf), "%lu", (unsigned long)st->steps_count);
            OLED_DrawStr(4, 15, buf, 2, 1);
            OLED_DrawStr(66, 21, "PAS", 1, 1);
            (void)snprintf(buf, sizeof(buf), "%lu.%luKM %luKC",
                           (unsigned long)(dist_hm / 10UL), (unsigned long)(dist_hm % 10UL), (unsigned long)kcal);
            OLED_DrawStr(4, 37, buf, 1, 1);
        }
        return;
    }

    if (st->nav_depth == 1U) {
        UX_DrawMenu3("ACTIVITE", k_sport_hub_menu, NULL, 7U, st->nav_menu_idx);
        return;
    }

    switch (st->nav_menu_idx) {
        case 0U: { /* 19 Sports Picker (nav_sub_idx == 0) or Active Workout (nav_sub_idx == 1) */
            if ((st->nav_sub_idx == 0U) && !st->sport_active && !st->hrr_active) {
                const char *sp_items[SW_SPORT_COUNT + 1U];
                for (uint8_t i = 0U; i < SW_SPORT_COUNT; i++) {
                    sp_items[i] = k_sport_names[st->sport_order[i] % SW_SPORT_COUNT];
                }
                sp_items[SW_SPORT_COUNT] = "<- RETOUR";
                UX_DrawMenu3("SPORTS", sp_items, NULL, SW_SPORT_COUNT + 1U, st->nav_sport_sel);
            } else if (st->hrr_active) {
                UX_DrawHeaderRight("RECUP FC", "60S");
                (void)snprintf(buf, sizeof(buf), "%02uS", st->hrr_sec_left);
                OLED_DrawStr(22, 16, buf, 2, 1);
                (void)snprintf(buf, sizeof(buf), "FC:%u (-%u)", st->heart_bpm,
                               (st->hrr_start_bpm > st->heart_bpm) ? (st->hrr_start_bpm - st->heart_bpm) : 0U);
                OLED_DrawStr(8, 37, buf, 1, 1);
            } else {
                uint8_t sp = (uint8_t)(st->sport_type % SW_SPORT_COUNT);
                UX_DrawHeaderRight(k_sport_names[sp], st->sport_active ? "ACT" : "PAU");
                if (sp == 4U) { /* HIIT Tabata */
                    (void)snprintf(buf, sizeof(buf), "%02uS", st->tabata_sec_left);
                    OLED_DrawStr(22, 16, buf, 2, 1);
                    (void)snprintf(buf, sizeof(buf), "%s %u/8 %uB",
                                   st->tabata_work ? "EFFORT" : "REPOS", st->tabata_round, st->heart_bpm);
                    OLED_DrawStr(4, 37, buf, 1, 1);
                } else {
                    (void)snprintf(buf, sizeof(buf), "%02u:%02u", (st->sport_sec / 60U) % 100U, st->sport_sec % 60U);
                    OLED_DrawStr(14, 16, buf, 2, 1);
                    if (sp == 0U) {
                        (void)snprintf(buf, sizeof(buf), "S%u %uREPS %uB", st->gym_sets, st->gym_reps, st->heart_bpm);
                    } else if (sp == 2U) {
                        (void)snprintf(buf, sizeof(buf), "%uL (%uM) %uB", st->swim_laps, (unsigned)(st->swim_laps * 25U), st->heart_bpm);
                    } else {
                        (void)snprintf(buf, sizeof(buf), "%u BPM  Z%u", st->heart_bpm, st->current_hr_zone);
                    }
                    OLED_DrawStr(4, 37, buf, 1, 1);
                }
            }
            break;
        }
        case 1U: { /* Triathlon */
            const char *stg = (st->tri_stage == 0U) ? "NAGE" : (st->tri_stage == 1U) ? "T1" :
                              (st->tri_stage == 2U) ? "VELO" : (st->tri_stage == 3U) ? "T2" : "COURSE";
            UX_DrawHeaderRight("TRIATHLON", stg);
            (void)snprintf(buf, sizeof(buf), "%02u:%02u", (st->tri_total_sec / 60U) % 100U, st->tri_total_sec % 60U);
            OLED_DrawStr(14, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), "%uBPM S1:ETP+", st->heart_bpm);
            OLED_DrawStr(4, 37, buf, 1, 1);
            break;
        }
        case 2U: /* Bilan Pas */
            UX_DrawHeaderRight("BILAN PAS", "JOUR");
            (void)snprintf(buf, sizeof(buf), "%lu.%luKM %luKC",
                           (unsigned long)(dist_hm / 10UL), (unsigned long)(dist_hm % 10UL), (unsigned long)kcal);
            OLED_DrawStr(4, 16, buf, 1, 1);
            (void)snprintf(buf, sizeof(buf), "ACTIF: %lu MIN", (unsigned long)(st->steps_count / 110UL));
            OLED_DrawStr(4, 27, buf, 1, 1);
            OLED_DrawStr(4, 38, "S1: RESET PAS", 1, 1);
            break;

        case 3U: /* Histo 7 Jours */
            UX_DrawHeaderRight("7 JOURS", "PAS");
            for (uint8_t d = 0U; d < 7U; d++) {
                uint32_t v = (d == 6U) ? st->steps_count : (uint32_t)k_week_steps[d];
                int16_t bh = (int16_t)((v * 20UL) / 12000UL);
                if (bh < 2) bh = 2;
                if (bh > 20) bh = 20;
                OLED_FillRect((int16_t)(8 + d * 11), (int16_t)(34 - bh), 7, bh, 1);
            }
            (void)snprintf(buf, sizeof(buf), "AUJ: %lu", (unsigned long)st->steps_count);
            OLED_DrawStr(10, 38, buf, 1, 1);
            break;

        case 4U: { /* Calibrage Piste 400m / 1000m */
            uint16_t dm = (st->nav_sub_idx == 0U) ? 400U : 1000U;
            UX_DrawHeaderRight("PISTE", st->track_calib_active ? "ACT" : "PRET");
            (void)snprintf(buf, sizeof(buf), "%uM", st->track_calib_active ? st->track_calib_dist_m : dm);
            OLED_DrawStr(18, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), "FOULEE: %uCM", st->stride_cm);
            OLED_DrawStr(6, 37, buf, 1, 1);
            break;
        }
        case 5U: { /* Historique Seances */
            if (st->history_count == 0U) {
                UX_DrawHeaderRight("SEANCES", "0/0");
                OLED_DrawStr(16, 22, "AUCUNE", 1, 1);
            } else {
                uint8_t hi = (uint8_t)(st->history_view_idx % st->history_count);
                const SW_WorkoutRecord_t *w = &st->workout_history[hi];
                (void)snprintf(buf, sizeof(buf), "%u/%u", (unsigned)(hi + 1U), (unsigned)st->history_count);
                UX_DrawHeaderRight("SEANCES", buf);
                OLED_DrawStr(4, 15, k_sport_names[w->sport_type % SW_SPORT_COUNT], 1, 1);
                (void)snprintf(buf, sizeof(buf), "DUREE %uM%02uS", w->duration_sec / 60U, w->duration_sec % 60U);
                OLED_DrawStr(4, 26, buf, 1, 1);
                (void)snprintf(buf, sizeof(buf), "%uBPM  %uKC", w->avg_bpm, w->kcal);
                OLED_DrawStr(4, 37, buf, 1, 1);
            }
            break;
        }
        default:
            break;
    }
}

/* ============================================================================
 * HUB 3: TEMPS (Chronometre, Minuteur, Pomodoro 25/5, Alarmes x3)
 * ==========================================================================*/
static void UX_RenderTemps(const SW_SystemState_t *st)
{
    char buf[24];
    uint32_t cs = st->chrono_tenths / 10UL;

    if (st->nav_depth == 0U) {
        UX_DrawCarouselHeader("TEMPS", 3U);
        (void)snprintf(buf, sizeof(buf), "%02lu:%02lu", (unsigned long)((cs / 60UL) % 100UL), (unsigned long)(cs % 60UL));
        OLED_DrawStr(14, 16, buf, 2, 1);
        if (st->chrono_running) {
            OLED_DrawStr(6, 37, "CHRONO ACTIF", 1, 1);
        } else {
            (void)snprintf(buf, sizeof(buf), "ALRM %02u:%02u %s",
                           st->alarms[0].hour, st->alarms[0].min, st->alarms[0].enabled ? "ON" : "OF");
            OLED_DrawStr(4, 37, buf, 1, 1);
        }
        return;
    }

    if (st->nav_depth == 1U) {
        UX_DrawMenu3("TEMPS", k_temps_menu, NULL, 5U, st->nav_menu_idx);
        return;
    }

    switch (st->nav_menu_idx) {
        case 0U: { /* Chronometre */
            uint32_t ls = st->chrono_lap_tenths / 10UL;
            UX_DrawHeaderRight("CHRONO", st->chrono_running ? "RUN" : "STOP");
            (void)snprintf(buf, sizeof(buf), "%02lu:%02lu", (unsigned long)((cs / 60UL) % 100UL), (unsigned long)(cs % 60UL));
            OLED_DrawStr(6, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), ".%lu", (unsigned long)(st->chrono_tenths % 10UL));
            OLED_DrawStr(68, 22, buf, 1, 1);
            (void)snprintf(buf, sizeof(buf), "TOUR %02lu:%02lu.%lu",
                           (unsigned long)((ls / 60UL) % 100UL), (unsigned long)(ls % 60UL),
                           (unsigned long)(st->chrono_lap_tenths % 10UL));
            OLED_DrawStr(4, 37, buf, 1, 1);
            break;
        }
        case 1U: /* Minuteur */
            UX_DrawHeaderRight("MINUTEUR", st->timer_running ? "RUN" : "PRET");
            (void)snprintf(buf, sizeof(buf), "%02u:%02u", st->timer_rem_sec / 60U, st->timer_rem_sec % 60U);
            OLED_DrawStr(14, 16, buf, 2, 1);
            OLED_DrawStr(4, 37, st->timer_running ? "S1: PAUSE" : "S1:GO S2:DUR", 1, 1);
            break;

        case 2U: /* Pomodoro */
            UX_DrawHeaderRight("POMODORO", st->pomo_work ? "25M" : "5M");
            (void)snprintf(buf, sizeof(buf), "%02u:%02u", st->pomo_sec_left / 60U, st->pomo_sec_left % 60U);
            OLED_DrawStr(14, 16, buf, 2, 1);
            OLED_DrawStr(4, 37, st->pomo_active ? "S1: PAUSE" : "S1:GO S2:RST", 1, 1);
            break;

        case 3U: { /* Alarmes x3 */
            uint8_t ai = (uint8_t)(st->alarm_sel_idx % SW_ALARMS_MAX);
            const SW_AlarmItem_t *al = &st->alarms[ai];
            static const char * const k_al_kind[3] = {"REVEIL", "RAPPEL", "MEDOC"};
            (void)snprintf(buf, sizeof(buf), "%u/3", (unsigned)(ai + 1U));
            UX_DrawHeaderRight("ALARME", buf);
            (void)snprintf(buf, sizeof(buf), "%02u:%02u", al->hour, al->min);
            OLED_DrawStr(6, 16, buf, 2, 1);
            OLED_DrawStr(68, 20, al->enabled ? "ON" : "OFF", 1, 1);
            (void)snprintf(buf, sizeof(buf), "%s S1L:+15", k_al_kind[al->kind % 3U]);
            OLED_DrawStr(4, 37, buf, 1, 1);
            break;
        }
        default:
            break;
    }
}

/* ============================================================================
 * HUB 4: NOTIFS & OUTILS (Messages, Torche, Musique, Photo, Meteo, GPS, TZ2)
 * ==========================================================================*/
static void UX_RenderOutils(const SW_SystemState_t *st)
{
    char buf[24];
    if (st->nav_depth == 0U) {
        UX_DrawCarouselHeader("OUTILS", 4U);
        (void)snprintf(buf, sizeof(buf), "%u MSG", st->notif_unread);
        OLED_DrawStr(14, 16, buf, 2, 1);
        if (st->notif_unread > 0U) {
            char t[15];
            strncpy(t, st->notif_title, 14U);
            t[14] = '\0';
            OLED_DrawStr(4, 37, t, 1, 1);
        } else {
            OLED_DrawStr(4, 37, "TORCHE / MEDIA", 1, 1);
        }
        return;
    }

    if (st->nav_depth == 1U) {
        UX_DrawMenu3("OUTILS", k_outils_menu, NULL, 8U, st->nav_menu_idx);
        return;
    }

    switch (st->nav_menu_idx) {
        case 0U: /* Messages */
            UX_DrawHeaderRight("MESSAGES", (st->notif_unread > 0U) ? "1" : "0");
            if (st->notif_unread == 0U) {
                OLED_DrawStr(12, 23, "AUCUN MSG", 1, 1);
            } else {
                char l0[15], l1[15], l2[15];
                strncpy(l0, st->notif_title, 14U); l0[14] = '\0';
                strncpy(l1, st->notif_body, 14U);  l1[14] = '\0';
                OLED_DrawStr(2, 14, l0, 1, 1);
                OLED_DrawStr(2, 25, l1, 1, 1);
                if (strlen(st->notif_body) > 14U) {
                    strncpy(l2, &st->notif_body[14], 14U); l2[14] = '\0';
                    OLED_DrawStr(2, 37, l2, 1, 1);
                }
            }
            break;

        case 2U: { /* Musique BLE HID */
            char trk[15];
            UX_DrawHeaderRight("MUSIQUE", "BLE");
            strncpy(trk, st->media_track, 14U); trk[14] = '\0';
            OLED_DrawStr(4, 17, trk, 1, 1);
            OLED_DrawStr(14, 34, st->media_playing ? "> LECTURE" : "PAUSE", 1, 1);
            break;
        }
        case 3U: /* Photo BLE HID */
            UX_DrawHeaderRight("CAMERA", "BLE");
            OLED_DrawStr(8, 17, "S1: DECLENCH.", 1, 1);
            (void)snprintf(buf, sizeof(buf), "PRISES: %u", st->hid_shots);
            OLED_DrawStr(14, 34, buf, 1, 1);
            break;

        case 4U: /* Meteo & Agenda */
            UX_DrawHeaderRight("METEO", "RDV");
            (void)snprintf(buf, sizeof(buf), "%dC PLUIE %u%%", (int)st->weather_temp_c, st->weather_rain_pct);
            OLED_DrawStr(4, 17, buf, 1, 1);
            (void)snprintf(buf, sizeof(buf), "%s %.8s", st->calendar_time, st->calendar_title);
            OLED_DrawStr(4, 34, buf, 1, 1);
            break;

        case 5U: { /* Guidage GPS */
            char st_name[15];
            uint8_t nd = (uint8_t)(st->nav_dir % 5U);
            UX_DrawHeaderRight("GPS", st->nav_active ? "ACT" : "OFF");
            OLED_DrawBitmap(4, 15, k_nav_arrows_16x16[nd], 16, 16, 1);
            (void)snprintf(buf, sizeof(buf), "%uM", st->nav_dist_m);
            OLED_DrawStr(24, 16, buf, 2, 1);
            strncpy(st_name, st->nav_street, 14U); st_name[14] = '\0';
            OLED_DrawStr(4, 37, st_name, 1, 1);
            break;
        }
        case 6U: { /* Double Fuseau TZ2 */
            int16_t tz_m = (int16_t)st->hours * 60 + (int16_t)st->minutes + (int16_t)st->tz2_offset_half_h * 30;
            while (tz_m < 0) tz_m += 1440;
            tz_m %= 1440;
            UX_DrawHeaderRight("FUSEAU 2", "UTC");
            (void)snprintf(buf, sizeof(buf), "%02d:%02d", (int)(tz_m / 60), (int)(tz_m % 60));
            OLED_DrawStr(14, 16, buf, 2, 1);
            (void)snprintf(buf, sizeof(buf), "DECAL %+dH", (int)(st->tz2_offset_half_h / 2));
            OLED_DrawStr(12, 37, buf, 1, 1);
            break;
        }
        default:
            break;
    }
}

/* ============================================================================
 * HUB 5: REGLAGES (Liste complete en francais + Calibrage + Diag + OTA)
 * ==========================================================================*/
static void UX_RenderReglages(const SW_SystemState_t *st)
{
    char buf[24];
    if (st->nav_depth == 0U) {
        UX_DrawCarouselHeader("REGLAGES", 5U);
        OLED_DrawStr(10, 16, "CONFIG", 2, 1);
        (void)snprintf(buf, sizeof(buf), "NUIT:%s LUM:%s",
                       st->night_mode_enabled ? "ON" : "OF",
                       st->auto_brightness_enabled ? "ON" : "OF");
        OLED_DrawStr(4, 37, buf, 1, 1);
        return;
    }

    if (st->nav_depth == 1U) {
        const char *vals[14] = {
            st->night_mode_enabled ? "ON" : "OF",
            st->auto_brightness_enabled ? "ON" : "OF",
            st->pill_hand_pause_enabled ? "ON" : "OF",
            st->wrist_nav_enabled ? "ON" : "OF",
            st->look_to_wake_enabled ? "ON" : "OF",
            st->smart_wake_enabled ? "ON" : "OF",
            st->sedentary_alert_enabled ? "ON" : "OF",
            st->fall_sos_enabled ? "ON" : "OF",
            st->auto_sport_enabled ? "ON" : "OF",
            st->cinema_mode_enabled ? "ON" : "OF",
            ">", ">", ">", NULL
        };
        UX_DrawMenu3("REGLAGES", k_reglages_menu, vals, 14U, st->nav_menu_idx);
        return;
    }

    switch (st->nav_menu_idx) {
        case 10U: /* Calibrage Miyota 12h00 */
            UX_DrawHeaderRight("AIGUILLES", "12H");
            OLED_DrawStr(4, 16, "S1:+5M  S2:+1M", 1, 1);
            OLED_DrawStr(4, 27, "S1 LONG: 12H00", 1, 1);
            OLED_DrawStr(4, 38, "S2 LONG: SORTIR", 1, 1);
            break;

        case 11U: /* Diagnostic Capteurs (2 cartes propres de 3 lignes) */
            if ((st->nav_sub_idx & 1U) == 0U) {
                UX_DrawHeaderRight("CAPTEURS", "1/2");
                (void)snprintf(buf, sizeof(buf), "IMU:%s ALS:%s",
                               st->hw_imu_ok ? "OK" : "--", st->hw_als_ok ? "OK" : "--");
                OLED_DrawStr(4, 17, buf, 1, 1);
                (void)snprintf(buf, sizeof(buf), "DRV:%s FLS:%s",
                               st->hw_drv_ok ? "OK" : "--", st->hw_flash_ok ? "OK" : "--");
                OLED_DrawStr(4, 34, buf, 1, 1);
            } else {
                UX_DrawHeaderRight("CAPTEURS", "2/2");
                (void)snprintf(buf, sizeof(buf), "TMP:%s HR :%s",
                               st->hw_temp_ok ? "OK" : "--", st->hw_hr_ok ? "OK" : "--");
                OLED_DrawStr(4, 17, buf, 1, 1);
                (void)snprintf(buf, sizeof(buf), "%uMV  %uLUX", st->battery_mv, st->ambient_lux);
                OLED_DrawStr(4, 34, buf, 1, 1);
            }
            break;

        case 12U: /* Confirmation Mode OTA */
            UX_DrawHeaderRight("MISE A JR", "BLE");
            OLED_DrawStr(6, 17, "PASSER EN OTA?", 1, 1);
            OLED_DrawStr(6, 34, "S1:OUI  S2:NON", 1, 1);
            break;

        default:
            break;
    }
}

static void UX_RenderSosOverlay(const SW_SystemState_t *st)
{
    char buf[24];
    if (st->sos_sent) {
        UX_DrawHeaderRight("! SOS !", "ENV");
        (void)snprintf(buf, sizeof(buf), "ICE:%s", st->ice_name);
        buf[14] = '\0';
        OLED_DrawStr(4, 16, buf, 1, 1);
        (void)snprintf(buf, sizeof(buf), "%s", st->ice_phone);
        buf[14] = '\0';
        OLED_DrawStr(4, 27, buf, 1, 1);
        OLED_DrawStr(8, 38, "S2: FERMER", 1, 1);
    } else {
        UX_DrawHeaderRight("! CHUTE !", "SOS");
        (void)snprintf(buf, sizeof(buf), "%02uS", st->sos_countdown_sec);
        OLED_DrawStr(26, 16, buf, 2, 1);
        OLED_DrawStr(8, 37, "S2: ANNULER", 1, 1);
    }
}

void SmileWatch_RenderCurrentScreen(void)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    I2C_HandleTypeDef *hi2c = SmileWatch_GetI2c();
    if (st == NULL) return;

    OLED_Clear();

    if (!st->display_awake) {
        OLED_Flush(hi2c);
        return;
    }

    if (st->torch_active) {
        OLED_FillRect(0, 0, 88, 48, 1);
        OLED_Flush(hi2c);
        return;
    }

    if (st->sos_active) {
        UX_RenderSosOverlay(st);
        OLED_Flush(hi2c);
        return;
    }

    switch (st->nav_hub % 6U) {
        case 0U: UX_RenderHome(st);     break;
        case 1U: UX_RenderSante(st);    break;
        case 2U: UX_RenderSportHub(st); break;
        case 3U: UX_RenderTemps(st);    break;
        case 4U: UX_RenderOutils(st);   break;
        case 5U: UX_RenderReglages(st); break;
        default: UX_RenderHome(st);     break;
    }

    OLED_Flush(hi2c);
    st->oled_lit_pixels = OLED_CountLitPixels();
}

/* ============================================================================
 * 2-BUTTON CHRONOGRAPH NAVIGATION HANDLER
 * S2 (2h Top) = Action / Validate / Start-Stop
 * S1 (4h Bot) = Scroll / Next (Short), Back / Sleep (Long)
 * ==========================================================================*/
void SmileWatch_HandleButtonEvent(SW_ButtonEvent_t evt, uint32_t now_ms)
{
    SW_SystemState_t *st = SmileWatch_GetState();
    Miyota_Handle_t  *mi = SmileWatch_GetMiyota();
    I2C_HandleTypeDef *hi2c = SmileWatch_GetI2c();
    if ((evt == SW_BTN_EVT_NONE) || (st == NULL) || (mi == NULL)) return;

    /* Ergonomic mapping: S2 (2h Top) = Scroll/Back, S1 (4h Bot) = Enter/Action */
    if (evt == SW_BTN_EVT_2H_SHORT)      evt = SW_BTN_EVT_4H_SHORT;
    else if (evt == SW_BTN_EVT_4H_SHORT) evt = SW_BTN_EVT_2H_SHORT;
    else if (evt == SW_BTN_EVT_2H_LONG)  evt = SW_BTN_EVT_4H_LONG;
    else if (evt == SW_BTN_EVT_4H_LONG)  evt = SW_BTN_EVT_2H_LONG;

    st->last_activity_ms = now_ms;

    /* 1. Torch active -> any button turns off */
    if (st->torch_active) {
        st->torch_active = false;
        OLED_SetContrast(hi2c, st->oled_contrast);
        SmileWatch_RenderCurrentScreen();
        return;
    }

    /* 2. Fall SOS overlay -> S1 cancels */
    if (st->sos_active) {
        if ((evt == SW_BTN_EVT_4H_SHORT) || (evt == SW_BTN_EVT_4H_LONG)) {
            st->sos_active = false;
            st->sos_sent = false;
            st->sos_countdown_sec = 0U;
            SmileWatch_TriggerHaptic(now_ms, 50U);
            SmileWatch_RenderCurrentScreen();
            return;
        }
    }

    /* 3. Wake sleeping OLED (zero vibration) */
    if (!st->display_awake) {
        if (st->survival_mode && (evt != SW_BTN_EVT_2H_SHORT)) return;
        st->display_awake = true;
        if (st->survival_mode) {
            SmileWatch_JumpToHub(0U, 0U, 0U);
        } else if (st->hr_measuring) {
            HAL_GPIO_WritePin(HR_5V_EN_GPIO_Port, HR_5V_EN_Pin, GPIO_PIN_SET);
        }
        SmileWatch_SyncMiyota();
        OLED_PowerOn();
        OLED_Init(hi2c);
        SmileWatch_RenderCurrentScreen();
        return;
    }

    /* ==================== DEPTH 0: 6-SCREEN ROOT CAROUSEL ==================== */
    if (st->nav_depth == 0U) {
        if (evt == SW_BTN_EVT_4H_SHORT) {
            st->nav_hub = (uint8_t)((st->nav_hub + 1U) % 6U);
            st->nav_menu_idx = 0U;
            st->nav_sub_idx = 0U;
            UX_SyncLegacyScreen(st);
        } else if (evt == SW_BTN_EVT_4H_LONG) {
            if (st->nav_hub != 0U) {
                SmileWatch_JumpToHub(0U, 0U, 0U);
            } else {
                st->display_awake = false;
                OLED_PowerOff();
                SmileWatch_SyncMiyota();
                return;
            }
        } else if (evt == SW_BTN_EVT_2H_SHORT) {
            if (st->nav_hub == 0U) {
                st->nav_depth = 1U;
                st->nav_sub_idx = 0U;
            } else if ((st->nav_hub == 2U) && st->sport_active) {
                /* Resume active workout view directly */
                st->nav_depth = 2U;
                st->nav_menu_idx = st->tri_active ? 1U : 0U;
                st->nav_sub_idx = 1U;
            } else {
                st->nav_depth = 1U;
                st->nav_menu_idx = 0U;
                st->nav_sub_idx = 0U;
            }
            UX_SyncLegacyScreen(st);
        } else if ((evt == SW_BTN_EVT_2H_LONG) && (st->nav_hub == 0U)) {
            /* Home S2 Long shortcut: Favorite Sport #1 or Chronometer */
            if (st->home_s2_long_sport != 0U) {
                st->sport_type = (uint8_t)(st->sport_order[0] % SW_SPORT_COUNT);
                st->sport_sec = 0U;
                st->sport_active = true;
                SmileWatch_JumpToHub(2U, 2U, 0U);
                st->nav_sub_idx = 1U;
                SmileWatch_TriggerHaptic(now_ms, 50U);
            } else {
                SmileWatch_JumpToHub(3U, 2U, 0U);
            }
        }
        SmileWatch_RenderCurrentScreen();
        return;
    }

    /* ==================== DEPTH 1: SCROLLABLE 3-LINE MENU ==================== */
    if (st->nav_depth == 1U) {
        if (st->nav_hub == 0U) {
            /* Home Daily Summary cards */
            if (evt == SW_BTN_EVT_4H_SHORT) {
                st->nav_sub_idx++;
                if (st->nav_sub_idx >= 3U) {
                    st->nav_depth = 0U;
                }
            } else if ((evt == SW_BTN_EVT_4H_LONG) || (evt == SW_BTN_EVT_2H_SHORT)) {
                st->nav_depth = 0U;
            }
            SmileWatch_RenderCurrentScreen();
            return;
        }

        static const uint8_t k_menu_counts[6] = {3U, 7U, 7U, 5U, 8U, 14U};
        uint8_t cnt = k_menu_counts[st->nav_hub % 6U];

        if (evt == SW_BTN_EVT_4H_SHORT) {
            st->nav_menu_idx = (uint8_t)((st->nav_menu_idx + 1U) % cnt);
        } else if (evt == SW_BTN_EVT_4H_LONG) {
            st->nav_depth = 0U;
        } else if (evt == SW_BTN_EVT_2H_SHORT) {
            if (st->nav_menu_idx == (uint8_t)(cnt - 1U)) {
                /* "<- RETOUR" item */
                st->nav_depth = 0U;
            } else if ((st->nav_hub == 4U) && (st->nav_menu_idx == 1U)) {
                /* Outils -> Lampe Torche immediate */
                SmileWatch_ToggleTorch(now_ms);
            } else if ((st->nav_hub == 5U) && (st->nav_menu_idx < 10U)) {
                /* Reglages boolean toggles in-place */
                switch (st->nav_menu_idx) {
                    case 0U: st->night_mode_enabled      = !st->night_mode_enabled; break;
                    case 1U: st->auto_brightness_enabled = !st->auto_brightness_enabled; break;
                    case 2U: st->pill_hand_pause_enabled = !st->pill_hand_pause_enabled; SmileWatch_SyncMiyota(); break;
                    case 3U: st->wrist_nav_enabled       = !st->wrist_nav_enabled; break;
                    case 4U: st->look_to_wake_enabled    = !st->look_to_wake_enabled; break;
                    case 5U: st->smart_wake_enabled      = !st->smart_wake_enabled; break;
                    case 6U: st->sedentary_alert_enabled = !st->sedentary_alert_enabled; break;
                    case 7U: st->fall_sos_enabled        = !st->fall_sos_enabled; break;
                    case 8U: st->auto_sport_enabled      = !st->auto_sport_enabled; break;
                    case 9U: SmileWatch_SetCinemaMode(!st->cinema_mode_enabled, 120U, now_ms); break;
                    default: break;
                }
                st->hw_flash_ok = FlashStorage_Save(st, mi);
            } else {
                st->nav_depth = 2U;
                st->nav_sub_idx = 0U;
                if ((st->nav_hub == 2U) && (st->nav_menu_idx == 0U)) {
                    st->nav_sport_sel = 0U;
                    st->nav_sub_idx = st->sport_active ? 1U : 0U;
                }
                UX_SyncLegacyScreen(st);
            }
        }
        SmileWatch_RenderCurrentScreen();
        return;
    }

    /* ==================== DEPTH 2: ACTIVE TOOL / DETAIL VIEW ==================== */
    /* Special case: Hub 2 -> Menu 0 (19-Sport Picker vs Active Workout) */
    if ((st->nav_hub == 2U) && (st->nav_menu_idx == 0U)) {
        if ((st->nav_sub_idx == 0U) && !st->sport_active && !st->hrr_active) {
            if (evt == SW_BTN_EVT_4H_SHORT) {
                st->nav_sport_sel = (uint8_t)((st->nav_sport_sel + 1U) % (SW_SPORT_COUNT + 1U));
            } else if (evt == SW_BTN_EVT_4H_LONG) {
                st->nav_depth = 1U;
            } else if (evt == SW_BTN_EVT_2H_SHORT) {
                if (st->nav_sport_sel == SW_SPORT_COUNT) {
                    st->nav_depth = 1U;
                } else {
                    st->sport_type = (uint8_t)(st->sport_order[st->nav_sport_sel] % SW_SPORT_COUNT);
                    st->sport_sec = 0U;
                    st->sport_active = true;
                    if (st->sport_type == 4U) {
                        st->tabata_work = true;
                        st->tabata_round = 1U;
                        st->tabata_sec_left = st->tabata_work_sec;
                    }
                    st->nav_sub_idx = 1U;
                    SmileWatch_TriggerHaptic(now_ms, 50U);
                }
            }
            SmileWatch_RenderCurrentScreen();
            return;
        }
        /* Active or Paused Workout */
        if (evt == SW_BTN_EVT_2H_SHORT) {
            st->sport_active = !st->sport_active;
            SmileWatch_TriggerHaptic(now_ms, 50U);
        } else if (evt == SW_BTN_EVT_4H_SHORT) {
            if (st->sport_type == 0U) { st->gym_sets++; }
            else if (st->sport_type == 2U) { st->swim_laps++; }
        } else if (evt == SW_BTN_EVT_4H_LONG) {
            if (st->sport_active) {
                st->sport_active = false;
                st->hrr_active = true;
                st->hrr_sec_left = 60U;
                st->hrr_start_bpm = st->heart_bpm;
                SmileWatch_SaveWorkoutSession();
                SmileWatch_TriggerHaptic(now_ms, 50U);
            } else {
                st->hrr_active = false;
                st->nav_sub_idx = 0U;
            }
        }
        SmileWatch_RenderCurrentScreen();
        return;
    }

    /* Universal S1 Long in Depth 2 = Back to Menu (Depth 1) */
    if (evt == SW_BTN_EVT_4H_LONG) {
        if ((st->nav_hub == 2U) && (st->nav_menu_idx == 1U) && st->tri_active) {
            st->tri_active = false;
            st->sport_active = false;
            SmileWatch_SaveWorkoutSession();
            SmileWatch_TriggerHaptic(now_ms, 50U);
        }
        st->nav_depth = 1U;
        UX_SyncLegacyScreen(st);
        SmileWatch_RenderCurrentScreen();
        return;
    }

    /* Tool-specific S2 (Action) & S1 Short (Sub-action) */
    switch (st->nav_hub % 6U) {
        case 1U: /* SANTE */
            if (st->nav_menu_idx == 0U) {
                if (evt == SW_BTN_EVT_4H_SHORT) { st->nav_sub_idx = (uint8_t)((st->nav_sub_idx + 1U) % 3U); }
                else if (evt == SW_BTN_EVT_2H_SHORT) {
                    st->hr_measuring = !st->hr_measuring;
                    HAL_GPIO_WritePin(HR_5V_EN_GPIO_Port, HR_5V_EN_Pin, st->hr_measuring ? GPIO_PIN_SET : GPIO_PIN_RESET);
                }
            } else if ((st->nav_menu_idx == 1U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->hr_measuring = !st->hr_measuring;
                HAL_GPIO_WritePin(HR_5V_EN_GPIO_Port, HR_5V_EN_Pin, st->hr_measuring ? GPIO_PIN_SET : GPIO_PIN_RESET);
            } else if ((st->nav_menu_idx == 2U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->temp_base_deci_c = st->temp_deci_c;
                SmileWatch_UpdatePhysioEngine(true, now_ms);
            } else if ((st->nav_menu_idx == 4U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                SmileWatch_StartNapTimer((st->nap_rem_sec > 0U) ? 0U : 20U, now_ms);
            } else if ((st->nav_menu_idx == 5U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->breath_rem_sec = (st->breath_rem_sec > 0U) ? 0U : 300U;
                st->breath_phase_sec = 0U;
                SmileWatch_TriggerHaptic(now_ms, 50U);
            }
            break;

        case 2U: /* SPORT HUB */
            if ((st->nav_menu_idx == 1U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                SmileWatch_NextTriathlonStage(now_ms);
            } else if ((st->nav_menu_idx == 2U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->steps_count = 0UL;
                st->steps_at_last_calib = 0UL;
            } else if (st->nav_menu_idx == 4U) {
                if ((evt == SW_BTN_EVT_4H_SHORT) && !st->track_calib_active) {
                    st->nav_sub_idx ^= 1U;
                } else if (evt == SW_BTN_EVT_2H_SHORT) {
                    SmileWatch_ToggleTrackCalibration((st->nav_sub_idx == 0U) ? 400U : 1000U, now_ms);
                }
            } else if ((st->nav_menu_idx == 5U) && (evt == SW_BTN_EVT_4H_SHORT) && (st->history_count > 0U)) {
                st->history_view_idx = (uint8_t)((st->history_view_idx + 1U) % st->history_count);
            }
            break;

        case 3U: /* TEMPS */
            if (st->nav_menu_idx == 0U) { /* Chronometre */
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    st->chrono_running = !st->chrono_running;
                    SmileWatch_TriggerHaptic(now_ms, 50U);
                } else if (evt == SW_BTN_EVT_4H_SHORT) {
                    if (st->chrono_running) {
                        st->chrono_lap_tenths = st->chrono_tenths;
                    } else {
                        st->chrono_tenths = 0UL;
                        st->chrono_lap_tenths = 0UL;
                    }
                }
            } else if (st->nav_menu_idx == 1U) { /* Minuteur */
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    if (st->timer_rem_sec == 0U) st->timer_rem_sec = st->timer_preset_sec;
                    st->timer_running = !st->timer_running;
                    SmileWatch_TriggerHaptic(now_ms, 50U);
                } else if ((evt == SW_BTN_EVT_4H_SHORT) && !st->timer_running) {
                    static const uint16_t k_presets[6] = {60U, 180U, 300U, 600U, 900U, 1800U};
                    st->nav_sub_idx = (uint8_t)((st->nav_sub_idx + 1U) % 6U);
                    st->timer_preset_sec = k_presets[st->nav_sub_idx];
                    st->timer_rem_sec = st->timer_preset_sec;
                }
            } else if (st->nav_menu_idx == 2U) { /* Pomodoro */
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    st->pomo_active = !st->pomo_active;
                    SmileWatch_TriggerHaptic(now_ms, 50U);
                } else if (evt == SW_BTN_EVT_4H_SHORT) {
                    st->pomo_active = false;
                    st->pomo_work = true;
                    st->pomo_sec_left = 1500U;
                }
            } else if (st->nav_menu_idx == 3U) { /* Alarmes x3 */
                uint8_t ai = (uint8_t)(st->alarm_sel_idx % SW_ALARMS_MAX);
                if (evt == SW_BTN_EVT_4H_SHORT) {
                    st->alarm_sel_idx = (uint8_t)((ai + 1U) % SW_ALARMS_MAX);
                } else if (evt == SW_BTN_EVT_2H_SHORT) {
                    st->alarms[ai].enabled = !st->alarms[ai].enabled;
                    if (ai == 0U) st->alarm_enabled = st->alarms[0].enabled;
                    st->hw_flash_ok = FlashStorage_Save(st, mi);
                } else if (evt == SW_BTN_EVT_2H_LONG) {
                    uint16_t m = (uint16_t)(st->alarms[ai].hour * 60U + st->alarms[ai].min + 15U) % 1440U;
                    st->alarms[ai].hour = (uint8_t)(m / 60U);
                    st->alarms[ai].min  = (uint8_t)(m % 60U);
                    if (ai == 0U) { st->alarm_hour = st->alarms[0].hour; st->alarm_min = st->alarms[0].min; }
                    st->hw_flash_ok = FlashStorage_Save(st, mi);
                }
            }
            break;

        case 4U: /* OUTILS */
            if ((st->nav_menu_idx == 0U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->notif_unread = 0U;
            } else if (st->nav_menu_idx == 2U) {
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    st->media_playing = !st->media_playing;
                    BLE_SmileWatch_SendHidMedia(0x01U); /* HID Play/Pause */
                    BLE_SmileWatch_SendNus(st->media_playing ? "{\"t\":\"music\",\"n\":\"play\"}\n"
                                                             : "{\"t\":\"music\",\"n\":\"pause\"}\n");
                }
            } else if ((st->nav_menu_idx == 3U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->hid_shots++;
                BLE_SmileWatch_SendHidMedia(0x08U); /* HID Vol+ -> Camera Shutter */
            } else if ((st->nav_menu_idx == 5U) && (evt == SW_BTN_EVT_2H_SHORT)) {
                st->nav_active = !st->nav_active;
            } else if (st->nav_menu_idx == 6U) {
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    st->tz2_offset_half_h = (int8_t)((st->tz2_offset_half_h >= 24) ? -24 : (st->tz2_offset_half_h + 2));
                } else if (evt == SW_BTN_EVT_4H_SHORT) {
                    st->tz2_offset_half_h = (int8_t)((st->tz2_offset_half_h <= -24) ? 24 : (st->tz2_offset_half_h - 2));
                }
            }
            break;

        case 5U: /* REGLAGES */
            if (st->nav_menu_idx == 10U) { /* Calibrage Miyota 12h00 */
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    SmileWatch_AlignMiyotaStep(300);
                } else if (evt == SW_BTN_EVT_4H_SHORT) {
                    SmileWatch_AlignMiyotaStep(60);
                } else if (evt == SW_BTN_EVT_2H_LONG) {
                    uint32_t rtc12 = ((uint32_t)(st->hours % 12U) * 3600UL) +
                                     ((uint32_t)st->minutes * 60UL) + (uint32_t)st->seconds;
                    Miyota_SetCalibrated12h00(mi, rtc12);
                    st->hw_flash_ok = FlashStorage_Save(st, mi);
                }
            } else if ((st->nav_menu_idx == 11U) && (evt == SW_BTN_EVT_4H_SHORT)) {
                st->nav_sub_idx ^= 1U;
            } else if (st->nav_menu_idx == 12U) { /* Confirmation OTA */
                if (evt == SW_BTN_EVT_2H_SHORT) {
                    SmileWatch_EnterOtaMode();
                } else if (evt == SW_BTN_EVT_4H_SHORT) {
                    st->nav_depth = 1U;
                }
            }
            break;

        default:
            break;
    }

    SmileWatch_RenderCurrentScreen();
}
