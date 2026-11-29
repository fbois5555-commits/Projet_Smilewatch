# 🎙️ ACTE 1 — Intro, Genèse & Le Défi du Zéro-App (~22 minutes)

> **Rythme de parole :** ~130 mots/min. Ce fichier contient le **texte complet parlé** (pas un résumé), découpé plan par plan pour que tu puisses le lire/adapter directement face caméra ou en voix off.

---

## 1.1 Le Hook & L’État des Lieux Réel (00:00 – 04:30)

`[B-ROLL MACRO — Plan très serré sur l’établi. Lumière chaude. On glisse lentement sur la carte mère PCBA V2.1, le mouvement Miyota 2035 minuscule, l’écran OLED 0.5", la bobine de cuivre Qi, et la pile bouton LIR3048]`

`[VOIX OFF]`
« Est-ce qu’il est vraiment possible, tout seul dans sa chambre et à l’atelier, de concevoir de A à Z une montre connectée hybride… qui soit étanche, qui embarque des capteurs médicaux précis au dixième de degré, qui se recharge sans fil, qui cache un écran sous un vrai cadran à aiguilles… et surtout, qui n’ait besoin **d’aucune application smartphone** pour fonctionner ? »

`[CUT SEC — FACE-CAM, toi assis à ton bureau, les pièces reçues étalées devant toi sur un tapis de soudure]`

« Salut à tous. Ce que vous voyez là devant moi, ce n’est pas une montre finie. Ce sont juste les premières briques d’un projet qui me hante depuis le mois d’avril : la **SmileWatch**.

Soyons honnêtes dès la première seconde : je n’ai pas encore commencé l’assemblage. Là, sur mon bureau, j’ai reçu la carte mère assemblée par l’usine, j’ai le mouvement d’horlogerie, j’ai les composants de base… mais il me manque encore mes carrures en acier imprimées en 3D métal, mes deux autres circuits imprimés — le cadran et la carte capteurs — prennent du retard, et je viens même de réaliser qu’il faut que je recommande des joints toriques.

La plupart des vidéos sur internet vous montrent un montage propre en 10 minutes où tout marche par magie. Moi, j’ai envie de faire l’inverse. J’ai envie de prendre le temps — une heure, deux heures, trois heures s’il le faut — pour **tout** vous raconter dans l’ordre chronologique. Comment on part d’une feuille blanche, comment on dessine chaque dixième de millimètre en 3D, comment on se plante sur un routage 6 couches, comment on évite de justesse de cramer une commande usine à cause d’un composant tourné à 180 degrés… et puis, au fil des semaines, on va recevoir les dernières pièces, on va tout souder, tout fermer, et aller tester l’étanchéité chez un vrai horloger à Paris. »

---

## 1.2 Pourquoi faire une montre hybride ? Le problème du marché (04:30 – 09:00)

`[FACE-CAM + B-ROLL montres connectées classiques vs montre mécanique]`

« Tout commence début avril 2026. À la base, je suis frustré par deux mondes qui ne se parlent pas.

D’un côté, vous avez les montres connectées classiques — Apple Watch, Garmin, WearOS. C’est génial technologiquement, mais soyons clairs : vous avez un mini-smartphone carré et noir collé au poignet. Il faut le recharger tous les soirs ou tous les deux jours. Et le pire, c’est l’obsolescence logicielle : si le fabricant décide d’abandonner son application mobile dans trois ans, ou s’il ferme ses serveurs cloud, votre montre devient une brique.

De l’autre côté, vous avez l’horlogerie traditionnelle. C’est beau, c’est discret, ça traverse les décennies… mais ça ne vous donne ni votre fréquence cardiaque, ni votre suivi de sommeil, ni vos notifications discrètes quand vous êtes en réunion ou en cours.

Mon cahier des charges pour la SmileWatch tient donc en **quatre promesses non négociables** :

`[CAPTURE — README.md + Media/Photo_général.png + Media/Vue_transparente.png]`

`[VOIX OFF]`
Premièrement : **l’esthétique d’une vraie montre**. Un boîtier rond en acier inoxydable 316L, un verre saphir plat, et de vraies aiguilles physiques animées par un mouvement à quartz japonais, un **Miyota 2035**.

Deuxièmement : **un affichage invisible quand on n’en a pas besoin**. On découpe une petite fenêtre en bas du cadran pour y glisser un écran micro-OLED monochrome de **0.5 pouce**, soit **88 pixels sur 48**. Quand il est éteint, il est noir profond. Quand il s’allume, il vous affiche l’essentiel.

Troisièmement : **des capteurs biomédicaux sérieux**. Pas un gadget approximatif, mais un capteur optique PPG `MAX30101` pour la fréquence cardiaque et l’oxygénation du sang, un accéléromètre-gyroscope intelligent `LSM6DSOX`, et un capteur de température clinique `TMP117` capable de descendre à **±0.1 °C** de précision.

Et quatrièmement : **zéro connecteur, étanchéité totale, et zéro application propriétaire**. Pas de port USB qui s’oxyde avec la sueur ou l’eau de la piscine. Tout se recharge par induction sans fil Qi, et la montre dialogue nativement avec iOS et Android. »

---

## 1.3 La Technologie du « Zéro-App » : Comment fonctionne le Bluetooth SIG ? (09:00 – 15:30)

`[FACE-CAM]`
« Alors attendez, comment c’est possible qu’une montre faite maison affiche vos notifications iPhone, règle son heure toute seule et envoie votre cardio dans Apple Santé… sans jamais installer d’application ? C’est là que la magie des standards **Bluetooth SIG** intervient. »

`[ANIM #1 — anim_01_ble_sig.html]`

`[VOIX OFF sur l’animation]`
« Quand vous achetez un appareil connecté classique, le constructeur invente son propre langage secret par-dessus le Bluetooth Low Energy. En gros, la montre envoie une suite d’octets incompréhensibles, et seule l’application officielle du constructeur sait les traduire. Résultat : sans l’application, la montre est aveugle et muette.

Mais le Bluetooth SIG — l’organisme qui gère la norme Bluetooth mondiale — a prévu des **profils standards universels** que tous les téléphones modernes comprennent nativement au niveau de leur système d’exploitation.

Regardez comment on les exploite dans la SmileWatch :
1. Le premier, c’est le **CTS** — *Current Time Service*, identifiant `0x1805`. Dès que la montre se connecte à votre téléphone, elle lui demande simplement : *« Quelle heure est-il, et dans quel fuseau horaire sommes-nous ? »*. Le téléphone répond instantanément, gère même le passage à l’heure d’été ou d’hiver, et la montre cale ses aiguilles toute seule.
2. Le deuxième, c’est l’**ANCS** chez Apple (*Apple Notification Center Service*) et son équivalent **ANS** sur Android. C’est un canal système sécurisé qui permet à la montre de s’abonner aux notifications du téléphone : appels entrants, SMS, WhatsApp, rappels calendrier. Le cortex de la montre filtre ensuite les priorités, tronque le texte pour le faire tenir sur nos 88×48 pixels, et déclenche une vibration différente selon l’urgence.
3. Le troisième et le quatrième, ce sont les profils médicaux **HRS** (*Heart Rate Service*, `0x180D`) et **HTS** (*Health Thermometer Service*, `0x1809`). C’est exactement le même langage qu’utilisent les ceintures cardio Garmin ou Polar ! Dès que vous connectez la montre, Apple Santé ou Google Health Connect reconnaissent nativement les mesures de pouls et de température sans aucun intermédiaire.
4. Et enfin, le profil **BAS** (*Battery Service*, `0x180F`) qui affiche directement le pourcentage de batterie de votre montre dans le widget batterie de votre iPhone ou Android, plus un profil **HID** — comme un clavier ou une télécommande Bluetooth — pour mettre la musique en pause ou déclencher l’appareil photo du téléphone à distance.

Bref : la montre parle la langue maternelle du téléphone. Même dans 15 ans, tant que le Bluetooth existera, la SmileWatch continuera de fonctionner. »

---

## 1.4 Le Bilan de Liaison BLE : Survivre dans une cage en acier (15:30 – 22:00)

`[FACE-CAM]`
« Sauf que… parler Bluetooth, c’est bien joli sur le papier. Mais quand vous enfermez votre antenne dans une carrure en **acier inoxydable 316L** et que vous la collez contre un poignet humain — qui est composé à 65 % d’eau, un matériau qui absorbe les ondes à 2.4 GHz comme un micro-ondes — est-ce que le signal passe seulement ?

Pour ne pas découvrir ça après avoir payé 500 € de prototypage, j’ai posé tout le **Link Budget** — le bilan de liaison théorique — en dB. »

`[ANIM #10 — Schéma à créer : Bilan de liaison BLE 99 dB]`

`[VOIX OFF sur l’animation]`
« Voici le calcul exact. Notre microcontrôleur, le `STM32WB55`, peut émettre jusqu’à **+6 dBm**, mais prenons une valeur prudente de **+4 dBm**. En face, un smartphone récent a une sensibilité de réception d’environ **-95 dBm** en Bluetooth 1 Mbps.
La différence entre ce qu’on envoie et le minimum que le téléphone arrive à entendre, c’est notre budget total : **4 moins -95 = 99 décibels**. Tant que nos pertes cumulées restent sous les 99 dB, le message passe.

Maintenant, on enlève tout ce qui nous bouffe du signal dans la vraie vie :
- D’abord, la perte naturelle dans l’air (*Free Space Path Loss*) à 2.44 GHz : à 3 mètres, on perd déjà **-50 dB**. À 5 mètres, **-54 dB**. À 10 mètres, **-60 dB**.
- Ensuite, la **carrure en acier 316L**. L’antenne est encerclée par du métal : l’onde ne peut s’échapper que vers le haut à travers le verre saphir, ou un peu par le fond en résine. Ça nous coûte **-10 à -14 dB** de directivité.
- Puis **votre poignet**, juste derrière la montre, qui absorbe encore **-10 à -15 dB**.
- Et enfin, soyons pessimistes : imaginons que mon routage PCB maison soit imparfait et que l’antenne céramique soit légèrement désaccordée. On se prend une pénalité de **-6 à -8 dB**.

Faites l’addition à **3 mètres** (téléphone dans la poche ou sur le bureau) : `50 + 12 + 12 + 7 = 81 dB` de pertes. Il nous reste **+18 dB de marge** ! À 5 mètres dans la même pièce, il reste **+14 dB**. Et même à 10 mètres en champ libre, il reste encore **+8 dB**.
Et côté code, on blinde la connexion en réglant le **`Supervision Timeout`** à **4 ou 5 secondes** au lieu de 1 seconde : comme ça, si vous passez rapidement derrière un mur en béton, la montre ne coupe pas la session, elle attend patiemment que le paquet suivant passe.

`[CAPTURE — git log / dates 5 – 15 avril 2026 + panier Mouser]`

`[FACE-CAM]`
« Voilà. Entre le 5 et le 15 avril, le concept est verrouillé, les datasheets sont épluchées, et je valide un premier panier de composants chez Mouser. À ce moment-là, je suis super confiant. Je me dis que le plus dur est fait.

Spoiler : j’avais tort. Parce que maintenant, il va falloir faire rentrer toute cette technologie… dans moins de 40 millimètres de diamètre. Et c’est là que la mécanique va commencer à me rendre fou. »
