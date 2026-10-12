# Corrections — cinquième série, 4 octobre 2026

Autorisation : flip vidéo/webcam/image ; images infrarouges Leap comme source de données ; lancement sans terminal ; apprentissage Auto du maximum par donnée avec deux clics ; durée de persistance réglable. Maintenance de l’application existante. Aucune nouvelle phase préparée.

## Comportements

- **Flips** : Project inputs → Video analysis → Image orientation. Horizontal et vertical, indépendants pour Camera/Video/Image et IR A/B. Aperçu, analyse, coordonnées, Grid et Flow suivent l’orientation. Les pixels RAW et leurs temps restent intacts. Un flip annule le fond caméra appris ; refaire cette calibration si Foreground est utilisé.
- **Image fixe** : le dialogue Video / image accepte PNG/JPG/BMP et les formats Qt disponibles. Une seule image RAW, conservée à son timestamp original, sans débit inventé. Luminosité, couleurs et Grid sont analysables ; un flip réanalyse immédiatement. Pas de faux événements ou de références temporelles de mouvement. Les commandes de transport restent destinées aux vidéos et sessions.
- **Leap IR A/B** : permission séparée, bouton de sélection des deux énergies et ouverture des images dans Project inputs. Images, Motion, Persistence et Grid rejoignent les fenêtres réordonnables/détachables. Les chemins sont `/ih/v1/source/leap/orion/infrared/a/…` et `/b/…`, avec événements dans le namespace correspondant. Les sources d’analyse sont indépendantes ; IR A/B sont deux caméras, distinctes des slots HAND A/B. Les images monochromes restent dans leur géométrie native, avec distorsion conservée. L’analyse reprend le moteur CPU vidéo et les mêmes permissions/budgets. Sans données/routes/aperçus IR demandés, les requêtes SDK et analyses IR cessent. IR OFF ne détruit pas le SDK et conserve le suivi des mains déjà actif.
- **Terminal** : executable Windows compilé en sous-système GUI. Le raccourci et le double-clic ne créent pas de console. Stdout redirigé et logs restent disponibles. Headless peut réutiliser la console existante de son parent pour Ctrl+C, sans en créer une.
- **Auto highest** : premier clic sur une donnée continue/entière lance une capture agrégée ; second clic garde le pic et active sa normalisation immédiatement. Aucun délai fixe. Chaque mesure numérique valide acceptée compte, même entre deux rafraîchissements d’écran, indépendamment du tap d’enregistrement. Positif : 0…maximum. Signé : −amplitude…+amplitude. Le choix de sortie explicite reste conservé. Captures parallèles indépendantes ; séquence vide/invalide/à zéro conserve la plage précédente. L’Auto en cours est annulé au remplacement du projet ; seules les calibrations terminées sont sauvegardées.
- **Persistence decay** : curseur et champ numérique 0,05…10 s, défaut 0,7 s. Constante exponentielle commune Camera/IR : environ 37 % reste après une durée, 5 % après trois. Modifier la durée ne réinitialise pas la trace ; effet à la prochaine image fraîche. Ne remplace pas Smooth ni HELD.

Les réglages restent compatibles avec les projets version 1. Validation non destructive des champs nouveaux. Le logo reste absent conformément à la demande antérieure. Le guide Help a été étendu avec quatre captures réelles supplémentaires, sans génération d’images.

## Vérification

Builds Release, Debug et cœur sans Qt : **PASS**. Suites complètes finales : **21/21 Release**, **21/21 Debug**, **4/4 cœur sans Qt**. Aucun contournement du chemin Qt dans le shell : l’environnement du test CTest est corrigé. Les deux packages finaux passent leur validation avec PATH limité à System32 et sans chemins Qt/SDK externes : contrôle logiciel dans le standard, démarrage headless, puis contrôle avec images IR physiques dans Orion.

- Tests de pic bref écrasé avant un rafraîchissement UI, pics signés et entiers, données invalides/vides/zéro, captures parallèles et enregistrement simultané. Le test session vérifie le remappage d’une route active, l’intégrité RAW et les sauvegardes/calibrations/paramètres invalides.
- Tests du modèle de décroissance exponentielle et de sa modification sans reset ; valeurs hors bornes rejetées.
- Tests IR avec deux images asymétriques : positions indépendantes, flips X/Y, propriétés RAW et timestamp, Grid/masque, absence de travail hors demande, disparition et reprise logicielle. Tests d’un PNG fixe : pas de faux FPS, conservation après 650 ms, flip réactif au temps original, absence d’événements inventés.
- Le catalogue IR A/B est enregistré au démarrage, avant activation des sources. Un test vérifie la découverte des chemins motion/luminance à l’arrêt ; aucun traitement d’image physique n’est requis pour choisir ses données avant un projet.
- Le moniteur ne construit plus des historiques de points manquants pour les chemins jamais acquis. Cela évite les redessins et copies inutiles du catalogue IR inactif. Le catalogue augmenté avait exposé un ralentissement Debug dans le test de filtrage ; le test isolé et le test de modèles passent après cette correction, sans supprimer les contrôles ni les préconditions du scénario.
- La fixture QML d’images IR est isolée du SDK physique : elle ne charge pas le contrôleur réel pour tester des images simulées. La vérification matérielle reste un scénario distinct avec `--real-ir`. Les timeouts de la vérification finale venaient d’une omission du chemin des DLL Qt dans l’environnement CTest du nouveau test : Windows bloquait avant le démarrage de l’app. Ce test utilise maintenant le même chemin Qt et le même verrou OSCQuery que les autres tests QML. Les premiers logs sont conservés.
- Fixture SDK : requêtes d’images suspendues/reprises par demande, suivi connecté conservé, 40 transitions Leap ON/OFF avec fermeture SDK lente simulée.
- Test QML `corrections-auto-ir-flip` : vrais boutons Auto/flip, contrôle de durée, sélection et aperçus IR, apprentissage 0,12 après un pic suivi de 0,01 ; console absente et zéro timestamp rejeté.
- PE Windows : sous-système **2 (GUI)** pour Release et Debug. Les captures du guide sont réalisées dans des fenêtres Qt/QML natives, avec valeurs/images de validation explicitement identifiées.
- Lecture matérielle autonome : deux images IR natives **640×240**, puis reconnexion logicielle avec source indépendante conservée. Test du package Orion final avec SDK natif : **226 mises à jour A, 228 B**, aucun timestamp rejeté ; Auto 0,12, persistance 2,4 s et console absente. Ce sont des lectures physiques d’images, pas une validation de gestes réalisés pendant la session.
- Médias IR physiques pendant 14 secondes, caméra vidéo OFF : Spout a envoyé **602 images A et 601 B**, zéro erreur de média et aucun timestamp rejeté ; les deux récepteurs ont lu **376 / 375 images** de 640×240. Les files d’images non bloquantes ont signalé **2 / 4 pertes par contention**, sans masquer ces pertes ou interrompre l’acquisition. Le suivi Orion et les deux analyses sont restés connectés ; l’arrêt logiciel libère les workers proprement.

Les logs reproductibles et hashes sont dans `artifacts/corrections-round5/`. Les tests logiciels et physiques sont distingués ; aucun reboot, cycle USB, changement de pilote/service ou demande d’intervention physique.

## Livrables finaux

- Portable standard : `artifacts/INPUT-HUB-1.0.0-win64-20261004-124253/inputhub.exe`.
- Portable Orion : `artifacts/INPUT-HUB-1.0.0-win64-with-Orion-20261004-124351/inputhub.exe`.
- Installateurs : `artifacts/INPUT-HUB-1.0.0-Setup.exe` et `artifacts/INPUT-HUB-1.0.0-Setup-with-Orion.exe` ; manifestes et symboles Release reconstruits.
- Les deux exécutables portables sont identiques au build Release final, SHA-256 `5ECE3584F42659F5131E31FC9B33962EEA053F74B7F4CA2832B53A380C355C9F`.
- Installateur standard, SHA-256 `0011498C3065ADD68E77B33BE34987A5B4513FEA853A0D11A99E05E98DA72798`.
- Installateur Orion, SHA-256 `50F209A46BABF9EEDDB36CBC837605DF6245E49783469213A3EE7238B334F1C5`.
- Le guide et les quatre captures round5 des deux portables ont les mêmes hashes que les sources documentaires. PE GUI vérifié dans les deux packages. Contrôles, headless et fermeture native bornée passent ; aucun blocage restant dans ces vérifications.

Preuves finales : `release-complete-tests.txt`, `debug-complete-tests.txt`, `core-tests.txt`, `packaged-validation.txt`, `orion-native-probe.txt`, `deliverable-hashes.json` dans `artifacts/corrections-round5/`. Utiliser ces nouveaux livrables pour les corrections ; les anciennes copies externes ne sont pas remplacées automatiquement.

## Fichiers modifiés

- Core : `include/inputhub/core/registry.hpp`, `src/core/registry.cpp` ; capture de pics indépendante.
- Acquisition : `include/inputhub/sources/source.hpp`, `leap_orion_source.hpp`, `temporal_video_buffer.hpp`, `src/sources/leap_orion_source.cpp`, `video_source.cpp` ; demande IR, historique RAW, images fixes.
- Analyse : `include/inputhub/analysis/video.hpp`, `perception.hpp`, `src/analysis/video.cpp`, `perception.cpp` ; durée, orientation et workers IR indépendants.
- Session : `include/inputhub/session/controller.hpp`, `src/session/controller.cpp`, `project_validation.cpp` ; Auto, IR et sauvegarde/validation.
- UI/plateforme/média : `qml/Creative.qml`, `ProjectInputs.qml`, `SignalEditor.qml`, `src/ui/main.cpp`, `diagnostics.cpp`, `src/outputs/spout.cpp`, `include/inputhub/platform/runtime_support.hpp`, `src/platform/runtime_support.cpp`, `CMakeLists.txt`.
- Tests : `tests/core_tests.cpp`, `analysis_tests.cpp`, `perception_tests.cpp`, `session_tests.cpp`, `acquisition_tests.cpp`, `leap_pause_mock.cpp`, `ui_model_tests.cpp`.
- Documentation : README, PROJECT_STATUS, USER_GUIDE, TUTORIAL et ses quatre captures round5, PHASE_5_FORMATS, PUBLIC_API, PERCEPTION, HEADLESS, présent rapport.

## Limites

- Orion compatible et son service restent nécessaires aux images physiques. Le package standard n’embarque pas les DLL Leap. L’image IR n’est pas rectifiée ; les descripteurs restent empiriques.
- Une image fixe n’offre pas d’historique temporel ; luminosité/couleurs/Grid sont les usages couverts. Le nouveau contrôle de persistance concerne les traces vidéo/IR, pas une durée de maintien des événements.
- L’Auto mesure les échantillons acceptés par le moteur ; il ne peut récupérer une mesure perdue en amont par le périphérique ou une file bornée saturée. Les pertes restent visibles.
- Des tests courts ne sont pas une certification de longue durée ni de nouvelle machine. Pas de nouveau geste Leap ou stimulus audio physique demandé. Installations externes non remplacées automatiquement.

Phase suivante : aucune définie ; nouvelle instruction explicite requise.

STOPPED — waiting for explicit authorization to start the next phase.
