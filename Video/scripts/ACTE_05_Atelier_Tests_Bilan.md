# 🎙️ ACTE 5 & 6 — L’Atelier (« Point de Non-Retour »), Étanchéité à Sec & Bilan (~45 minutes)

> **Note de tournage :** Ces deux actes seront tournés **en vrai mode vlog** dès réception des carrures SLM 316L, des joints toriques et des PCBs Cadran & Capteur. Les répliques ci-dessous servent de guide pour tes explications face caméra et en voix off par-dessus les macros d’atelier.

---

## 5.1 Réception des Pièces Manquantes & Contrôle Mécanique à Blanc (00:00 – 12:00)

`[VLOG LIVE — Unboxing devant la caméra]`
- Déballage des **carrures Acier 316L SLM + reprise CNC**, des nouveaux **joints toriques**, du **cadran PCB FR4 0.4 mm**, et de la **carte capteurs V2**.
- **Ce qu’il faut montrer et expliquer à l’écran :**
  - Inspection des portées usinées CNC (gorge du saphir, épaulement de la base).
  - **Taraudage des passages de boutons** (M1.0 / M1.2 / M1.4) et essai à sec des poussoirs étanches `Alps SKSLLAE010`.
  - **Test de clipsage à blanc** de la base résine SLA avec le nouveau joint torique et le **posage O4** sous la petite presse / étau à mors téflon (vérifier l’effort 50–100 N sans cisailler le joint).
  - Vérification de la compression du **pad thermique** (20–30 %) entre le disque 316L et le `TMP117`, et du maintien isostatique du Miyota 2035.

---

## 5.2 Les Micro-Soudures Critiques & Le Banc de Test à Plat (12:00 – 25:00)

`[VLOG LIVE + MACRO ÉTABLI]`
1. **Soudure de la nappe OLED 14 broches (pas 0.62 mm) :**  
   `[VOIX OFF]` « Pas de connecteur mécanique ici : la nappe souple sans raidisseur se soude directement à plat sur les 14 pastilles du PCB supérieur, puis on la replie proprement sous le cadran FR4 avec sa fenêtre acrylique. »
2. **Soudure du Miyota 2035 :**  
   `[VOIX OFF]` « Règle vitale : les fils de la bobine font 15 µm, ils fondent instantanément si on les touche au fer. On soude uniquement sur les deux languettes métalliques du châssis vers les pastilles de 1 mm du PCB. »
3. **Module inférieur :** Mise en place du disque thermique 316L, pad élastomère, bobine Qi collée + **disque isolant Kapton** obligatoire, insertion de la `LIR3048` dans le contact latéral Harwin + calage Poron, centrage du **masque Kapton noir 120 µm** sur le `MAX30101`.
4. **Le Banc de Test à Plat (avant le point de non-retour) :**  
   `[FACE-CAM]` « Avant de souder les deux cartes ensemble définitivement, on branche le câble **Tag-Connect TC2030** (6 broches à ressorts sans embase), on flashe le firmware, et on vérifie **100 % de la chaîne électrique à plat** : OLED, I2C, `TMP117`, `MAX30101`, `LSM6DSOX`, `VEML6030`, vibreur haptique et moteur Miyota. »

---

## 5.3 Le « Point de Non-Retour » & La Fermeture Étanche (25:00 – 33:00)

`[VLOG LIVE — Tension maximale à l’atelier]`
- Insertion du **connecteur THT Samtec** entre la carte mère et la carte capteurs, soudure par le dessous et **arasage des broches à ras** (`[FACE-CAM]` : *« À partir de cette seconde, on ne peut plus ouvrir la montre sans dessoudage destructif »*).
- Pose des aiguilles des heures et des minutes à **midi pile (`12:00`)**.
- **Chassage de la glace saphir** sur son joint Téflon/Hytrel à la presse d’établi avec la cale **posage O4** glissée par-dessous, puis retrait du posage O4.
- **Collage UV** de la fenêtre inférieure en verre minéral optique 12 mm (cordon continu contrôlé à la loupe horlogère).
- Graissage léger du joint torique au silicone horloger et **clipsage final de la base** à la presse douce jusqu’au clic franc.

---

## 6.1 Le Test d’Étanchéité à Sec chez l’Horloger Parisien (33:00 – 40:00)

`[VLOG LIVE — Déplacement + Boutique Horloger à Paris]`
`[FACE-CAM]`
« Hors de question de jeter nos deux seuls prototypes dans un verre d’eau ! Si une micro-fuite existe, on noie toute l’électronique. On va donc utiliser la vraie méthode horlogère : le **test d’étanchéité à sec par déformation sous pression d’air** sur une machine *Witschi Proofmaster* (3 à 5 bars). Zéro goutte d’eau : la cloche mesure la micro-déformation du boîtier. Si ça passe, la montre est officiellement certifiée pour la douche et la piscine, avec ticket imprimé. Si ça fuit, c’est juste de l’air qui rentre, zéro dégât. »

*(Capturer le test en direct + le verdict sur le ticket imprimé !)*

---

## 6.2 Tests Réels au Poignet & Bilan Final (40:00 – 45:00+)

`[VLOG LIVE — Poignet + Smartphone]`
- Appairage natif iOS / Android **sans application** : synchro de l’heure (`CTS`) + rattrapage automatique des aiguilles, première notification sur l’OLED (`ANCS`), cardio dans Apple Santé (`HRS`), température (`HTS`), test recharge sur socle Qi.
- **Bilan honnête face caméra :** Ce qui a fonctionné du premier coup, les galères les plus dures depuis avril, et ce que je changerais pour une éventuelle V3.
