# Test Miyota 2035 sur NUCLEO-L476RG

Code autonome pour valider le piratage du mouvement **Miyota 2035** (pistes coupées + fils soudés sur les plots de la bobine) avant de passer sur `Carte_V2` (`STM32WB55`).

## 1. Câblage sur la NUCLEO-L476RG (direct, sans résistance)

| Signal Miyota | Broche STM32L476RG | Connecteur Arduino | Remarque |
| :--- | :--- | :--- | :--- |
| Bobine `H+` | `PA7` | `D11` | Même broche que `Carte_V2` |
| Bobine `H-` | `PB5` | `D4` | Même broche que `Carte_V2` |
| Bouton `B1` | `PC13` | — | Natif sur la Nucleo |
| LED `LD2` | `PA5` | — | Natif sur la Nucleo |

> **Pilotage direct 3.3V (zéro composant) :** le code envoie par défaut des impulsions courtes de **10 ms** (réglables entre **8 et 12 ms**), suivies d'un freinage électrodynamique `LOW-LOW` pour éviter tout rebond du rotor.

## 2. Intégration dans STM32CubeIDE

1. Créer un projet STM32CubeIDE pour la carte **NUCLEO-L476RG** (garder la config par défaut des périphériques pour avoir `USART2` / `huart2` à 115200 bauds, ou passer `USE_UART_LOG` à `0` dans `miyota_l476rg_test.c`).
2. Copier [miyota_l476rg_test.c](miyota_l476rg_test.c) dans `Core/Src/`.
3. Dans `Core/Src/main.c`, déclarer le prototype et appeler `Miyota_L476RG_TestRun()` juste avant le `while (1)` :

```c
void Miyota_L476RG_TestRun(void);

int main(void)
{
  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_USART2_UART_Init(); /* Optionnel si USE_UART_LOG = 0 */

  Miyota_L476RG_TestRun();
  while (1) {}
}
```

## 3. Utilisation pendant le test

- **Appui court sur `B1` (bouton bleu)** : change le mode :
  1. `1 Hz` (tic-tac normal, 1 pas/s)
  2. `10 Hz` (avance rapide modérée)
  3. `22 Hz` (`45 ms` entre pas, vitesse de rattrapage cible du firmware)
  4. `Rafale 60 pas @ 22 Hz` (fait exactement 1 tour de trotteuse pour vérifier qu'aucun pas n'est sauté)
  5. `Pause` (frein électrodynamique `LOW-LOW`)
- **Appui long sur `B1` (> 800 ms)** : ajuste la largeur d'impulsion directe 3.3V (`8 ms` → `9 ms` → `10 ms` → `11 ms` → `12 ms`).
