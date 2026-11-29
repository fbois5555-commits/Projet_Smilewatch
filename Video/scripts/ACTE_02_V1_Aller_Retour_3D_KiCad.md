# 🎙️ ACTE 2 — La V1 : L’Aller-Retour Permanent entre SolidWorks (3D) et KiCad (Avril – Septembre 2026)

> **Pourquoi cet acte mélange 3D et KiCad ?** Parce que dans la vraie vie, on ne finit pas la mécanique avant de faire l’électronique. Chaque millimètre gagné sur KiCad change le boîtier SolidWorks, et chaque contrainte du boîtier casse le routage sur KiCad.

---

## 2.1 Le Ping-Pong 3D ↔ Électronique : Faire rentrer un laboratoire dans 38 mm (00:00 – 09:00)

`[CAPTURE — git log d’avril 2026 : 6 avril Début 3D → 18 avril Début KiCad → 21 avril Update KiCad et 3D → 29 avril Routage PCB]`

`[VOIX OFF]`
« Dès le 6 avril, j’ouvre SolidWorks. Et à partir du 18 avril, ma vie devient un ping-pong permanent entre deux logiciels : **SolidWorks** pour la mécanique et **KiCad** pour l’électronique.

Pour comprendre pourquoi c’est si dur, il faut visualiser l’empilement vertical — ce qu’on appelle la **chaîne de cotes en Z**. Dans une montre normale, vous avez un cadran, un mouvement à quartz tout plat, une pile bouton, et un fond. Terminé.

Dans la SmileWatch, du haut vers le bas, il faut empiler huit couches différentes :
1. La glace supérieure en **Saphir plat** avec son joint d’étanchéité en Hytrel/Téflon.
2. Le **cadran**, que j’ai eu l’idée d’usiner directement comme un **PCB FR4 ultra-fin de 0.4 mm** : ça me permet d’avoir des découpes laser/fraisage au dixième de millimètre pour l’écran et l’axe des aiguilles, tout en utilisant le vernis et la dorure ENIG du PCB pour les index horlogers.
3. L’écran **PMOLED 0.5" (CH1115)**, avec sa nappe souple à 14 broches qu’il faut replier proprement sous le cadran, protégé par une petite fenêtre acrylique.
4. Le mouvement **Miyota 2035**, débarrassé de sa tige de couronne puisqu’on règle l’heure par Bluetooth.
5. La **carte mère (PCB supérieur)**, qui vient littéralement coiffer le Miyota avec un chevauchement de 0.8 mm.
6. La **carte capteurs (PCB inférieur)**, qui regarde vers le poignet.
7. La **batterie rechargeable LIR3048** de 280 mAh, qui fait à elle seule **4.90 mm d’épaisseur**, coincée dans un contact latéral CMS Harwin et calée par de la mousse Poron.
8. Et tout au fond, collée dans la base, la **bobine de réception sans fil Qi** avec sa feuille de ferrite.

À chaque fois que je déplaçais un condensateur sur KiCad, il tapait dans le Miyota sur SolidWorks. Et à chaque fois que je réduisais l’épaisseur de la carrure sur SolidWorks, je perdais des millimètres carrés précieux pour router mes pistes sur KiCad. »

---

## 2.2 Les Premiers Choix Mécaniques & Le Passage du Chassage au Clipsage (09:00 – 19:00)

`[CAPTURE — SolidWorks 3D/Montre.SLDASM + Base.SLDPRT + carrure.SLDPRT]`

`[FACE-CAM + VOIX OFF]`
« Côté boîtier, j’ai fait le choix de l’**acier inoxydable 316L** fabriqué par **impression 3D métal (SLM / DMLS)**, suivi d’une **reprise d’usinage CNC** sur toutes les portées critiques : la gorge du verre saphir, l’épaulement du fond, et les passages de boutons. Pourquoi ? Parce que l’impression 3D métal seule a une rugosité qui ne permet jamais d’assurer une étanchéité à 3 ou 5 bars sur un joint. Il faut que la CNC vienne rectifier ces surfaces au centième de millimètre.

Pour le fond de boîte — la base inférieure qui touche la peau — j’ai choisi l’**impression 3D résine SLA haute précision** commandée en extérieur. Attention au piège classique des makers : si vous imprimez une pièce en FDM à filament fondu, l’eau passe entre les couches par microporosité. En résine SLA industrielle (tolérance ±0.05 mm), la matière est intrinsèquement étanche et l’état de surface est lisse contre le poignet. »

`[ANIM #2 — anim_02_chassage_clipsage.html]`

`[VOIX OFF sur l’animation]`
« Et là, grosse évolution de conception sur la fermeture de la montre : au début, je pensais tout assembler par chassage classique. Mais avec la base en résine SLA et un joint torique périphérique de 38 mm, j’ai basculé sur un **clipsage mécanique**.

Le problème ? Pour comprimer le joint torique et franchir le cran de clipsage sur toute la circonférence, il faut exercer une poussée axiale parfaitement droite de **50 à 100 Newtons** — soit l’équivalent de 5 à 10 kilos. Si vous appuyez avec les pouces, vous poussez forcément un peu de travers, la base se met en biais et cisaille le joint torique.

Et ce n’est pas le pire ! Lors de l’assemblage de la face avant, quand on vient chasser en force la glace saphir à la presse d’établi, l’effort axial se transmet juste derrière… directement sur le mouvement Miyota 2035 qui risque de se faire écraser.

La solution, ça a été de dessiner un **outillage d’atelier sur mesure** sur SolidWorks : le **posage O4**. C’est une cale imprimée en 3D qu’on glisse par l’arrière de la carrure avant de poser le saphir. Elle vient prendre appui sur les épaulements internes pour encaisser 100 % de la force de la presse, sans jamais toucher au Miyota. Une fois le saphir chassé, on retire la cale O4 par le bas, et on peut passer au module inférieur. »

---

## 2.3 Les Trois Casse-Têtes Physiques du Fond de Boîte (19:00 – 31:00)

`[CAPTURE — SolidWorks : Pont_thermique, Pad_thermique, Verre_capteur_cardiaque, Bobine_receptrice]`

`[FACE-CAM]`
« Sous la montre, face au poignet, j’avais trois défis physiques à résoudre dans la même pièce en résine SLA : prendre la température à 0.1 degré près, lire le pouls par optique, et recharger la batterie par induction. »

`[ANIM #3 — anim_03_pont_thermique.html]`

`[VOIX OFF sur l’animation]`
« Premier défi : **le pont thermique**. Le capteur `TMP117` a une précision médicale de **±0.1 °C**, mais il est soudé sur le PCB inférieur, enfermé à l’intérieur d’un boîtier étanche. Si je le laisse mesurer l’air interne, il va mesurer la chaleur dégagée par la batterie et les régulateurs, pas la température de ma peau !

J’ai donc conçu un **pont thermique traversant** : un disque cylindrique en acier 316L décolleté vient traverser la base en résine SLA (qui, elle, est isolante thermiquement). Ce disque est au contact direct du poignet. À l’intérieur, entre le dos du disque métallique et le boîtier du `TMP117`, on intercale un **pad élastomère thermique** haute conductivité (`> 3 W/m·K`).

Mais attention à la cote Z : un pad élastomère doit être compressé entre **20 et 30 %** de son épaisseur. En dessous de 10 %, le contact thermique est mauvais et la mesure devient lente et imprécise. Au-dessus de 40 %, la contrainte mécanique devient telle qu’elle risque de fissurer le PCB ou d’arracher les minuscules soudures DFN du capteur `TMP117` ! Tout s’est joué au dixième de millimètre sur SolidWorks. »

`[ANIM #6 — anim_06_ppg_optique.html]`

`[VOIX OFF sur l’animation]`
« Deuxième défi : **le capteur cardio et SpO2 (`MAX30101`)**. Il fonctionne par photopléthysmographie : des LEDs vertes, rouges et infrarouges éclairent les vaisseaux sanguins sous la peau, et une photodiode mesure la lumière réfléchie qui varie à chaque battement de cœur.

Pour le protéger de l’eau, il regarde à travers une fenêtre en **verre minéral optique de 12 mm** scellée à la colle UV. Mais si on pose le capteur tel quel derrière le verre, la lumière des LEDs rebondit directement à l’intérieur de l’épaisseur du verre vers la photodiode sans jamais toucher la peau : c’est la **diaphonie optique**, et ça tue complètement le signal.

Solution : on découpe un **masque optique en Kapton noir de 120 µm** d’épaisseur, centré pile entre les LEDs et la photodiode, pour bloquer tout trajet direct dans le verre et forcer les photons à plonger dans le poignet. »

`[ANIM #7 — anim_07_qi_batterie.html]`

`[VOIX OFF sur l’animation]`
« Troisième défi : **la recharge sans fil Qi**. La bobine Würth est collée au fond de la base. Elle intègre une plaque de ferrite au dos pour empêcher le champ magnétique de perturber l’électronique au-dessus. Mais côté spires de cuivre, le fil émaillé est affleurant : si on pose la batterie bouton `LIR3048` dessus, au moindre frottement ou vibration, c’est le court-circuit. D’où l’ajout obligatoire d’un **disque isolant en Kapton** entre la bobine et la batterie. »

---

## 2.4 Fin de la V1 & La Claque de la Relecture (31:00 – 38:00)

`[CAPTURE — KiCad/Carte_V1 + git log : 29 avril Routage PCB → 29 juin Début de relecture]`

`[FACE-CAM]`
« Fin avril, je boucle le premier routage de la carte V1. Je suis content, j’ai l’impression d’avoir fini. Et puis en juin, je prends du recul, j’ouvre mes schémas pour faire une relecture à tête reposée… et là, c’est la douche froide.

Sur la V1, j’utilisais un module tout-en-un `STM32WB5MMG`. La gestion d’alimentation était perfectible, le convertisseur boost pour les LEDs du capteur cardiaque était bruyant, les régulateurs LDO consommaient trop en veille, et il y avait des doutes sur la tenue mécanique de l’antenne et de la mise à la masse du boîtier.

Si j’avais envoyé la V1 en production, j’aurais probablement gaspillé plusieurs centaines d’euros pour une montre avec une autonomie médiocre et des bugs matériels. Alors j’ai pris la décision la plus difficile mais la plus saine du projet : **tout reprendre à zéro pour concevoir une V2 irréprochable**. »
