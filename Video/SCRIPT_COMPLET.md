# 🎙️ Index Maître du Script — SmileWatch (Version Longue ~2h30 – 3h00)

Le script complet mot-pour-mot est découpé en **5 fichiers détaillés** dans `Video/scripts/` pour garder une vraie profondeur technique (zéro généralités) et coller chronologiquement à l’histoire réelle du projet :

| Acte | Durée estimée | Contenu principal | Fichier |
| :--- | :--- | :--- | :--- |
| **Acte 1** | ~22 min | Hook pièces reçues, 4 promesses, **Bluetooth SIG (Zéro-App)**, **Link Budget BLE 99 dB** | [ACTE_01_Genese_BLE.md](scripts/ACTE_01_Genese_BLE.md) |
| **Acte 2** | ~38 min | **Aller-retour V1 3D ↔ KiCad**, chaîne de cotes Z, **chassage → clipsage + posage O4**, **pont thermique**, **PPG + Kapton**, **Qi**, claque de la relecture | [ACTE_02_V1_Aller_Retour_3D_KiCad.md](scripts/ACTE_02_V1_Aller_Retour_3D_KiCad.md) |
| **Acte 3** | ~40 min | **Refonte V2/V2.1** (6 couches, WLCSP-100, carrure flottante RF), **galères JLCPCB** (`IC3` +180°, `Q3`, `J1`, `0.135 mm`), **Autonomie & « Sortie du Placard »** | [ACTE_03_Refonte_V2_JLCPCB_Energie.md](scripts/ACTE_03_Refonte_V2_JLCPCB_Energie.md) |
| **Acte 4** | ~35 min | **Firmware Dual-Core M4/M0+**, **hack Miyota `LOW-LOW`**, **PPG/SpO2 IIR**, **Sommeil & Réveil doux (`-20 min`)**, **Pré-maladie**, **MLC 19 sports**, **OLED 528 o + Flash 365 j** | [ACTE_04_Code_Algorithmes_Simulateur.md](scripts/ACTE_04_Code_Algorithmes_Simulateur.md) |
| **Acte 5 & 6** | ~45 min | **Vlog Atelier** (réception manquants, méca à blanc, micro-soudures, banc à plat Tag-Connect, **Point de non-retour**), **test à sec Witschi Proofmaster**, **tests poignet & bilan** | [ACTE_05_Atelier_Tests_Bilan.md](scripts/ACTE_05_Atelier_Tests_Bilan.md) |

---

## 🎨 Animations Zéro-Texte (Style Piola × Cyprien)
Toutes les animations prêtes sont dans `Video/animations/` :
- [anim_01_ble_sig.html](animations/anim_01_ble_sig.html) — Zéro App (Bluetooth SIG)
- [anim_02_chassage_clipsage.html](animations/anim_02_chassage_clipsage.html) — Chassage vs Clipsage & Posage O4
- [anim_03_pont_thermique.html](animations/anim_03_pont_thermique.html) — Pont thermique `TMP117`
- [anim_04_carrure_rf.html](animations/anim_04_carrure_rf.html) — Carrure 316L flottante & RF
- [anim_05_miyota_lavet.html](animations/anim_05_miyota_lavet.html) — Hack moteur Lavet Miyota 2035
- [anim_06_ppg_optique.html](animations/anim_06_ppg_optique.html) — Diaphonie optique & masque Kapton 120 µm
- [anim_07_qi_batterie.html](animations/anim_07_qi_batterie.html) — Recharge Qi & isolation Kapton
- [anim_08_autonomie_batterie.html](animations/anim_08_autonomie_batterie.html) — 4 scénarios d’autonomie & « Sortie du Placard »
- [anim_09_sommeil_algorithmes.html](animations/anim_09_sommeil_algorithmes.html) — Sommeil, réveil doux (`-20 min`) & MLC

*(Prochaine animation à ajouter quand on reprend : `anim_10_link_budget_ble.html`, `anim_11_stackup_6couches.html`, `anim_12_pause_aiguilles_oled.html`.)*
