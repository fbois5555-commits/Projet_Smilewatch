# 🎙️ ACTE 4 — Le Cerveau, Le Code & Les Algorithmes Embarqués (~35 minutes)

---

## 4.1 Architecture Dual-Core & Découpage du Code (`Code/SmileWatch1/`) (00:00 – 07:00)

`[CAPTURE — STM32CubeIDE + fichiers Core/Src/ : main.c, ble_smilewatch.c, miyota_driver.c, oled_ch1115.c, sensors_driver.c, smilewatch_ui.c, flash_storage.c]`

`[VOIX OFF]`
« Côté logiciel, le `STM32WB55` est en réalité **deux processeurs dans la même puce** :
- Un **ARM Cortex-M0+** entièrement dédié à la radio Bluetooth 5.4 et aux profils standards (`CTS`, `ANCS`, `HRS`, `HTS`, `BAS`, `HID`, `OTA`).
- Un **ARM Cortex-M4 à 64 MHz** qui fait tourner tout notre applicatif : le moteur des aiguilles, les capteurs, l’interface écran et le stockage en Flash. Les deux cœurs discutent entre eux via une boîte aux lettres matérielle appelée **IPCC**.

Pour garder un code propre et modulaire, j’ai découpé le firmware en six briques bien distinctes : `ble_smilewatch.c` pour la radio, `miyota_driver.c` pour l’horlogerie, `oled_ch1115.c` pour l’afficheur, `sensors_driver.c` pour les capteurs biomédicaux, `smilewatch_ui.c` pour la machine à états des menus, et `flash_storage.c` pour l’historique local. »

---

## 4.2 Le Hack du Mouvement Miyota 2035 (`miyota_driver.c`) (07:00 – 14:00)

`[ANIM #5 — anim_05_miyota_lavet.html]`

`[VOIX OFF sur l’animation]`
« Comment pilote-t-on un mouvement à quartz d’horlogerie depuis un microcontrôleur ? Un Miyota 2035 possède un **moteur pas-à-pas Lavet** prévu pour une pile de `1.55 V`, avec une bobine de `2.8 kΩ`. Pour avancer d’une seconde, il faut inverser la polarité à chaque pas : `+` / `-` aux secondes paires, puis `-` / `+` aux secondes impaires.

Attention au piège : pas question de mettre un pont diviseur de tension classique vers la masse ! Comme la commande est bipolaire, un pied à la masse casserait la symétrie et créerait des fuites constantes. On utilise donc directement deux broches GPIO du STM32 en `3.3 V`. Comme la tension est double, le courant est double (~1.18 mA) : pour ne pas saturer ou faire rebondir le rotor contre les encoches du stator, on réduit simplement la durée d’impulsion à **8–12 ms** (au lieu des 31.25 ms d’origine), ce qui donne exactement la même énergie magnétique (~39 µJ) !

Et le détail qui change tout entre deux secondes (pendant les 990 ms de repos) : au lieu de laisser les broches en haute impédance, on force **`H+ = 0V` et `H- = 0V` (`LOW-LOW`)**. En court-circuitant ainsi la bobine à la masse, n’importe quel choc au poignet induit un courant de Lenz qui freine instantanément le rotor : c’est le **freinage électrodynamique**, indispensable pour que les aiguilles ne tremblent jamais.

Et si vous consultez l’écran OLED entre **`:24` et `:35`** ? L’algorithme détecte que l’aiguille des minutes ou des secondes va passer devant la fenêtre OLED : il la met automatiquement en **pause mécanique** juste avant le bord, puis rattrape son retard à **32 Hz** dès que l’écran s’éteint ! »

---

## 4.3 Comment la Montre Mesure le Sommeil, la Santé & 19 Sports (`sensors_driver.c`) (14:00 – 27:00)

`[ANIM #9 — anim_09_sommeil_algorithmes.html]`

`[VOIX OFF sur l’animation]`
« Beaucoup de gens se demandent comment une montre sans écran tactile géant ni téléphone connecté arrive à analyser votre sommeil, votre stress ou vos séries de musculation. Voici exactement ce qui tourne dans `sensors_driver.c` :

1. **Cardio, SpO2 & Stress (`MAX30101`) :**
   Quand la montre lance une mesure, elle active dynamiquement le boost `+5V` (`TPS61023`). Le signal brut de la photodiode contient énormément de bruit (mouvements du bras, lumière ambiante). On le passe donc dans un **filtre passe-bande IIR** pour isoler uniquement la fréquence cardiaque (BPM). Pour la **SpO2** (oxygène sanguin), on compare le rapport d’absorption entre la LED **Rouge** et l’**Infrarouge** (l’hémoglobine oxygénée n’absorbe pas les mêmes longueurs d’onde). Et en mesurant la micro-variation de temps entre chaque battement — la **HRV (`RMSSD`)** — on en déduit votre niveau de **Stress** et votre **Body Battery**.
   Et bien sûr, on implémente une détection **On-Wrist** : si la montre est posée sur une table, elle coupe immédiatement les mesures optiques.

2. **Mesure du Sommeil & Réveil Doux (`-20 min`) :**
   La nuit, la montre fusionne trois signaux : l’immobilité prolongée sur l’accéléromètre, la baisse naturelle du rythme cardiaque au repos (**RHR**), et l’évolution de votre température cutanée via le **`TMP117`**.
   Lorsqu’une alarme est programmée, la montre ouvre une fenêtre de **20 minutes avant l’heure cible**. Dès qu’elle détecte des micro-mouvements caractéristiques d’une phase de **sommeil léger** dans cette fenêtre, elle déclenche le contrôleur haptique **`DRV2605L`** pour vous réveiller en douceur avant que vous ne replongiez en sommeil profond.

3. **Détection Pré-Maladie & Sécurité :**
   Chaque matin au réveil, le **Résumé Réveil** compare votre nuit à votre ligne de base : si votre température cutanée (`TMP117`) monte anormalement, couplée à une hausse du pouls au repos et une chute de la HRV, la montre vous alerte d’un début potentiel d’infection ou de surentraînement. Elle surveille aussi la **tachycardie au repos** (`> 105 BPM` immobile pendant 10 min) et intègre une **détection de chute** avec compte à rebours SOS de **10 secondes** et affichage de votre contact d’urgence `ICE`.

4. **19 Sports en Zéro-Clic grâce au Machine Learning Core (`LSM6DSOX`) :**
   Comment reconnaître la musculation, la natation ou le rameur sans vider la batterie ? Le capteur `LSM6DSOX` possède un **Machine Learning Core (MLC)** intégré : c’est un petit arbre de décision matériel qui tourne **directement à l’intérieur de la puce IMU**, pendant que le processeur principal STM32 dort en mode `STOP 2` !
   En musculation, il détecte les mouvements périodiques pour compter vos répétitions et lance automatiquement le chrono de repos entre les séries. En piscine (bassin 25 m), il détecte les poussées au mur pour compter vos longueurs et distingue même le crawl de la brasse. »

---

## 4.4 L’Écran 528 Octets, la Flash 365 Jours & Le Simulateur Web (`oled_ch1115.c`, `flash_storage.c`) (27:00 – 35:00)

`[CAPTURE — simulateur_montre.html + smilewatch_web.html]`

`[FACE-CAM + VOIX OFF]`
« Pour l’écran PMOLED `88×48` (`CH1115`), tout tient dans un *framebuffer* de seulement **528 octets en RAM**, envoyé en I2C par DMA pour ne pas bloquer le CPU. Un capteur de luminosité `VEML6030` ajuste automatiquement le contraste selon que vous soyez en plein soleil ou dans le noir, et le mode **Look-to-Wake** allume l’écran dès que vous tournez le poignet.

Côté interface, j’ai développé **9 écrans × 3 vues = 27 vues** complètes (avec même un mode dynamique `split_6h`, un chronomètre, un Pomodoro `25m/5m`, le double fuseau horaire, une lampe torche OLED et le guidage GPS Turn-by-Turn). Pour coder et tester tout ça avant même d’avoir le hardware dans les mains, j’ai écrit ce **simulateur complet dans le navigateur** (`simulateur_montre.html`).

Et toutes vos séances de sport et nuits de sommeil sont enregistrées en local dans un **buffer circulaire en mémoire Flash interne** capable de stocker **328 à 365 jours** d’historique. Si vous voulez exporter une séance vers **Strava** en `.TCX` ou `.CSV`, il suffit d’ouvrir la page statique **`smilewatch_web.html`** en **WebBLE** depuis n’importe quel navigateur Chrome/Edge — toujours 0 € et 0 app à installer ! »
