/**
  ******************************************************************************
  * @file           : miyota_l476rg_test.c
  * @brief          : Banc de test Miyota 2035 sur NUCLEO-L476RG (STM32CubeIDE)
  *
  * Câblage sur la Nucleo-L476RG (connecteurs Arduino, SANS résistance) :
  *   - Bobine Miyota H+  -> PA7 (Arduino D11)
  *   - Bobine Miyota H-  -> PB5 (Arduino D4)
  *   - Bouton bleu B1    -> PC13 (natif Nucleo, actif à l'état BAS)
  *   - LED verte LD2     -> PA5  (natif Nucleo)
  *   - UART2 ST-Link     -> PA2/PA3 (115200 bauds, logs optionnels)
  *
  * Pilotage direct 3.3V (zéro composant externe) :
  *   Impulsions courtes (8-12 ms, défaut 10 ms) + freinage électrodynamique LOW-LOW.
  *
  * Contrôles :
  *   - Appui court sur B1 : changer de mode de test
  *       Mode 0 : 1 Hz   (tic-tac normal, défaut 10 ms)
  *       Mode 1 : 10 Hz  (avance rapide modérée)
  *       Mode 2 : 22 Hz  (rattrapage rapide, MIYOTA_FAST_PERIOD_MS = 45 ms)
  *       Mode 3 : Rafale de 60 pas à 22 Hz
  *       Mode 4 : Pause / Frein électrodynamique (LOW-LOW)
  *   - Appui long sur B1 (> 800 ms) : ajuster la durée d'impulsion 3.3V
  *       6 ms -> 8 ms -> 10 ms -> 12 ms -> 15 ms
  ******************************************************************************
  */

#include "main.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Mettre à 1 si USART2 (huart2) est activé dans CubeMX (actif par défaut sur NUCLEO-L476RG) */
#define USE_UART_LOG    1

#if USE_UART_LOG
extern UART_HandleTypeDef huart2;
#endif

/* Broches Miyota sur NUCLEO-L476RG (identiques à Carte_V2 : PA7 et PB5) */
#define MIYOTA_HP_PORT  GPIOA
#define MIYOTA_HP_PIN   GPIO_PIN_7   /* Arduino D11 */
#define MIYOTA_HM_PORT  GPIOB
#define MIYOTA_HM_PIN   GPIO_PIN_5   /* Arduino D4  */

/* Bouton B1 et LED LD2 natifs de la NUCLEO-L476RG */
#ifndef B1_GPIO_Port
#define B1_GPIO_Port    GPIOC
#define B1_Pin          GPIO_PIN_13
#endif
#ifndef LD2_GPIO_Port
#define LD2_GPIO_Port   GPIOA
#define LD2_Pin         GPIO_PIN_5
#endif

typedef enum {
    TEST_MODE_1HZ = 0,
    TEST_MODE_10HZ,
    TEST_MODE_22HZ,
    TEST_MODE_BURST_60,
    TEST_MODE_PAUSE,
    TEST_MODE_COUNT
} MiyotaTestMode_t;

static const char *mode_names[TEST_MODE_COUNT] = {
    "1 Hz (Normal)",
    "10 Hz (Rapide)",
    "22 Hz (Catch-up)",
    "Rafale 60 pas @ 22 Hz",
    "Pause (Frein LOW-LOW)"
};

/* Impulsions calibrées pour mouvement propre en direct 3.3V (défaut = 10 ms) */
static const uint32_t pulse_presets_ms[] = { 6U, 8U, 10U, 12U, 15U };
#define NUM_PULSE_PRESETS  (sizeof(pulse_presets_ms) / sizeof(pulse_presets_ms[0]))
#define DEFAULT_PULSE_IDX  2U  /* 10 ms */

static void Log_Print(const char *msg)
{
#if USE_UART_LOG
    HAL_UART_Transmit(&huart2, (uint8_t *)msg, (uint16_t)strlen(msg), 50U);
#else
    (void)msg;
#endif
}

static void Miyota_Test_GpioInit(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    /* Frein LOW-LOW avant activation en sortie */
    HAL_GPIO_WritePin(MIYOTA_HP_PORT, MIYOTA_HP_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MIYOTA_HM_PORT, MIYOTA_HM_PIN, GPIO_PIN_RESET);

    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;

    GPIO_InitStruct.Pin = MIYOTA_HP_PIN;
    HAL_GPIO_Init(MIYOTA_HP_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = MIYOTA_HM_PIN;
    HAL_GPIO_Init(MIYOTA_HM_PORT, &GPIO_InitStruct);

    /* LD2 (PA5) */
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
    GPIO_InitStruct.Pin = LD2_Pin;
    HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

    /* B1 (PC13) en entrée */
    GPIO_InitStruct.Pin  = B1_Pin;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);
}

static void Miyota_BrakeLowLow(void)
{
    HAL_GPIO_WritePin(MIYOTA_HP_PORT, MIYOTA_HP_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(MIYOTA_HM_PORT, MIYOTA_HM_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);
}

/**
  * @brief Exécute un pas Lavet bloquant (impulsion calibrée + frein LOW-LOW)
  */
static void Miyota_StepBlocking(uint8_t *next_polarity, uint32_t pulse_ms)
{
    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET);

    if (*next_polarity == 0U) {
        HAL_GPIO_WritePin(MIYOTA_HP_PORT, MIYOTA_HP_PIN, GPIO_PIN_SET);
        HAL_GPIO_WritePin(MIYOTA_HM_PORT, MIYOTA_HM_PIN, GPIO_PIN_RESET);
        *next_polarity = 1U;
    } else {
        HAL_GPIO_WritePin(MIYOTA_HP_PORT, MIYOTA_HP_PIN, GPIO_PIN_RESET);
        HAL_GPIO_WritePin(MIYOTA_HM_PORT, MIYOTA_HM_PIN, GPIO_PIN_SET);
        *next_polarity = 0U;
    }

    HAL_Delay(pulse_ms);
    Miyota_BrakeLowLow();
}

/**
  * @brief Boucle principale de test à appeler depuis main() après SystemClock_Config()
  */
void Miyota_L476RG_TestRun(void)
{
    Miyota_Test_GpioInit();
    Miyota_BrakeLowLow();

    MiyotaTestMode_t mode = TEST_MODE_1HZ;
    uint8_t  polarity     = 0U;
    uint8_t  pulse_idx    = DEFAULT_PULSE_IDX; /* 10 ms par défaut */
    uint32_t last_step_ms = HAL_GetTick();
    uint16_t burst_rem    = 0U;

    /* Gestion bouton B1 (anti-rebond + détection appui court / long) */
    bool     btn_prev     = false;
    uint32_t btn_down_ms  = 0U;
    bool     long_handled = false;

    char buf[96];
    Log_Print("\r\n=== Test Miyota 2035 sur NUCLEO-L476RG ===\r\n");
    snprintf(buf, sizeof(buf), "Mode: %s | Impulsion: %lu ms\r\n",
             mode_names[mode], (unsigned long)pulse_presets_ms[pulse_idx]);
    Log_Print(buf);

    while (1) {
        uint32_t now = HAL_GetTick();
        bool btn_pressed = (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET);

        /* Front descendant : appui détecté */
        if (btn_pressed && !btn_prev) {
            btn_down_ms  = now;
            long_handled = false;
        }
        /* Maintien > 800 ms : appui long -> change la durée d'impulsion */
        else if (btn_pressed && !long_handled && ((now - btn_down_ms) >= 800U)) {
            long_handled = true;
            pulse_idx = (uint8_t)((pulse_idx + 1U) % NUM_PULSE_PRESETS);
            snprintf(buf, sizeof(buf), "-> Impulsion: %lu ms\r\n",
                     (unsigned long)pulse_presets_ms[pulse_idx]);
            Log_Print(buf);
        }
        /* Relâchement après appui court -> change le mode */
        else if (!btn_pressed && btn_prev && !long_handled && ((now - btn_down_ms) >= 35U)) {
            mode = (MiyotaTestMode_t)((mode + 1U) % TEST_MODE_COUNT);
            burst_rem = (mode == TEST_MODE_BURST_60) ? 60U : 0U;
            last_step_ms = now;
            snprintf(buf, sizeof(buf), "-> Mode: %s\r\n", mode_names[mode]);
            Log_Print(buf);
        }
        btn_prev = btn_pressed;

        /* Exécution du mode courant */
        uint32_t period_ms = 0U;
        uint32_t active_pulse_ms = pulse_presets_ms[pulse_idx];
        switch (mode) {
            case TEST_MODE_1HZ:         period_ms = 1000U; break;
            case TEST_MODE_10HZ:        period_ms = 100U;  break;
            case TEST_MODE_22HZ:        period_ms = 45U;   break;
            case TEST_MODE_BURST_60:    period_ms = (burst_rem > 0U) ? 45U : 0U; break;
            case TEST_MODE_PAUSE:
            default:                    period_ms = 0U;    break;
        }

        /* Sécurité : l'impulsion ne doit jamais dépasser la période - 5 ms */
        if ((period_ms > 5U) && (active_pulse_ms >= period_ms)) {
            active_pulse_ms = period_ms - 5U;
        }

        if ((period_ms > 0U) && ((now - last_step_ms) >= period_ms)) {
            last_step_ms = now;
            Miyota_StepBlocking(&polarity, active_pulse_ms);

            if (mode == TEST_MODE_BURST_60 && burst_rem > 0U) {
                burst_rem--;
                if (burst_rem == 0U) {
                    Log_Print("Rafale 60 pas terminee.\r\n");
                }
            }
        }
    }
}
