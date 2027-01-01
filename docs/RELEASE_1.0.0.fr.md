# INPUT HUB 1.0.0 portable pour Windows 64 bits

[Notes de version en anglais](https://github.com/marcmalade/input-hub/releases/tag/v1.0.0)

## Téléchargement et démarrage

1. [Téléchargez INPUT-HUB-1.0.0-win64-portable.exe](https://github.com/marcmalade/input-hub/releases/download/v1.0.0/INPUT-HUB-1.0.0-win64-portable.exe).
2. Lancez le fichier et choisissez un dossier vide pour l’extraction.
3. Dans ce dossier, double-cliquez sur **`inputhub.exe`**. Gardez les DLL et les sous-dossiers à côté de l’application.

Cette version portable est distribuée sans les bibliothèques Orion `Leap.dll` et `LeapC.dll`.

## Correctif de routage

Quand une destination refuse une valeur continue, INPUT HUB tient compte de la mesure la plus récente avant de réessayer. Par exemple, si la destination accepte 0,2, refuse 0,9 et que le signal revient à 0,2, INPUT HUB maintient **0,2** à la reprise. La valeur refusée de 0,9 est écartée. Un test de régression couvre ce scénario.

## Vérification

Les tests de démarrage avec et sans interface graphique ont réussi sous Windows 64 bits avec des sources synthétiques.

Empreinte SHA-256 du fichier auto-extractible

`1ae933e475a64d32a8149626a0dff1b853f671f6cb4545dab4d8ee236bde638c`
