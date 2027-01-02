<p align="center">
  <img src="docs/media/seventh-moon-labs.svg" width="324" alt="Seventh Moon Labs">
</p>

<h1 align="center">INPUT HUB</h1>

<p align="center">
  <a href="README.md">Lire en anglais</a> · <strong>Français</strong> · <a href="#leap-motion-controller-1">Configurer le Leap Motion</a> · <a href="#entrées-et-pilotes">Autres entrées</a>
</p>

<p align="center">
  <a href="https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe"><img src="docs/media/download-fr.svg" width="396" alt="Télécharger INPUT HUB portable pour Windows 64 bits sans Orion"></a><br>
  <a href="https://s3.eu-west-1.amazonaws.com/downloads.ultraleap.com/software/tracking-software/3.2.1/tracking-software-windows-3.2.1.zip">Télécharger Orion 3.2.1 pour Windows (ZIP, 508 Mo)</a> · <a href="#entrées-et-pilotes">Guide des entrées et dépendances</a><br>
  <a href="docs/TUTORIAL.fr.md"><strong>Ouvrir le tutoriel illustré</strong></a>
</p>

<p align="center">
  <a href="docs/RELEASE_1.0.0.fr.md">Notes de version en français</a> · <a href="https://github.com/marcmalade/input-hub/releases/tag/v1.0.0">Notes en anglais</a>
</p>

**[Version portable pour Windows 64 bits (.exe)](https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe) · v1.0.0 · 39 Mo · Sans Orion**

Traversez la scène pour déplacer une projection. Joignez le pouce et l’index pour jouer une note. Chantez dans un micro pour faire varier l’opacité d’une couche vidéo.

INPUT HUB mesure le mouvement et le son, suit les mains et lit les données des contrôleurs. Choisissez un signal, réglez sa plage et envoyez-le à votre logiciel audio ou vidéo par **OSC** ou **MIDI**. Partagez l’image de la caméra ou un masque de mouvement via **Spout**.

## Captures d’écran

Cliquez sur une capture pour l’agrandir. Les aperçus infrarouges du Leap montrent une mire stéréo.

<table>
  <tr>
    <td width="50%" align="center" valign="top"><strong>Router un signal</strong><br>
      <a href="docs/help/screenshots/workspace.png"><img src="docs/help/screenshots/workspace.png" width="100%" alt="Mouvement de la caméra, crête audio et route OSC au-dessus des quatre aperçus vidéo"></a></td>
    <td width="50%" align="center" valign="top"><strong>Localiser le mouvement</strong><br>
      <a href="docs/help/screenshots/advanced-selected.png"><img src="docs/help/screenshots/advanced-selected.png" width="100%" alt="Mire vidéo, masque de mouvement et énergie de chaque case de la grille"></a></td>
  </tr>
  <tr>
    <td width="50%" align="center" valign="top"><strong>Comparer les deux vues IR du Leap</strong><br>
      <a href="docs/help/screenshots/round5-infrared.png"><img src="docs/help/screenshots/round5-infrared.png" width="100%" alt="Vues infrarouges A et B du Leap et mouvement détecté entre deux images"></a></td>
    <td width="50%" align="center" valign="top"><strong>Calibrer la plage d’un geste</strong><br>
      <a href="docs/help/screenshots/round5-auto.png"><img src="docs/help/screenshots/round5-auto.png" width="100%" alt="Calibrage du microphone avec un maximum appris de 0,12 et la courbe de réponse"></a></td>
  </tr>
</table>

## Votre premier routage

1. Lancez `INPUT-HUB-1.0.0-win64-portable.exe`, extrayez le contenu dans un dossier vide et ouvrez **`inputhub.exe`**. Gardez les DLL et les sous-dossiers à côté de l’application.
2. Cliquez sur **Synthetic demo**. Suivez la sinusoïde dans l’inspecteur, puis ouvrez **Monitor out** pour observer la valeur envoyée.
3. Sur le même PC, réglez un récepteur OSC, par exemple [OSC In CHOP dans TouchDesigner](https://docs.derivative.ca/OSC_In_CHOP), sur le port UDP **9010**. Cherchez `/ih/v1/source/synthetic/a/sine`. La démo envoie ce signal à `127.0.0.1`. Vous pouvez aussi [ouvrir le projet d’exemple](docs/phase5-demo.ihub).
4. Pour passer à une source physique, ouvrez **Project inputs** et activez **Audio in**. Sélectionnez **peak** pour le micro, cliquez sur **Auto · learn highest**, jouez le passage le plus fort puis cliquez à nouveau pour mémoriser le pic. Cliquez sur **Send selected signal to OSC** et repérez le nouveau canal dans le récepteur.

## Des idées à essayer

| Usage | Exemple de branchement |
| --- | --- |
| Création visuelle en direct | Découpez l’image en 4 × 4 zones. Dans TouchDesigner, reliez l’énergie de chaque zone à une tuile de la projection. Une danseuse peut ainsi éclairer la scène case par case. |
| Musique électronique | Ouvrez un filtre à mesure que vous levez la paume grâce à un contrôleur continu MIDI. Pincez deux doigts pour jouer une note et utilisez un pad de l’APC Key 25 pour passer à la scène suivante. |
| Installation interactive | Filmez la salle vide et cliquez sur **Learn background**. Envoyez le masque de premier plan par **Spout** et utilisez l’énergie du mouvement transmise par **OSC** pour régler l’opacité d’une deuxième couche. |
| Répétition | Enregistrez les signaux de l’interprète dans un fichier `.ihrec`. Rejouez la même phrase en boucle pour affiner la courbe de réponse, puis sauvegardez le routage et le calibrage dans un projet `.ihub`. |

## Du pincement à la note MIDI

Sur le banc d’essai, entre deux images de la webcam, le Leap transmettait en moyenne **huit à neuf trames de suivi**. Pour contrôler un filtre, on veut la position la plus récente. Pour jouer une note, on veut l’instant où le pouce touche l’index. INPUT HUB horodate les deux flux avec une horloge commune et garde les événements dans un journal séparé. On peut ainsi lisser la trajectoire de la paume et conserver l’instant précis de `pinch_on`.

Lors d’un [essai matériel de dix secondes](docs/PHASE_4_VALIDATION.md), la **Zoom Q2n-4K** fournissait environ **12,6 images/s** et le **Leap Motion Controller 1** environ **106,8 trames de suivi/s**. Ces trois sorties fonctionnaient en même temps.

| Action sur scène | Résultat observé à la réception |
| --- | --- |
| Mouvement devant la caméra | Le récepteur local a reçu **114 paquets OSC**. |
| Rapprochement du pouce et de l’index | Le port MIDI virtuel a reçu les messages de début et de fin de la **note 60**. |
| Masque de mouvement issu de la caméra | INPUT HUB a envoyé **114 images par Spout**. Une deuxième application a lu les pixels de la texture. |

Le test a aussi révélé un problème. Le contrôleur a détecté des transitions parasites lors de deux pincements volontaires. L’essai a relevé 20 mises à jour de la route et 40 envois MIDI. En mode `--live`, la route MIDI par défaut impose désormais 300 ms entre deux déclenchements. Le journal conserve chaque transition d’origine.

Un [second essai de 35 secondes](docs/PHASE_6_VALIDATION.md) a réuni la webcam, le micro-casque, l’entrée MIDI, la manette et le Leap. Le récepteur OSC a compté **5 737 paquets** en sortie de routage. Le récepteur Spout a repris la lecture des pixels après son redémarrage. Pour rendre l’essai reproductible, des générateurs simulaient la position du point d’attention et les contrôles MIDI CC.

## Leap Motion Controller 1

> Le fichier .exe portable est livré sans les DLL Orion. Cette section concerne le premier modèle de Leap Motion Controller.

**[Orion 3.2.1 pour Windows · ZIP officiel](https://s3.eu-west-1.amazonaws.com/downloads.ultraleap.com/software/tracking-software/3.2.1/tracking-software-windows-3.2.1.zip)** (508 Mo) · [Versions proposées par Ultraleap](https://www.ultraleap.com/downloads/leap-controller/)

Pour le premier Leap Motion Controller, la configuration testée utilise le service de suivi USB **Orion 3.2.1** et les bibliothèques x64 de la même version. L’archive contient l’installeur et le SDK.

1. Décompressez l’archive Ultraleap. Si Orion 3.2.1 fonctionne déjà, gardez votre configuration. Pour une première installation, lancez `Leap_Motion_Orion_Setup_win_3.2.1.exe` et vérifiez que le service Orion détecte votre main.
2. Fermez INPUT HUB. Depuis `LeapSDK/lib/x64/`, copiez **`LeapC.dll`** et **`Leap.dll`** à côté de `inputhub.exe`. LeapC sert au suivi et aux images infrarouges. Leap.dll reconnaît les gestes historiques comme le balayage et la frappe du doigt.
3. Relancez INPUT HUB. Ouvrez **Project inputs** et activez **Leap Motion in**. Passez la main au-dessus du contrôleur et vérifiez que ses coordonnées varient dans **Signals**.
4. Pour la stéréo infrarouge, autorisez les images dans le panneau de configuration Orion. Activez **Leap IR cameras · A / B** puis cliquez sur **Open IR images**. Les vues A et B correspondent aux deux caméras. HAND A et HAND B désignent les mains suivies.

**Le suivi fonctionne mais les images restent noires ?** Vérifiez l’autorisation des images et ouvrez un aperçu IR pour demander des trames. En cas de conflit USB entre la caméra et le Leap, la [configuration testée](docs/PHASE_4_VALIDATION.md) utilisait deux ports distincts directement sur le PC. Consultez les [chemins des DLL et les priorités du projet](docs/THIRD_PARTY.md#optional-leap-setup).

### Deux signaux à essayer

- **Filtre MIDI** · Sélectionnez la position verticale de la paume, calibrez sa plage et choisissez **Send selected signal to MIDI**. Associez le CC à la fréquence de coupure dans votre synthétiseur.
- **Caméra infrarouge** · Activez **Leap IR cameras · A / B** et cliquez sur **Open IR images**. En déplaçant une main devant les deux objectifs, comparez les courbes de mouvement A et B. Les deux vues conservent la distorsion des lentilles d’origine.

[Suivi des mains et gestes](docs/PHASE_2_VALIDATION.md) · [Test des deux caméras IR](docs/CORRECTIONS_2026-10-04_ROUND5.md) · [Dépendances et licences](docs/THIRD_PARTY.md)

## Entrées et pilotes

[Configuration du Leap Motion Controller 1](#leap-motion-controller-1) · [Test des périphériques](docs/PHASE_2_VALIDATION.md)

Activez les sources utiles dans **Project inputs → Inputs**. Le portable Windows inclut Qt, les modules multimédias et les bibliothèques d’exécution Visual C++. Une webcam, un fichier vidéo ou la démo intégrée suffit pour commencer.

| Entrée | À préparer sous Windows | Premier signal à vérifier |
| --- | --- | --- |
| [Zoom Q2n-4K](https://zoomcorp.com/en/us/video-recorders/video-recorders/q2n-4k-handy-video-recorder/q2n-4k-support/) ou webcam USB | Choisissez **WEBCAM** sur la Zoom. Selon la [liste des pilotes Zoom](https://zoomcorp.com/en/us/Product_Driver/), ce modèle utilise le pilote standard de Windows. Autorisez [l’accès à la caméra pour les applications de bureau](https://support.microsoft.com/en-us/windows/privacy/windows-camera-microphone-and-privacy). | **Video / Camera in** → ouvrez l’aperçu et traversez le cadre. L’énergie du mouvement doit augmenter. |
| Micro-casque, micro de la Q2n-4K ou interface audio | Autorisez [l’accès au microphone](https://support.microsoft.com/en-us/windows/privacy/windows-camera-microphone-and-privacy). Choisissez le périphérique d’enregistrement dans Windows. Installez le pilote du fabricant si l’interface le demande. | **Audio in** → parlez dans le micro. Vérifiez le niveau de crête et la valeur RMS avant de calibrer la plage. |
| [Akai APC Key 25](https://support.akaipro.com/en/support/solutions/articles/69000802493-akai-pro-windows-11-compatibility) ou autre contrôleur MIDI | Branchez le contrôleur USB et vérifiez que Windows affiche son port MIDI. INPUT HUB ouvre les entrées WinMM disponibles. | **MIDI / CC in** → **MIDI Learn** → tournez un potentiomètre. Repérez son port et son numéro de contrôleur. |
| Manette Freaks and Geeks A11AGH1 ou autre manette Windows | Vérifiez les axes et boutons dans `joy.cpl`. L’application utilise [Microsoft GameInput](https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/overviews/input-faq). Si le composant manque, Microsoft indique la commande `winget install Microsoft.GameInput` dans un terminal administrateur. | **Gamepad in** → bougez un stick puis appuyez sur un bouton. Vérifiez séparément la position de l’axe et l’événement d’appui. |
| OSC depuis un téléphone, une tablette ou un autre ordinateur | Envoyez les messages OSC en UDP vers l’adresse IP du PC sur le port **9000**. Sur le même PC, utilisez `127.0.0.1`. | **OSC in** → **OSC Learn** → déplacez une commande. Son adresse apparaît dans la liste des signaux. |
| Vidéo ou image fixe | Choisissez **Load video / image…** dans **Project inputs**. Le fichier utilise l’entrée caméra. Pour revenir à la webcam, choisissez un format dans **Webcam format**. | Lancez une vidéo pour le mouvement ou chargez une image pour la luminosité, la couleur et les cases de la grille. |

Le [rapport de test des périphériques](docs/PHASE_2_VALIDATION.md) recense 6 axes et 14 boutons sur la manette. Le port de l’APC Key 25 a été ouvert pendant l’essai. La vérification des messages MIDI s’est faite sur un port virtuel de bouclage. Pour lister les périphériques que Windows présente à INPUT HUB, exécutez `.\inputhub.exe --list-devices --list-device-modes` dans le dossier extrait.

## Connexion à d’autres logiciels

- **OSC** · Indiquez l’adresse IP et le port UDP du récepteur. Pour un premier essai, utilisez **127.0.0.1:9010** et [OSC In CHOP](https://docs.derivative.ca/OSC_In_CHOP). Ouvrez [OSCQuery](docs/ROUTING.md) à l’adresse `http://127.0.0.1:5678/` pour consulter les chemins et les valeurs des signaux.
- **MIDI** · Choisissez une sortie physique ou un port virtuel partagé avec votre logiciel de musique. [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) permet de relier deux applications sur le même PC. Sélectionnez le même port de part et d’autre et affectez un contrôleur continu à un paramètre.
- **Spout** · Sur le même PC Windows, choisissez `INPUT HUB Motion` ou `INPUT HUB Foreground` dans un [récepteur Spout](https://spout.zeal.co/index.html). Ces textures nécessitent une session DirectX 11. Le portable contient l’émetteur.

**Exemple en direct.** Le [guide de routage](docs/ROUTING.md) relie `/ih/v1/event/leap/orion/semantic/a/pinch_on` à la note MIDI 60. Avec la caméra seule, sélectionnez `/ih/v1/source/video/camera/motion/energy` et envoyez ce signal au récepteur OSC.

## Guides et code source

[Projet sans périphérique](docs/phase5-demo.ihub) · [Exemple de routage](docs/phase4-routing-example.json) · [Enregistrement et relecture](docs/PHASE_5_FORMATS.md) · [Mode sans interface](docs/HEADLESS.md) · [Compilation](docs/DEVELOPMENT.md) · [Licences des composants](docs/THIRD_PARTY.md)

Consultez le [tutoriel illustré](docs/TUTORIAL.fr.md) en ligne ou ouvrez **Help / Tutorial** dans l’application pour le lire hors connexion. Le [guide utilisateur](docs/USER_GUIDE.md) détaille le calibrage, le choix des périphériques et le dépannage.

<details>
<summary><strong>Compilation, diagnostic, routage et sessions</strong></summary>

Ces commandes servent à compiler le code source. Pour la version portable, commencez par [votre premier routage](#votre-premier-routage).

### Compiler sous Windows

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

Avec un générateur à configuration unique, ajoutez `-DCMAKE_BUILD_TYPE=Debug`. Qt est requis avec `INPUTHUB_BUILD_UI=ON`.

L’adaptateur MIDI Windows utilise WinMM et ouvre par défaut toutes les entrées disponibles. Les manettes utilisent Windows GameInput. Si CMake trouve le SDK Orion 3.2.1 local, il active l’adaptateur LeapC pour les mains et l’infrarouge ainsi que le module de reconnaissance des gestes historiques qui utilise `Leap.dll`. Cette DLL est copiée à côté de l’exécutable de développement et chargée à la demande. Les autres sources démarrent indépendamment du SDK. Si la bibliothèque LeapC se trouve ailleurs, indiquez son chemin dans `INPUTHUB_LEAPC_DLL`.

### Diagnostic

Lancez `inputhub --list-devices` pour consulter les identifiants et les modes des caméras et microphones Qt, les indices des entrées MIDI Windows et les manettes GameInput. Les nouveaux projets s’ouvrent avec les entrées désactivées et le sélecteur **Project inputs**. **Synthetic demo** active les générateurs de test. L’option de développement `--live` démarre les adaptateurs réels disponibles.

La vidéo et l’audio utilisent les périphériques par défaut. OSC écoute sur le port UDP 9000 et MIDI sur tous les ports d’entrée. Les périphériques indisponibles restent visibles avec un message d’erreur et le logiciel réessaie de les connecter. Vous pouvez arrêter ou reconnecter chaque source indépendamment. L’aperçu caméra affiche les images brutes et la vue **Perception** affiche les résultats d’analyse.

Avant le démarrage, `Source::configure` accepte `device_id`, les paramètres caméra `width`, `height` et `fps`, les paramètres microphone `sample_rate` et `channels`, les paramètres OSC `port` et `bind_address`, l’indice MIDI `device_index` et le chemin Orion `dll_path`. La caméra conserve une résolution d’analyse indépendante via `analysis_width` et `analysis_height`.

`LeapOrionSource::latest_native_image()` et `image_history()` donnent accès à des copies en nombre limité des deux vues infrarouges d’origine et de leurs grilles de distorsion. L’adaptateur historique conserve jusqu’à 1 024 événements natifs de balayage, de cercle, de frappe de touche et de toucher d’écran avec les horodatages du service. Les routes de la phase 4 peuvent envoyer les signaux dérivés à TouchDesigner par OSC ou MIDI. INPUT HUB fonctionne indépendamment de TouchDesigner.

`TemporalVideoBuffer::shifted` retrouve les images par horodatage, notamment avec le décalage de 50 ms. `AudioSource::raw_since` et `OscSource::raw_since` donnent accès aux historiques bornés des entrées brutes et au nombre d’échantillons manqués.

`inputhub-diagnostic` exécute un court test de validation en console sans matériel. Pour lancer un projet sans interface, utilisez `inputhub --headless project.ihub`.

Consultez aussi [l’architecture](docs/ARCHITECTURE.md), [l’API publique](docs/PUBLIC_API.md), [le routage](docs/ROUTING.md), [l’état du projet](PROJECT_STATUS.md) et le [document de référence](docs/INPUT_HUB_CODEX_MASTER_COMMAND.md).

### Perception

Choisissez **ECO**, **BALANCED** ou **FULL** pour définir la résolution de travail et les ressources allouées aux analyses Leap et Face. Par défaut, l’analyse suit les nouvelles images vidéo. Le plafond facultatif limite l’analyse à 15, 25 ou 30 Hz selon le profil. L’acquisition conserve sa propre cadence. **Learn background** utilise 20 images stables pour calibrer le fond. **FACE** et **FLOW** sont facultatifs. Le [guide de perception](docs/PERCEPTION.md) décrit les algorithmes, la validité, les cadences, les limites, le calibrage et l’installation des modèles optionnels.

Pour une utilisation en direct, compilez et lancez la version Release.

```powershell
cmake --build build --config Release -- /m:1 /nr:false
./scripts/run-diagnostics.ps1 -Configuration Release
```

Les contrôles complémentaires sont `inputhub-analysis-tests`, `inputhub-perception-tests`, `inputhub-perception-tests --face-models` et `inputhub-analysis-tests --benchmark`. La commande `inputhub --perception-probe --profile 1 --face` effectue un diagnostic de développement de 15 secondes en direct et affiche les fréquences par source, les erreurs, les rejets et la charge du processeur. Consultez le [rapport de validation de la phase 3](docs/PHASE_3_VALIDATION.md).

### Interaction, routage et sorties

L’onglet **Routes** affiche en direct les valeurs d’entrée, les valeurs traitées et les sorties, les fréquences de mise à jour, les erreurs, l’état des destinations, les émetteurs de médias et les 22 règles d’interaction indépendantes des capteurs. Pendant la session, vous pouvez parcourir les règles et changer l’ordre de priorité des sources candidates. L’option `--routing-config docs/phase4-routing-example.json` charge au démarrage des règles, routes, traitements, destinations et modèles supplémentaires pour la session. Les projets modifiables au format `.ihub` sont décrits plus bas.

Avec `--live`, l’énergie du mouvement de la webcam part vers OSC en UDP sur le port 9010, la valeur d’interaction `focus_x` vers une deuxième destination OSC sur le port 9011 et le début du pincement de la main Leap HAND A vers la note MIDI 60. OSCQuery écoute en HTTP sur le port local 5678. Cinq émetteurs Spout nommés sont disponibles. Pour choisir une sortie MIDI, définissez `INPUTHUB_MIDI_OUT_PORT` avec une partie de son nom. Par défaut, le premier port de bouclage virtuel est prioritaire.

L’application démarre même si le récepteur est indisponible. L’état de la destination distingue l’envoi d’un datagramme UDP de la confirmation d’un récepteur distant. Le [guide de routage](docs/ROUTING.md) précise les chemins, le format JSON, les paramètres de traitement et les limites.

Utilisez `inputhub --list-devices --list-device-modes` pour examiner les formats caméra. Les variables facultatives `INPUTHUB_CAMERA_WIDTH`, `INPUTHUB_CAMERA_HEIGHT` et `INPUTHUB_CAMERA_FPS` sélectionnent le mode d’acquisition. Le format JPEG correspondant est privilégié quand il est disponible pour réduire la bande passante USB. Sur la Q2n-4K testée, les valeurs `864`, `480` et `15` avec `QT_MEDIA_BACKEND=windows` sélectionnent le mode validé. Lors du test simultané, l’ancien Leap Motion Controller utilisait un port USB distinct, directement sur le PC.

### Espace de création, projets et relecture

La vue par défaut va de **Sources** à **Signals**, puis à **Routes & Outputs**. Cliquez sur un signal pour examiner sa valeur en direct et son historique récent, puis envoyez-le vers OSC ou MIDI CC. **OSC/MIDI Learn** sélectionne le prochain contrôle reçu. L’inspecteur regroupe le calibrage de la pièce, du microphone, du Leap et des plages de valeurs génériques. Le moniteur avancé est accessible dans l’en-tête. L’interface utilise une palette monochrome sombre et le logo Seventh Moon Labs fourni par l’utilisateur, mis à jour le 3 octobre 2026.

Au démarrage sans argument, **Project inputs** s’ouvre avec toutes les sources désactivées. Sélectionnez les entrées et les analyses, le profil de traitement, le niveau de détail **Essential** ou **Full** des grilles et des régions détectées, puis la cadence d’aperçu de 5, 15 ou 30 images par seconde. Enregistrez ces choix avec le projet. Les listes de sources et de signaux conservent leur position de défilement pendant les mises à jour.

Pour démarrer la démonstration sans activer de périphérique, exécutez cette commande.

```powershell
& ./build/Release/inputhub.exe --demo --project docs/phase5-demo.ihub
```

Le champ du projet accepte les fichiers JSON `.ihub`. Le champ de session accepte les enregistrements JSON Lines `.ihrec`. La barre inférieure permet d’enregistrer, d’arrêter, de charger, de lire, de mettre en pause, de se déplacer dans la session, de régler la vitesse ou de lire en boucle. Pendant la relecture, le logiciel suspend les adaptateurs physiques et réutilise les mêmes chemins publics de signaux qu’en direct. Le [guide des formats et du déroulement d’une session](docs/PHASE_5_FORMATS.md) décrit les fichiers, le calibrage et les limites. INPUT HUB fonctionne sans environnement d’exécution Python ou TouchDesigner.

</details>
