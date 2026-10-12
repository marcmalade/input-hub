# Corrections — deuxième série, 3 octobre 2026

Autorisation : les huit corrections demandées par l’utilisateur après sa seconde vidéo, puis sa demande de reprise. Il s’agit de maintenance du projet existant ; aucune nouvelle phase n’a été commencée.

## Comportement livré

1. **Vidéo et webcam** : les timestamps de présentation disponibles sont conservés dans les frames natives ; les frames répétées ne sont pas analysées à nouveau. La cadence reçue pilote les analyses, avec réduction régulière si le budget choisi est inférieur. Le menu Camera mode expose les formats/FPS réellement annoncés par le périphérique et un choix automatique. Le seuil de différence s’applique aussi à l’énergie interactive, aux régions et à la grille ; les différences brutes restent consultables. Une image noire légèrement bruitée ne devient plus une énergie de mouvement.
2. **Fichiers** : Open et Load ouvrent un dialogue de fichiers pour les projets/templates `.ihub`, sessions `.ihrec` et vidéos. Load video input ouvre directement le sélecteur vidéo. Lecture vidéo avec Qt Multimedia, bouclage à la cadence originale, sans sortie audio ni sous-titres. Le fichier choisi est conservé dans le projet.
3. **Leap OFF** : OFF suspend la publication et l’analyse sans détruire/recréer la connexion SDK sur le thread UI. Le module reste chargé pendant le processus ; la destruction finale appartient au worker. Les demandes d’IR sont désactivées par défaut. Reprise sans compter la pause volontaire comme des frames perdues. Les messages de connexion initiaux non graphiques n’entraînent plus une destruction immédiate.
4. **Données demandées** : cases indépendantes pour les données, sélection persistante par projet et mode Selected data only. Les routes actives et leurs dépendances sont également prises en compte. Catalogue disponible avant l’activation des périphériques ; les chemins OSC découverts plus tard restent utilisables. Pas d’envoi au registre des signaux inutilisés ; invalidation sans modifier leur dernière valeur brute ni leur timestamp original. FFT, fenêtres temporelles, grille/couleurs, blobs, périodicité, flow, face et images d’aperçu sont conditionnés par la demande. Check grid choisit uniquement les énergies de cellules.
5. **OSC multiple** : Send checked data crée des routes indépendantes pour toutes les cases, même de sources différentes. Un même hôte/port partage son sender, les doublons sont ignorés. Adresses publiques individuelles conservées.
6. **Interface** : logo retiré des deux vues, provider d’image inutilisé supprimé ; détails techniques filtrés par défaut et accessibles via Technical/recherche. Inspecteur masqué sans sélection. Aperçus ouvrables/fermables, ordonnables avec ‹/›, détachables avec ↗ ; fenêtres déplaçables et redimensionnables par Windows. Présence, ordre, détachement, position et taille enregistrés dans le projet.
7. **Sorties** : Normalize, Invert, Smooth, Learn range et Set range mettent à jour les routes existantes. Bornage final à 0…1 ou −1…+1 pour les valeurs signées, après les traitements. Les ranges connues et des ranges de travail pour les unités physiques servent de point de départ ; plage apprise/manuelle prioritaire. Une petite valeur déjà dans 0…1 ne vaut pas automatiquement 1 : par exemple plage 0…0,04 transforme 0,02 en 0,5. L’original reste intact.
8. **Charge** : maximum 30 Hz par route continue par défaut (10/20/30/60 disponibles), suppression des valeurs inchangées à 0,0001 près avec rappel après une seconde sur un flux actif ; événements discrets conservés. Observations UI à 10 Hz, aperçus à 15 FPS sur un nouveau projet. Pas de routes artistiques ni de partage Spout automatique au démarrage normal. Les options explicites `--live`/`--routing-probe` conservent les chemins de validation MEDIA.

## Validation

Builds finaux : Windows x64 Release **PASS**, Debug **PASS**, cœur/analyse sans Qt Debug **PASS**. CTest : Release **18/18 PASS** (33,27 s), Debug **18/18 PASS** (47,87 s), sans Qt **4/4 PASS** (6,03 s). La dernière correction de calcul applique le nettoyage morphologique avant les énergies temporelles et de grille, en conservant leur différence brute. Après correction du libellé de cadence UI pour afficher les 10 Hz effectivement utilisés, les quatre tests concernés ont été rejoués : Release **4/4 PASS** (8,79 s), Debug **4/4 PASS** (10,78 s).

Régressions vérifiées : image noire bruitée, pixels isolés et maintien de la détection de vrais mouvements ; peak audio sans FFT ; sélection restreinte, reprise et découverte d'un événement après configuration avec timestamp original ; plafonnement/suppression des sorties continues et conservation de 20 événements discrets ; réception UDP effective de trois sources (peak + motion + grille), absence de doublons et partage de sender ; transformation 0,02 → 0,5 sur une route existante sans réécrire RAW ; valeur signée −0,6 conservée ; sélection, disposition et géométrie des fenêtres enregistrées/restaurées ; anciens projets, record/replay, modèle et scroll conservés.

Fichiers générés puis décodés par le backend Windows : MP4/H.264 **20 FPS**, MKV/H.264 **6,995 FPS** pour 7 FPS nominal, MOV/H.264 **20 FPS**, AVI/MJPEG **19,982 FPS** pour 20 FPS nominal. Présentation originale conservée ; arrêt vidéo sans arrêter le peer synthétique. Les probes de package traversent aussi la boucle du clip de quatre secondes.

Packages indépendants de l'environnement de développement : standard et Orion **PASS**. Dialogues Qt déployés. Scroll source/signal conservé à **140 px** ; 40 transitions Leap, fermeture/réouverture d'une fenêtre détachée et lecture vidéo simultanées : **209/209 ticks UI**, **82/83 frames** en 4,2 s, fermeture du processus réussie. Le SDK simulé avec destruction de 300 ms passe ses 40 cycles. Ces vérifications ne prouvent pas la reconnaissance de gestes physiques.

Observation caméra réelle de 15 s, ECO/Essential, trois données demandées, deux aperçus, avec le mode de diagnostic MEDIA explicite : acquisition/analyse **12,25 Hz**, **0 drops**, **0 samples rejetés**, environ **1,57%** de capacité CPU totale (16 threads logiques), pic **422,7 MiB RAM**. **14 valeurs motion/energy reçues, min=max=0** sur le flux stationnaire ; différence brute 0,0041–0,0055 conservée. Dans une première observation sombre avant le dernier nettoyage, la différence brute était 0,0170–0,0214 et le résidu d'énergie inférieur à 0,00003. La luminosité de l'input a changé entre ces observations : elles ne constituent pas une comparaison de performance à scène strictement identique, ni une garantie longue durée.

Le service Leap Windows était présent/en cours d'exécution, mais le probe de connexion de tracking n'a pas obtenu de flux avant son timeout. Les transitions avec les DLL réelles chargées passent dans l'UI ; le tracking/gestes physiques reste **non vérifié dans cette session**. Aucune intervention physique, modification de service/driver ou reboot demandé.

## Livrables finaux

- Standard : `artifacts/INPUT-HUB-1.0.0-win64-20261003-192319/inputhub.exe`.
- Avec les DLL Orion locales : `artifacts/INPUT-HUB-1.0.0-win64-with-Orion-20261003-192430/inputhub.exe`.
- Installateurs reconstruits : `artifacts/INPUT-HUB-1.0.0-Setup.exe` et `artifacts/INPUT-HUB-1.0.0-Setup-with-Orion.exe`. Aucun remplacement automatique de l'installation externe.
- SHA-256 du binaire : `B08C258A3474F48C1A2581FE6D2A4A9327DBE31317898340F50B1DCD2C53A300`.
- SHA-256 setup standard : `38D96B179E4E39FA951F4F5EDB928CF67A793DDC3A276DCE42A96F2239A4FB28`.
- SHA-256 setup Orion : `55CD38D5B701471D8B3787B882DC6C3B76B431AC29F46BB32D49D8E5DE5FA3C0`.

Les preuves locales sont dans `artifacts/corrections-round2/` : logs de build et CTest, `media-tests.log`, `ui-probe.log`, captures et mesures natives. Le test de SDK simulé injecte un message de log avant la connexion et une destruction de connexion de 300 ms. Il ne constitue pas une validation de gestes physiques.

## Fichiers modifiés

- `include/inputhub/core/{engine,registry}.hpp`, `src/core/{engine,registry}.cpp` : sélection, découverte tardive, invalidation et conservation RAW/temps.
- `include/inputhub/analysis/{audio,video,perception}.hpp`, `src/analysis/{audio,video,perception}.cpp` : bruit, cadence et calculs/aperçus demandés.
- `include/inputhub/sources/{video_source,temporal_video_buffer,leap_orion_source,leap_legacy_gesture_source}.hpp`, `src/sources/{video_source,leap_orion_source,leap_legacy_gesture_source}.cpp` : média, timestamps et pause Leap.
- `include/inputhub/routing/routing.hpp`, `src/routing/routing.cpp`, `src/interaction/interaction.cpp` : routes actives, bornage, cadence et dépendances.
- `include/inputhub/session/controller.hpp`, `src/session/{controller,project_validation}.cpp` : contrôles, sélection multiple, shaping actif et persistance.
- `include/inputhub/ui/diagnostics.hpp`, `src/ui/{diagnostics,main}.cpp`, `qml/{Creative,Main}.qml` : interface, dialogues et probes natives.
- `tests/{analysis_tests,core_tests,routing_tests,session_tests,acquisition_tests}.cpp`, `tests/leap_pause_mock.cpp`, `CMakeLists.txt` : régressions comportementales.
- `scripts/corrections-round2-profile.py`, ce rapport, `PROJECT_STATUS.md` et guides utilisateur/formats : preuves et documentation.

## Limites explicites

- Un slot vidéo actif : webcam **ou** fichier, avec les mêmes chemins publics pour conserver les mappings existants. Camera mode remet ce slot sur la webcam. Les inputs audio/MIDI/OSC/Leap restent indépendants.
- MP4/MKV/AVI/MOV sont des conteneurs. La lecture dépend des codecs reconnus par le backend multimédia de Windows ; une erreur de décodeur reste visible dans la santé de la source. Pas de promesse de décodage de tous les codecs existants.
- La cadence d’un périphérique ne peut dépasser ce que son driver et son flux fournissent. L’UI choisit un format annoncé ; elle ne fabrique pas de frames intermédiaires. Les fenêtres temporelles utilisent les frames réellement disponibles.
- Les ranges de travail des mesures sans plage physique déclarée sont des valeurs initiales ajustables, pas une calibration universelle. Les routes scalaires OSC/MIDI existantes restent le chemin de sortie ; les vecteurs bruts se routent via leurs composantes sémantiques pertinentes.
- OFF Leap garde la connexion SDK vivante et cesse l’analyse/publication. La fermeture finale libère la connexion sur son worker. Aucun reboot, unplug/replug ou changement de driver/service n’a été effectué.
- Mesures courtes, un seul PC ; pas de nouveau soak de longue durée ni de validation de gestes physiques.

Phase suivante : aucune définie ; maintenance limitée à la demande reçue.

STOPPED — waiting for explicit authorization to start the next phase.
