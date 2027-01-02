# INPUT HUB — Tutoriel illustré

[Retour au README français](../README.fr.md) · [Read in English](TUTORIAL.en.md)

Envoyez votre premier signal OSC à partir d’une webcam ou d’une vidéo. Pour essayer sans périphérique, utilisez **Synthetic demo**. Cliquez sur les captures pour les agrandir. Elles montrent l’application avec une vidéo de test et des données de validation.

Dans l’application, ouvrez **Help / Tutorial** pour lire le guide en français hors connexion.

## Sommaire

1. [Premier projet](#premier-projet)
2. [Sélection, listes courtes et calculs nécessaires](#sélection-listes-courtes-et-calculs-nécessaires)
3. [Contrôler chaque donnée individuellement](#contrôler-chaque-donnée-individuellement)
4. [Cadence webcam / vidéo et utilité des profils](#cadence-webcam--vidéo-et-utilité-des-profils)
5. [Grid : transformer l’image en zones indépendantes](#grid--transformer-limage-en-zones-indépendantes)
6. [Optical Flow : direction du déplacement dans l’image](#optical-flow--direction-du-déplacement-dans-limage)
7. [Autres analyses vidéo et particularités](#autres-analyses-vidéo-et-particularités)
8. [Audio : niveaux, spectre et événements](#audio--niveaux-spectre-et-événements)
9. [Leap Motion, MIDI, OSC et gamepad](#leap-motion-midi-osc-et-gamepad)
10. [OSC / MIDI, Monitor out et valeurs HELD](#osc--midi-monitor-out-et-valeurs-held)
11. [Sauvegarder, lire et organiser](#sauvegarder-lire-et-organiser)
12. [Dépannage pratique](#dépannage-pratique)

## Premier projet

### Comprendre les quatre objets

- **Entrée** : webcam, fichier vidéo, microphone, Leap, MIDI, OSC ou gamepad.
- **Analyse** : transforme cette entrée en données comme audio peak, motion energy ou cellule Grid.
- **Donnée** : un canal précis, identifié par un chemin public `/ih/v1/…`. Chaque donnée peut avoir ses propres réglages.
- **Route** : envoie une donnée traitée à une adresse OSC ou à un contrôle MIDI. Les images de prévisualisation et Spout sont des sorties média séparées.

### Premier projet : vidéo → mouvement → OSC

1. Ouvrir **Project inputs**, onglet **1 · Inputs**. Activer **Video / Camera in** pour utiliser la webcam, ou choisir **Load video / image…**. Le fichier active automatiquement l’entrée et l’analyse vidéo.
2. Dans **2 · Video analysis**, commencer par BALANCED et **Cadence · follow input frames**. Laisser Face et Optical Flow désactivés si seules l’énergie et la présence sont utiles.
3. Fermer le panneau avec **Done**. Dans Signals, utiliser **Show all data** si le catalogue est masqué. Cliquer sur All sources et effacer la recherche si nécessaire.
4. Rechercher `motion/energy`, cocher cette donnée et cliquer sur son nom ou **Edit**.
5. Dans son éditeur, cliquer sur **Normalize observed range**, ou choisir une plage d’entrée explicite. Régler le lissage et la courbe selon le mouvement souhaité.
6. Dans Routes & Outputs, saisir l’adresse IP numérique et le port d’écoute du destinataire. Pour un logiciel sur le même PC, commencer avec `127.0.0.1`.
7. Cliquer **Send checked data**. Ouvrir **Monitor out** pour observer la valeur qui part et sa courbe.
8. Cliquer **Hide unselected data** pour réduire les listes. Sauvegarder le projet avec **Save…**.

[![Creative réel, données retenues et prévisualisations](help/screenshots/workspace.png)](help/screenshots/workspace.png)

*Creative : sélection de données, réglage individuel et prévisualisations Grid / Flow. Cliquer sur l’image dans le navigateur pour la voir à sa résolution d’origine.*

### Essayer sans périphérique

## Sélection, listes courtes et calculs nécessaires

**Une case cochée dans Signals = une donnée retenue.** La sélection se conserve dans le projet. Elle peut réunir plusieurs familles : par exemple audio peak, video motion/energy et plusieurs cellules Grid.

| Commande | Effet |
| --- | --- |
| Show all data / Hide unselected data | Affiche le catalogue ou seulement les données cochées. Le même choix s’applique à Creative, Advanced monitor et Monitor out, y compris les listes de routes. |
| All sources / une famille / recherche | Affine les données de la vue courante. Ces filtres s’ajoutent à la sélection : un résultat vide peut simplement signifier qu’aucune donnée cochée ne correspond. |
| Fold · enabled sources | Replie la liste des adaptateurs d’entrée pour garder ceux qui sont ON. C’est distinct de la sélection des canaux de données. |
| Analyze / publish only needed data | Réduit les calculs et publications aux données cochées, aux routes activées et aux prévisualisations ouvertes. Afficher tout le catalogue ne désactive pas cette économie. |
| Technical | Révèle les données de diagnostic habituellement masquées, comme dimensions et compteurs. Une donnée technique cochée reste visible dans la vue sélectionnée. |

### Décocher une donnée déjà envoyée

Décocher **met en pause les routes existantes de cette donnée**. Elles sont conservées dans le projet, et affichées PAUSED si toutes les routes sont visibles. Recocher les réactive. Les paquets déjà remis à une destination peuvent terminer leur envoi. **×** dans Active routes supprime une route ; cette action est différente d’une pause.

Créer une route par **Send selected signal** coche automatiquement son canal. Les anciens projets gardent leurs routes actives ; leurs canaux sont ajoutés à la sélection lors du chargement. Les routes déjà marquées désactivées restent désactivées.

### Liste vide : que faire ?

1. Cliquer **Show all data**.
2. Choisir **All sources** et vider la recherche, ou choisir la famille voulue.
3. Cocher les canaux utiles, puis revenir à **Hide unselected data**.
4. Dans Monitor out, créer au moins une route pour les canaux que l’on veut visualiser en sortie.

Project inputs conserve toujours le catalogue complet des adaptateurs, même lorsque les listes principales sont repliées. On peut donc réactiver une entrée masquée.

[![Panneau réel Data et outputs](help/screenshots/data-options.png)](help/screenshots/data-options.png)

*Affichage, calculs nécessaires, cadence des aperçus et fréquence des sorties sont présentés séparément.*

[![Advanced monitor limité aux canaux cochés](help/screenshots/advanced-selected.png)](help/screenshots/advanced-selected.png)

*Advanced monitor respecte aussi la sélection des données.*

## Contrôler chaque donnée individuellement

Ouvrir **Edit** sur une ligne de Signals ou de Monitor out, ou **Controls…** dans l’inspecteur. Le titre et le chemin indiquent la donnée en cours. Sélectionner une autre donnée charge ses réglages propres. Ils sont enregistrés par chemin et s’appliquent à **toutes les routes OSC / MIDI de cette donnée**.

La chaîne est : **plage / normalisation → bornage → gain → bornage → courbe → inversion → lissage → gate → bornage final**. RAW et le timestamp d’acquisition ne sont jamais remplacés par ce traitement.

### Normalisation et plage

#### Auto : apprendre le maximum de votre séquence

1. Sélectionner une donnée numérique, puis ouvrir **Controls… / Edit**.
2. Cliquer **Auto · learn highest**. Le bouton devient **Auto ● learning · click to keep** et affiche le pic et le nombre de mesures.
3. Effectuer la séquence à calibrer : parler, bouger, jouer un contrôle… Il n’y a pas de délai imposé. Chaque nouvelle mesure numérique valide acceptée est prise en compte, même entre deux rafraîchissements d’écran.
4. Recliquer **Auto** : le maximum est conservé, la normalisation activée et les routes de cette donnée mises à jour immédiatement. Une amplitude positive utilise 0…maximum ; une donnée signée utilise −amplitude…+amplitude. Le choix de sortie 0…1 ou −1…+1 reste conservé.
5. Sauvegarder le projet pour garder cette plage. Pour une autre séquence, recommencer Auto. Les valeurs au-dessus du maximum appris sont bornées.

Exemple : un pic à 0,12 suivi immédiatement de 0,01 donne un maximum appris de 0,12. Ensuite 0,06 sort à 0,5 avant gain/courbe/gate. Un apprentissage vide, invalide ou entièrement à zéro conserve l’ancienne plage. Les événements, textes et vecteurs ne se calibrent pas avec Auto. Plusieurs données peuvent apprendre séparément ; revenir à chaque donnée pour arrêter son Auto. Un chargement de projet annule les apprentissages encore ouverts.

[![Capture réelle de l’éditeur avec Auto et maximum appris](help/screenshots/round5-auto.png)](help/screenshots/round5-auto.png)

*Pic numérique de validation : 0,12. Capture réelle, sans mesure physique de microphone.*

- **Normalize observed range** calibre immédiatement l’amplitude de l’historique récent et de la dernière mesure valide. Pour une amplitude positive, 0…pic devient 0…1. Pour une amplitude signée, −pic…+pic devient −1…+1.
- **Input minimum / maximum + Apply range** permet une plage connue et reproductible. Exemple : min 0, max 0,08 ; une entrée de 0,02 donne 0,25 avant les autres traitements.
- **Learn range · 3 s** observe les valeurs valides pendant trois secondes. La plage ne se met pas à suivre automatiquement chaque nouveau pic.
- **Output range** choisit 0…1 ou −1…+1. La plage signée est utile pour direction, balance, vitesse X/Y ou pitch bend ; elle garde le sens négatif/positif.
- **Normalization OFF** retire le remappage. Les sorties restent bornées : à utiliser surtout pour une donnée déjà dans la bonne plage.

La plage de sortie choisie reste conservée quand on ajuste ou apprend la plage d'entrée. Après calibration, un pic plus grand est borné. Recliquer Normalize ou ajuster la plage pour une autre amplitude. Un signal constant valide à zéro reste zéro ; il ne doit pas devenir un faux maximum.

### Gain, courbe et inversion

| Réglage | Usage |
| --- | --- |
| Gain 0…4× | Amplifie ou atténue la valeur normalisée. Les valeurs trop grandes saturent à la borne ; réduire le gain laisse plus de marge. |
| Courbe < 1 | Fait monter davantage les petites valeurs. Exemple : 0,25 avec exposant 0,5 devient 0,50. |
| Courbe = 1 | Réponse linéaire. |
| Courbe > 1 | Garde les faibles valeurs plus basses et réserve les grandes sorties aux gestes forts. Exemple : 0,50 avec exposant 2 devient 0,25. |
| Invert | Pour 0…1 : 0 devient 1 et 1 devient 0. Pour −1…+1 : inverse le signe. |

La courbe signée conserve le signe avant inversion. La visualisation dans l’éditeur montre la transformation statique ; elle n’inclut pas le lissage dans le temps.

### Lissage et noise gate

**Smooth** adoucit les variations en secondes. Commencer avec 0,05 à 0,20 s pour essayer une réponse moins nerveuse ; remettre 0 pour une réponse immédiate. Une valeur élevée ajoute un retard visible. Le traitement suit le temps des mesures, et ne crée pas de nouvelles mesures pendant HELD.

**Noise gate** met à zéro les valeurs dont l’amplitude absolue après lissage est inférieure au seuil choisi. À 0,10, une sortie 0,04 devient zéro ; 0,20 passe. C’est un zéro valide envoyé, pas une donnée manquante ni une suspension de route. Le gate ne possède pas d’hystérésis : autour du seuil, ajouter un peu de lissage ou ajuster le seuil.

Gain, courbe, lissage et gate sont désactivés pour les événements discrets ; leur temps d’origine doit rester intact. Les vecteurs et textes demandent un canal numérique exploitable. **Reset this data** réinitialise uniquement les réglages de ce chemin, sans supprimer son alias ni ses routes.

[![Éditeur réel de donnée, plage, gain, courbe et gate](help/screenshots/data-editor.png)](help/screenshots/data-editor.png)

*Exemple de validation : entrée 0,02, plage 0…0,08, gain 2, exposant 0,5, gate 0,8. Le résultat avant gate est environ 0,707 ; le gate le met à zéro. Les autres canaux conservent leurs réglages.*

## Cadence webcam / vidéo et utilité des profils

**Trois fréquences différentes :** l’acquisition reçoit les images du périphérique ou du fichier ; l’analyse calcule les données sur des images disponibles ; les aperçus rafraîchissent des images pour l’écran. La fréquence OSC est encore un plafond indépendant pour les contrôles continus.

### Suivre l’entrée

**Cadence · follow input frames** est le réglage par défaut, quel que soit le profil. Les calculs utilisent les timestamps des images reçues. Une source à 12 Hz ne devient pas une source à 30 Hz ; une source à 25 Hz n’est pas artificiellement recalée à 30. Si le traitement ne suit pas, l’analyse prend la plus récente image disponible ; elle ne bloque pas l’acquisition et ne fabrique pas de frames intermédiaires.

Le panneau affiche **Input … Hz → analysis … Hz** pour comparer la cadence observée et le travail réellement effectué. Cela reste une observation instantanée, pas une garantie de traitement de chaque image sous toute charge.

### Pourquoi garder ECO, BALANCED, FULL ?

| Profil | Image de travail vidéo | Budget Leap sémantique | Budget Face | Plafond vidéo optionnel |
| --- | --- | --- | --- | --- |
| ECO | 160×90 | 50 Hz | 2 Hz | 15 Hz |
| BALANCED | 240×135 | 75 Hz | 5 Hz | 25 Hz |
| FULL | 320×180 | 100 Hz | 10 Hz | 30 Hz |

Les profils diminuent la quantité de pixels analysés et les budgets des analyses concernées. ECO convient aux grandes zones et à l’énergie globale ; FULL donne plus de détail aux petites régions et cellules. Ils ne changent pas le format webcam choisi ni les timestamps RAW. Les analyses désactivées ou non demandées ne sont pas rendues nécessaires par le profil FULL.

**Cadence · analysis budget ceiling** est une option supplémentaire pour économiser du CPU. Elle active le plafond 15/25/30 Hz ci-dessus, tout en restant au rythme d’une entrée plus lente. Il s’agit d’un sous-échantillonnage du travail d’analyse, pas d’une conversion des FPS de l’entrée.

### Ordre pour réduire la charge

1. Désactiver les entrées et analyses inutiles.
2. Garder **Analyze / publish only needed data** activé, et cocher uniquement les canaux utiles.
3. Fermer les aperçus inutiles ; un aperçu ouvert peut demander une analyse même sans route.
4. Désactiver Face / Optical Flow si ces mesures ne sont pas utilisées.
5. Passer FULL → BALANCED → ECO si le détail spatial reste suffisant.
6. Si nécessaire, activer le plafond d’analyse et réduire Preview FPS ou le plafond OSC.

[![Panneau réel des budgets et cadence d’analyse](help/screenshots/video-analysis.png)](help/screenshots/video-analysis.png)

*Le panneau explique le rôle des profils et sépare cadence de l’entrée et plafond optionnel.*

### Flip horizontal / vertical et durée de persistance

Dans **Project inputs → 2 · Video analysis → Image orientation**, activer **Flip horizontal** et/ou **Flip vertical** pour Video / Webcam / Image, Leap IR A ou Leap IR B. Chaque image a son orientation indépendante. Les aperçus, coordonnées, cellules Grid et directions Optical Flow suivent cette orientation. Les pixels RAW et timestamps restent intacts. Une modification d’orientation efface le fond appris de la caméra : refaire Learn background si cette analyse est utilisée.

**Persistence decay** accepte une valeur précise ou le curseur, de 0,05 à 10 secondes. C’est la constante de décroissance exponentielle commune aux traces vidéo et IR : après cette durée sans nouvelle activité, environ 37 % de la trace reste ; après trois durées, environ 5 %. Le réglage s’applique à la prochaine image fraîche sans effacer la trace en cours. Il ne règle ni le Smooth individuel ni la durée de maintien HELD.

[![Capture réelle des flips et de la durée de persistance](help/screenshots/round5-analysis.png)](help/screenshots/round5-analysis.png)

## Grid : transformer l’image en zones indépendantes

**Grid** découpe l’image en cellules fixes. Chaque cellule devient un petit capteur spatial. Un geste dans la zone gauche peut piloter une sortie, et une zone droite une autre. La grille ne détecte pas l’identité ou le nombre exact de personnes.

Choisir dans Project inputs → Video analysis : **3×3 = 9 cellules**, **4×4 = 16** ou **8×4 = 32**. L’origine est en haut à gauche. Les indices commencent à zéro, et le chemin est `…/grid/ligne/colonne/mesure`. Par exemple `/ih/v1/source/video/camera/grid/0/0/energy` correspond à l’énergie de mouvement de la cellule en haut à gauche.

| Mesure | Interprétation |
| --- | --- |
| energy | Quantité de changement / mouvement dans la cellule. Ce n’est pas la luminosité absolue ni un compte de personnes. |
| presence | Présence de mouvement dans cette cellule selon le seuil de l’analyse. |
| persistence | Trace amortie de l’activité récente. |
| luma / color | Luminosité et couleur de la cellule. Cocher ces canaux seulement s’ils sont utiles ; les détails de couleur demandent du travail supplémentaire. |

### Tutoriel : deux zones, deux contrôles

1. Activer Video / Camera in, choisir 4×4 et laisser Grid / Blobs allowed.
2. Cliquer **Select cell energies** pour cocher l’énergie de toutes les cellules. Ce bouton sélectionne des données ; il n’envoie encore rien en OSC.
3. Dans Signals, afficher tout le catalogue et rechercher `grid/`. Garder seulement les cellules souhaitées, ou utiliser Clear cells puis cocher deux énergies.
4. Ouvrir Edit pour chaque cellule, choisir sa propre plage et son gate. Une cellule peut être plus sensible que l’autre.
5. Cliquer Send checked data. Les adresses restent distinctes pour chaque cellule.
6. Ouvrir l’aperçu Grid pour situer visuellement l’énergie et Monitor out pour suivre les valeurs envoyées.

Changer la grille change la géométrie des cellules. L’application efface alors la sélection Grid et met ses anciennes routes en pause. Rechoisir les cellules et leurs mappings. Un contrôle HELD issu d’une ancienne cellule n’est pas une nouvelle mesure.

**Grid / Blobs allowed** autorise ces calculs. En mode nécessaire seulement, les cellules sont calculées lorsqu’une donnée Grid ou son aperçu les demande ; les blobs se calculent lorsqu’ils sont demandés séparément.

[![Aperçu réel Grid et valeurs de cellules dans Creative](help/screenshots/workspace.png)](help/screenshots/workspace.png)

*Les valeurs et nuances de l’aperçu Grid montrent l’activité locale. La sélection des sorties reste indépendante de l’ouverture de cet aperçu.*

## Optical Flow : direction du déplacement dans l’image

**Optical Flow** désigne l’estimation du déplacement apparent de motifs entre images. INPUT HUB utilise une recherche légère de correspondances sur des petits patches texturés, à résolution réduite, avec la référence temporelle proche de 50 ms. Il ne mesure pas directement une profondeur ou une distance physique.

Dans Project inputs → Video analysis, activer **Optical Flow allowed**, puis choisir les canaux utiles, par exemple **Select Flow X / Y**. Video / Camera in et son analyse doivent être ON. Le calcul fonctionne lorsqu’une donnée Flow est retenue ou lorsque l’aperçu Flow est ouvert.

| Donnée | Lecture |
| --- | --- |
| flow/x, flow/y | Déplacement moyen rapporté aux dimensions de l’image, par seconde. X positif vers la droite, Y positif vers le bas. Les signes conviennent à une sortie −1…+1. |
| speed | Amplitude de ce déplacement moyen ; la normaliser avec sa propre plage. |
| direction | Angle en radians. Une direction n’est pas fiable si le mouvement est trop faible ; la validité l’indique. |
| coherence | Accord des déplacements locaux : valeur élevée lorsque les patches vont dans une direction commune. |
| rotation | Descripteur signé de rotation apparente autour du centre de l’image. |
| expansion / contraction | Indices de mouvement radial apparent. Ce sont des approximations visuelles, pas des mesures de rapprochement en mètres. |

### Motion, Optical Flow et « flow » Leap

**Motion energy** indique combien l’image change. **Optical Flow** cherche dans quelle direction des détails de l’image se déplacent. Le canal **flow** des gestes Leap décrit une propriété du mouvement de la main ; ce n’est pas l’algorithme d’optical flow vidéo. Le canal Interaction/flow dépend de la politique de sources choisie.

### Conditions et limites

Une surface uniforme, une image noire, des détails trop peu contrastés ou de grands changements rapides peuvent donner une mesure invalide ou peu confiante. Le matching a une portée locale limitée. Plusieurs mouvements opposés peuvent s’annuler dans la moyenne ; utiliser Grid pour l’activité locale, ou regarder coherence. Une caméra qui bouge transforme tout l’arrière-plan en mouvement apparent.

L’aperçu Flow affiche une flèche globale et les valeurs X/Y, pas une carte dense de tous les pixels. Une donnée invalide garde éventuellement sa dernière sortie HELD ; vérifier la validité et la confiance pour distinguer maintien et suivi réel.

[![Prévisualisation Optical Flow réelle dans l’application](help/screenshots/workspace.png)](help/screenshots/workspace.png)

## Autres analyses vidéo et particularités

### Différence temporelle et masque 50 ms

L’analyse compare l’image actuelle à une image passée choisie par timestamp, près de 16, 33, 50, 100 ou 250 ms. **50 ms ne signifie pas un nombre fixe de frames.** La donnée actual_delay précise le décalage réellement disponible. Une webcam lente fournit moins de références temporelles ; les mesures restent liées aux images existantes.

Le masque de mouvement applique une différence d’image, un seuil et un nettoyage léger. Un changement de lumière, l’exposition automatique, du bruit ou le mouvement de la caméra peuvent apparaître comme activité. Il décrit un changement observé, pas avec certitude un geste humain.

### Energy, présence, centre et balance

- **motion/energy** : intensité globale du changement. **occupancy** : part de l’image marquée active.
- **presence** : présence de mouvement selon les critères ; une personne parfaitement immobile peut ne plus déclencher cette présence.
- **centroid X/Y** : centre de la région active. **spread** : étendue de cette activité. **balance X/Y** : répartition entre les côtés, avec signe.
- **stillness** : faible activité estimée. **onset** : événement de début d’activité ; ce n’est pas un état maintenu à 1.

### Persistence, fast / medium / slow, variance

Persistence garde une trace qui décroît après l’activité. Sa durée se règle dans Project inputs → Video analysis → Persistence decay (0,05–10 s). Les fenêtres rapides et lentes distinguent des changements brefs d’une évolution plus lente. Variance et complexity décrivent la variabilité observée ; leur sens est empirique et dépend du contenu et de la cadence. Ce ne sont pas des catégories de geste reconnues.

### Background / foreground

**Learn background** apprend une référence de scène sur 20 images. Pendant l’apprentissage, une scène stable donne une meilleure référence. Le premier plan représente ce qui diffère de cette référence, même si un élément est ensuite immobile. La calibration se sauvegarde dans le projet ; un changement de résolution d’analyse ou de point de vue peut nécessiter un nouvel apprentissage.

### Blobs

Les blobs sont des régions connectées du masque, en nombre borné. Ils peuvent fournir présence, position, taille, surface, vitesse et âge. Un blob est une région visuelle : une personne peut produire plusieurs blobs, et plusieurs personnes un seul. Il n’identifie personne ; les indices ne constituent pas une identité persistante garantie.

### Couleur de scène et couleur de région mouvante

Les moyennes RGB, luma, contraste, saturation et warmth de scène concernent l’ensemble de l’image. Les canaux **moving/…** se limitent à la région qui bouge. Sans région valable, ils sont invalides ; HELD peut conserver la dernière couleur de mouvement sans prétendre qu’un nouveau mouvement existe.

### Periodicity

Le module examine l’historique d’énergie pour estimer régularité, irrégularité, période et pulsation. Il nécessite suffisamment d’historique et une répétition nette. Ce n’est pas une horloge musicale ou un détecteur BPM précis.

### Face

L’analyse optionnelle utilise les modèles disponibles et des landmarks pour mesurer présence, position, taille, estimations de pose de tête, ouverture des yeux/de la bouche, blink et géométrie de sourire. Elle ne reconnaît ni identité ni émotion. La confiance et la visibilité du visage comptent. Elle fonctionne à un budget inférieur à la vidéo pour limiter son coût.

## Audio : niveaux, spectre et événements

Activer **Audio in** dans Project inputs : cela lance l’acquisition et l’analyse audio. La fréquence d’échantillonnage audio et les mises à jour des descripteurs sont distinctes des FPS vidéo.

| Famille | Usage |
| --- | --- |
| peak | Pointe d’amplitude, utile pour un contrôle vif. Plus sensible aux transitoires que RMS. |
| RMS / energy | Niveau moyen ou énergie du bloc. Utile pour une réponse plus stable. |
| low / mid / high | Énergie des bandes de fréquences. Une mesure spectrale peut nécessiter une FFT ; ne cocher que les bandes utiles. |
| centroid / rolloff | Répartition spectrale en Hz ; choisir une plage adaptée avant d’en faire un contrôle 0…1. |
| flux / transient / crest | Évolution ou caractère transitoire du signal, avec des échelles propres. |
| flatness / noisiness / tonality | Descripteurs de texture spectrale ; ils ne reconnaissent pas une source sonore avec certitude. |
| onset | Événement de changement bref / attaque, distinct d’un détecteur de beat. |

### Tutoriel : volume → contrôle réactif

1. Cocher audio peak ou RMS.
2. Ouvrir Edit, calibrer la plage d’amplitude, puis essayer une courbe < 1 pour rendre de petites amplitudes plus présentes.
3. Ajouter un gate pour le bruit faible et un peu de Smooth si la sortie est trop nerveuse.
4. Créer une route OSC et observer Monitor out. Tester séparément les autres canaux ; leurs plages ne changent pas lorsqu’on règle peak.

Les canaux d’entrée absents restent invalides, et ne représentent pas des zéros mesurés. Les champs channel/… exposent les canaux disponibles ; afficher seulement les données retenues évite de garder des canaux inutilisés dans la liste.

## Leap Motion, MIDI, OSC et gamepad

### Caméras infrarouges du Leap

1. Avec l’exécutable portable sans Orion, suivez le [guide de configuration du Leap Motion](../README.fr.md#leap-motion-controller-1) pour utiliser [Orion 3.2.1 pour Windows](https://s3.eu-west-1.amazonaws.com/downloads.ultraleap.com/software/tracking-software/3.2.1/tracking-software-windows-3.2.1.zip) et ses bibliothèques 64 bits. Autorisez les images dans le panneau de configuration Orion.
2. Dans **Project inputs → Inputs**, activer **Leap IR cameras · A / B**. Le suivi des mains et les caméras IR disposent de contrôles séparés.
3. **Select IR motion A + B** retient les deux énergies de mouvement. Pour d’autres données, montrer le catalogue, choisir Leap et rechercher `infrared/a/` ou `infrared/b/` : luminosité, mouvement, coordonnées, cellules Grid ou persistence.
4. **Open IR images** ouvre les deux images monochromes. Le menu **Open preview +** propose aussi leurs masques de mouvement, traces et Grid. Les fenêtres se ferment, se réordonnent et se détachent comme les autres.
5. Créer des routes OSC pour les données cochées, puis contrôler le résultat dans Monitor out. Les images sont des médias, jamais des messages OSC de pixels.

Les chemins commencent par `/ih/v1/source/leap/orion/infrared/a/` et `…/b/`. IR A/B désignent les deux caméras stéréo ; ils ne désignent pas HAND A/B ni des mains anatomiques. Les images gardent leur géométrie et leur distorsion native ; elles ne sont pas rectifiées. Les couleurs sont achromatiques : choisir surtout luminance et contraste plutôt que teinte. Sans données IR retenues ni aperçu IR ouvert, les requêtes d’image SDK et l’analyse cessent. Désactiver IR ne coupe pas le suivi des mains déjà actif.

[![Capture réelle des sources IR A et B et leurs prévisualisations](help/screenshots/round5-infrared.png)](help/screenshots/round5-infrared.png)

*Interface réelle avec deux images de validation logicielle ; ce visuel explique les commandes et ne prouve pas un geste physique.*

### Leap Motion

Activer Leap Motion in lance le contrôleur Orion et l’analyse sémantique. Les adaptateurs individuels donnent accès aux gestes legacy si cette dépendance est disponible. Le projet cible l’ancien contrôleur avec Orion compatible ; il n’installe pas automatiquement un nouveau service de tracking.

**HAND A et HAND B** ont des schémas symétriques. A/B sont des emplacements indexés : ne pas les interpréter automatiquement comme gauche/droite anatomiques. Positions, vitesses, pinch, grab, ouverture et géométrie de doigts se normalisent individuellement selon la plage de travail.

Les mesures entre deux mains (distance, midpoint, expansion, symmetry…) exigent deux mains valides. Presence à zéro peut être une vraie absence détectée ; un tracking indisponible est invalid. Entry/exit et pinch on/off sont des événements timestampés et ne se maintiennent pas en plateau.

### OSC Learn

Activer OSC in, choisir **OSC Learn** et envoyer un contrôle. Le prochain canal modifié apparaît et peut être nommé, coché, calibré et routé. Les adresses inconnues restent découvrables ; il n’y a pas une liste fixe d’entrées external_1/external_2.

### MIDI Learn

Activer MIDI / CC in puis MIDI Learn. Notes, CC et autres messages conservent leur signification RAW. Choisir le canal précis, sa plage et son mapping. Un pitch bend est naturellement signé ; un CC unipolaire se prête à 0…1.

### Gamepad

Activer le gamepad, cocher l’axe ou le bouton utile. Un axe centré peut utiliser −1…+1, une gâchette 0…1. La découverte et la validité dépendent du périphérique réellement connecté.

### Interaction

Les canaux Interaction donnent des concepts communs tels que focus, energy, presence ou flow. La politique décide quelles entrées les alimentent : source manuelle, préférée, dernière valide, confiance, maximum ou mélange. La ligne de décision du monitor avancé aide à voir la provenance. Une étiquette de rôle n’impose pas une signification artistique dans le logiciel destinataire.

## OSC / MIDI, Monitor out et valeurs HELD

**Send checked data** crée une route pour chaque donnée cochée vers le même hôte/port OSC. Chaque donnée garde son adresse. Les routes identiques ne sont pas dupliquées. **Send selected signal to OSC** permet aussi une adresse de destination personnalisée.

Pour MIDI CC, choisir le port, le canal 1…16 et le numéro CC 0…127. Les valeurs internes restent précises ; leur traduction MIDI peut être limitée par le format MIDI. OSC convient pour des valeurs continues plus fines.

### Lire Monitor out

- **OUT** : valeur après les réglages de la donnée et remise à la destination locale.
- **LIVE** : entrée fraîche ; **HELD** : dernière valeur conservée parce que l’entrée est absente, invalide ou trop ancienne.
- **EVENT / last sent** : dernier événement transmis ; le graphe le représente comme une impulsion, sans le répéter en sortie.
- **PAUSED** : route conservée mais désactivée par la sélection.
- **READY / OFFLINE**, sent, drops : état local de destination et compteurs. UDP n’accuse pas réception ; READY n’est pas une preuve que le logiciel distant a utilisé le paquet.

Les lignes mouvantes utilisent l’échelle 0…1 ou −1…+1. L’observation graphique est à 10 Hz et peut regrouper visuellement plusieurs événements sans supprimer leurs envois. **Edit** ouvre les contrôles de la donnée correspondante.

### Maintien de dernière valeur

Un contrôle continu garde sa dernière valeur livrée ; sa courbe reste en plateau, y compris pendant la recréation d’une route au rechargement du projet. Une vraie nouvelle valeur valide, même zéro, la remplace. Le timestamp d’origine reste conservé et l’état HELD explicite. Une source jamais mesurée n’invente pas zéro.

Les sorties inchangées / maintenues peuvent être rappelées au maximum à 1 Hz. Une destination indisponible limite aussi ses tentatives pendant ce plateau. Les événements discrets ne sont pas conservés ni rejoués comme rappels.

[![Monitor out réel filtré sur deux données retenues](help/screenshots/output-monitor.png)](help/screenshots/output-monitor.png)

*Les réglages appartiennent à chaque donnée ; il n’y a pas de réglage de courbe global dans ce monitor.*

## Sauvegarder, lire et organiser

### Image fixe

**Load video / image…** accepte aussi PNG, JPG/JPEG et BMP (WebP selon le plugin fourni). Une image fixe fournit luminosité, couleurs et Grid sur une seule image conservée ; les flips la réanalysent immédiatement à son timestamp original. Aucun FPS n’est inventé et les mesures temporelles de mouvement ne sont pas valides sans historique vidéo. Les commandes Play/vitesse/Loop sont destinées aux vidéos et sessions, pas à cette image fixe. Remettre un format webcam ou charger une vidéo pour revenir au flux animé.

### Trois types de fichiers

| Fichier | Contenu / commande |
| --- | --- |
| .ihub | Projet ou template : entrées, analyse, sélection, plages, contrôles individuels, routes et disposition. Open / Load le restaure ; Save l’enregistre. |
| .ihrec | Session de signaux et événements publiés, avec timestamps et valeurs RAW lorsqu’elles sont disponibles. Ce n’est pas un enregistrement audio/vidéo. |
| .mp4 / .mkv / .mov / .avi | Fichier vidéo en entrée, réellement décodé. Le codec du contenu doit être pris en charge par le backend Windows. |

### Transport VIDEO et REPLAY

La barre **VIDEO** commande le fichier vidéo chargé ; **REPLAY** commande la session .ihrec. Play démarre/reprend, Pause suspend, Stop arrête et revient au début. Le curseur change la position ; en pause de session, les états sont restaurés sans rejouer les événements.

Le bouton de vitesse passe par 0,25×, 0,5×, 1×, 2×, 3× et 4×. Loop remet au début en fin de fichier/session. La webcam directe ne se rembobine pas. Un seul slot vidéo reçoit soit la webcam soit un fichier. Une lecture vidéo peut être analysée et enregistrée comme session de données.

Recharger un projet avec le même fichier vidéo conserve sa lecture. Le projet garde sa configuration ; la position de lecture en cours n’est pas un fichier de montage vidéo.

### Aperçus libres

**Open preview +** choisit les vues. **×** ferme ; **‹ / ›** change l’ordre ; **↗** détache une fenêtre ; Dock la remet dans l’espace de travail. Les fenêtres libres sont déplaçables et redimensionnables. La disposition et la géométrie sont sauvegardées. Fermer les vues inutiles évite leur travail d’image.

[![Panneau réel de choix des entrées](help/screenshots/project-inputs.png)](help/screenshots/project-inputs.png)

*Une famille peut être activée avec ses analyses ; les adaptateurs individuels restent disponibles.*

## Dépannage pratique

**Fenêtre terminal :** l’exécutable Windows utilise le sous-système graphique. Un lancement depuis le raccourci ou par double-clic ouvre l’application sans terminal. Les diagnostics redirigés et fichiers de log restent disponibles. Un terminal que vous avez ouvert vous-même reste sous votre contrôle.

| Symptôme | Vérifier |
| --- | --- |
| Liste trop longue | Cocher les canaux utiles puis Hide unselected data dans Creative ou le monitor. Afficher le catalogue reste possible sans activer toutes les analyses. |
| Liste vide | Show all data, All sources, recherche vide. Aucun canal coché donne volontairement une liste vide en vue sélectionnée. |
| Normalize semble sans effet | Vérifier la donnée indiquée dans l’éditeur, sa dernière valeur valide et sa plage. Si la donnée vaut déjà 1, changer la plage ou regarder une valeur intermédiaire. Le graphe d’entrée RAW ne doit pas être modifié par les réglages de sortie. |
| Gate donne zéro | Réduire le seuil ou le désactiver. Il agit après gain / courbe / inversion / lissage. Vérifier OUT et la courbe de réponse. |
| Courbe figée HELD | Regarder validité et age. Le plateau est un maintien, pas du tracking frais. Vérifier que l’entrée et l’analyse correspondante sont ON. |
| Optical Flow invalide | Vérifier permission, donnée cochée / aperçu, analyse vidéo ON et détails texturés dans l’image. Une image noire ou uniforme ne donne pas de direction fiable. |
| Grid n’apparaît pas | Vérifier Grid / Blobs allowed et l’analyse vidéo. Select cell energies sélectionne la grille courante ; Show all data permet de choisir d’autres mesures de cellule. |
| Vidéo lente / CPU élevé | Comparer Input Hz et analysis Hz. Fermer les vues, réduire la résolution de travail avec ECO, désactiver Face / Flow inutiles, puis essayer le plafond optionnel. Preview FPS ne règle pas l’entrée. |
| OSC non reçu | Vérifier IP, port d’écoute, adresse de donnée et configuration du destinataire. Les compteurs sont locaux ; UDP ne confirme pas la réception. |
| Routes invisibles mais conservées | Show all routes. Les routes décochées sont PAUSED. Une case retenue sans route ne crée pas encore une sortie Monitor out. |
| Appareil indisponible | Lire l’erreur de l’adaptateur et vérifier si un autre logiciel le monopolise. L’arrêt/reprise logiciel peut libérer l’accès. Une reconnexion physique ou un reboot n’est pas un diagnostic de routine ; le Q2n doit retrouver son mode webcam après une déconnexion physique. |

Les signaux sont des observations : conserver leurs informations de validité, confiance et âge lorsqu’elles comptent pour le mapping. Les descriptions empiriques ne promettent pas une reconnaissance sémantique certaine.

### Pour aller plus loin

[Guide utilisateur](USER_GUIDE.md) · [Formats de sauvegarde](PHASE_5_FORMATS.md) · [Lancement sans interface](HEADLESS.md)
