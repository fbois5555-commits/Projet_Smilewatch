/**
  ******************************************************************************
  * @file           : smilewatch_ui.c
  * @brief          : SmileWatch V2 Application State Machine & 8-Screen UI (x3 Sub-views)
  *                   88x48 1-bit PMOLED Rendering (Topwin QG-8848TSWYG02 / CH1115)
  *                   Includes Automatic 6h Hand Split-Screen Avoidance
  ******************************************************************************
  */

#include "smilewatch_ui.h"
#include "ble_smilewatch.h"
#include "sensors_driver.h"
#include "flash_storage.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define SW_OLED_TIMEOUT_MS          12000UL  /* Auto-sleep OLED after 12 s inactivity */
#define SW_BTN_LONG_MS              600UL    /* Long press threshold */
#define SW_BTN_DEBOUNCE_MS          30UL

static I2C_HandleTypeDef *s_hi2c = NULL;
static SW_SystemState_t   s_state;
static Miyota_Handle_t    s_miyota;

/* Internal button polling & task timers */
static bool     s_btn2h_prev        = false;
static bool     s_btn4h_prev        = false;
static uint32_t s_btn2h_down_ms     = 0U;
static uint32_t s_btn4h_down_ms     = 0U;
static bool     s_btn2h_long_fired  = false;
static bool     s_btn4h_long_fired  = false;
static uint32_t s_last_rtc_tick_ms  = 0U;
static uint32_t s_last_render_ms    = 0U;
static uint32_t s_last_bb_tick_ms   = 0U;
static uint32_t s_last_baseline_ms  = 0U;
static uint32_t s_last_coherence_ms = 0U;
static uint32_t s_win_steps         = 0UL;

void SmileWatch_TriggerHaptic(uint32_t now_ms, uint16_t duration_ms)
{
    HAL_GPIO_WritePin(DRV_EN_GPIO_Port, DRV_EN_Pin, GPIO_PIN_SET);
    s_state.haptic_until_ms = now_ms + (uint32_t)duration_ms;
}

void SmileWatch_EnterOtaMode(void)
{
    /* Reboot directly into BLE_Ota (STM_OTA) without cutting power */
    *(volatile uint8_t *)(SRAM1_BASE + 0UL) = 0x01U; /* CFG_REBOOT_ON_BLE_OTA_APP */
    *(volatile uint8_t *)(SRAM1_BASE + 1UL) = 0x07U; /* Sector 7 = 0x08007000 */
    *(volatile uint8_t *)(SRAM1_BASE + 2UL) = 64U;   /* 256 KB app slot */
    OLED_PowerOff();
    NVIC_SystemReset();
}

static void SmileWatch_UpdateSplit6h(void)
{
    /* Full-width 88x48 layout permanently enabled (split_6h removed per UX spec) */
    s_state.split_6h = false;
    s_state.split_6h_force = false;
}

static void SmileWatch_UpdateAdaptiveSport(void)
{
    uint32_t hr_max_est = (s_state.hr_max > 185U) ? (uint32_t)s_state.hr_max : 185UL;
    uint32_t rhr        = (s_state.rhr_base_bpm >= 42U) ? (uint32_t)s_state.rhr_base_bpm : 56UL;

    /* Uth VO2max estimate: 15.3 * (HRmax / RHR) */
    uint32_t vo2 = (153UL * hr_max_est) / (10UL * rhr);
    if (vo2 < 32UL) vo2 = 32UL;
    if (vo2 > 72UL) vo2 = 72UL;
    s_state.vo2_max = (uint8_t)vo2;

    /* Karvonen Heart Rate Reserve TRIMP & Recovery time */
    int32_t hrr_num = ((int32_t)s_state.heart_bpm - (int32_t)rhr) * 100L;
    int32_t hrr_den = (int32_t)(hr_max_est - rhr);
    if (hrr_den < 40L) hrr_den = 40L;
    int32_t hrr_pct = hrr_num / hrr_den;
    if (hrr_pct < 10L) hrr_pct = 10L;
    if (hrr_pct > 100L) hrr_pct = 100L;

    uint32_t dur_min = (s_state.sport_sec >= 60U) ? ((uint32_t)s_state.sport_sec / 60UL) : 1UL;
    uint32_t trimp   = (dur_min * (uint32_t)hrr_pct * (10UL + ((uint32_t)hrr_pct / 12UL))) / 600UL;
    uint32_t rec     = 4UL + (trimp / 2UL) +
                       ((100UL - (uint32_t)s_state.body_battery) / 6UL) +
                       ((s_state.readiness_state == 2U) ? 8UL : 0UL);
    if (rec < 4UL) rec = 4UL;
    if (rec > 72UL) rec = 72UL;
    s_state.recovery_hours = (uint8_t)rec;
}

void SmileWatch_UpdatePhysioEngine(bool imu_still, uint32_t now_ms)
{
    /* 1. Auto-learned personal baselines (EMA) every >= 60s during calm stillness */
    if ((now_ms != 0UL) && ((now_ms - s_last_baseline_ms) >= 60000UL) &&
        imu_still && !s_state.sport_active) {
        s_last_baseline_ms = now_ms;
        if ((s_state.heart_bpm >= 40U) && (s_state.heart_bpm <= 85U)) {
            uint32_t rhr_ema = ((uint32_t)s_state.rhr_base_bpm * 7UL + (uint32_t)s_state.heart_bpm + 4UL) / 8UL;
            if (rhr_ema < 42UL) rhr_ema = 42UL;
            if (rhr_ema > 80UL) rhr_ema = 80UL;
            s_state.rhr_base_bpm = (uint8_t)rhr_ema;
        }
        if ((s_state.hrv_rmssd_ms >= 15U) && (s_state.hrv_rmssd_ms <= 130U) &&
            (s_state.heart_bpm <= (uint8_t)(s_state.rhr_base_bpm + 12U))) {
            uint32_t hrv_ema = ((uint32_t)s_state.hrv_base_ms * 7UL + (uint32_t)s_state.hrv_rmssd_ms + 4UL) / 8UL;
            if (hrv_ema < 20UL) hrv_ema = 20UL;
            if (hrv_ema > 120UL) hrv_ema = 120UL;
            s_state.hrv_base_ms = (uint16_t)hrv_ema;
        }
        if ((s_state.temp_deci_c >= 355) && (s_state.temp_deci_c <= 374)) {
            int32_t t_ema = ((int32_t)s_state.temp_base_deci_c * 15L + (int32_t)s_state.temp_deci_c + 8L) / 16L;
            s_state.temp_base_deci_c = (int16_t)t_ema;
        }
    }

    /* 2. Real Stress Score (5..98) from HRV drop, HR elevation above RHR, and Temp drift */
    uint32_t hrv_base = (s_state.hrv_base_ms >= 15U) ? (uint32_t)s_state.hrv_base_ms : 15UL;
    uint32_t hrv_drop = (hrv_base > (uint32_t)s_state.hrv_rmssd_ms)
                        ? (((hrv_base - (uint32_t)s_state.hrv_rmssd_ms) * 100UL) / hrv_base)
                        : 0UL;
    uint32_t hr_elev  = (s_state.heart_bpm > s_state.rhr_base_bpm)
                        ? ((uint32_t)(s_state.heart_bpm - s_state.rhr_base_bpm) * 2UL)
                        : 0UL;
    int32_t  t_diff   = (int32_t)s_state.temp_deci_c - (int32_t)s_state.temp_base_deci_c;
    uint32_t temp_pen = (t_diff > 4L) ? ((uint32_t)(t_diff - 4L) * 4UL) : 0UL;

    uint32_t stress = 10UL + ((hrv_drop * 65UL) / 100UL) + ((hr_elev * 55UL) / 100UL) + temp_pen;
    if (stress < 5UL) stress = 5UL;
    if (stress > 98UL) stress = 98UL;
    s_state.stress_score = (uint8_t)stress;

    /* 3. Combined Anomaly & Readiness State: 0=FORME, 1=MODERE, 2=REPOS! */
    uint8_t flags = 0U;
    if (!s_state.sport_active && (s_state.heart_bpm >= (uint8_t)(s_state.rhr_base_bpm + 18U))) flags++;
    if (((uint32_t)s_state.hrv_rmssd_ms * 100UL) < (hrv_base * 75UL)) flags++;
    if (t_diff >= 5L) flags++;

    if ((flags >= 2U) || (s_state.temp_deci_c >= 378)) {
        s_state.readiness_state = 2U;
    } else if ((flags == 1U) || (s_state.body_battery < 40U)) {
        s_state.readiness_state = 1U;
    } else {
        s_state.readiness_state = 0U;
    }

    /* 4. Sleep Stage Classification: 0=EVEIL, 1=LEGER, 2=PROFOND, 3=REM */
    if (!imu_still || s_state.sport_active || (s_state.heart_bpm > (uint8_t)(s_state.rhr_base_bpm + 16U))) {
        s_state.sleep_stage = 0U;
    } else if ((s_state.heart_bpm <= (uint8_t)(s_state.rhr_base_bpm + 2U)) &&
               ((uint32_t)s_state.hrv_rmssd_ms >= ((hrv_base * 105UL) / 100UL))) {
        s_state.sleep_stage = 2U;
    } else if ((s_state.heart_bpm >= (uint8_t)(s_state.rhr_base_bpm + 5U)) &&
               ((uint32_t)s_state.hrv_rmssd_ms <= ((hrv_base * 90UL) / 100UL))) {
        s_state.sleep_stage = 3U;
    } else {
        s_state.sleep_stage = 1U;
    }

    /* 5. Dynamic Body Battery (5..100, rate-limited every 10 s) */
    if ((now_ms != 0UL) && ((now_ms - s_last_bb_tick_ms) >= 10000UL)) {
        s_last_bb_tick_ms = now_ms;
        int16_t bb = (int16_t)s_state.body_battery;
        if (s_state.sport_active && (s_state.heart_bpm > 115U)) {
            bb -= (s_state.heart_bpm > 155U) ? 2 : 1;
        } else if (s_state.stress_score >= 55U) {
            bb -= 1;
        } else if (imu_still && (s_state.stress_score <= 28U)) {
            bb += (s_state.sleep_stage == 2U) ? 2 : 1;
        }
        if (bb < 5) bb = 5;
        if (bb > 100) bb = 100;
        s_state.body_battery = (uint8_t)bb;
    }

    SmileWatch_UpdateAdaptiveSport();
}

void SmileWatch_ApplyBleCalibration(uint16_t phone_gps_dist_m,
                                    uint32_t phone_steps,
                                    uint32_t watch_steps_window,
                                    uint32_t now_ms)
{
    (void)now_ms;
    if (watch_steps_window == 0UL) {
        watch_steps_window = (s_state.steps_count > s_state.steps_at_last_calib)
                             ? (s_state.steps_count - s_state.steps_at_last_calib)
                             : s_state.steps_count;
    }

    if ((phone_gps_dist_m >= 100U) && (watch_steps_window >= 100UL)) {
        uint32_t meas_stride = ((uint32_t)phone_gps_dist_m * 100UL) / watch_steps_window;
        if (meas_stride < 55UL) meas_stride = 55UL;
        if (meas_stride > 115UL) meas_stride = 115UL;
        s_state.stride_cm = (uint8_t)(((uint32_t)s_state.stride_cm * 60UL + meas_stride * 40UL + 50UL) / 100UL);
        s_state.last_ble_gps_dist_m = phone_gps_dist_m;
    }

    if ((phone_steps >= 100UL) && (watch_steps_window >= 100UL)) {
        int32_t err_pct = (((int32_t)watch_steps_window - (int32_t)phone_steps) * 100L) / (int32_t)phone_steps;
        if (err_pct < -50L) err_pct = -50L;
        if (err_pct > 50L) err_pct = 50L;
        s_state.calib_error_pct = (int8_t)err_pct;

        if (err_pct > 5L) {
            int32_t adj = err_pct * 3L;
            if (adj < 15L) adj = 15L;
            if (adj > 60L) adj = 60L;
            uint16_t next_th = (uint16_t)(s_state.mlc_thresh_mg + (uint16_t)adj);
            s_state.mlc_thresh_mg = (next_th > 1850U) ? 1850U : next_th;
        } else if (err_pct < -5L) {
            int32_t adj = (-err_pct) * 3L;
            if (adj < 15L) adj = 15L;
            if (adj > 60L) adj = 60L;
            uint16_t next_th = (s_state.mlc_thresh_mg > (uint16_t)adj) ? (uint16_t)(s_state.mlc_thresh_mg - (uint16_t)adj) : 980U;
            s_state.mlc_thresh_mg = (next_th < 980U) ? 980U : next_th;
        }

        int32_t abs_err = (err_pct < 0L) ? -err_pct : err_pct;
        int32_t t_conf = 99L - abs_err;
        if (t_conf < 60L) t_conf = 60L;
        if (t_conf > 99L) t_conf = 99L;
        s_state.mlc_confidence_pct = (uint8_t)(((uint32_t)s_state.mlc_confidence_pct * 4UL + (uint32_t)t_conf * 6UL + 5UL) / 10UL);
    }

    s_state.steps_at_last_calib = s_state.steps_count;
    Sensors_SetImuThreshold(s_hi2c, s_state.mlc_thresh_mg);
    SmileWatch_UpdateAdaptiveSport();
    s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
}

void SmileWatch_AutoDetectSport(uint16_t imu_energy_mg,
                                uint16_t imu_gyro_dps,
                                uint16_t spm,
                                uint32_t now_ms)
{
    (void)now_ms;
    uint8_t cls = 0U; /* 0=REPOS, 1=MARCHE, 2=COURSE, 3=MUSCU, 4=VELO, 5=NAGE */

    if ((imu_energy_mg < 160U) && (spm < 40U)) {
        cls = 0U;
    } else if ((imu_energy_mg < 260U) && (imu_gyro_dps < 60U) &&
               (s_state.heart_bpm >= 112U) && (spm < 50U)) {
        cls = 4U; /* VELO */
    } else if ((imu_gyro_dps >= 135U) && (imu_energy_mg >= 300U) && (spm < 75U)) {
        cls = 5U; /* NAGE */
    } else if ((imu_gyro_dps >= 85U) && (imu_energy_mg >= 240U) && (spm < 70U)) {
        cls = 3U; /* MUSCU */
    } else if ((imu_energy_mg >= 420U) || (spm >= 135U)) {
        cls = 2U; /* COURSE */
    } else if ((spm >= 50U) || (imu_energy_mg >= 160U)) {
        cls = 1U; /* MARCHE */
    }

    s_state.detected_activity = cls;
    if (!s_state.auto_sport_enabled) {
        return;
    }

    if (cls == 2U) {
        s_state.sport_type   = 1U; /* COURSE */
        s_state.sport_active = true;
    } else if (cls == 3U) {
        s_state.sport_type   = 0U; /* MUSCU */
        s_state.sport_active = true;
    } else if (cls == 4U) {
        s_state.sport_type   = 3U; /* VELO */
        s_state.sport_active = true;
    } else if (cls == 5U) {
        s_state.sport_type   = 2U; /* NAGE25M */
        s_state.sport_active = true;
    }
}

static bool SmileWatch_IsNightQuiet(void)
{
    return s_state.night_mode_enabled;
}

void SmileWatch_StartTriathlon(uint32_t now_ms)
{
    s_state.tri_active    = true;
    s_state.tri_stage     = 0U; /* NAGE */
    s_state.tri_total_sec = 0U;
    s_state.sport_type    = 2U; /* NAGE25M */
    s_state.sport_active  = true;
    s_state.sport_sec     = 0U;
    s_state.current_screen = SW_SCREEN_SPORT;
    s_state.sub_view       = 1U;
    s_state.display_awake  = true;
    s_state.last_activity_ms = now_ms;
    Sensors_PlayHaptic(s_hi2c, 14U);
    SmileWatch_TriggerHaptic(now_ms, 120U);
}

void SmileWatch_NextTriathlonStage(uint32_t now_ms)
{
    if (!s_state.tri_active) {
        SmileWatch_StartTriathlon(now_ms);
        return;
    }
    if (s_state.tri_stage < 4U) {
        s_state.tri_stage++;
        if (s_state.tri_stage == 2U) s_state.sport_type = 3U;      /* VELO */
        else if (s_state.tri_stage == 4U) s_state.sport_type = 1U; /* COURSE */
        Sensors_PlayHaptic(s_hi2c, 16U);
        SmileWatch_TriggerHaptic(now_ms, 90U);
    } else {
        s_state.tri_active   = false;
        s_state.sport_active = false;
        s_state.sport_sec    = s_state.tri_total_sec;
        SmileWatch_SaveWorkoutSession();
    }
}

void SmileWatch_TriggerSedentaryAlert(uint32_t now_ms)
{
    if (!s_state.sedentary_alert_enabled || SmileWatch_IsNightQuiet() || s_state.survival_mode) {
        return;
    }
    s_state.sedentary_alert_active = true;
    s_state.sedentary_min          = 0U;
    s_state.last_activity_ms       = now_ms;
    if (!s_state.display_awake) {
        s_state.display_awake = true;
        OLED_PowerOn();
        OLED_Init(s_hi2c);
    }
    Sensors_PlayHaptic(s_hi2c, 1U);
    SmileWatch_TriggerHaptic(now_ms, 20U);
}

void SmileWatch_ToggleTrackCalibration(uint16_t dist_m, uint32_t now_ms)
{
    (void)now_ms;
    if (!s_state.track_calib_active) {
        s_state.track_calib_active      = true;
        s_state.track_calib_dist_m      = (dist_m >= 100U) ? dist_m : 400U;
        s_state.track_calib_start_steps = s_state.steps_count;
    } else {
        s_state.track_calib_active = false;
        uint32_t delta = (s_state.steps_count > s_state.track_calib_start_steps)
                         ? (s_state.steps_count - s_state.track_calib_start_steps)
                         : 0UL;
        if (delta >= 50UL) {
            uint32_t meas = ((uint32_t)s_state.track_calib_dist_m * 100UL) / delta;
            if (meas < 55UL) meas = 55UL;
            if (meas > 115UL) meas = 115UL;
            s_state.stride_cm = (uint8_t)(((uint32_t)s_state.stride_cm * 60UL + meas * 40UL + 50UL) / 100UL);
            s_state.calib_error_pct = 0;
            if (s_state.mlc_confidence_pct <= 97U) {
                s_state.mlc_confidence_pct = (uint8_t)(s_state.mlc_confidence_pct + 2U);
            }
            s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
        }
    }
}

void SmileWatch_CheckImuHrCoherence(uint16_t recent_steps_per_min, uint32_t now_ms)
{
    (void)now_ms;
    if ((recent_steps_per_min >= 70U) && !s_state.sport_active &&
        (s_state.heart_bpm <= (uint8_t)(s_state.rhr_base_bpm + 10U))) {
        uint16_t next_th = (uint16_t)(s_state.mlc_thresh_mg + 25U);
        s_state.mlc_thresh_mg = (next_th > 1850U) ? 1850U : next_th;
        if (s_state.imu_fp_rejects < 255U) {
            s_state.imu_fp_rejects++;
        }
        Sensors_SetImuThreshold(s_hi2c, s_state.mlc_thresh_mg);
        s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
    }
}

void SmileWatch_SubmitSportFeedback(int8_t rep_delta, int8_t corrected_sport, uint32_t now_ms)
{
    (void)now_ms;
    if ((rep_delta == 0) && (corrected_sport < 0)) {
        if (s_state.mlc_confidence_pct <= 96U) {
            s_state.mlc_confidence_pct = (uint8_t)(s_state.mlc_confidence_pct + 3U);
        } else {
            s_state.mlc_confidence_pct = 99U;
        }
        s_state.calib_error_pct = 0;
    } else {
        if (rep_delta < 0) {
            uint16_t next_th = (uint16_t)(s_state.mlc_thresh_mg + 30U);
            s_state.mlc_thresh_mg = (next_th > 1850U) ? 1850U : next_th;
            if ((s_state.sport_type == 0U) && (s_state.gym_reps > (uint8_t)(-rep_delta))) {
                s_state.gym_reps = (uint8_t)(s_state.gym_reps - (uint8_t)(-rep_delta));
            }
            s_state.calib_error_pct = 10;
            if (s_state.mlc_confidence_pct > 67U) s_state.mlc_confidence_pct = (uint8_t)(s_state.mlc_confidence_pct - 2U);
        } else if (rep_delta > 0) {
            uint16_t next_th = (s_state.mlc_thresh_mg > 30U) ? (uint16_t)(s_state.mlc_thresh_mg - 30U) : 980U;
            s_state.mlc_thresh_mg = (next_th < 980U) ? 980U : next_th;
            if (s_state.sport_type == 0U) {
                s_state.gym_reps = (uint8_t)(s_state.gym_reps + (uint8_t)rep_delta);
            }
            s_state.calib_error_pct = -10;
            if (s_state.mlc_confidence_pct > 67U) s_state.mlc_confidence_pct = (uint8_t)(s_state.mlc_confidence_pct - 2U);
        }
        if ((corrected_sport >= 0) && (corrected_sport < (int8_t)SW_SPORT_COUNT)) {
            s_state.sport_type = (uint8_t)corrected_sport;
            if (s_state.history_count > 0U) {
                uint8_t latest = (uint8_t)((s_state.history_head + SW_HISTORY_MAX - 1U) % SW_HISTORY_MAX);
                s_state.workout_history[latest].sport_type = s_state.sport_type;
            }
            if (s_state.mlc_trees_used < 8U) {
                s_state.mlc_trees_used++;
            }
        }
    }

    Sensors_SetImuThreshold(s_hi2c, s_state.mlc_thresh_mg);
    SmileWatch_UpdateAdaptiveSport();
    s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
}

void SmileWatch_UpdatePowerEstimate(uint32_t now_ms)
{
    (void)now_ms;
    s_state.oled_lit_pixels = OLED_CountLitPixels();

    if (s_state.survival_mode || (s_state.power_profile == 0U)) {
        s_state.current_inst_ua = 16UL;
        s_state.current_avg_ua  = 16U;
        uint32_t days = (s_state.battery_pct == 0U) ? 0UL :
                        ((2520000UL * (uint32_t)s_state.battery_pct) / (100UL * 155UL * 24UL));
        if ((s_state.battery_pct > 0U) && (days < 1UL)) days = 1UL;
        s_state.autonomy_days = (uint16_t)days;
        return;
    }

    uint32_t base_ua = 46UL; /* Miyota 7uA + STM32 Stop2 3.5uA + LDOs/TMP/ALS 35.5uA */
    uint32_t ai_ua   = 15UL + 13UL + 3UL +
                       (s_state.wrist_nav_enabled ? 12UL : 0UL) +
                       (s_state.sport_active ? 480UL : 0UL);
    uint32_t ble_avg_ua  = s_state.ble_connected ? ((s_state.power_profile == 1U) ? 20UL : 35UL) : 0UL;
    uint32_t ble_inst_ua = ble_avg_ua + (s_state.ota_active ? 4500UL : 0UL);

    uint32_t contrast_pct = (s_state.ambient_lux < 15U) ? 45UL :
                            (s_state.ambient_lux < 200U) ? 75UL : 100UL;
    uint32_t oled_lit     = s_state.display_awake ? (uint32_t)s_state.oled_lit_pixels : 800UL;
    uint32_t oled_ref_ua  = 600UL + (11400UL * oled_lit * contrast_pct) / (4224UL * 100UL);
    uint32_t oled_inst_ua = s_state.display_awake ? oled_ref_ua : 0UL;
    uint32_t oled_min_day = (s_state.power_profile == 1U) ? 2UL :
                            (s_state.power_profile == 3U) ? 45UL : 10UL;
    uint32_t oled_avg_ua  = (oled_ref_ua * oled_min_day) / 1440UL;

    uint32_t hr_inst_ua = (s_state.hr_measuring &&
                           (s_state.sport_active || (s_state.current_screen == SW_SCREEN_HEART)))
                          ? 15000UL : 0UL;
    uint32_t hr_avg_ua  = !s_state.hr_measuring ? 0UL :
                          (s_state.power_profile == 1U) ? 125UL :
                          (s_state.power_profile == 3U) ? 1125UL : 500UL;

    uint32_t hap_inst_ua     = (s_state.haptic_until_ms != 0U) ? 80000UL : 0UL;
    uint32_t hap_avg_ua      = 5UL;
    uint32_t miyota_burst_ua = (s_miyota.analog_pos_sec != s_miyota.target_pos_sec) ? 220UL : 0UL;

    s_state.current_inst_ua = base_ua + ai_ua + ble_inst_ua + oled_inst_ua + hr_inst_ua + hap_inst_ua + miyota_burst_ua;
    uint32_t avg_ua = base_ua + ai_ua + ble_avg_ua + oled_avg_ua + hr_avg_ua + hap_avg_ua;
    if (avg_ua < 16UL) avg_ua = 16UL;
    if (avg_ua > 65000UL) avg_ua = 65000UL;
    s_state.current_avg_ua = (uint16_t)avg_ua;

    uint32_t days = (s_state.battery_pct == 0U) ? 0UL :
                    ((252000UL * (uint32_t)s_state.battery_pct) / (100UL * avg_ua * 24UL));
    if ((s_state.battery_pct > 0U) && (days < 1UL)) days = 1UL;
    s_state.autonomy_days = (uint16_t)days;
}

static void SmileWatch_SyncMiyotaWithPillPause(void)
{
    uint32_t h12      = (uint32_t)(s_state.hours % 12U);
    uint32_t real_sec = (h12 * 3600UL) + ((uint32_t)s_state.minutes * 60UL) + (uint32_t)s_state.seconds;
    bool in_pill_zone = (s_state.minutes >= 24U) && (s_state.minutes <= 35U);

    if (s_state.pill_hand_pause_enabled && s_state.display_awake && !s_state.survival_mode && in_pill_zone) {
        uint32_t park_sec = (h12 * 3600UL) + (24UL * 60UL);
        uint32_t dist_past_park = (s_miyota.analog_pos_sec + MIYOTA_SEC_PER_12H - park_sec) % MIYOTA_SEC_PER_12H;
        if ((dist_past_park > 0UL) && (dist_past_park < 780UL)) {
            s_miyota.target_pos_sec = s_miyota.analog_pos_sec;
        } else {
            s_miyota.target_pos_sec = park_sec;
        }
        s_state.pill_hand_paused = true;
    } else {
        s_state.pill_hand_paused = false;
        s_miyota.target_pos_sec  = real_sec % MIYOTA_SEC_PER_12H;
    }
}

void SmileWatch_Init(I2C_HandleTypeDef *hi2c)
{
    s_hi2c = hi2c;
    memset(&s_state, 0, sizeof(s_state));

    s_state.hours            = 10U;
    s_state.minutes          = 10U;
    s_state.seconds          = 30U;
    s_state.day              = 18U;
    s_state.month            = 11U;
    memcpy(s_state.weekday_str, "MER", 4U);

    s_state.battery_pct      = 84U;
    s_state.battery_mv       = 4020U;
    s_state.qi_charging      = false;
    s_state.ble_connected    = true;
    s_state.survival_mode    = false;
    s_state.auto_brightness_enabled = true;
    s_state.oled_contrast    = 185U;
    s_state.look_to_wake_enabled = true;
    s_state.stop2_active     = false;
    s_state.coach_enabled    = true;
    s_state.target_hr_zone   = 3U;
    s_state.current_hr_zone  = 1U;
    s_state.coach_status     = 0U;
    s_state.coach_rec_code   = 1U;
    s_state.training_load_acute   = 42U;
    s_state.training_load_chronic = 40U;
    s_state.pre_illness_alert     = false;
    s_state.wake_summary_active   = false;
    s_state.wake_summary_shown_today = false;
    s_state.last_sleep_min   = 46U;
    s_state.torch_active     = false;
    s_state.tz2_enabled      = true;
    s_state.tz2_offset_half_h = -12;
    s_state.pomo_active      = false;
    s_state.pomo_work        = true;
    s_state.pomo_sec_left    = 1500U;
    s_state.tachy_alert_active = false;
    s_state.tachy_sec        = 0U;
    s_state.nap_detect_active = false;
    s_state.nap_sched_min    = 0U;
    s_state.nap_rem_sec      = 0U;
    s_state.nap_elapsed_min  = 0U;
    s_state.cinema_mode_enabled = false;
    s_state.cinema_rem_min   = 0U;
    s_state.uv_sun_sec       = 0U;
    s_state.uv_alert_active  = false;
    s_state.alarm_sel_idx    = 0U;
    s_state.alarms[0]        = (SW_AlarmItem_t){ 7U, 30U, true,  0U };
    s_state.alarms[1]        = (SW_AlarmItem_t){ 13U, 0U, false, 1U };
    s_state.alarms[2]        = (SW_AlarmItem_t){ 20U, 0U, false, 2U };
    s_state.haptic_level     = 1U;
    s_state.auto_gym_set_enabled = true;
    s_state.gym_still_sec    = 0U;
    s_state.tabata_work_sec  = 20U;
    s_state.tabata_rest_sec  = 10U;
    s_state.tabata_rounds_total = 8U;
    s_state.program_count    = 0U;
    s_state.program_idx      = 0U;
    s_state.program_active   = false;
    (void)snprintf(s_state.device_uid, sizeof(s_state.device_uid), "SW-%08lX",
                   (unsigned long)(HAL_GetUIDw0() ^ HAL_GetUIDw1() ^ HAL_GetUIDw2()));

    s_state.heart_bpm        = 72U;
    s_state.spo2_pct         = 98U;
    s_state.hr_measuring     = true;
    s_state.body_battery     = 78U;
    s_state.stress_score     = 24U;
    s_state.hr_min           = 48U;
    s_state.hr_max           = 126U;
    s_state.temp_deci_c      = 366;
    s_state.temp_base_deci_c = 365;
    s_state.steps_count      = 6420UL;
    s_state.steps_goal       = 10000UL;
    s_state.ambient_lux      = 250U;

    s_state.sleep_min        = 462U;
    s_state.sleep_score      = 86U;
    s_state.sleep_deep_pct   = 28U;
    s_state.sleep_rem_pct    = 22U;

    s_state.sport_type          = 0U;
    s_state.sport_metric        = 142U;
    s_state.mlc_confidence_pct  = 78U;
    s_state.mlc_thresh_mg       = 1320U;
    s_state.stride_cm           = 74U;
    s_state.recovery_hours      = 14U;
    s_state.vo2_max             = 51U;
    s_state.sport_sessions_done = 12U;
    s_state.sport_active        = false;
    s_state.sport_sec           = 754U;
    s_state.gym_sets            = 3U;
    s_state.gym_reps            = 12U;
    s_state.gym_rest_sec        = 45U;
    s_state.swim_laps           = 16U;
    s_state.swim_stroke         = 0U;
    s_state.run_pace_sec        = 315U;

    s_state.chrono_running     = false;
    s_state.chrono_tenths      = 0UL;
    s_state.chrono_lap_tenths  = 428UL;
    s_state.timer_running      = false;
    s_state.timer_rem_sec      = 300U;
    s_state.timer_preset_sec   = 300U;

    s_state.notif_unread     = 1U;
    s_state.notif_index      = 0U;
    strncpy(s_state.notif_title, "SMS - ALEXIS", sizeof(s_state.notif_title) - 1U);
    strncpy(s_state.notif_body,  "RDV FABLAB MARDI 13H30 OK", sizeof(s_state.notif_body) - 1U);
    s_state.nav_active       = false;
    s_state.nav_dir          = 1U;
    s_state.nav_dist_m       = 120U;
    strncpy(s_state.nav_street, "RUE PONTOISE", sizeof(s_state.nav_street) - 1U);
    strncpy(s_state.nav_eta, "13:28", sizeof(s_state.nav_eta) - 1U);
    s_state.weather_temp_c   = 19;
    s_state.weather_rain_pct = 15U;
    strncpy(s_state.weather_desc, "ECLAIRCIES", sizeof(s_state.weather_desc) - 1U);
    strncpy(s_state.calendar_time, "13:30", sizeof(s_state.calendar_time) - 1U);
    strncpy(s_state.calendar_title, "FABLAB B204", sizeof(s_state.calendar_title) - 1U);

    s_state.media_playing    = false;
    s_state.hid_mode         = 0U;
    strncpy(s_state.media_track, "DAFT PUNK-VER", sizeof(s_state.media_track) - 1U);
    s_state.hid_shots        = 0U;
    s_state.alarm_enabled    = true;
    s_state.alarm_hour       = 7U;
    s_state.alarm_min        = 30U;
    s_state.ota_active       = false;
    s_state.ota_progress_pct = 0U;
    s_state.fw_major         = 2U;
    s_state.fw_minor         = 1U;
    s_state.flash_used_pct   = 6U;
    s_state.ram_used_pct     = 2U;
    s_state.mlc_trees_used   = 4U;

    s_state.current_screen   = SW_SCREEN_HOME;
    s_state.sub_view         = 0U;
    s_state.split_6h_mode    = 0U;
    s_state.split_6h_force   = false;
    SmileWatch_UpdateSplit6h();
    s_state.display_awake    = true;

    s_state.wrist_nav_enabled       = true;
    s_state.fall_sos_enabled        = true;
    s_state.smart_wake_enabled      = true;
    s_state.pill_hand_pause_enabled = true;
    s_state.pill_hand_paused        = false;
    s_state.smart_wake_triggered    = false;
    s_state.sos_active           = false;
    s_state.sos_countdown_sec    = 0U;
    s_state.sos_sent             = false;

    /* Default seed workout history (overridden if Flash Page 127 has saved records) */
    s_state.workout_history[0].sport_type   = 0U;
    s_state.workout_history[0].duration_sec = 1080U;
    s_state.workout_history[0].avg_bpm      = 132U;
    s_state.workout_history[0].kcal         = 145U;
    s_state.workout_history[0].recovery_h   = 14U;

    s_state.workout_history[1].sport_type   = 1U;
    s_state.workout_history[1].duration_sec = 1920U;
    s_state.workout_history[1].avg_bpm      = 158U;
    s_state.workout_history[1].kcal         = 380U;
    s_state.workout_history[1].recovery_h   = 24U;

    s_state.workout_history[2].sport_type   = 2U;
    s_state.workout_history[2].duration_sec = 1500U;
    s_state.workout_history[2].avg_bpm      = 144U;
    s_state.workout_history[2].kcal         = 290U;
    s_state.workout_history[2].recovery_h   = 18U;

    s_state.history_count    = 3U;
    s_state.history_head     = 3U;
    s_state.history_view_idx = 2U;

    s_state.hrv_rmssd_ms        = 54U;
    s_state.hrv_base_ms         = 52U;
    s_state.rhr_base_bpm        = 56U;
    s_state.sleep_stage         = 0U;
    s_state.readiness_state     = 0U;
    s_state.baseline_nights     = 5U;
    s_state.steps_at_last_calib = 0UL;
    s_state.calib_error_pct     = 0;
    s_state.last_ble_gps_dist_m = 0U;
    s_state.imu_fp_rejects      = 0U;
    s_state.power_profile       = 2U;
    s_state.auto_sport_enabled  = true;
    s_state.detected_activity   = 0U;
    s_state.track_calib_active  = false;
    s_state.track_calib_dist_m  = 400U;
    s_state.track_calib_start_steps = 0UL;
    strncpy(s_state.ice_name,  "MAMAN", sizeof(s_state.ice_name) - 1U);
    strncpy(s_state.ice_phone, "0612345678", sizeof(s_state.ice_phone) - 1U);

    s_state.night_mode_enabled      = false;
    s_state.sedentary_alert_enabled = true;
    s_state.sedentary_min           = 0U;
    s_state.sedentary_alert_active  = false;
    s_state.tri_active              = false;
    s_state.tri_stage               = 0U;
    s_state.tri_total_sec           = 0U;
    s_state.tabata_work             = true;
    s_state.tabata_round            = 1U;
    s_state.tabata_sec_left         = 20U;
    s_state.breath_phase_sec        = 0U;
    s_state.breath_rem_sec          = 0U;
    s_state.hrr_active              = false;
    s_state.hrr_sec_left            = 0U;
    s_state.hrr_start_bpm           = 0U;
    s_state.hrr_drop_bpm            = 0U;

    HAL_GPIO_WritePin(TCA_EN_GPIO_Port, TCA_EN_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(HR_5V_EN_GPIO_Port, HR_5V_EN_Pin, GPIO_PIN_SET);

    SW_SensorPresence_t pres;
    Sensors_Init(s_hi2c, &pres);
    s_state.hw_imu_ok  = pres.imu_ok;
    s_state.hw_hr_ok   = pres.hr_ok;
    s_state.hw_temp_ok = pres.temp_ok;
    s_state.hw_als_ok  = pres.als_ok;
    s_state.hw_drv_ok  = pres.drv_ok;

    for (uint8_t i = 0U; i < SW_SPORT_COUNT; i++) {
        s_state.sport_order[i] = i;
    }
    s_state.home_s2_long_sport = 0U;
    s_state.nav_hub            = 0U;
    s_state.nav_depth          = 0U;
    s_state.nav_menu_idx       = 0U;
    s_state.nav_sub_idx        = 0U;
    s_state.nav_sport_sel      = 0U;

    Miyota_Init(&s_miyota);
    if (FlashStorage_Load(&s_state, &s_miyota)) {
        s_state.hw_flash_ok = true;
        SmileWatch_UpdateSplit6h();
        SmileWatch_SyncMiyotaWithPillPause();
    } else {
        SmileWatch_SyncMiyotaWithPillPause();
        s_miyota.analog_pos_sec = s_miyota.target_pos_sec;
        s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
    }
    Sensors_SetImuThreshold(s_hi2c, s_state.mlc_thresh_mg);

    OLED_Init(s_hi2c);
    SmileWatch_UpdatePhysioEngine(true, 0UL);
    SmileWatch_UpdatePowerEstimate(0UL);
    SmileWatch_RenderCurrentScreen();
    SmileWatch_UpdatePowerEstimate(0UL);
}

void SmileWatch_SaveWorkoutSession(void)
{
    uint8_t idx = (uint8_t)(s_state.history_head % SW_HISTORY_MAX);
    uint16_t dur = (s_state.sport_sec > 0U) ? s_state.sport_sec : 60U;
    uint16_t est_kcal = (uint16_t)((((uint32_t)dur * (uint32_t)((s_state.heart_bpm > 70U) ? s_state.heart_bpm : 110U)) / 900UL));
    if (est_kcal < 10U) est_kcal = 10U;

    s_state.workout_history[idx].sport_type   = (uint8_t)(s_state.sport_type % SW_SPORT_COUNT);
    s_state.workout_history[idx].duration_sec = dur;
    s_state.workout_history[idx].avg_bpm      = (s_state.heart_bpm > 45U) ? s_state.heart_bpm : 120U;
    s_state.workout_history[idx].kcal         = est_kcal;
    s_state.workout_history[idx].recovery_h   = s_state.recovery_hours;

    s_state.history_head = (uint8_t)((idx + 1U) % SW_HISTORY_MAX);
    if (s_state.history_count < SW_HISTORY_MAX) {
        s_state.history_count++;
    }
    s_state.history_view_idx = idx;
    s_state.sport_sessions_done++;
    s_state.hrr_active    = true;
    s_state.hrr_sec_left  = 60U;
    s_state.hrr_start_bpm = s_state.heart_bpm;
    /* Training load analysis & next-session optimization */
    uint16_t sess_trimp = (uint16_t)(((uint32_t)dur / 60UL) * (uint32_t)((s_state.current_hr_zone > 0U) ? s_state.current_hr_zone : 2U));
    s_state.training_load_acute   = (uint16_t)((s_state.training_load_acute * 6U + sess_trimp) / 7U);
    s_state.training_load_chronic = (uint16_t)((s_state.training_load_chronic * 27U + sess_trimp) / 28U);
    if (s_state.pre_illness_alert || (s_state.readiness_state == 2U)) {
        s_state.coach_rec_code = 4U; /* REPOS! */
        s_state.target_hr_zone = 1U;
    } else if (s_state.training_load_acute > (uint16_t)((s_state.training_load_chronic * 13U) / 10U)) {
        s_state.coach_rec_code = 0U; /* Z2 REC */
        s_state.target_hr_zone = 2U;
    } else if (s_state.readiness_state == 0U) {
        s_state.coach_rec_code = 2U; /* Z4 SEU */
        s_state.target_hr_zone = 4U;
    } else {
        s_state.coach_rec_code = 1U; /* Z3 END */
        s_state.target_hr_zone = 3U;
    }
    SmileWatch_UpdateAdaptiveSport();
    Sensors_SetImuThreshold(s_hi2c, s_state.mlc_thresh_mg);
    s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
}

bool SmileWatch_NeedsFastTick(void)
{
    return s_state.display_awake || s_state.sport_active || s_state.hrr_active || s_state.sos_active || s_state.torch_active;
}

void SmileWatch_ToggleTorch(uint32_t now_ms)
{
    s_state.torch_active = !s_state.torch_active;
    s_state.last_activity_ms = now_ms;
    if (s_state.torch_active) {
        s_state.display_awake = true;
        OLED_PowerOn();
        OLED_Init(s_hi2c);
        OLED_SetContrast(s_hi2c, 255U);
    } else {
        OLED_SetContrast(s_hi2c, s_state.oled_contrast);
    }
    SmileWatch_RenderCurrentScreen();
}

void SmileWatch_StartPomodoro(uint32_t now_ms)
{
    s_state.pomo_active = !s_state.pomo_active;
    s_state.pomo_work = true;
    s_state.pomo_sec_left = 1500U;
    s_state.current_screen = SW_SCREEN_CHRONO;
    s_state.sub_view = 1U;
    s_state.display_awake = true;
    s_state.last_activity_ms = now_ms;
    SmileWatch_RenderCurrentScreen();
}

void SmileWatch_StartNapTimer(uint8_t minutes, uint32_t now_ms)
{
    s_state.nap_sched_min = minutes;
    s_state.nap_rem_sec = (uint16_t)minutes * 60U;
    s_state.last_activity_ms = now_ms;
}

void SmileWatch_ArchiveDailyRecord(void)
{
    /* 90% circular ring buffer (328 days); remaining 10% (37 days) is safety/queue margin */
    uint16_t idx = (uint16_t)(s_state.daily_head % SW_DAILY_RING_CAP);
    s_state.daily_history[idx].steps_k10     = (uint16_t)(s_state.steps_count / 10UL);
    s_state.daily_history[idx].rhr_bpm       = s_state.rhr_base_bpm;
    s_state.daily_history[idx].hrv_ms        = (uint8_t)(s_state.hrv_rmssd_ms > 255U ? 255U : s_state.hrv_rmssd_ms);
    s_state.daily_history[idx].sleep_min_x10 = s_state.last_sleep_min;
    s_state.daily_history[idx].body_bat      = s_state.body_battery;
    s_state.daily_head = (uint16_t)((idx + 1U) % SW_DAILY_RING_CAP);
    if (s_state.daily_count < SW_DAILY_RING_CAP) s_state.daily_count++;
    if (s_state.daily_unsynced_count < SW_DAILY_RING_CAP) s_state.daily_unsynced_count++;
    /* Reminder when approaching 90% ring capacity (~295/328 days) */
    s_state.sync_needed_alert = (s_state.daily_unsynced_count >= 295U);
    s_state.hw_flash_ok = FlashStorage_Save(&s_state, &s_miyota);
}

void SmileWatch_MarkWebSynced(void)
{
    s_state.daily_unsynced_count = 0U;
    s_state.sync_needed_alert    = false;
    s_state.last_sync_day        = s_state.day;
    s_state.last_sync_month      = s_state.month;
    s_state.last_sync_hour       = s_state.hours;
    s_state.last_sync_min        = s_state.minutes;
    s_state.hw_flash_ok          = FlashStorage_Save(&s_state, &s_miyota);
}

void SmileWatch_SetCinemaMode(bool enabled, uint8_t minutes, uint32_t now_ms)
{
    s_state.cinema_mode_enabled = enabled;
    s_state.cinema_rem_min      = enabled ? minutes : 0U;
    s_state.last_activity_ms    = now_ms;
    if (enabled && s_state.display_awake) {
        s_state.display_awake = false;
        OLED_PowerOff();
        SmileWatch_SyncMiyotaWithPillPause();
    }
}

void SmileWatch_AlignMiyotaStep(int16_t delta_sec)
{
    int32_t next = (int32_t)s_miyota.target_pos_sec + (int32_t)delta_sec;
    while (next < 0) next += (int32_t)MIYOTA_SEC_PER_12H;
    s_miyota.target_pos_sec = (uint32_t)(next % (int32_t)MIYOTA_SEC_PER_12H);
}

void SmileWatch_ShowWakeSummary(uint32_t now_ms)
{
    int16_t dt = (int16_t)(s_state.temp_deci_c - s_state.temp_base_deci_c);
    bool hr_up = (s_state.heart_bpm >= (uint8_t)(s_state.rhr_base_bpm + 6U));
    bool hrv_dn = (s_state.hrv_rmssd_ms < (uint16_t)((s_state.hrv_base_ms * 80U) / 100U));
    s_state.pre_illness_alert = (dt >= 8) && hr_up && hrv_dn;
    if (s_state.pre_illness_alert || (s_state.readiness_state == 2U)) {
        s_state.coach_rec_code = 4U;
        s_state.target_hr_zone = 1U;
    } else if (s_state.training_load_acute > (uint16_t)((s_state.training_load_chronic * 13U) / 10U)) {
        s_state.coach_rec_code = 0U;
        s_state.target_hr_zone = 2U;
    } else if (s_state.readiness_state == 0U) {
        s_state.coach_rec_code = 2U;
        s_state.target_hr_zone = 4U;
    } else {
        s_state.coach_rec_code = 1U;
        s_state.target_hr_zone = 3U;
    }
    s_state.wake_summary_active = true;
    s_state.wake_summary_shown_today = true;
    s_state.current_screen = SW_SCREEN_HOME;
    s_state.sub_view = 0U;
    s_state.last_activity_ms = now_ms;
    if (!s_state.display_awake && !s_state.survival_mode) {
        s_state.display_awake = true;
        OLED_PowerOn();
        OLED_Init(s_hi2c);
        SmileWatch_SyncMiyotaWithPillPause();
    }
    SmileWatch_RenderCurrentScreen();
}

void SmileWatch_HandleLookToWake(bool looking_at_watch, uint32_t now_ms)
{
    if (!looking_at_watch || SmileWatch_IsNightQuiet() || s_state.survival_mode || s_state.sos_active) {
        return;
    }
    s_state.last_activity_ms = now_ms;
    if (!s_state.display_awake) {
        s_state.display_awake = true;
        OLED_PowerOn();
        OLED_Init(s_hi2c);
        SmileWatch_SyncMiyotaWithPillPause();
        SmileWatch_TriggerHaptic(now_ms, 15U);
        SmileWatch_RenderCurrentScreen();
    }
}

void SmileWatch_HandleGesture(SW_GestureType_t gesture, uint32_t now_ms)
{
    if (!s_state.wrist_nav_enabled || SmileWatch_IsNightQuiet() || s_state.sos_active || s_state.survival_mode) return;
    if (!s_state.display_awake && s_state.look_to_wake_enabled) return;
    s_state.last_activity_ms = now_ms;

    if (!s_state.display_awake) {
        if (gesture == SW_GESTURE_WRIST_DOWN) return;
        s_state.display_awake = true;
        SmileWatch_SyncMiyotaWithPillPause();
        OLED_PowerOn();
        OLED_Init(s_hi2c);
    } else {
        switch (gesture) {
            case SW_GESTURE_FLICK_NEXT:
                if (s_state.nav_depth == 0U) {
                    s_state.nav_hub = (uint8_t)((s_state.nav_hub + 1U) % 6U);
                }
                break;
            case SW_GESTURE_FLICK_PREV:
                if (s_state.nav_depth == 0U) {
                    s_state.nav_hub = (uint8_t)((s_state.nav_hub + 5U) % 6U);
                }
                break;
            case SW_GESTURE_DOUBLE_PINCH:
                SmileWatch_HandleButtonEvent(SW_BTN_EVT_2H_SHORT, now_ms);
                return;
            case SW_GESTURE_WRIST_DOWN:
                s_state.display_awake = false;
                OLED_PowerOff();
                SmileWatch_SyncMiyotaWithPillPause();
                return;
            default:
                break;
        }
    }
    SmileWatch_RenderCurrentScreen();
}

void SmileWatch_HandleWristFlick(uint32_t now_ms)
{
    SmileWatch_HandleGesture(SW_GESTURE_FLICK_NEXT, now_ms);
}

void SmileWatch_TriggerFallSos(uint32_t now_ms)
{
    if (!s_state.fall_sos_enabled || s_state.survival_mode) return;
    s_state.last_activity_ms = now_ms;
    s_state.sos_active        = true;
    s_state.sos_countdown_sec = 10U;
    s_state.sos_sent          = false;
    if (!s_state.display_awake) {
        s_state.display_awake = true;
        SmileWatch_SyncMiyotaWithPillPause();
        OLED_PowerOn();
        OLED_Init(s_hi2c);
    }
    Sensors_PlayHaptic(s_hi2c, 14U);
    SmileWatch_TriggerHaptic(now_ms, 220U);
    SmileWatch_RenderCurrentScreen();
}

static bool SmileWatch_IsGpsAppTitle(const char *title)
{
    return (strncmp(title, "MAPS", 4U) == 0) ||
           (strncmp(title, "WAZE", 4U) == 0) ||
           (strncmp(title, "PLANS", 5U) == 0) ||
           (strncmp(title, "GPS", 3U) == 0);
}

static uint32_t SmileWatch_ParseGpsNotification(const char *body)
{
    s_state.nav_active = true;

    if (strstr(body, "DROITE") != NULL) {
        s_state.nav_dir = 1U;
    } else if (strstr(body, "GAUCHE") != NULL) {
        s_state.nav_dir = 2U;
    } else if (strstr(body, "ROND") != NULL) {
        s_state.nav_dir = 3U;
    } else if (strstr(body, "ARRIV") != NULL) {
        s_state.nav_dir = 4U;
    } else {
        s_state.nav_dir = 0U;
    }

    uint32_t dist = 0UL;
    bool found_digit = false;
    const char *p = body;
    while (*p != '\0') {
        if ((*p >= '0') && (*p <= '9')) {
            found_digit = true;
            dist = (dist * 10UL) + (uint32_t)(*p - '0');
        } else if (found_digit) {
            break;
        }
        p++;
    }
    if (dist > 999UL) dist = 999UL;
    s_state.nav_dist_m = (s_state.nav_dir == 4U) ? 0U : (uint16_t)dist;

    const char *street_ptr = strstr(body, "->");
    if (street_ptr != NULL) {
        street_ptr += 2;
    } else if ((*p == 'M') || (*p == 'm')) {
        street_ptr = p + 1;
    } else {
        street_ptr = body;
    }
    while (*street_ptr == ' ') {
        street_ptr++;
    }
    if (*street_ptr != '\0') {
        strncpy(s_state.nav_street, street_ptr, sizeof(s_state.nav_street) - 1U);
        s_state.nav_street[sizeof(s_state.nav_street) - 1U] = '\0';
    }

    /* Differentiated DRV2605L haptic cue per turn direction */
    if (s_state.nav_dir == 1U) return 110U;
    if (s_state.nav_dir == 2U) return 220U;
    if (s_state.nav_dir == 3U) return 160U;
    if (s_state.nav_dir == 4U) return 320U;
    return 80U;
}

void SmileWatch_PushNotification(const char *title, const char *body, uint32_t now_ms)
{
    if ((title == NULL) || (body == NULL)) return;
    strncpy(s_state.notif_title, title, sizeof(s_state.notif_title) - 1U);
    s_state.notif_title[sizeof(s_state.notif_title) - 1U] = '\0';
    strncpy(s_state.notif_body, body, sizeof(s_state.notif_body) - 1U);
    s_state.notif_body[sizeof(s_state.notif_body) - 1U] = '\0';

    s_state.notif_unread     = 1U;
    s_state.current_screen   = SW_SCREEN_NOTIF;
    s_state.last_activity_ms = now_ms;

    uint32_t haptic_ms = 180U;
    if (SmileWatch_IsGpsAppTitle(title)) {
        s_state.sub_view = 1U;
        haptic_ms = SmileWatch_ParseGpsNotification(body);
    } else {
        s_state.sub_view = 0U;
    }

    if (!s_state.display_awake && !s_state.survival_mode && !SmileWatch_IsNightQuiet()) {
        s_state.display_awake = true;
        OLED_PowerOn();
        OLED_Init(s_hi2c);
    }
    if (!SmileWatch_IsNightQuiet()) {
        SmileWatch_TriggerHaptic(now_ms, haptic_ms);
    }
    SmileWatch_RenderCurrentScreen();
}

void SmileWatch_LoopTask(uint32_t now_ms)
{
    bool b2 = (HAL_GPIO_ReadPin(BTN_TOP_2H_GPIO_Port, BTN_TOP_2H_Pin) == GPIO_PIN_RESET);
    bool b4 = (HAL_GPIO_ReadPin(BTN_BOT_4H_GPIO_Port, BTN_BOT_4H_Pin) == GPIO_PIN_RESET);

    if (b2 && !s_btn2h_prev) { s_btn2h_down_ms = now_ms; s_btn2h_long_fired = false; }
    if (b4 && !s_btn4h_prev) { s_btn4h_down_ms = now_ms; s_btn4h_long_fired = false; }

    /* Emergency hardware OTA shortcut: S1 + S2 held together >= 5 s */
    if (b2 && b4) {
        s_btn2h_long_fired = true;
        s_btn4h_long_fired = true;
        if (((now_ms - s_btn2h_down_ms) >= 5000UL) && ((now_ms - s_btn4h_down_ms) >= 5000UL)) {
            SmileWatch_EnterOtaMode();
        }
    } else {
        if (b2 && !s_btn2h_long_fired && ((now_ms - s_btn2h_down_ms) >= SW_BTN_LONG_MS)) {
            s_btn2h_long_fired = true;
            SmileWatch_HandleButtonEvent(SW_BTN_EVT_2H_LONG, now_ms);
        }
        if (b4 && !s_btn4h_long_fired && ((now_ms - s_btn4h_down_ms) >= SW_BTN_LONG_MS)) {
            s_btn4h_long_fired = true;
            SmileWatch_HandleButtonEvent(SW_BTN_EVT_4H_LONG, now_ms);
        }
    }

    if (!b2 && s_btn2h_prev && !s_btn2h_long_fired && ((now_ms - s_btn2h_down_ms) >= SW_BTN_DEBOUNCE_MS)) {
        SmileWatch_HandleButtonEvent(SW_BTN_EVT_2H_SHORT, now_ms);
    }
    if (!b4 && s_btn4h_prev && !s_btn4h_long_fired && ((now_ms - s_btn4h_down_ms) >= SW_BTN_DEBOUNCE_MS)) {
        SmileWatch_HandleButtonEvent(SW_BTN_EVT_4H_SHORT, now_ms);
    }
    s_btn2h_prev = b2;
    s_btn4h_prev = b4;

    if ((s_state.haptic_until_ms != 0U) && ((int32_t)(now_ms - s_state.haptic_until_ms) >= 0)) {
        HAL_GPIO_WritePin(DRV_EN_GPIO_Port, DRV_EN_Pin, GPIO_PIN_RESET);
        s_state.haptic_until_ms = 0U;
    }

    SW_SensorSample_t sample;
    memset(&sample, 0, sizeof(sample));
    if (s_state.survival_mode) {
        /* Extreme survival mode: no pedometer, no IMU, no HR, no I2C polling — Miyota + Qi check only */
        s_state.qi_charging = (HAL_GPIO_ReadPin(BQ_CHG_GPIO_Port, BQ_CHG_Pin) == GPIO_PIN_RESET);
    } else {
        Sensors_Poll(s_hi2c, now_ms, s_state.hr_measuring, s_state.mlc_thresh_mg, &sample);
        if (s_state.hw_imu_ok) {
            if (sample.steps_delta > 0UL) {
                s_state.steps_count += sample.steps_delta;
                s_win_steps         += sample.steps_delta;
            }
            if (sample.wrist_flick_evt) {
                SmileWatch_HandleWristFlick(now_ms);
            }
            if (sample.fall_detected_evt) {
                SmileWatch_TriggerFallSos(now_ms);
            }
        }
    }
    if (sample.temp_valid) {
        s_state.temp_deci_c = sample.temp_deci_c;
    }
    if (sample.als_valid) {
        s_state.ambient_lux = sample.ambient_lux;
        if (s_state.display_awake && s_state.auto_brightness_enabled) {
            uint8_t target_c = (s_state.ambient_lux < 10U) ? 8U :
                               (s_state.ambient_lux < 60U) ? 45U :
                               (s_state.ambient_lux < 250U) ? 130U : 255U;
            if (target_c != s_state.oled_contrast) {
                s_state.oled_contrast = target_c;
                OLED_SetContrast(s_hi2c, target_c);
            }
        }
    }
    if (sample.hr_valid) {
        s_state.heart_bpm = sample.heart_bpm;
        s_state.spo2_pct  = sample.spo2_pct;
        if (sample.heart_bpm < s_state.hr_min) s_state.hr_min = sample.heart_bpm;
        if (sample.heart_bpm > s_state.hr_max) s_state.hr_max = sample.heart_bpm;
    }
    if (sample.hrv_valid) {
        s_state.hrv_rmssd_ms = sample.hrv_rmssd_ms;
    }
    if (s_state.hw_imu_ok || s_state.hw_temp_ok || s_state.hw_als_ok) {
        s_state.qi_charging = sample.qi_charging;
    }
    if ((now_ms - s_last_coherence_ms) >= 15000UL) {
        s_last_coherence_ms = now_ms;
        uint16_t spm = (uint16_t)(s_win_steps * 4UL);
        if (s_state.hw_imu_ok && s_state.hw_hr_ok) {
            SmileWatch_CheckImuHrCoherence(spm, now_ms);
        }
        if (s_state.hw_imu_ok) {
            SmileWatch_AutoDetectSport(sample.imu_energy_mg, sample.imu_gyro_dps, spm, now_ms);
        }
        s_win_steps = 0UL;
    }

    if ((now_ms - s_last_rtc_tick_ms) >= 1000UL) {
        s_last_rtc_tick_ms += 1000UL;
        if ((s_state.seconds & 1U) == 0U) {
            uint16_t mv = SmileWatch_ReadVbatMv();
            if (mv > 100U) {
                s_state.battery_mv = mv;
                if (mv <= 3200U) {
                    s_state.battery_pct = 0U;
                } else if (mv >= 4180U) {
                    s_state.battery_pct = 100U;
                } else {
                    s_state.battery_pct = (uint8_t)(((uint32_t)(mv - 3200U) * 100UL) / 980UL);
                }
            }
            s_state.qi_charging = (HAL_GPIO_ReadPin(BQ_CHG_GPIO_Port, BQ_CHG_Pin) == GPIO_PIN_RESET);
        }
        s_state.seconds++;
        if (s_state.seconds >= 60U) {
            s_state.seconds = 0U;
            s_state.minutes++;
            if (s_state.minutes >= 60U) {
                s_state.minutes = 0U;
                s_state.hours = (uint8_t)((s_state.hours + 1U) % 24U);
                if (s_state.hours == 0U) {
                    s_state.smart_wake_triggered = false;
                    s_state.wake_summary_shown_today = false;
                    SmileWatch_ArchiveDailyRecord();
                }
            }
        }
        /* Ultimate Reserve Mode (< 10% battery): save Flash before cutting BLE, HR, and sensors */
        if ((s_state.battery_pct <= 10U) && !s_state.qi_charging) {
            if (!s_state.survival_mode) {
                SmileWatch_ArchiveDailyRecord();
            }
            s_state.survival_mode = true;
            s_state.ble_connected = false;
            s_state.hr_measuring  = false;
            s_state.power_profile = 0U;
            HAL_GPIO_WritePin(HR_5V_EN_GPIO_Port, HR_5V_EN_Pin, GPIO_PIN_RESET);
        } else if ((s_state.battery_pct > 15U) && s_state.survival_mode) {
            s_state.survival_mode = false;
        }
        /* Live Sport Coach HR Zone + Haptic Coaching (every 20s) */
        if (s_state.sport_active && s_state.coach_enabled) {
            uint16_t hr_pct = ((uint16_t)s_state.heart_bpm * 100U) / 190U;
            s_state.current_hr_zone = (hr_pct < 60U) ? 1U : (hr_pct < 70U) ? 2U : (hr_pct < 80U) ? 3U : (hr_pct < 90U) ? 4U : 5U;
            if (s_state.current_hr_zone > s_state.target_hr_zone) {
                s_state.coach_status = 2U; /* RALENTIR */
                if (((s_state.sport_sec % 20U) == 0U) && !SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 14U);
                    SmileWatch_TriggerHaptic(now_ms, 120U);
                }
            } else if ((s_state.current_hr_zone < s_state.target_hr_zone) && (s_state.sport_sec >= 30U)) {
                s_state.coach_status = 1U; /* ACCELERER */
                if (((s_state.sport_sec % 20U) == 0U) && !SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 1U);
                    SmileWatch_TriggerHaptic(now_ms, 50U);
                }
            } else {
                s_state.coach_status = 0U; /* ZONE OK */
            }
        }
        /* Morning Wake Summary trigger (06h..11h once awake) */
        if (!s_state.wake_summary_shown_today && (s_state.hours >= 6U) && (s_state.hours <= 11U) && (s_state.sleep_stage == 0U)) {
            SmileWatch_ShowWakeSummary(now_ms);
        }
        s_state.stop2_active = !SmileWatch_NeedsFastTick();
        SmileWatch_UpdatePhysioEngine(sample.imu_still, now_ms);
        SmileWatch_UpdatePowerEstimate(now_ms);
        SmileWatch_UpdateSplit6h();
        SmileWatch_SyncMiyotaWithPillPause();

        if (s_state.sos_active && !s_state.sos_sent) {
            if (s_state.sos_countdown_sec > 0U) {
                s_state.sos_countdown_sec--;
                Sensors_PlayHaptic(s_hi2c, 14U);
                SmileWatch_TriggerHaptic(now_ms, 150U);
            }
            if (s_state.sos_countdown_sec == 0U) {
                s_state.sos_sent = true;
                Sensors_PlayHaptic(s_hi2c, 47U);
                SmileWatch_TriggerHaptic(now_ms, 400U);
            }
        } else if (s_state.sos_active && s_state.sos_sent && ((s_state.seconds & 1U) == 0U)) {
            Sensors_PlayHaptic(s_hi2c, 47U);
            SmileWatch_TriggerHaptic(now_ms, 220U);
        }

        if (s_state.sport_active) {
            s_state.sport_sec++;
            /* Auto-finish gym set after 20s stillness */
            if (s_state.auto_gym_set_enabled && (s_state.sport_type == 0U) && (s_state.gym_reps > 0U)) {
                if (sample.imu_still) {
                    s_state.gym_still_sec++;
                    if (s_state.gym_still_sec >= 20U) {
                        s_state.gym_still_sec = 0U;
                        s_state.gym_sets++;
                        s_state.gym_reps = 0U;
                        s_state.gym_rest_sec = 60U;
                        Sensors_PlayHaptic(s_hi2c, 14U);
                        SmileWatch_TriggerHaptic(now_ms, 80U);
                    }
                } else {
                    s_state.gym_still_sec = 0U;
                }
            }
            if (s_state.tri_active) {
                s_state.tri_total_sec++;
            }
            /* Tabata 20s Work / 10s Rest x 8 when HIIT (4) is active */
            if (s_state.sport_type == 4U) {
                if (s_state.tabata_sec_left > 1U) {
                    s_state.tabata_sec_left--;
                } else {
                    if (s_state.tabata_work) {
                        s_state.tabata_work = false;
                        s_state.tabata_sec_left = (s_state.tabata_rest_sec > 0U) ? s_state.tabata_rest_sec : 10U;
                        Sensors_PlayHaptic(s_hi2c, 16U);
                        SmileWatch_TriggerHaptic(now_ms, 80U);
                    } else {
                        s_state.tabata_work = true;
                        s_state.tabata_sec_left = (s_state.tabata_work_sec > 0U) ? s_state.tabata_work_sec : 20U;
                        uint8_t max_r = (s_state.tabata_rounds_total > 0U) ? s_state.tabata_rounds_total : 8U;
                        s_state.tabata_round = (s_state.tabata_round < max_r) ? (uint8_t)(s_state.tabata_round + 1U) : 1U;
                        Sensors_PlayHaptic(s_hi2c, 14U);
                        SmileWatch_TriggerHaptic(now_ms, 140U);
                    }
                }
            } else if ((s_state.sport_type == 14U) && ((s_state.sport_sec % 30U) == 0U)) {
                /* Gainage / Mobilite: micro-vibration toutes les 30s */
                if (!SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 1U);
                    SmileWatch_TriggerHaptic(now_ms, 30U);
                }
            } else if ((s_state.sport_type == 13U) && ((s_state.sport_sec % 1200U) == 0U)) {
                /* Trail: rappel hydratation toutes les 20 min */
                if (!SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 14U);
                    SmileWatch_TriggerHaptic(now_ms, 100U);
                }
            }
        }
        /* Guided Coherence Breathing 5s Inhale / 5s Exhale (5-min session or Yoga) */
        if (s_state.breath_rem_sec > 0U) {
            s_state.breath_rem_sec--;
            s_state.breath_phase_sec = (uint8_t)((s_state.breath_phase_sec + 1U) % 10U);
            if (s_state.breath_rem_sec == 0U) {
                if (!SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 16U);
                    SmileWatch_TriggerHaptic(now_ms, 250U);
                }
            } else if ((s_state.breath_phase_sec == 0U) || (s_state.breath_phase_sec == 5U)) {
                if (!SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 1U);
                    SmileWatch_TriggerHaptic(now_ms, 20U);
                }
            }
        } else if ((s_state.current_screen == SW_SCREEN_SPORT) && (s_state.sub_view == 1U) && (s_state.sport_type == 9U)) {
            s_state.breath_phase_sec = (uint8_t)((s_state.breath_phase_sec + 1U) % 10U);
            if ((s_state.breath_phase_sec == 0U) || (s_state.breath_phase_sec == 5U)) {
                Sensors_PlayHaptic(s_hi2c, 1U);
                SmileWatch_TriggerHaptic(now_ms, 20U);
            }
        }
        /* Post-workout 60s Heart Rate Recovery (HRR60) */
        if (s_state.hrr_active) {
            if (s_state.hrr_sec_left > 0U) {
                s_state.hrr_sec_left--;
            }
            if (s_state.hrr_sec_left == 0U) {
                s_state.hrr_active = false;
                s_state.hrr_drop_bpm = (s_state.hrr_start_bpm > s_state.heart_bpm)
                                       ? (uint8_t)(s_state.hrr_start_bpm - s_state.heart_bpm)
                                       : 0U;
            }
        }
        /* Sedentary 50-minute stillness counter */
        if ((s_state.seconds == 0U) && s_state.sedentary_alert_enabled && !s_state.sport_active) {
            if (sample.imu_still) {
                if (s_state.sedentary_min < 255U) s_state.sedentary_min++;
                if (s_state.sedentary_min >= 50U) {
                    SmileWatch_TriggerSedentaryAlert(now_ms);
                }
            } else {
                s_state.sedentary_min = 0U;
                s_state.sedentary_alert_active = false;
            }
        }
        if (s_state.nav_active && (s_state.nav_dist_m > 0U)) {
            s_state.nav_dist_m = (s_state.nav_dist_m > 5U) ? (uint16_t)(s_state.nav_dist_m - 5U) : 0U;
        }
        if (s_state.gym_rest_sec > 0U) {
            s_state.gym_rest_sec--;
        }
        if (s_state.timer_running) {
            if (s_state.timer_rem_sec > 0U) {
                s_state.timer_rem_sec--;
            }
            if (s_state.timer_rem_sec == 0U) {
                s_state.timer_running = false;
                SmileWatch_TriggerHaptic(now_ms, 250U);
            }
        }
        /* Pomodoro 25m/5m */
        if (s_state.pomo_active) {
            if (s_state.pomo_sec_left > 0U) {
                s_state.pomo_sec_left--;
            }
            if (s_state.pomo_sec_left == 0U) {
                s_state.pomo_work = !s_state.pomo_work;
                s_state.pomo_sec_left = s_state.pomo_work ? 1500U : 300U;
                Sensors_PlayHaptic(s_hi2c, 14U);
                SmileWatch_TriggerHaptic(now_ms, 180U);
            }
        }
        /* Scheduled Nap Timer */
        if (s_state.nap_rem_sec > 0U) {
            s_state.nap_rem_sec--;
            if (s_state.nap_rem_sec == 0U) {
                s_state.nap_sched_min = 0U;
                if (s_state.body_battery <= 88U) s_state.body_battery = (uint8_t)(s_state.body_battery + 12U);
                Sensors_PlayHaptic(s_hi2c, 52U);
                SmileWatch_TriggerHaptic(now_ms, 260U);
            }
        }
        /* Daytime Nap Detection (12h..18h light sleep / stillness) */
        if ((s_state.seconds == 0U) && (s_state.hours >= 12U) && (s_state.hours <= 18U) && !s_state.sport_active) {
            if (sample.imu_still && (s_state.sleep_stage == 1U)) {
                s_state.nap_elapsed_min++;
                if (s_state.nap_elapsed_min >= 20U) {
                    s_state.nap_detect_active = true;
                    if ((s_state.nap_elapsed_min == 20U) && (s_state.body_battery <= 90U)) {
                        s_state.body_battery = (uint8_t)(s_state.body_battery + 10U);
                    }
                }
            } else {
                s_state.nap_elapsed_min = 0U;
                s_state.nap_detect_active = false;
            }
        }
        /* Cinema Mode 2h countdown */
        if ((s_state.seconds == 0U) && s_state.cinema_mode_enabled && (s_state.cinema_rem_min > 0U)) {
            s_state.cinema_rem_min--;
            if (s_state.cinema_rem_min == 0U) {
                s_state.cinema_mode_enabled = false;
            }
        }
        /* UV / Strong Sun Alert (> 25000 lux for 10 min) */
        if ((s_state.ambient_lux >= 25000U) && !SmileWatch_IsNightQuiet() && !s_state.survival_mode) {
            if (s_state.uv_sun_sec < 600U) {
                s_state.uv_sun_sec++;
            } else if (!s_state.uv_alert_active) {
                s_state.uv_alert_active = true;
                SmileWatch_PushNotification("CREME SOL!", "METS CREME SOLAIRE", now_ms);
            }
        } else {
            s_state.uv_sun_sec = 0U;
            s_state.uv_alert_active = false;
        }
        /* Multi-Alarms check */
        if (s_state.seconds == 0U) {
            for (uint8_t ai = 0U; ai < SW_ALARMS_MAX; ai++) {
                if (s_state.alarms[ai].enabled &&
                    (s_state.hours == s_state.alarms[ai].hour) &&
                    (s_state.minutes == s_state.alarms[ai].min)) {
                    Sensors_PlayHaptic(s_hi2c, 52U);
                    SmileWatch_TriggerHaptic(now_ms, 280U);
                }
            }
        }
        /* Resting Tachycardia Alert (>105 BPM while still for 10 min) */
        if (!s_state.sport_active && sample.imu_still && (s_state.heart_bpm > 105U) && s_state.hr_measuring) {
            if (s_state.tachy_sec < 600U) {
                s_state.tachy_sec++;
            } else if (!s_state.tachy_alert_active) {
                s_state.tachy_alert_active = true;
                if (!SmileWatch_IsNightQuiet()) {
                    Sensors_PlayHaptic(s_hi2c, 14U);
                    SmileWatch_TriggerHaptic(now_ms, 150U);
                }
            }
        } else {
            s_state.tachy_sec = 0U;
            s_state.tachy_alert_active = false;
        }

        /* Smart Wake-Up (-20 min window, triggers outside Deep Sleep) */
        if (s_state.alarm_enabled && s_state.smart_wake_enabled &&
            !s_state.smart_wake_triggered && (s_state.seconds == 0U)) {
            uint16_t now_min   = (uint16_t)((uint16_t)s_state.hours * 60U + (uint16_t)s_state.minutes);
            uint16_t alarm_min = (uint16_t)((uint16_t)s_state.alarm_hour * 60U + (uint16_t)s_state.alarm_min);
            uint16_t delta_min = (uint16_t)((alarm_min - now_min + 1440U) % 1440U);
            if ((delta_min >= 1U) && (delta_min <= 20U) && (s_state.sleep_stage != 2U)) {
                s_state.smart_wake_triggered = true;
                s_state.current_screen       = SW_SCREEN_SMART;
                s_state.sub_view             = 1U;
                s_state.last_activity_ms     = now_ms;
                if (!s_state.display_awake && !s_state.survival_mode) {
                    s_state.display_awake = true;
                    OLED_PowerOn();
                    OLED_Init(s_hi2c);
                }
                Sensors_PlayHaptic(s_hi2c, 52U);
                SmileWatch_TriggerHaptic(now_ms, 180U);
            }
        }

        if (s_state.alarm_enabled &&
            (s_state.hours == s_state.alarm_hour) &&
            (s_state.minutes == s_state.alarm_min) &&
            (s_state.seconds == 0U)) {
            s_state.current_screen   = SW_SCREEN_SMART;
            s_state.sub_view         = 1U;
            s_state.last_activity_ms = now_ms;
            if (!s_state.display_awake && !s_state.survival_mode) {
                s_state.display_awake = true;
                OLED_PowerOn();
                OLED_Init(s_hi2c);
            }
            SmileWatch_TriggerHaptic(now_ms, 300U);
        }
    }

    Miyota_Task(&s_miyota, now_ms);

#if 0 /* Bench test mode: keep OLED awake continuously */
    if (s_state.display_awake && ((now_ms - s_state.last_activity_ms) >= SW_OLED_TIMEOUT_MS)) {
        s_state.display_awake = false;
        OLED_PowerOff();
        SmileWatch_SyncMiyotaWithPillPause();
        /* Power-saving: cut +5V_HR boost when screen sleeps outside active sport/HRR60 */
        if (!s_state.sport_active && !s_state.hrr_active) {
            HAL_GPIO_WritePin(HR_5V_EN_GPIO_Port, HR_5V_EN_Pin, GPIO_PIN_RESET);
        }
    }
#endif

    BLE_SmileWatch_Poll(now_ms);

    if ((now_ms - s_last_render_ms) >= 100UL) {
        s_last_render_ms = now_ms;
        if (s_state.chrono_running) {
            s_state.chrono_tenths++;
        }
        if (s_state.display_awake) {
            if (s_state.menu_anim_ticks > 0U) {
                s_state.menu_anim_ticks--;
            }
            s_state.ppg_phase = (uint8_t)((s_state.ppg_phase + 1U) % 22U);
            SmileWatch_RenderCurrentScreen();
        }
    }
}

SW_SystemState_t* SmileWatch_GetState(void)
{
    return &s_state;
}

Miyota_Handle_t* SmileWatch_GetMiyota(void)
{
    return &s_miyota;
}

I2C_HandleTypeDef* SmileWatch_GetI2c(void)
{
    return s_hi2c;
}

void SmileWatch_SyncMiyota(void)
{
    SmileWatch_SyncMiyotaWithPillPause();
}
