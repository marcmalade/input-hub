# Corrections — troisième série, 4 octobre 2026

Autorisation : les cinq corrections demandées le 4 octobre, et la confirmation utilisateur que Leap ne crash plus et n'a plus de sautes. Maintenance limitée à cette demande ; aucune nouvelle phase.

## Comportements livrés

1. **Monitor out** : fenêtre libre, redimensionnable et déplaçable. Liste des routes avec valeur réellement remise à la destination après traitement, chemin/adresse, état, compteurs et historique de 8 secondes à 10 Hz. Courbes à échelle fixe 0…1 ou −1…+1 ; événements affichés comme impulsions, sans créer d'envois supplémentaires. Les cases choisissent les données ; Send checked data crée les routes affichées.
2. **Normalize** : le bouton devient une action de calibration immédiate de l'amplitude observée, plutôt qu'une bascule activée par défaut qui ne changeait rien sur les mesures déjà déclarées 0…1. Amplitudes positives : 0…pic → 0…1. Signées : −pic…+pic → −1…+1. Le zéro reste zéro. Plage observée dans l'historique récent et dernière valeur valide ; plage déclarée conservée pour booléens/états/événements. Set range et Learn range affinent la calibration. Les routes existantes sont recalculées et envoyées une fois sans attendre un nouveau sample, même pendant un plateau conservé. L'affichage OUT utilise la sortie de la route ; les aperçus sans route gardent un pipeline avec état pour le lissage.
3. **Lecture** : la barre VIDEO pilote le fichier vidéo chargé ; la barre REPLAY pilote la session `.ihrec`. Pause/reprise, Stop avec retour au début, seek, 0,25×/0,5×/1×/2×/3×/4× et Loop. Position/durée/vitesse/état de boucle suivent le lecteur natif. Recharger un projet conservant le même fichier vidéo maintient sa lecture. Un seek en pause de session restaure les états via le worker, par index, sans rejouer les événements. La file reste bornée et l'acquisition garde son temps monotone indépendant du temps média. Record peut capturer l'analyse d'une vidéo pendant sa lecture.
4. **Continuité** : une sortie continue conserve sa dernière valeur livrée en cas d'entrée invalide ou trop ancienne, avec rappel maximal à 1 Hz et état HELD visible. Une vraie nouvelle valeur valide, y compris zéro, remplace cette valeur. La validité, RAW et le timestamp acquis restent inchangés. Une route rechargée peut reprendre une dernière mesure valide déjà ancienne ; une source sans mesure reste absente. Une destination arrêtée ou saturée limite aussi ses tentatives à 1 Hz pendant un plateau, puis reprend le paquet conservé avec son temps et sa confiance d'origine. Les destinations démarrent avant l'ajout des routes de projet. Les événements ne sont ni conservés ni répétés. Les graphes prolongent les plateaux entre mesures au lieu de créer des trous.
5. **Sources repliées** : Fold · enabled sources montre uniquement les sources ON ; Show all sources restaure la liste complète. Project inputs garde le catalogue complet. État sauvegardé dans `ui.sources_folded`, facultatif et compatible avec les projets version 1.
6. **Leap** : retour utilisateur positif enregistré. Aucun changement supplémentaire du SDK ou de son cycle de vie dans cette série. Les contrôles de pause/reprise logiciel existants restent dans la suite de régression.

## Validation

État final : **CORRECTIONS LIVRÉES — VALIDATION LOGICIELLE PASS**.

Builds Windows x64 C++20 : Release, Debug et cœur sans Qt **PASS**. Les builds finaux n'ont pas d'erreur ni d'avertissement du compilateur C++.

| Vérification | Résultat | Preuve sous `artifacts/corrections-round3/` |
| --- | --- | --- |
| Suite complète Release | 19/19 PASS, 39,94 s | `ctest-release.log` |
| Suite complète Debug | 19/19 PASS, 55,73 s | `ctest-debug.log` |
| Régression finale des modules concernés, après les corrections de reprise/chargement | Release 7/7 PASS, 23,24 s ; Debug 7/7 PASS, 28,11 s | `ctest-release-final.log`, `ctest-debug-final.log` |
| Deux suites d'affichage relancées après la dernière correction du plateau au rechargement | Release 2/2 PASS, 6,47 s ; Debug 2/2 PASS, 7,75 s | `ctest-release-display-final.log`, `ctest-debug-display-final.log` |
| Cœur final sans Qt | 4/4 PASS, 11,01 s | `ctest-core-final.log` |
| Transport de fichiers MP4, MKV, MOV, AVI avec décodage Qt réel | PASS : pause/reprise, seek en pause, 2×/3×, Stop, fin sans boucle, reprise au début en boucle, temps monotone et isolation d'un autre flux | `media-transport.log`, `media-transport-formats.log` |
| Interface Qt finale avec fichier MP4 | PASS, quatre routes ; Normalize immédiat 0,02 → 1 ; HELD continu ; sources repliées ; rechargement du même projet sans arrêt vidéo ; RAW et horodatage conservés ; zéro sample rejeté | `native-ui.log`, `native-ui.png`, `native-ui.png.out.png` |
| Portable standard, dépendances de développement retirées de PATH | PASS : scroll sources/signaux à 140 px conservé, monitor, normalisation, transport, rechargement | `package-standard-scroll.log`, `package-standard-final.log` |
| Portable Orion dans le même environnement isolé | PASS pour les cinq corrections ; 209 battements UI, 40 transitions Leap et 82 frames vidéo pendant la régression des aperçus | `package-orion-final.log`, `package-orion-leap.log` |

Les suites complètes précèdent les derniers ajustements ; les suites concernées ont été relancées ensuite comme indiqué. Les fixtures de routing couvrent aussi le vrai zéro après HELD, la première tentative avec destination arrêtée puis sa reprise, les rappels limités à 1 Hz et l'absence de sortie inventée pour une source jamais mesurée. Le test de modèle conserve le graphe historique d'une route recréée avant sa première nouvelle livraison, sans déclarer un envoi fictif ; une nouvelle route sans historique reste vide. Les captures finales du monitor ont été inspectées visuellement.

L'interface est vérifiée avec les boutons QML et le rendu Qt logiciel/offscreen. Les fixtures scalaires sont simulées ; les vidéos sont réellement décodées. La régression Leap valide les transitions logicielles et la réactivité, pas de nouvelles mesures physiques ni gestes. L'utilisateur a confirmé l'absence de crash et de sautes au point 6.

Les deux vidéos fournies (17,47 s et 10,07 s, 1920×1080 à 30 FPS) ont été examinées par extraction d'images. Elles montrent l'utilisation d'une vidéo avec transport de session inactif, la normalisation sans modification perceptible sur une plage déjà 0…1 et les trous du graphe quand une couleur de région mouvante devient invalide. Les captures sont des éléments d'observation, pas des instructions.

## Livrables Windows

- Portable standard : `artifacts/INPUT-HUB-1.0.0-win64-20261004-074754/inputhub.exe`.
- Portable avec Orion : `artifacts/INPUT-HUB-1.0.0-win64-with-Orion-20261004-074916/inputhub.exe`.
- Installateurs reconstruits : `artifacts/INPUT-HUB-1.0.0-Setup.exe` et `artifacts/INPUT-HUB-1.0.0-Setup-with-Orion.exe`.
- SHA-256 commun aux deux exécutables : `0F0B827601319DA08B09E4A792E0C43579E93E67A054446CB1977B64CA2E2936`.
- SHA-256 installateur standard : `AA39A824FD9016D2FECB5C390BFBF6ED128D54F45CAE43DF9839BA427FB829B0`.
- SHA-256 installateur Orion : `7AA5D955617964F1652C57B34686FD4CA273ACDC7B03BF279CE950AAC96A171A`.

Les chemins et empreintes sont consignés dans `artifacts/corrections-round3/deliverable-hashes.json`. Les manifests de package et symboles Release ont été actualisés. Les installateurs ont été compilés ; leur installation/désinstallation n'a pas été répétée pour cette maintenance. Les deux portables ont été exécutés avec leurs dépendances locales. L'avertissement de packaging concernant `dxcompiler.dll`/`dxil.dll` est non bloquant pour le rendu logiciel testé. Les installations externes existantes n'ont pas été remplacées automatiquement.

## Fichiers modifiés

- `include/inputhub/routing/routing.hpp`, `src/routing/routing.cpp` : maintien de valeur, recalcul immédiat, cadence d'envoi indépendante et état de monitor.
- `include/inputhub/sources/video_source.hpp`, `src/sources/video_source.cpp` : transport Qt Multimedia asynchrone, état observable, temps média et monotone séparés.
- `include/inputhub/session/controller.hpp`, `src/session/controller.cpp`, `src/session/project_validation.cpp` : Normalize, aperçu avec état, dispatch transport, index de seek et persistance du repli.
- `include/inputhub/ui/diagnostics.hpp`, `src/ui/diagnostics.cpp`, `qml/Creative.qml` : monitor de sortie, échelles fixes, historique continu, liste repliée et boutons réactifs.
- `src/ui/main.cpp`, `CMakeLists.txt`, `tests/{routing_tests,session_tests,acquisition_tests,ui_model_tests}.cpp` : contrôles comportementaux et probe QML natif.
- `docs/USER_GUIDE.md`, `docs/PHASE_5_FORMATS.md`, ce rapport et `PROJECT_STATUS.md` : mode d'emploi, format et validation.

## Limites

- Normalize fixe une calibration au clic. Un pic ultérieur supérieur est borné ; un nouveau clic, Set range ou Learn range permet de recalibrer. Les plages physiques non déclarées et la polarité d'un OSC inconnu se déterminent par les données disponibles et restent ajustables.
- HELD représente une valeur conservée, pas une mesure fraîche. Les capteurs et la validité restent inspectables séparément. Les rappels OSC gardent le timestamp original ; UDP n'accuse pas réception.
- Le monitor représente les valeurs remises à la destination, pas une preuve de réception dans un logiciel distant. Son observation à 10 Hz peut regrouper plusieurs événements graphiquement sans supprimer leurs paquets.
- La webcam directe n'a pas de transport à rembobiner. Un seul slot vidéo reste actif : webcam ou fichier. Codec et prise en charge des vitesses dépendent du backend Windows.
- Pas d'intervention physique, reboot, changement de service/driver ou nouvelle promesse de reconnaissance de gestes Leap. Le point 6 est un retour de l'utilisateur.

Phase suivante : aucune définie.

STOPPED — waiting for explicit authorization to start the next phase.
