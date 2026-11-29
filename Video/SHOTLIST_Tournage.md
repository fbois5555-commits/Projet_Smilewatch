# 🎥 Shot List & Rétroplanning — SmileWatch (Deadline 20 Janvier)

> **Principe :** On filme tout ce qui est **déjà possible dès cette semaine** (rétrospective + pièces déjà reçues + CAO) sans attendre les PCBs Cadran/Capteur ni les carrures, puis on vlog chaque arrivée et chaque étape d’assemblage en temps réel.

---

## 📦 Phase 1 : À filmer DÈS MAINTENANT (29 nov – 13 déc)
*Tu n’as pas besoin des carrures ni des derniers PCBs pour tourner 50 % du docu !*

### A. Plans physiques (avec les pièces déjà reçues)
- [ ] **Plan d’ouverture / Teaser :** Étalage propre de toutes les pièces déjà reçues sur le bureau (PCB carte mère, Miyota 2035, OLED, saphir, bobine Qi, batterie LIR3048, composants).
- [ ] **Macro pièces clés :** Gros plan sur la nappe 14 broches de l’OLED (pour montrer la taille minuscule), sur la bobine du Miyota, et sur le `STM32WB55` / carte mère PCBA reçue.
- [ ] **Vlog commande manquante :** Face-cam courte où tu expliques l’état actuel réel : *"J’ai reçu ça, mais j’attends encore les carrures 316L, les PCBs Cadran/Capteur, et il faut que je rachète des joints toriques."*

### B. Captures d’écran & Explications techniques (« Ce qu’il faut refaire »)
- [ ] **SolidWorks (`3D/`) :**
  - Tour complet de l’assemblage `Montre.SLDASM` + coupe transversale pour montrer le manque de place.
  - Zoom dédié sur le **passage du chassage au clipsage** (gorge du joint torique, effort axial, cale `posage O4`).
  - Zoom dédié sur le **pont thermique complet** (`Pont_thermique` + `Pad_thermique` + `TMP117` sur la carte capteur).
- [ ] **KiCad & Galères JLCPCB (`Kicad/Carte_V1` vs `Carte_V2`) :**
  - Comparaison visuelle V1 vs V2 (pourquoi le changement de architecture).
  - Montrer `positions.csv` et l’histoire de la rotation `IC3` (`+180°`).
  - Montrer la ligne RF 50 Ω (`0.135 mm`) et la zone keep-out de l’antenne.
  - Montrer l’interface/historique commande JLCPCB (ruptures de stock, retrait de `J1` Samtec, validation `#W2026112203094487`).
- [ ] **Firmware & Simulateur :**
  - Capture de `simulateur_montre.html` (montrer les 27 vues + la pause des aiguilles `:24..:35`).
  - Capture de `smilewatch_web.html` et du code `Code/SmileWatch1` (pilotage moteur Miyota).

---

## 🔧 Phase 2 : À filmer DÈS RÉCEPTION des pièces manquantes (Décembre)
*Règle d’or : ne jamais déballer ou assembler hors caméra.*

- [ ] **Unboxing carrures SLM 316L :** Première prise en main, inspection visuelle des portées usinées, état de surface.
- [ ] **Réception nouveaux joints toriques + PCB Cadran + PCB Capteur :** Plan macro du cadran FR4 0.4 mm et de la carte capteur.
- [ ] **Tests mécaniques à blanc (avant toute soudure) :**
  - Passage des boutons et taraudage dans la carrure 316L.
  - Test d’emboîtement / clipsage de la base SLA avec le joint torique et le posage O4.
  - Vérification de l’épaisseur / compression du pad thermique (cible 20–30 %).
  - Vérification du maintien du Miyota 2035 dans la carrure/cadran.

---

## ⚡ Phase 3 : L’Assemblage & Tests (Fin Décembre – Début Janvier)
*Chaque étape critique = 1 plan large (vlog) + 1 plan serré (macro/établi).*

- [ ] **Soudure nappe OLED** (pas 0.62 mm) + repliement sous le cadran.
- [ ] **Soudure bobine Miyota** (sur les languettes châssis) + pose des aiguilles à midi pile.
- [ ] **Module inférieur :** Pose disque thermique, pad élastomère, bobine Qi + disque Kapton, batterie LIR3048 + Poron.
- [ ] **Banc de test à plat (avant soudure THT) :** Premier flash Tag-Connect + vérification I2C / écran / capteurs / moteur.
- [ ] **Point de non-retour :** Soudure du connecteur Samtec J1, arasage des broches, collage UV du verre minéral, chassage saphir à la presse, clipsage final de la base.
- [ ] **Le test d’étanchéité à sec :** Déplacement chez l’horloger parisien + passage sous cloche *Witschi Proofmaster* + verdict en direct.
- [ ] **Démos finales au poignet :** Connexion iOS/Android sans app, cardio, température, sport.

---

## 📅 Rétroplanning jusqu’au 20 Janvier

| Période | Objectif Principal |
| :--- | :--- |
| **29 nov – 13 déc** | Tourner toute la **Phase 1** (pièces reçues + SolidWorks + KiCad/JLC + Simulateur). Commander les joints toriques. |
| **14 déc – 27 déc** | Réception carrures/PCBs → **Phase 2** (méca à blanc) + début **Phase 3** (soudures & tests à plat). |
| **28 déc – 5 jan** | Fin assemblage, étanchéité à sec chez l’horloger, tests réels au poignet. |
| **6 jan – 15 jan** | Dérushage, face-cam de liaison, voix-off/schémas explicatifs, montage complet. |
| **16 jan – 19 jan** | Mixage audio, sous-titres, visionnage critique, export final (marge pour le **20 janvier**). |
