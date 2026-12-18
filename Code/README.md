# Code — Firmware STM32WB55, Bootloader BLE OTA & SmileWatch Studio

Ce dossier regroupe le firmware embarqué C pour le **STM32WB55** (`Carte_V2`), le bootloader de mise à jour sans fil Bluetooth LE (**FOTA**) et les outils PC de pilotage en direct.

## Contenu du Dossier

- **`SmileWatch1/`** — Firmware applicatif principal (`0x08007000`, `LENGTH = 484K`, tag OTA `0x94448A29`) :
  - `Core/Src/main.c` : Horloges `HSE 32 MHz` (`Y1`) + `LSE 32.768 kHz` (`Y2`), `I2C1` (400 kHz), `ADC1_IN13` (`PC4` VBAT avec `VREFBUF` 2,50 V), `IPCC`, `RTC` et séquenceur `STM32_WPAN`.
  - `Core/Src/smilewatch_ui.c` & `Core/Src/smilewatch_ux.c` : Ergonomie à **6 écrans pleine largeur** (`Accueil`, `Santé`, `Sport`, `Temps`, `Outils`, `Réglages`), menus déroulants 3 lignes à bandeau blanc inversé (`≤ 4 lignes`), logique 2 boutons (**`S2` haut = Défiler / Retour**, **`S1` bas = Entrer / Valider / Start-Stop**), podomètre/chute SOS, contraste auto `VEML6030`, 19 sports triables via BLE et entrée `STM_OTA` (`S1+S2` 5 s, `Réglages > Mise à jour` ou commande BLE).
  - `Core/Src/oled_ch1115.c` : Driver PMOLED `88×48` (`CH1115`, I2C `0x3C`), rotation 180° et centrage matériel.
  - `Core/Src/sensors_driver.c` : Drivers I2C1 (`LSM6DSOX`, `VEML6030`, `DRV2605L`, `TMP117`, `MAX30101`).
  - `Core/Src/miyota_driver.c` : Pilotage bipolaire du mouvement analogique Miyota 2035 (`PA7`/`PB5`).
  - `Core/Src/flash_storage.c` : Sauvegarde non-volatile en **Page 127 (`0x0807F000`, 4 Ko)**.
  - `Core/Src/ble_smilewatch.c` & `STM32_WPAN/App/app_ble.c` : Publicité BLE **`SmileWatch`**, **Bonding Just-Works**, profils BLE SIG natifs (**`HID 0x1812`** média/photo, **`BAS 0x180F`**, **`DIS 0x180A`**, **`HRS 0x180D`**, **`CTS 0x1805`**), **Client GATT iOS `CTS + ANCS`** (synchro heure et notifications natives iPhone), et service GATT custom `534D5730-0001-4C45-8000-00805F9B34FB` (télémétrie live 20 octets, synchro heure, configuration, test haptique, changement d'écran, tri 19 sports et reboot OTA).
  - `Makefile` : Compilation directe GCC (`make -j12 all`) générant `Debug/SmileWatch1.elf` et `Debug/SmileWatch1.bin`.
- **`BLE_Ota_SmileWatch/`** — Bootloader BLE OTA (`0x08000000`, secteurs `0..6`, publicité **`STM_OTA`** à `+6 dBm`), compatible redémarrage logiciel SRAM1 (`0x20000000`) ou maintien de `S2` (`PC5`) à la mise sous tension.
- **`smilewatch_manager.py`** — **SmileWatch Studio** (`python Code/smilewatch_manager.py`, interface locale sur `http://127.0.0.1:8765`) :
  - Connexion BLE en direct à `SmileWatch`, suivi temps réel des capteurs (`IMU`, `ALS`, `DRV2605L`, `FLASH`, `TMP117`, `MAX30101`), pas, lux, batterie et heure.
  - Synchronisation de l'heure PC en 1 clic, bascule des réglages Config `9A` avec sauvegarde Flash, test du vibreur et **mise à jour firmware OTA en 1 clic**.
- **`flash_ble_ota.py`** — Script CLI de flashage Bluetooth OTA (`python Code/flash_ble_ota.py Code/SmileWatch1/Debug/SmileWatch1.bin`).
