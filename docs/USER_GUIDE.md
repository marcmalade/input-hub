# INPUT HUB — guide utilisateur

INPUT HUB transforme les entrées de capteurs en signaux inspectables, puis en
commandes OSC/MIDI ou en images Spout. L'application fonctionne sans Python et
sans TouchDesigner. L'interface reste monochrome, sans logo.

**Help / Tutorial** ouvre le mode d'emploi détaillé hors ligne, avec des captures
réelles de l'application. Le [tutoriel complet](TUTORIAL.html) explique pas à pas
les réglages individuels, Grid, Optical Flow, les analyses particulières et le
dépannage. Les aides du panneau d'entrées et des éditeurs ouvrent le bon sujet.

## Premier lancement

L'installateur Windows s'installe pour l'utilisateur courant, sans demander de
droits administrateur. Le raccourci du menu Démarrer ouvre **Project inputs** :
les sources restent éteintes jusqu'à votre sélection. Le bouton **Synthetic demo**
active deux générateurs sans activer les périphériques. Cliquez sur
un sinus dans **Signals** pour voir sa valeur, sa validité et son historique.
Dans **Routes & Outputs**, choisissez l'adresse IP numérique et le port OSC de
votre logiciel, puis **Send selected signal to OSC**. Le destinataire doit écouter
sur ce port. Une émission UDP réussie ne prouve pas sa réception.

Pour les appareils réels, ouvrez votre projet `.ihub`, ou lancez `inputhub.exe`
sans argument. **Sources** propose ON/OFF pour chaque entrée et chaque analyse.
Le bouton **Project inputs** reste accessible dans l'en-tête avant chaque projet.
Le panneau a trois onglets : **Inputs**, **Video analysis**, **Data & outputs**.
Les boutons de famille Audio, Video/Camera et Leap activent ensemble l'entrée
et son analyse. **Individual adapters** garde les réglages séparés et les
générateurs. **All inputs OFF** arrête toutes les sources en logiciel.

**ECO / BALANCED / FULL** choisit la résolution de travail : 160×90, 240×135 ou
320×180, ainsi que les budgets Leap / Face. Par défaut, **follow input frames**
suit les images fraîches disponibles, sans forcer les FPS de l'entrée. Le
**analysis budget ceiling** optionnel ajoute un plafond de travail de 15/25/30 Hz ;
une source plus lente reste plus lente. Input Hz → analysis Hz montre les cadences
observées. **Grid / Blobs disabled** retire ces calculs et publications ; les
chemins découverts deviennent invalides. **Allowed** autorise leur calcul quand
une donnée ou un aperçu les demande. Les données RAW restent séparées. FACE et FLOW sont
optionnels ; FACE nécessite aussi **Face analysis** et **Camera in** activés.
**Preview FPS** permet 5, 15 ou 30 images/s (15 sur un nouveau projet), indépendamment
de l'acquisition. La cadence réelle dépend des images reçues ; le projet Q2n
fourni reste réglé à 15 Hz. **Save** enregistre les sources ON/OFF, le profil,
le volume de données, FACE/FLOW et la cadence des aperçus dans le `.ihub`.

Les menus suivent l'ordre Audio, Video, Camera, MIDI/CC/OSC, Leap Motion,
Gamepad, puis générateurs de test. Les valeurs en direct se mettent à jour sans
réinitialiser le défilement. `--live` reste disponible pour un diagnostic avec
toutes les sources actives.

**Fold · enabled sources** replie la liste pour ne garder que les sources ON.
**Show all sources** réaffiche le catalogue complet ; Project inputs permet aussi
de réactiver une source masquée. Ce choix est sauvegardé par projet.

## Choisir les données et les fichiers

Les cases dans **Signals** choisissent les données utiles à votre projet.
**Hide unselected data / Show all data** filtre l'affichage dans Creative,
Advanced monitor et Monitor out. **Analyze / publish only needed data**, dans
Data & outputs, limite séparément les calculs/publications aux données cochées,
routes activées et aperçus ouverts. Décocher pause les routes du canal ; recocher
les réactive. Créer une route coche son canal. Par exemple cochez Audio peak,
Video motion/energy, puis **Select cell energies** dans Video analysis pour la
grille 3×3, 4×4 ou 8×4 choisie. **Send checked data** envoie ces données au même hôte/port
OSC, chacune à sa propre adresse publique. Les doublons de routes sont ignorés.
**Technical** révèle les mesures de diagnostic masquées ; la recherche les
retrouve également.

**Open…** et **Load…** ouvrent l'explorateur de fichiers : projets/templates
`.ihub`, sessions `.ihrec`, vidéos MP4/MKV/AVI/MOV. **Load video input…** sélectionne
directement une vidéo, lue en boucle à sa cadence originale, sans audio sortant.
Le slot vidéo reçoit soit la webcam soit ce fichier. **Camera mode** dans
Project inputs remet la webcam et propose ses formats/FPS annoncés ainsi qu'un
choix automatique. Le profil d'analyse limite sa charge sans modifier la cadence
des frames reçues. La prise en charge d'un conteneur dépend des codecs du fichier.

**Open preview +** choisit les aperçus. **×** ferme, **‹/›** change l'ordre,
**↗** détache dans une fenêtre Windows librement déplaçable et redimensionnable,
**Dock** réintègre. Save conserve la présence, l'ordre, le détachement, les
positions et tailles. Les aperçus fermés ne demandent plus d'images.

**Normalize** calibre immédiatement l'amplitude à partir de l'historique récent
et de la dernière valeur valide : 0…pic observé pour une amplitude positive,
−pic…+pic pour un contrôle signé. Le zéro reste zéro. Le bouton est une action,
pas une bascule qui désactiverait une normalisation déjà active. Les mesures
booléennes, états et événements gardent leur plage déclarée. Les nouveaux pics
au-delà de la plage choisie sont bornés ; cliquez à nouveau ou affinez la plage.
La normalisation et les autres réglages de l'inspecteur s'appliquent aussi aux
routes déjà actives, même sans attendre un nouveau sample. **Learn range** mesure la plage pendant trois secondes ;
**Set range** permet de la fixer. Exemple : min 0, max 0.04 transforme une mesure
0.02 en sortie 0.5. Les mesures signées gardent une sortie −1…+1 ; les autres
sortent dans 0…1. La valeur brute reste conservée. Les plages de travail initiales
des mesures physiques sont ajustables à votre espace et à votre usage.

**Edit / Controls…** ouvre les réglages de la donnée indiquée par son titre et
son chemin. Chaque canal garde sa plage, sa normalisation, son gain 0…4×, sa
courbe 0,25…4, son inversion, son lissage et son noise gate. Courbe < 1 renforce
les petites valeurs ; > 1 garde les petites valeurs plus faibles. Le gate met
à zéro les amplitudes sous son seuil après lissage, sans supprimer les paquets.
La fenêtre montre la courbe de réponse et OUT. Ces réglages modifient uniquement
les routes de ce chemin. Les événements gardent leur temps d'origine et ne
subissent pas gain/courbe/lissage/gate. Les réglages se sauvegardent par projet.

**OSC max Hz** plafonne chaque route continue à 10/20/30/60 Hz, 30 par défaut.
Les valeurs inchangées sont supprimées avec rappel après une seconde si le flux
reste actif. Si une donnée continue devient absente ou discontinue, la sortie
conserve sa dernière valeur jusqu'à la prochaine mesure valide, avec un rappel
maximal de 1 Hz. **HELD** indique cet état ; l'entrée reste invalide et conserve
son timestamp original. Aucun zéro n'est inventé et aucun événement n'est répété.
Les événements discrets conservent leurs timestamps et leur cadence.

**Monitor out** ouvre une fenêtre déplaçable et redimensionnable qui regroupe les
routes sortantes avec leur valeur effectivement remise à la destination, leur
état LIVE/HELD, leur destination et une ligne mouvante. L'échelle est fixe à
0…1 ou −1…+1. Les courbes conservent les plateaux entre les mesures. Les données
cochées apparaissent après **Send checked data** ; une case seule ne crée pas de route.
Leap OFF suspend l'analyse et la publication tout en gardant sa connexion SDK
ouverte ; l'IR est désactivé par défaut. Pas de partage Spout automatique en
lancement normal ; les modes de diagnostic explicites `--live` le conservent.

Le projet fourni `examples/live-q2n.ihub` utilise une caméra 864 × 480 à 15 Hz,
le microphone Windows par défaut, les entrées MIDI, la manette et les adaptateurs
Leap. Son focus est volontairement piloté par un sinus de démonstration et sa
route MIDI vise `Default App Loopback (A)` : adaptez ces routes à votre installation.
Il faut démarrer l'application avec `--project examples/live-q2n.ihub` ou charger
ce fichier depuis l'interface. L'exemple n'est pas ouvert automatiquement.

## Sources et signaux

Dans **Project inputs → Video analysis**, **Flip horizontal / vertical** oriente
indépendamment Video / Webcam / Image et les deux caméras IR. Aperçu et données
suivent le flip ; RAW et timestamps restent intacts. Refaire le fond caméra après
un changement d’orientation si Foreground est utilisé. **Load video / image…**
accepte aussi une image PNG/JPG/BMP : luminosité, couleur et Grid sont disponibles
sans inventer des FPS ou du mouvement temporel.

Pour le Leap, activer **Leap IR cameras · A / B** dans **Inputs**. Le package avec
Orion et le service compatible sont nécessaires. Choisir **Select IR motion A + B**
ou rechercher `infrared/a/` / `infrared/b/` dans le catalogue. **Open IR images**
ouvre leurs images monochromes ; le menu des aperçus propose motion, persistence
et Grid. IR A/B sont les caméras stéréo, distinctes des slots HAND A/B. Les images
conservent leur distorsion native. Sans sélection IR ni aperçu, la demande d’images
et leur analyse s’arrêtent. IR OFF conserve le suivi des mains s’il était actif.

Dans l’éditeur d’une donnée, **Auto · learn highest** démarre l’apprentissage.
Effectuer sa séquence, puis **recliquer Auto** pour conserver le maximum et
l’appliquer immédiatement à la normalisation. Aucune durée fixe. Les pics entre
rafraîchissements d’écran sont retenus ; les données signées utilisent la plus
grande amplitude absolue. Une séquence vide ou à zéro conserve l’ancienne plage.
Le maximum se sauvegarde dans le projet, séparément pour chaque donnée.

**Persistence decay**, dans **Video analysis**, est réglable de **0,05 à 10 s**,
par curseur ou valeur exacte. Cette durée règle la décroissance exponentielle des
traces vidéo et IR : environ 37 % reste après une durée, 5 % après trois.
Le changement n’efface pas la trace et s’applique à la prochaine image fraîche.
Le Smooth individuel et le maintien HELD restent distincts.

Le lancement Windows par raccourci ou double-clic ne crée plus de fenêtre terminal.
Les logs et diagnostics redirigés restent utilisables.

La colonne de gauche sélectionne une famille de signaux. `MISSING` signifie
absence ou invalidité, jamais une mesure zéro. Le moniteur avancé montre les
erreurs détaillées, fréquences et pertes. Un périphérique absent reste visible
et les autres sources continuent.

L'adaptateur caméra et celui du microphone utilisent les périphériques par défaut
si aucun ID n'est enregistré. Pour choisir un appareil précis, exécutez
`inputhub --list-devices --list-device-modes` puis renseignez `device_id` dans le
projet ; l'interface V1 ne comporte pas de sélecteur de modèle caméra/microphone.
Le format JSON est décrit dans [PHASE_5_FORMATS.md](PHASE_5_FORMATS.md).

MIDI reçoit tous les ports disponibles par défaut : notes, CC, pitch bend et
program changes. **MIDI Learn** et **OSC Learn** sélectionnent le prochain contrôle
reçu. Les adresses OSC inconnues sont découvertes automatiquement. Une manette
doit être reconnue par Windows GameInput ; l'application n'installe pas de pilote.

Le Leap Motion Controller 1 utilise le service Orion compatible installé
séparément. HAND A et HAND B sont des emplacements de suivi, pas une promesse de
main gauche/droite. LeapC donne accès au suivi et aux images IR stéréo natives ;
les anciens gestes passent par l'adaptateur distinct Leap.dll. Voir
[THIRD_PARTY.md](THIRD_PARTY.md) pour l'installation optionnelle.

## Perception, calibration et sorties

ECO, BALANCED et FULL ajustent l'analyse, pas la cadence des capteurs. FACE et FLOW
peuvent être activés séparément ; ils sont désactivés par défaut. Les mesures
restent utiles sans IA. Learn Background apprend 20 images stables. Calibrate
Silence et Learn Range observent trois secondes ; la calibration ne remplace
pas les données brutes.

Le masque « 50 ms » compare des images horodatées ; à 15 images/s, une caméra
n'offre pas un intervalle exactement égal à 50 ms. La référence antérieure
disponible et le décalage mesuré sont explicités dans les signaux temporels.

OSC/MIDI transportent des données. Spout transporte les images séparément :
Camera, Motion, Foreground, Temporal 50ms, Persistence et les deux images Leap IR A/B. Le partage Spout nécessite
une session Windows avec DirectX 11 ; la présence d'un récepteur n'est pas
nécessaire pour continuer l'acquisition. Le masque Foreground nécessite un fond
appris. La liste des chemins et des processeurs est dans [ROUTING.md](ROUTING.md).

## Sauvegarder et rejouer

Enregistrez votre configuration avec Save Project dans un dossier personnel
accessible en écriture. `.ihub` conserve capteurs, réglages, calibration, politiques
et routes. Le remplacement du fichier est atomique. Un format invalide est rejeté.

Record crée un `.ihrec` de signaux et événements horodatés, sans enregistrer un
film ou une piste audio brute. Load recording puis Play suspend les sources
directes en logiciel et réinjecte les signaux ; pause, seek, boucle et vitesse
0,25× / 0,5× / 1× / 2× / 3× / 4× sont disponibles. Un seek en pause restaure les
contrôles sans rejouer les événements précédents. Stop arrête et rembobine.
Les interactions sont recalculées avec les politiques
actuelles. Après Stop, redémarrez les sources souhaitées. Un fichier interrompu
peut récupérer ses lignes complètes ; la perte finale reste inconnue.

Quand le dernier fichier chargé est une vidéo, la même barre indique **VIDEO** :
Play/Pause, Stop, le curseur, la vitesse et Loop pilotent ce fichier. La position,
la durée et l'état du bouton Loop suivent le lecteur réel. Stop remet la vidéo
au début et Play la redémarre ; le réglage Loop peut être désactivé. La webcam
en direct n'est pas un média à rembobiner. Les commandes sont désactivées tant
qu'aucune vidéo ou session n'est chargée. Record peut enregistrer les données
d'analyse d'une vidéo pendant sa lecture.

## Installation et dépannage

Les journaux et éventuels fichiers `.dmp` se trouvent dans
`%LOCALAPPDATA%/Seventh Moon Labs/INPUT HUB/logs`. Ils restent locaux.
Copiez les journaux avec votre projet lorsque vous signalez un problème.
Ne lancez qu'une instance par installation pour éviter les collisions de ports,
de noms Spout et de fichiers de journal.

Une application peut monopoliser une caméra ou un port MIDI : vérifiez le
moniteur, puis libérez le périphérique dans cette application. Ne redémarrez pas
Windows et ne débranchez pas les appareils comme premier diagnostic. Après une
déconnexion physique, la Q2n-4K doit être rallumée et remise manuellement en mode
webcam. Stop/Start dans INPUT HUB ne coupe pas son alimentation USB.

La désinstallation retire les fichiers livrés et les raccourcis. Les projets,
enregistrements personnels et journaux ne sont pas supprimés récursivement.
Le mode sans fenêtre est décrit dans [HEADLESS.md](HEADLESS.md).
