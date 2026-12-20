# Reprise du projet CarPlay sur ix35

État au 20 décembre 2026. Ce document résume le projet pour le reprendre plus tard. Le détail de chaque essai est dans [PASSERELLE.fr.md](PASSERELLE.fr.md), le prototype PC dans [tools/carplay_prototype/README.fr.md](../tools/carplay_prototype/README.fr.md), la compilation d'origine dans [BUILDING.md](BUILDING.md).

## Objectif et matériel

Afficher CarPlay sur l'écran d'origine d'une Hyundai ix35 2014 (poste LG GEN15, logiciel 8.2.6), par la prise USB d'origine, avec un adaptateur Carlinkit et sans PC à l'usage.

Poste : Windows CE, processeur MIPS (documentation : Au1354, référence exacte du poste non confirmée), écran 800 × 480 en 16 bits, pile USB USBware.

## Où on en est

| Brique | État | Vérifié sur |
| --- | --- | --- |
| Poste ↔ Carlinkit (`1314:1521`) par USBware : ouverture des canaux bulk `0x81` et `0x01` | fonctionne | véhicule |
| Échange `Open` et réception de vidéo CarPlay directement par le poste | fonctionne (3 messages vidéo complets ; arrêt ensuite sur une unité de 50 820 octets, au-dessus de la limite de 49 152 du test) | véhicule |
| Décodeur matériel : H.264 Main, et High sans transformées 8×8 | fluide | véhicule |
| Décodeur matériel : High avec 8×8 | écran noir (mires V1 à V13), cause non établie | véhicule |
| Flux CarPlay du Carlinkit : High 3.1, 23 images sur 24 avec 8×8 | incompatible avec le décodeur matériel | PC |
| Direct avec transcodage sur PC (PC → ADB Wi-Fi → Samsung → poste), image et tactile | fonctionne (2 × 300 images, 44 événements tactiles) | véhicule |
| Décodage logiciel OpenH264 sur le poste | **prêt, pas encore essayé** | PC et émulation MIPS |
| Son CarPlay | kits préparés, aucun résultat consigné | non |
| Tactile en liaison directe, appels, micro | à faire | non |

Le paragraphe de PASSERELLE.fr.md qui dit que le direct par le Samsung reste à vérifier est antérieur à l'essai réussi noté dans le README du prototype.

## Prochaine étape : essai OpenH264 sur le véhicule

Il répond à une question : le processeur du poste décode-t-il et affiche-t-il assez vite pour se passer du décodeur matériel ?

La clé préparée contient `Lancer-Test-OpenH264.exe` à la racine et `IX35Diag\OpenH264\` (`capture.h264`, `capture.crc`, `LIRE-MOI.txt`). SHA-256 de l'exécutable de la clé : `2d488a4ccded6a143ab82b6c5c80b2397d0da7b292d279890ca3f93eed5e16c3`.

1. Véhicule à l'arrêt, clé insérée, sans Carlinkit ni téléphone.
2. Depuis Windows CE, lancer `Lancer-Test-OpenH264.exe`. Laisser la clé branchée.
3. Écran noir pendant la vérification (peut-être une minute ou plus) : ne pas toucher l'écran.
4. Lecture en boucle pendant environ 30 secondes, puis message « Résultats enregistrés ».
5. Lire `IX35Diag\OpenH264\OpenH264-report-NN.txt`, résumé à la fin.

| Résultat | Lecture |
| --- | --- |
| 24 images identiques, image visible | le décodage est bon ; regarder la cadence et les temps de décodage, conversion et affichage |
| 24 identiques, écran noir | problème d'affichage seulement (`screen bits per pixel`, repli gris) |
| moins de 24, `PIXELS DIFFER` | le code généré diverge sur le poste |
| rapport tronqué | la dernière ligne écrite situe le plantage |

Repères proposés pour décider : à partir d'environ 15 images/s en lecture, brancher l'entrée Carlinkit sur ce lecteur ; nettement en dessous, optimiser la conversion et l'affichage selon les temps mesurés, ou chercher à alimenter le décodeur matériel avec un flux sans 8×8. Les vitesses mesurées sous émulateur ne disent rien du poste.

Si le direct suit : relever la limite de 49 152 octets par unité vidéo, recevoir et décoder dans des fils séparés, puis tactile et son.

## Reconstruire depuis un clone propre (Windows, PowerShell)

```powershell
python -m pip install --target build ziglang==0.13.0
python -m pip install --target build/emulibs unicorn pefile
git clone https://github.com/cisco/openh264 build/openh264-ce
git -C build/openh264-ce checkout 652bdb7719f30b52b08e506645a7322ff1b2cc6f
python tools/build_openh264_ce.py build/openh264-ce build/OpenH264-Kit/Lancer-Test-OpenH264.exe
```

Le kit a aussi besoin de `IX35Diag\OpenH264\capture.h264` (un flux Annex B) et de `capture.crc` : un CRC-32 par image des plans Y, U, V, en petit-boutiste, calculé à partir du YUV décodé sur PC.

```powershell
$env:PYTHONPATH = "build/emulibs"
python tools/check_openh264_player.py build/OpenH264-Kit build/openh264-ce/check
```

Ajouter `--refuse-16-bit` pour vérifier le repli gris. Le script de build produit aussi `build/openh264-ce/obj/qemu-check.elf`, à exécuter depuis le dossier du kit avec `qemu-mipsel -cpu 4Kc`.

Le lecteur OpenH264 ne demande aucun SDK. Les pilotes de `radio/service` demandent le compilateur MIPS Microsoft et le SDK Windows CE 5 (voir BUILDING.md), et le test de pipes demande Windows CE Better Tools.

Piège : ne pas regrouper les objets avec `ld.lld -r`, le programme MIPS obtenu plante.

## Ce qui n'est pas dans Git

À sauvegarder à part, en privé. Rien de cela ne doit être publié.

- `build/` : rapports et captures du véhicule (`HyundaiRaporty/`, avec un trajet réel visible dans les captures vidéo), dumps du poste, `IX35Dec3.dll` et autres fichiers tirés du firmware, kits compilés.
- La clé USB : kits, rapports.
- WSL, `~/ix35-codec-check` : FFmpeg instrumenté, références YUV, QEMU.

## Précautions sur le poste

À l'arrêt seulement. Ne pas appuyer sur MAP pendant les essais du prototype, redémarrer le poste après un essai qui active l'USB. Ne pas modifier les filtres installés : les essais utilisent une copie privée. Une mise à jour du poste efface le programme installé.
