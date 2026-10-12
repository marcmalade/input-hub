# Corrections — quatrième série, 4 octobre 2026

Autorisation : les quatre corrections demandées avec la vidéo `ScreenWatcher_2026-10-04_09-27-47.mp4` et les deux captures. Maintenance de l'application existante ; aucune nouvelle phase. Les pièces jointes servent d'observation. La vidéo de 9,37 secondes a été examinée par extraction d'images ; elle montre notamment que le catalogue reste long malgré la sélection.

## Comportements livrés

1. **Masquer les données non retenues** : Show all data / Hide unselected data agit sur les chemins cochés, dans Creative, Advanced monitor et Monitor out, ainsi que sur les listes de routes. Les sources ON et les données cochées restent deux choix distincts. Le catalogue complet reste disponible pour ajouter des données ; une sélection vide affiche une aide. Un chemin technique explicitement coché reste visible. Le filtre persiste dans le projet et lors du changement de vue. Décocher un canal met ses routes existantes en pause ; recocher les réactive. Ajouter une route coche automatiquement son canal. Les anciennes routes actives sont intégrées à la sélection au chargement, sans réactiver celles qui étaient désactivées.
2. **Contrôles individuels** : Edit sur chaque donnée ou sortie ouvre un éditeur indépendant, avec son nom et son chemin. Normalize observed range, Learn range 3 s, plage d'entrée, sortie 0…1 ou −1…+1, gain 0…4, courbe 0,25…4 avec graphe de réponse, inversion, lissage et noise gate. Le reset ne concerne que cette donnée. Les réglages s'appliquent à toutes ses routes OSC/MIDI, sont réactifs sur une valeur conservée et se sauvegardent par chemin. Gain/courbe/lissage/gate ne transforment pas les événements discrets. Les valeurs RAW et leurs temps restent intacts.
3. **Project inputs repensé** : trois onglets Inputs, Video analysis, Data & outputs. Les boutons Audio, Video/Camera et Leap activent acquisition et analyse ensemble ; les adaptateurs individuels restent accessibles. Grid présente ses zones, dimensions, sélection d'énergies et aide contextuelle. La cadence suit par défaut les frames fraîches de l'entrée. ECO/BALANCED/FULL définissent surtout la résolution d'analyse 160×90 / 240×135 / 320×180 et les budgets Leap/Face. Le plafond d'analyse vidéo 15/25/30 Hz est désormais une option explicite ; il ne change pas l'acquisition. Le panneau distingue aussi sélection d'affichage, calculs nécessaires, rafraîchissement des aperçus et fréquence maximale des contrôles OSC.
4. **Help et tutoriel hors ligne** : bouton dans Creative et Advanced monitor, aides dans l'éditeur et Project inputs. Guide français en douze rubriques : démarrage, sélection, traitements individuels, cadence, Grid, Optical Flow, analyses vidéo, audio, autres entrées, sorties, projets/lecture et dépannage. Explications des différences temporelles, persistance, foreground, blobs, régions de couleur mouvantes, Flow par correspondance de patches, Face, HELD et événements. Tutoriels vidéo→OSC, Grid à deux zones et réglage d'amplitude. Sept captures réelles de l'application, sans génération d'images. Le guide et ses captures sont inclus dans les deux packages ; le bouton navigateur permet recherche, zoom et impression.

Chaîne d'une donnée continue : plage/remappage → bornage → gain → bornage → courbe signée → inversion → lissage → gate d'amplitude → bornage final. Le gate produit un zéro valide sous le seuil ; il ne suspend pas la route et n'a pas d'hystérésis. Le rendu des sorties ne crée pas d'envois supplémentaires.

## Validation

État final : **CORRECTIONS LIVRÉES — VALIDATION LOGICIELLE PASS**.

Les builds Windows x64 Release et Debug passent. Le cœur indépendant de Qt passe ses 4/4 tests (10,93 s). Les suites complètes passent : Release 20/20 (49,37 s), Debug 20/20 (66,05 s), dans `release-final-tests.log` et `debug-final-tests-isolated.log`. Après le dernier ajustement qui conserve la plage de sortie choisie quand on change ou apprend la plage d'entrée, les trois tests concernés repassent : Release 3/3 (13,48 s), Debug 3/3 (17,45 s), dans `release-range-tests.log` et `debug-range-tests.log`.

| Contrôle comportemental | Résultat et preuve sous `artifacts/corrections-round4/` |
| --- | --- |
| Sélection Qt et routes | Trois canaux/routes au départ ; deux après décochage ; route retirée de la vue et mise en pause. Afficher tout restaure le catalogue et les trois routes. Le bouton Monitor out et le passage Advanced/Creative respectent le choix. `native-final-logs/inputhub.log`, `tutorial-*.png` ; résultat `ROUND4_UI_PASS selected=2 visible_signals=2 visible_routes=2 rejected=0`. |
| Éditeur Qt | Boutons Normalize/Apply range, curseurs gain/courbe et gate réellement invoqués. Peak 0,02 → 1 après Normalize ; plage 0…0,08 + exposant 0,5 → 0,5 ; gain 2 → √0,5 ; gate 0,8 → zéro. Les autres canaux restent inchangés dans la fixture sans fichier. Le RAW 0,02 et son timestamp d'origine restent identiques. |
| Sources et Help | Boutons de familles ON/OFF vérifiés ; arrêt/reprise du fichier vidéo par le bouton Video/Camera. Bascule de cadence vérifiée. Help s'ouvre avec sa rubrique Grid et une capture chargée. Aucun TypeError, ReferenceError, boucle de binding ou image manquante dans le journal natif final. |
| Coût/cadence avec décodage Qt réel | MP4 320×180 à 20 FPS, ECO, motion energy seul et aperçus fermés. Sur deux fenêtres de 1,2 s : 24 frames reçues/24 analysées en suivi d'entrée ; 24 reçues/18 analysées avec plafond ECO. Zéro sample rejeté. `video-cadence.log`. La suite perception vérifie aussi l'image ECO réellement réduite à 160×90. |
| Modèles et projets | Filtre strict de données et routes, catalogue conservé, sélection vide, pause/reprise des envois, réglages individuels signés, persistance et validation des valeurs invalides couvertes par `ui_model_tests` et `session_tests`. |
| Documentation | Sept références d'images du HTML vérifiées, captures inspectées visuellement et Help inspecté dans le rendu Qt. Sources : `docs/help/screenshots/`. |
| Portable standard isolé | PATH limité à Windows, variables QML/plugins de développement retirées. Scroll sources/signaux conservé à 140 px ; contrôles individuels, sélection, arrêt/reprise du fichier et Help embarqué PASS. `package-standard-scroll.log`, `package-standard-ui.log`, `package-standard-help.png`. |
| Portable Orion isolé | Même contrôle des quatre corrections PASS ; régression des aperçus et de 40 transitions logicielles Leap PASS, 208 battements UI et 84 frames vidéo. `package-orion-ui.log`, `package-orion-leap.log`. Aucun défaut QML ni image manquante dans les journaux finaux. |

Le rendu de vérification est le vrai QML avec backend Qt logiciel/offscreen. Les valeurs scalaires sont simulées ; les vidéos sont réellement décodées. Une première suite Debug exécutée pendant la compression du package a dépassé un délai de la fixture UI ; son contrôle isolé repasse 1/1, puis la suite complète est reprise sans cette charge concurrente. Aucun nouveau test physique de webcam, audio ou geste Leap n'est revendiqué.

## Livrables Windows

- Portable standard final : `artifacts/INPUT-HUB-1.0.0-win64-20261004-103911/inputhub.exe`.
- Portable Orion final : `artifacts/INPUT-HUB-1.0.0-win64-with-Orion-20261004-104133/inputhub.exe`.
- Installateurs reconstruits : `artifacts/INPUT-HUB-1.0.0-Setup.exe` et `artifacts/INPUT-HUB-1.0.0-Setup-with-Orion.exe`.
- SHA-256 commun des exécutables, vérifié contre le dernier build : `C50A8CC50A8321D61A3A3E4CC7ADB04A018B377756E05DCB3CB883E51DE91F9C`.
- SHA-256 installateur standard : `8CD3E9C26B7A3AB0C75AB7D9805631D54B806478D54A1FBD6E732BB2D1153802`.
- SHA-256 installateur Orion : `7B6AA1C2875999304E4F6D495EB1324526BBE464DD8EA5AEE1275A2EF0A46458`.

Empreintes : `artifacts/corrections-round4/deliverable-hashes.json`. Les deux manifests et les symboles Release ont été actualisés. Le HTML et les sept captures de chaque package sont identiques aux sources finales, vérification par SHA-256. Les captures de Help confirment le chargement depuis le dossier embarqué. L'avertissement `dxcompiler.dll` / `dxil.dll` de windeployqt est non bloquant pour le rendu logiciel testé. Les packages de 10:39 / 10:41 remplacent les candidats antérieurs de cette série ; les anciennes installations externes n'ont pas été remplacées automatiquement.

## Fichiers modifiés

- `include/inputhub/routing/routing.hpp`, `src/routing/routing.cpp` : pause/reprise des routes d'un chemin, état enabled du monitor.
- `include/inputhub/ui/diagnostics.hpp`, `src/ui/diagnostics.cpp` : filtre strict des données et des routes, catalogue complet indépendant.
- `include/inputhub/session/controller.hpp`, `src/session/controller.cpp`, `src/session/project_validation.cpp` : contrôles par donnée, sauvegarde/validation, sélection et Help local.
- `include/inputhub/analysis/perception.hpp`, `src/analysis/perception.cpp` : suivi d'entrée ou plafond optionnel, dimensions Grid observables.
- `qml/Creative.qml`, `qml/Main.qml`, `qml/ProjectInputs.qml`, `qml/SignalEditor.qml`, `qml/HelpWindow.qml`, `qml/PanelButton.qml`, `qml/PanelEntry.qml` : panneaux, contrôles et navigation d'aide.
- `src/ui/main.cpp`, `tests/session_tests.cpp`, `tests/ui_model_tests.cpp`, `tests/perception_tests.cpp`, `CMakeLists.txt` : contrôles comportementaux, captures et compilation.
- `scripts/package-windows.ps1`, `README.md`, `docs/TUTORIAL.html`, `docs/help/screenshots/*.png`, `docs/USER_GUIDE.md`, `docs/PERCEPTION.md`, `docs/PHASE_5_FORMATS.md`, ce rapport et `PROJECT_STATUS.md` : packages, mode d'emploi, format et preuves.

## Limites pratiques

- Normalize calibre au clic ; un futur pic plus grand est borné. Recalibrer ou choisir une plage connue. Un vrai zéro reste zéro. Le traitement est commun aux routes d'un même chemin ; les chemins distincts ont leurs propres réglages.
- Une nouvelle sélection peut rester sans mesure tant que l'entrée ou l'analyse nécessaire est OFF. Afficher le catalogue ne force pas tous les calculs. Un aperçu ouvert peut demander du calcul supplémentaire.
- Les profils réduisent le travail spatial et certains budgets ; ils ne garantissent pas une cadence soutenue sur toute configuration. Si l'analyse prend du retard, elle choisit la frame fraîche la plus récente sans bloquer l'acquisition. Le débit affiché au redémarrage peut encore se stabiliser.
- Les sorties HELD conservent une mesure ; leur timestamp n'est pas rendu artificiellement récent. Les paquets déjà remis à une destination peuvent finir de partir après une pause. Monitor out observe la remise à la destination, pas un accusé de réception UDP distant.
- Pas de reboot, intervention physique, changement de service/driver ou réinstallation externe automatique. Installateurs compilés ; installation/désinstallation non répétée dans cette série. Codec et vitesse de lecture restent dépendants du backend Windows.

Phase suivante : aucune définie.

STOPPED — waiting for explicit authorization to start the next phase.
