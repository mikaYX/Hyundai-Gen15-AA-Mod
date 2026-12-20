# Prototype vidéo CarPlay externe

Ce prototype vérifie le passage de la vidéo d’un récepteur USB externe vers un flux que le lecteur local de l’ix35 peut traiter. Il produit du H.264 Main niveau 3.0, CABAC sans transformées 8×8, à 800 × 480 et 15 images/s. Le redimensionnement préserve les proportions. Un IDR avec ses en-têtes est émis toutes les 15 images. Le prototype couvre la vidéo seule.

```text
iPhone → dongle AutoKit/CCPA → Node.js → FFmpeg → H.264 Main sans 8×8
                                                     ├─ TCP → lecteur PC
                                                     └─ fichier HAA → lecteur WinCE
```

## Essai PC sans véhicule ni dongle

Prérequis de la démo, Python 3.10+ et FFmpeg avec libx264 et trace_headers. Le script peut utiliser FFmpeg fourni par imageio-ffmpeg si ffmpeg est absent du PATH. Depuis la racine du dépôt, la commande suivante convertit la mire V13 qui contient deux macroblocs 8×8 par image. Cette mire doit être présente sous build/IX35Video13/test2.haa.

```sh
python tools/carplay_prototype/video.py demo
```

La commande vérifie le profil, le niveau, la résolution, l’absence du mode 8×8, les 120 unités et les IDR. Elle décode également le fichier produit avec FFmpeg. Les sorties sont mises dans build/CarPlayPrototype. carplay.h264 est lisible sur le PC. carplay.haa contient huit secondes, empaquetées pour le lecteur WinCE. Le lecteur prototype IX35CarPlayClip.exe attend carplay.haa à côté de lui et utilise les filtres déjà installés dans Hyundai147. Le kit de démo fournit les deux fichiers. Son essai sur le poste pourra être groupé avec un futur test matériel.

## Capturer avec un récepteur externe

La cible choisie est un dongle USB Carlinkit de la famille AutoKit, tel que CPC200-CCPA, relié au PC ou à un mini-ordinateur Linux. L’iPhone se connecte au dongle selon son mode de connexion. Il faut Node.js, npm, Git pour installer une dépendance du pilote, et les droits d’accès USB au dongle. Sous Linux, node-carplay indique la dépendance libudev-dev. Le prototype utilise le pilote USB de la bibliothèque, sans activer de microphone côté hôte. [Pilote node-carplay et appareils compatibles](https://github.com/rhysmorgan134/node-CarPlay#about-the-project)

```sh
npm ci --prefix tools/carplay_prototype
node tools/carplay_prototype/receiver.mjs --check
python tools/carplay_prototype/video.py capture --dongle
```

La commande --check vérifie l’import des modules et affiche les identifiants USB pris en charge. La capture attend la connexion de l’iPhone au dongle, puis produit les mêmes fichiers H.264 et HAA à partir des 120 premières images converties. Il est également possible d’utiliser un enregistrement H.264 Annex B existant avec `capture --input chemin.h264`.

Sans programme ouvert sur le PC, le dongle redémarre en boucle (présent environ 9 s, absent environ 4 s) et Windows rejoue le son de connexion. C’est attendu : il ne reçoit plus le signal de vie que le pilote envoie toutes les 2 s. La boucle s’arrête tant que le récepteur est ouvert, et `receiver.mjs` attend jusqu’à 20 s que le dongle réapparaisse.

## Diffusion en direct sur le PC

```sh
python tools/carplay_prototype/video.py serve
ffplay -f h264 tcp://127.0.0.1:38760
```

Lancer la deuxième commande dans un autre terminal. Le serveur dessert un seul lecteur. Par défaut, il écoute sur le PC lui-même. La commande accepte aussi `--input chemin.h264` pour rejouer un enregistrement sans dongle. Sur l’ix35, la réception en direct passe par le relais Samsung et le kit décrit ci-dessous. Le clip HAA reste utilisable séparément.

## Vérifié lors de la préparation

- Bibliothèque node-carplay 4.1.0 importée avec le module USB.
- Conversion de la mire V13 et décodage complet des 120 images de sortie. Le clip est de profil Main sans 8×8.
- Le flux reçu en TCP local est identique à la sortie fichier sur la même mire.
- Le lecteur Windows CE a été compilé et ses parcours et son lecteur HAA ont été testés en émulation.

Une session iPhone → Carlinkit → PC a produit les 120 images de build/CarPlayCapture-01. Le poste a lu ce clip en local puis via le Samsung. Deux essais en direct ont livré chacun 300 images au décodeur sans erreur. Dans le second essai, le PC a relayé 44 événements tactiles et l’utilisateur a confirmé que les gestes commandaient CarPlay. La sortie audio sur les haut-parleurs reste à vérifier.


## Réception en direct sur l’ix35

La bêta autonome visée doit fonctionner avec l’iPhone, le Carlinkit et le poste. Les essais PC et Samsung valident l’image et le tactile sur le poste, avec transcodage sur le PC. Ils ne valident pas encore la chaîne autonome.

Deux captures avant conversion ont été vérifiées sur PC avec FFmpeg. Les demandes de 30 puis 15 images/s donnent toutes deux un flux annoncé à 800 × 480 et 25 images/s, H.264 High niveau 3.1 avec CABAC et possibilité de transformées 8×8. Les en-têtes seuls ne prouvent pas que les images utilisent ces transformées. Les captures et les traces locales sont dans `build/CarPlayNative`. Avant une bêta autonome, il faut établir que l’hôte USB du poste peut échanger avec le dongle, puis obtenir un flux que le poste décode directement ou valider un autre décodeur sur ce matériel.

Le diagnostic facultatif `IX35CarlinkUSB.exe` observe la prise à vide, avec le Carlinkit seul, puis avec la clé comme témoin. Il ne revendique aucune interface USB et n’écrit que son rapport sur la clé. Une absence de changement dans les périphériques Windows CE ne permet pas de conclure sur ce que voit USBware.

Ce kit réutilise AA Relay sur le Samsung, la connexion USB accessoire de l’ix35 et la redirection ADB déjà utilisée par la passerelle. Le PC et le Samsung communiquent via le débogage Wi-Fi. Le relais utilise son port local 5277 et le script crée une redirection temporaire et la retire à la fermeture. Le PC écoute seulement en local. Le serveur vérifie la signature de la session CarPlay avant d’envoyer la vidéo. Le lecteur Windows CE réutilise les filtres Hyundai147 et dispose de sa propre mémoire partagée. Android Auto doit être fermé pendant l’essai. L’essai utilise le mécanisme d’activation USB déjà validé et impose un redémarrage du poste après usage.

```text
iPhone → Carlinkit → PC et FFmpeg → ADB Wi-Fi → Samsung avec AA Relay
                                                    └─ USB → ix35 → lecteur WinCE
```

Lorsque tu voudras faire l’essai, à l’arrêt et sans appuyer sur MAP, copie les deux EXE du dossier IX35Diag/CarPlayLive de la clé dans My Device > Temp sur le poste. Retire la clé, lance IX35CarPlayLive.exe depuis Temp, puis suis le message demandant de brancher le Samsung. Lorsque le poste affiche « USB prêt », laisse le dialogue ouvert. Vérifie que le Samsung apparaît en état device avec adb devices côté PC sur la connexion déjà appairée en Wi-Fi.

Depuis la racine du dépôt, lance la commande ci-dessous avec le Carlinkit et l’iPhone connectés comme pour la capture PC. Quand le PC indique qu’il attend le poste, réponds Oui au dialogue du poste.

```sh
python tools/carplay_prototype/live_pc.py --seconds 20
```

Si le PC voit plusieurs appareils ADB, ajoute `--serial adresse:port` pour celui du Samsung. Le lecteur se lance seul et affiche un bandeau de fermeture. Les compteurs du poste s’affichent sur le PC à la fin. Pour fermer plus tôt, utilise le bandeau. Débranche ensuite le Samsung et redémarre le poste avant de réutiliser MAP ou de relancer le prototype. Si le test échoue, conserve la sortie du terminal PC et, avant de redémarrer si possible, les traces facultatives de My Device > Temp > CarPlayLive-view.txt.

Le dossier `IX35Diag/CarPlayTouch` fournit la variante avec retour tactile. Copie ses deux EXE dans Temp et remplace les anciennes copies temporaires. Lance le direct avec la même commande. Pour le premier essai, touche une application au centre de l’image, puis balaie la grille CarPlay. Le bandeau supérieur ferme toujours le lecteur. À la fin, le PC indique le nombre d’événements transmis au pilote Carlinkit. La réaction de CarPlay à l’écran valide le tactile. La relecture reste disponible pour la vidéo seule.

Le dossier `IX35Diag/CarPlayAudio` ajoute la musique stéréo PCM à 44,1 et 48 kHz. Sélectionne **Bluetooth Audio** sur le poste avant d’ouvrir Windows CE, puis copie les deux EXE du kit dans Temp. Le Carlinkit reste sur le PC et le Samsung relaie la session vers le poste. Lance `live_pc.py --seconds 20 --audio`, puis valide « USB prêt » lorsque le PC attend. Lance un morceau sur l’iPhone dans CarPlay et vérifie le son, ainsi que l’image et le tactile pendant la lecture. Les compteurs PCM du PC et de Windows CE aident à distinguer la réception des données de leur lecture. Les annonces, les appels et le microphone restent à valider ou à intégrer séparément.

Si la FM reste audible ou que Bluetooth Audio est indisponible, le dossier `IX35Diag/CarPlayAudioRoute` permet d’essayer la sortie navigation avec `live_pc.py --seconds 20 --audio-nav`. Laisse la FM active. Le poste convertit le flux en mono à 16 kHz, demande temporairement le canal utilisé par les indications vocales et le libère à la fin de la session. Cette sortie ne demande aucun appairage Bluetooth au poste. Les compteurs du PC indiquent aussi la source sélectionnée au début et à la fin. Cet essai vérifie l’audibilité par les haut-parleurs et le retour à la FM. La même version accepte `--audio` pour la sortie stéréo si Bluetooth Audio est disponible.

Sur le PC de développement, si FFmpeg n’est pas dans le PATH, PowerShell peut utiliser la copie locale avec `$env:PYTHONPATH="$pwd/build/analysislibs"` avant de lancer `live_pc.py`.

Le mode de relecture sépare la validation du trajet Samsung de la liaison réelle iPhone → dongle.

```sh
python tools/carplay_prototype/live_pc.py --replay build/CarPlayCapture-01/carplay.h264
```

Sur PC, check_live.py envoie la vraie capture par TCP au parseur du binaire Windows CE exécuté en émulation et compare les 120 unités de sortie. Il vérifie aussi le rejet d’un profil vidéo non prévu, d’une trame trop grande et la reprise à une IDR. La pile USB de la voiture et le tunnel ADB Wi-Fi ne sont pas simulés par ce test.
