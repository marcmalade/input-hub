# INPUT HUB

Seventh Moon Labs — application autonome qui centralise les données de capteurs pour la création.

[Lire en anglais](README.md)

## Windows 64 bits · Version portable 1.0.0

Le lien ci-dessous permet de télécharger directement la version portable pour Windows 64 bits sans Orion.

**[Télécharger INPUT HUB pour Windows 64 bits sans Orion (.exe)](https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe)** (39 Mo)

[Notes de version en français](docs/RELEASE_1.0.0.fr.md)

### Démarrage rapide

1. Double-cliquez sur `INPUT-HUB-1.0.0-win64-portable.exe` et choisissez un dossier vide pour l’extraction.
2. Ouvrez ce dossier et double-cliquez sur **`inputhub.exe`**. Gardez les DLL et les sous-dossiers à côté de l’application.
3. Pour essayer INPUT HUB sans périphérique, cliquez sur **Synthetic demo**.

## Présentation

INPUT HUB combine des données vidéo, audio, OSC, MIDI Windows et GameInput. Il peut aussi recevoir les données d’un contrôleur Leap Motion via Orion si vous disposez du SDK compatible. Neuf générateurs synthétiques permettent de tester le logiciel sans matériel.

Les phases 1 à 6 ont apporté un moteur C++20, un registre dynamique des signaux, une horloge monotone et un journal d’événements horodatés. L’interface de diagnostic monochrome en Qt 6 et QML affiche l’état des sources, les masques vidéo, les grilles spatiales, le spectre audio, la géométrie des mains et, en option, les points de repère du visage. Vous pouvez suivre les événements, la validité et la confiance des signaux, leur fréquence mesurée, leur historique récent, les règles d’interaction, les valeurs et erreurs des routes ainsi que l’état des émetteurs de médias. Le moteur de la phase 4 gère également OSC, OSCQuery, les sorties MIDI et les émetteurs Spout.

La phase 6 ajoute le fonctionnement sans interface à partir d’un projet, la gestion des défaillances, la relecture indépendante, les sauvegardes atomiques, la récupération d’enregistrements interrompus, la rotation des journaux, le diagnostic des plantages et le déploiement Windows. Les critères de publication figurent dans le [guide utilisateur](docs/USER_GUIDE.md), le [guide du mode sans interface](docs/HEADLESS.md), le [guide de compilation et de publication](docs/DEVELOPMENT.md) et le [rapport de validation](docs/PHASE_6_VALIDATION.md).

Le [tutoriel en français](docs/TUTORIAL.html) présente la sélection des entrées et des données, les réglages de chaque signal, la grille, le flux optique et les autres analyses à l’aide de captures d’écran. Dans l’application, ouvrez **Help / Tutorial**.

La mise à jour du 4 octobre ajoute l’apprentissage du maximum par donnée avec **Auto highest**. Cliquez une fois pour démarrer la mesure, puis une seconde fois pour retenir le pic. Vous pouvez aussi retourner indépendamment les images vidéo, webcam, fixes et infrarouges, sélectionner les données et aperçus infrarouges stéréo du Leap, et régler la décroissance de la persistance. Sous Windows, l’application de bureau démarre sans fenêtre de console. Consultez le [rapport de la cinquième série de corrections](docs/CORRECTIONS_2026-10-04_ROUND5.md) pour les résultats de validation et de déploiement.

## Compiler sous Windows

La compilation nécessite CMake 3.24 ou plus récent, un compilateur C++20, le SDK Windows et Qt 6.8 ou plus récent avec Quick, QuickControls2, Multimedia et Network. Le [rapport de validation de la phase 2](docs/PHASE_2_VALIDATION.md) décrit les outils et le matériel utilisés. Python sert à récupérer les SDK de développement et à lancer la sonde facultative en conditions réelles. Les deux exécutables fonctionnent sans Python.

Avant de configurer l’interface de la phase 4, lancez `./scripts/fetch-spout.ps1`. Ce script télécharge le SDK de développement Spout 2.007.017, vérifie son empreinte SHA-256 et le place dans `.deps/`, que Git ignore. Consultez la [licence d’origine](docs/third_party/Spout2-LICENSE.txt).

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="$PWD/.deps/Qt/6.8.3/msvc2022_64"
cmake --build build --config Debug -- /m:1 /nr:false
$env:PATH = "$PWD/.deps/Qt/6.8.3/msvc2022_64/bin;$env:PATH"
ctest --test-dir build -C Debug --output-on-failure
& ./build/Debug/inputhub.exe
```

Avec Visual Studio 2022, utilisez `-G "Visual Studio 17 2022"`. L’exécution en série de MSBuild évite les restrictions sur les canaux nommés dans l’environnement de compilation local. Le script `scripts/run-diagnostics.ps1` lance la version de développement en configurant les chemins Qt.

Pour compiler et tester le moteur sans Qt, utilisez les commandes suivantes.

```powershell
cmake -S . -B build-core -DINPUTHUB_BUILD_UI=OFF
cmake --build build-core --config Debug -- /m:1 /nr:false
ctest --test-dir build-core -C Debug --output-on-failure
```

Sur les autres plateformes C++20, choisissez un générateur CMake adapté et ajoutez `-DCMAKE_BUILD_TYPE=Debug` pour les générateurs à configuration unique. Les instructions ci-dessus ont été vérifiées sous Windows. Qt est requis quand `INPUTHUB_BUILD_UI=ON`.

L’adaptateur MIDI Windows utilise WinMM et ouvre par défaut toutes les entrées disponibles. Les manettes utilisent Windows GameInput. Si CMake trouve le SDK Orion 3.2.1 local, il active l’adaptateur LeapC pour les mains et l’infrarouge ainsi que le module de reconnaissance des gestes historiques qui utilise `Leap.dll`. Cette DLL est copiée à côté de l’exécutable de développement et chargée à la demande. Les autres sources démarrent indépendamment du SDK. Si la bibliothèque LeapC se trouve ailleurs, indiquez son chemin dans `INPUTHUB_LEAPC_DLL`.

## Diagnostic

Lancez `inputhub --list-devices` pour consulter les identifiants et les modes des caméras et microphones Qt, les indices des entrées MIDI Windows et les manettes GameInput. Les nouveaux projets s’ouvrent avec les entrées désactivées et le sélecteur **Project inputs**. **Synthetic demo** active les générateurs de test. L’option de développement `--live` démarre les adaptateurs réels disponibles.

La vidéo et l’audio utilisent les périphériques par défaut. OSC écoute sur le port UDP 9000 et MIDI sur tous les ports d’entrée. Les périphériques indisponibles restent visibles avec un message d’erreur et le logiciel réessaie de les connecter. Vous pouvez arrêter ou reconnecter chaque source indépendamment. L’aperçu caméra affiche les images brutes et la vue **Perception** affiche les résultats d’analyse.

Avant le démarrage, `Source::configure` accepte `device_id`, les paramètres caméra `width`, `height` et `fps`, les paramètres microphone `sample_rate` et `channels`, les paramètres OSC `port` et `bind_address`, l’indice MIDI `device_index` et le chemin Orion `dll_path`. La caméra conserve une résolution d’analyse indépendante via `analysis_width` et `analysis_height`.

`LeapOrionSource::latest_native_image()` et `image_history()` donnent accès à des copies en nombre limité des deux vues infrarouges d’origine et de leurs grilles de distorsion. L’adaptateur historique conserve jusqu’à 1 024 événements natifs de balayage, de cercle, de frappe de touche et de toucher d’écran avec les horodatages du service. Les routes de la phase 4 peuvent envoyer les signaux dérivés à TouchDesigner par OSC ou MIDI. INPUT HUB fonctionne indépendamment de TouchDesigner.

`TemporalVideoBuffer::shifted` retrouve les images par horodatage, notamment avec le décalage de 50 ms. `AudioSource::raw_since` et `OscSource::raw_since` donnent accès aux historiques bornés des entrées brutes et au nombre d’échantillons manqués.

`inputhub-diagnostic` exécute un court test de validation en console sans matériel. Pour lancer un projet sans interface, utilisez `inputhub --headless project.ihub`.

Consultez aussi [l’architecture](docs/ARCHITECTURE.md), [l’API publique](docs/PUBLIC_API.md), [le routage](docs/ROUTING.md), [l’état du projet](PROJECT_STATUS.md) et le [document de référence](docs/INPUT_HUB_CODEX_MASTER_COMMAND.md).

## Perception

Choisissez **ECO**, **BALANCED** ou **FULL** pour définir la résolution de travail et les ressources allouées aux analyses Leap et Face. Par défaut, l’analyse suit les nouvelles images vidéo. Le plafond facultatif limite l’analyse à 15, 25 ou 30 Hz selon le profil. L’acquisition conserve sa propre cadence. **Learn Background** utilise 20 images stables pour calibrer le fond. **FACE** et **FLOW** sont facultatifs. Le [guide de perception](docs/PERCEPTION.md) décrit les algorithmes, la validité, les cadences, les limites, le calibrage et l’installation des modèles optionnels.

Pour une utilisation en direct, compilez et lancez la version Release.

```powershell
cmake --build build --config Release -- /m:1 /nr:false
./scripts/run-diagnostics.ps1 -Configuration Release
```

Les contrôles complémentaires sont `inputhub-analysis-tests`, `inputhub-perception-tests`, `inputhub-perception-tests --face-models` et `inputhub-analysis-tests --benchmark`. La commande `inputhub --perception-probe --profile 1 --face` effectue un diagnostic de développement de 15 secondes en direct et affiche les fréquences par source, les erreurs, les rejets et la charge du processeur. Consultez le [rapport de validation de la phase 3](docs/PHASE_3_VALIDATION.md).

## Interaction, routage et sorties

L’onglet **Routes** affiche en direct les valeurs d’entrée, les valeurs traitées et les sorties, les fréquences de mise à jour, les erreurs, l’état des destinations, les émetteurs de médias et les 22 règles d’interaction indépendantes des capteurs. Pendant la session, vous pouvez parcourir les règles et changer l’ordre de priorité des sources candidates. L’option `--routing-config docs/phase4-routing-example.json` charge au démarrage des règles, routes, traitements, destinations et modèles supplémentaires pour la session. Les projets modifiables au format `.ihub` sont décrits plus bas.

Par défaut, l’énergie du mouvement de la webcam part vers OSC en UDP sur le port 9010, la valeur d’interaction `focus_x` vers une deuxième destination OSC sur le port 9011 et le début du pincement de la main Leap HAND A vers la note MIDI 60. OSCQuery écoute en HTTP sur le port local 5678. Cinq émetteurs Spout nommés sont disponibles. Pour choisir une sortie MIDI, définissez `INPUTHUB_MIDI_OUT_PORT` avec une partie de son nom. Par défaut, le premier port de bouclage virtuel est prioritaire.

L’application démarre même si le récepteur est indisponible. L’état de la destination distingue l’envoi d’un datagramme UDP de la confirmation d’un récepteur distant. Le [guide de routage](docs/ROUTING.md) précise les chemins, le format JSON, les paramètres de traitement et les limites.

Utilisez `inputhub --list-devices --list-device-modes` pour examiner les formats caméra. Les variables facultatives `INPUTHUB_CAMERA_WIDTH`, `INPUTHUB_CAMERA_HEIGHT` et `INPUTHUB_CAMERA_FPS` sélectionnent le mode d’acquisition. Le format JPEG correspondant est privilégié quand il est disponible pour réduire la bande passante USB. Sur la Q2n-4K testée, les valeurs `864`, `480` et `15` avec `QT_MEDIA_BACKEND=windows` sélectionnent le mode validé. Lors du test simultané, l’ancien Leap Motion Controller utilisait un port USB distinct, directement sur le PC.

## Espace de création, projets et relecture

La vue par défaut va de **Sources** à **Signals**, puis à **Routes & Outputs**. Cliquez sur un signal pour examiner sa valeur en direct et son historique récent, puis envoyez-le vers OSC ou MIDI CC. **OSC/MIDI Learn** sélectionne le prochain contrôle reçu. L’inspecteur regroupe le calibrage de la pièce, du microphone, du Leap et des plages de valeurs génériques. Le moniteur avancé est accessible dans l’en-tête. L’interface utilise une palette monochrome sombre et le logo Seventh Moon Labs fourni par l’utilisateur, mis à jour le 3 octobre 2026.

Au démarrage sans argument, **Project inputs** s’ouvre avec toutes les sources désactivées. Sélectionnez les entrées et les analyses, le profil de traitement, le niveau de détail **Essential** ou **Full** des grilles et des régions détectées, puis la cadence d’aperçu de 5, 15 ou 30 images par seconde. Enregistrez ces choix avec le projet. Les listes de sources et de signaux conservent leur position de défilement pendant les mises à jour.

Pour démarrer la démonstration sans activer de périphérique, exécutez cette commande.

```powershell
& ./build/Release/inputhub.exe --demo --project docs/phase5-demo.ihub
```

Le champ du projet accepte les fichiers JSON `.ihub`. Le champ de session accepte les enregistrements JSON Lines `.ihrec`. La barre inférieure permet d’enregistrer, d’arrêter, de charger, de lire, de mettre en pause, de se déplacer dans la session, de régler la vitesse ou de lire en boucle. Pendant la relecture, le logiciel suspend les adaptateurs physiques et réutilise les mêmes chemins publics de signaux qu’en direct. Le [guide des formats et du déroulement d’une session](docs/PHASE_5_FORMATS.md) décrit les fichiers, le calibrage et les limites. INPUT HUB fonctionne sans environnement d’exécution Python ou TouchDesigner.
