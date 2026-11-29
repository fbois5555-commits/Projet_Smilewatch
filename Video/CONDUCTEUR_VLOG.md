# 🎬 Conducteur Vlog / Documentaire — SmileWatch

> **Format :** Documentaire / Vlog maker chronologique (durée libre ~45–60 min+, rythmée par chapitres)  
> **Deadline cible :** 20 janvier 2027  
> **Fil rouge :** *Construire de zéro une montre hybride étanche, biomédicale et sans application propriétaire — avec toutes les vraies galères de conception, de commande usine et d’assemblage.*

---

## 🎯 Les 2 Grands Arcs Dramatiques

1. **Arc 1 — La refonte technique V1 → V2.1 :** Pourquoi la première version ne suffisait pas (passage du `STM32WB5MMG` au `STM32WB55`, routage RF 50 Ω sur 6 couches, abandon de l’époxy argent pour une carrure 316L flottante).
2. **Arc 2 — Les galères de commande & de fabrication (JLCPCB & sous-traitance) :** La réalité brutale du passage du schéma à l’usine (rotations SMT, composants en rupture, stackup à ~100 € d’écart, pièces qui arrivent au compte-gouttes : carrures SLM en attente, PCB Cadran & Capteur en retard, joints toriques à recommander).

---

## 📖 Découpage Chronologique (6 Actes)

### Acte 1 — L’Idée folle & les Contraintes (Avril 2026)
*À tourner en face-cam + captures `README.md` / `Media/`.*
- **Le pitch :** Une vraie montre à aiguilles (`Miyota 2035`), un micro-OLED caché (`CH1115`), des capteurs médicaux (`MAX30101` + `TMP117`), recharge sans fil Qi, étanche — et **zéro app mobile** grâce aux profils Bluetooth SIG standards (`CTS`, `ANCS`, `HRS`, `HTS`, `BAS`).
- **Les premiers choix (5–15 avril) :** Épluchage des datasheets, premiers paniers Mouser, début de la 3D.
- **Visuels du repo à utiliser :** `Media/Photo_général.png`, `Media/Vue_éclatée.png`, `Media/Vue_transparente.png`.

### Acte 2 — La Mécanique dans le détail (SolidWorks & Choix d’Architecture)
*À tourner sur SolidWorks (`3D/Montre.SLDASM`) + face-cam + animations `3D/Montre.mp4`.*
- **Comment tout a été dessiné :** L’enfer de l’empilement (2 PCBs, batterie `LIR3048` 4.90 mm, bobine Qi, Miyota 2035, écran OLED avec nappe repliée).
- **L’évolution chassage → clipsage :** Pourquoi et comment tu es passé d’un chassage classique au **clipsage de la base résine SLA** (effort 50–100 N, risque de cisailler le joint torique, nécessité d’une cale d’appui `posage O4`).
- **Le Pont Thermique dans son intégralité :**
  - Comment mesurer la température cutanée à ±0.1 °C (`TMP117`) à travers un boîtier étanche.
  - Le disque thermique traversant (Acier 316L décolleté / cuivre nickelé-doré) + le pad élastomère (`Bergquist`) avec sa fenêtre critique de **20 à 30 % de compression** (sous 10 % = mauvais contact ; au-dessus de 40 % = risque de fissurer le PCB ou d’arracher le boîtier DFN du TMP117).
- **Le maintien du Miyota 2035 :** Pourquoi zéro colle UV (capillarité fatale dans les engrenages) et maintien isostatique.

### Acte 3 — Électronique V1 → V2 & Les Galères JLCPCB (Juin – Nov 2026)
*À tourner sur KiCad (`Kicad/Carte_V1` et `Kicad/Carte_V2`) + captures des fichiers de prod / suivi.*
- **La claque de la relecture (juin–sept) :** Passage à la V2/V2.1 (`STM32WB55` WLCSP-100 pas 0.4 mm, boost `TPS61023`, LDOs `TPS7A02` 25 nA, suppression des LEDs de debug par manque de place).
- **L’arbitrage RF & Carrure flottante :** Abandon de l’époxy conductrice à l’argent, keep-out 6 couches sous l’antenne `2450AT`, ligne coplanaire 50 Ω à `0.135 mm`.
- **Le sprint « GO USINE » et les galères JLCPCB (12–23 nov) :**
  - Le choix du stackup `JLC06081H-2116` (~100 € moins cher que `2313`).
  - **L’erreur qui coûte cher évitée de justesse :** Rotation de `IC3` (`TPS61023`) à corriger à `293.2°` (`+180°`) dans `positions.csv`.
  - Le retrait manuel du connecteur Samtec `J1` de la BOM pour le souder à la main à la fin.
  - Les remplacements de dernière minute pour rupture de stock (`Q3` → `DMN2028UFU-13`, `C47` en `0201`, `Cadran.zip` à 192 segments).
  - La validation finale `#W2026112203094487`… et l’attente des PCBs Cadran & Capteur, des carrures SLM et des joints toriques à racheter.

### Acte 4 — Le Cerveau & le Zéro-App (Firmware & Simulateur)
*À tourner en capture d’écran (`Code/SmileWatch1`, `simulateur_montre.html`, `smilewatch_web.html`).*
- **Dual-Core STM32WB55 :** Cortex-M4 (algo, moteur, UI) + Cortex-M0+ (stack BLE 5.4).
- **Le hack du Miyota 2035 :** Piloter une bobine 1.55 V directement en GPIO 3.3 V avec freinage électrodynamique (`LOW-LOW`) et pause mécanique des aiguilles devant l’OLED (`:24..:35`).
- **Démo live :** Montrer les 27 vues sur `simulateur_montre.html` et la synchro/export Strava via `smilewatch_web.html`.

### Acte 5 — L’Atelier : Assemblage & « Point de non-retour » (Vlog temps réel)
*À filmer au fur et à mesure de l’arrivée des pièces (Décembre 2026).*
- **Réception des manquants :** Déballage des carrures 316L, nouveaux joints toriques, PCB Cadran & PCB Capteur.
- **Tests mécaniques à blanc :** Taraudage des boutons, test de clipsage de la base SLA au posage O4, vérification compression pad thermique.
- **Micro-soudures critiques :** Nappe OLED 14 broches (pas 0.62 mm), languettes de la bobine Miyota (jamais les fils de 15 µm !), disque Kapton sur la bobine Qi.
- **Test électrique 100 % à plat** avant de souder et d’araser le peigne THT Samtec (**le vrai point de non-retour**).
- **Fermeture :** Chassage du saphir, collage UV du verre minéral 12 mm, graissage du joint torique et clipsage final sous presse.

### Acte 6 — L’Épreuve du Réel & Bilan (Fin Décembre – Janvier 2027)
*À filmer en vlog terrain.*
- **Test d’étanchéité à sec** chez l’horloger parisien (*Witschi Proofmaster*, zéro risque de noyer l’électronique).
- **Premier flash Tag-Connect** & connexion native iOS/Android sans application.
- **Tests au poignet :** Cardio/SpO2, température cutanée via le pont thermique, vibrations haptiques, autonomie.
- **Conclusion :** Ce qui a marché, ce qui a cassé, et ce que tu ferais différemment sur une V3.
