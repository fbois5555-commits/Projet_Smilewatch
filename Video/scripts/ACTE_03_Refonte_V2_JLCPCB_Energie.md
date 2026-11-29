# 🎙️ ACTE 3 — La Grande Refonte V2, Les Galères JLCPCB & La Gestion d’Énergie (Novembre 2026)

---

## 3.1 La Refonte V2 / V2.1 : 6 Couches, WLCSP-100 & Compromis Extrêmes (00:00 – 12:00)

`[CAPTURE — KiCad/Carte_V2 + git log 1er – 11 novembre 2026]`

`[VOIX OFF]`
« Début novembre, on attaque le sprint final de conception : la **V2**, puis la **V2.1**. Ici encore, chaque modification électronique rejaillit immédiatement sur la 3D.

Premier gros changement : j’abandonne le module SiP `STM32WB5MMG` pour intégrer directement la puce nue **`STM32WB55` en boîtier WLCSP-100**. C’est un composant minuscule avec 100 billes de soudure en dessous, espacées de seulement **0.4 mm** !

Pour vous donner une idée de la densité : à 0.4 mm de pas, les canaux de routage entre les billes sont tellement étroits que sans payer des micro-vias enterrés hors de prix, les 6 couches du PCB sont saturées à 100 %. À tel point qu’on a dû prendre une décision radicale : **zéro LED de debug sur la carte mère**. Pas une seule ! Même sortir une broche vers une minuscule LED 0402 et sa résistance aurait bloqué le retour de masse et les alimentations sensibles. Même chose pour la résistance shunt `0 Ω` sur la bobine Miyota : supprimée faute de place. Tout le debug se fera par le connecteur à ressorts **Tag-Connect** (sans embase physique sur le PCB) puis par télémétrie Bluetooth OTA. »

`[ANIM #4 — anim_04_carrure_rf.html]`

`[VOIX OFF sur l’animation]`
« Deuxième arbitrage majeur de novembre, à cheval entre l’électronique et la mécanique : **que fait-on de la carrure en acier 316L vis-à-vis de la masse électrique ?**

Dans la première notice de montage, il était prévu de relier la carrure en acier au `GND` du PCB avec une goutte de **colle époxy conductrice à l’argent** sur le chant du circuit imprimé. Sur le papier, ça fait une belle cage de masse. Dans la réalité, l’époxy à l’argent s’effrite sous les chocs du poignet et complique énormément l’emboîtage.

On a donc tranché : **carrure 100 % flottante**. On supprime totalement la colle conductrice. Le plan de masse interne du PCB 6 couches sert seul de contrepoids RF pour notre antenne céramique Johanson `2450AT`. On dégage une zone *keep-out* de 4 × 6 mm sans aucun cuivre sur toutes les couches sous l’antenne, on garde au moins 1.5 mm de vide entre l’antenne et la paroi en acier, et l’onde Bluetooth s’échappe par la glace saphir. On perd 3 à 5 dB — soit 4 à 6 m de portée effective — ce qui est largement suffisant pour un téléphone dans la poche. »

---

## 3.2 Le Sprint « GO USINE » & Les Galères JLCPCB (12:00 – 25:00)

`[CAPTURE — git log 12 – 23 novembre 2026 + Kicad/Carte_V2/production/ + suivi_projet.html]`

`[FACE-CAM — Ton vécu, transparent]`
« Et là, entre le 12 et le 23 novembre, on rentre dans ce que j’appelle le boss de fin de la conception hardware : **la commande d’assemblage PCBA chez JLCPCB**. Quand vous faites juste fabriquer des PCBs nus, c’est facile. Mais quand vous demandez à l’usine de souder automatiquement des dizaines de composants 0201 et un BGA à 0.4 mm, chaque détail peut ruiner la commande.

Laissez-moi vous raconter les quatre sueurs froides que j’ai eues en dix jours :

1. **Le stackup 6 couches et la piste 50 Ohms :** Pour ne pas exploser le budget, je sélectionne l’empilement `JLC06081H-2116` (0.8 mm d’épaisseur), qui coûte environ **100 € de moins** que le stackup `2313`. Mais changer de stackup change la constante diélectrique et l’épaisseur du prepreg (`0.1164 mm`) : ma piste RF entre le microcontrôleur, le filtre `MLPF-WB-02D3` et l’antenne n’est plus à 50 Ohms ! Il a fallu tout recalculer et ajuster la largeur de piste coplanaire à **`0.135 mm`** pile avec `0.10 mm` d’isolation, et régénérer tous les Gerbers.
2. **Les ruptures de stock en temps réel :** Au moment de valider le panier de composants, le MOSFET `Q3` tombe en rupture chez JLCPCB. Panique, recherche d’équivalent compatible broche à broche en stock, bascule sur le `DMN2028UFU-13`. Même chose pour des régulateurs et condensateurs passés en `0201` (`C47`).
3. **Le connecteur Samtec J1 retiré à la main :** Entre la carte mère et la carte capteurs, la liaison rigide est assurée par un connecteur traversant Samtec. Si l’usine le soude avant l’assemblage de la montre, impossible de monter la batterie et les capteurs dans la base ! J’ai dû le retirer manuellement du fichier `bom.csv` pour qu’on le soude à la main tout à la fin, au moment du point de non-retour.
4. **Et la pire erreur évitée de justesse le 12 novembre :** En inspectant l’aperçu 3D de placement des composants dans le fichier `positions.csv`, je regarde de près `IC3` — le convertisseur élévateur `+5V` `TPS61023` qui alimente les LEDs du capteur cardiaque. Et là, je vois que le repère de broche 1 est tourné à l’envers de **180 degrés** ! Si je n’avais pas corrigé manuellement sa rotation à `293.2°` dans le CSV avant de payer, l’usine aurait soudé la puce à l’envers et elle aurait cramé dès la première mise sous tension.

Le 23 novembre, la commande PCBA `#W2026112203094487` de la carte mère est enfin approuvée et produite. C’est celle que j’ai dans les mains aujourd’hui. Mais pour le cadran FR4 et la carte capteurs, les délais s’allongent… »

---

## 3.3 Gestion de la Batterie, Autonomie & Le Scénario « Sortie du Placard » (25:00 – 40:00)

`[FACE-CAM]`
« Avant de passer au code, parlons d’un sujet sur lequel j’ai passé des heures de calcul : **comment faire tenir une montre connectée avec une toute petite pile bouton rechargeable `LIR3048` de 280 mAh** (soit environ `252 mAh` réellement utilisables avant la coupure à 3.0 V) ? »

`[ANIM #8 — anim_08_autonomie_batterie.html]`

`[VOIX OFF sur l’animation]`
« Pour grappiller chaque microampère en V2, j’ai remplacé les régulateurs LDO par des **`TPS7A02`** (3.3 V et 1.8 V) qui ne consomment que **25 nanoampères** au repos ! En veille profonde **`STOP 2`** avec l’horloge RTC 32.768 kHz active, le microcontrôleur descend à **~3.5 µA**. Le mouvement Miyota consomme environ **7 µA** en moyenne ramené à la batterie. Le podomètre matériel `LSM6DSOX` à 26 Hz tourne en permanence pour **~15 µA**. Et même le pont diviseur de mesure de tension batterie sur `PC4` (`2 × 1 MΩ`) a été calculé : il ne laisse fuir que **1.9 µA**.

Le vrai monstre énergétique de la montre, c’est le capteur optique cardiaque **`MAX30101`** : dès qu’il allume ses LEDs, il tire **15 milliampères** — soit mille fois plus que tout le reste de la montre en veille !
Regardez l’impact direct sur l’autonomie selon quatre scénarios :
- **Scénario Intensif / Sport continu :** Cardio optique allumé à 100 % → **~30 heures**.
- **Scénario Hybride Standard :** Aiguilles + BLE connecté + podomètre 24/7 + 50 notifs/jour + cardio mesuré par salves de 30 secondes toutes les 15 minutes → **~15 jours** d’autonomie !
- **Scénario Hybride Éco :** Cardio 1 fois par heure → **~47 jours (1 mois et demi)**.
- **Scénario Survie Horlogère (`< 10 %` de batterie) :** On coupe le Bluetooth, les capteurs, l’écran OLED et même le podomètre pour ne garder que la montre à aiguilles → **~670 jours, soit près de 22 mois** !

Et maintenant, la question que tout le monde oublie : **que se passe-t-il si vous laissez la montre dans un tiroir pendant 6 mois et que la batterie tombe complètement à plat ?** C’est ce que j’appelle le scénario *« Sortie du Placard »* :
1. Vers **3.0 V**, le superviseur de tension (BOR) du STM32 fige le processeur et les aiguilles s’arrêtent.
2. L’autodécharge naturelle continue jusqu’à **2.5 V**. À ce seuil critique, notre puce de protection **`AP9101C`** ouvre immédiatement son MOSFET et isole totalement la batterie (`< 100 nA`), ce qui la protège contre la mort chimique pendant 1 à 2 ans.
3. Quand vous la posez enfin sur un chargeur sans fil Qi, le récepteur **`BQ51003`** réalise un ***Zero-Power Boot*** : il n’a pas besoin de batterie pour démarrer, il s’auto-alimente depuis le champ magnétique et délivre 5 V.
4. Le chargeur **`BQ24040`** voit une batterie sous 2.8 V et lance une **pré-charge douce (Trickle Charge)** à 10–20 mA sans chauffer. À **2.9 V**, l’`AP9101C` referme le circuit et la charge normale démarre.
5. Au bout de 2 à 5 minutes, on repasse au-dessus de **3.0 V**, le STM32 redémarre, se connecte au téléphone pour récupérer l’heure exacte via `CTS`, affiche sur l’OLED *« Placez les aiguilles à 12:00 »*, puis les fait tourner en avance rapide à **20–30 Hz** jusqu’à l’heure pile ! »
