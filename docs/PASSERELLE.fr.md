# Passerelle de diagnostic ix35

Le Samsung reste relié par USB au poste. Le PC communique avec le Samsung par ADB sans fil. Le relais Android 0.7 reçoit les rapports Windows CE quand la session est arrêtée depuis le menu du mod. Aucun changement de logiciel sur le poste ou le téléphone n’est requis.

Depuis la racine du dépôt, avec Python 3.10+ et ADB dans le PATH, vérifier la connexion puis lancer la surveillance.

~~~powershell
adb devices -l
python tools/ix35_bridge.py status
python tools/ix35_bridge.py watch
~~~

Si plusieurs appareils sont connectés, ajouter l’option --serial suivie de l’identifiant affiché par ADB. En surveillance, le programme vérifie toutes les dix secondes si les rapports ont changé. Après une coupure, il recherche le même appareil associé par mDNS et vérifie son numéro de série. Si la découverte réseau échoue, reconnecter le Samsung depuis ADB. Ctrl+C arrête la surveillance.

À l’arrêt, lancer Android Auto, effectuer le test puis maintenir le coin supérieur gauche deux secondes et choisir « Arrêter Android Auto ». Laisser le câble branché pendant le transfert. Le PC vérifie les empreintes SHA-256 et classe les copies par date dans build/HyundaiRaporty, hors Git. Ces journaux peuvent contenir des informations personnelles. Un lot peut être encore incomplet si le téléphone est en train de recevoir les fichiers.

Pour une synchronisation ponctuelle, remplacer watch par sync. Pour afficher les nouveaux événements du relais Android dans une autre console, utiliser live. Les données détaillées du poste arrivent en fin de session. Les compteurs vidéo mesurent les images reçues, sans garantir le décodage. Le rapport précédent et le rapport courant d’un même lot peuvent correspondre à deux connexions différentes.

## V9 — contrôleur et sélecteur USB

Essai du 17 décembre 2026 archivé dans `build/HyundaiRaporty/ix35-v9-545eaaf15ff9.txt`. Rapport terminé. L’arbre de périphériques contient 39 nœuds identiques à vide, pendant les 85 échantillons de la phase iPhone et après le retrait, sans notification. La clé témoin ajoute un quarantième nœud de stockage USB, sans parent déclaré et sans numéro de port. Windows CE n’expose donc pas le contrôleur de la prise de façade. Ce résultat ne prouve pas que l’iPhone est invisible pour USBware, car seuls les nœuds et notifications Windows CE sont observés.

Le Lisa.exe installé contient set_usbmode, set_ipodmode et init_usbselector, ainsi que des messages d’arrivée et de retrait ActiveSync. L’image `NK_ActiveSync` contient les pilotes clients usbmsfn.dll et serialusbfn.dll, sans que la recherche par mots-clés ait identifié de pilote de contrôleur en mode périphérique. Ce pilote peut porter un nom non reconnu. `upgrade.lgu` est compressé ou chiffré et aucune image NK n’y est lisible directement. Suite prévue : copier l’image NK et Lisa.exe depuis le poste pour une analyse statique sur PC.

Sur véhicule stationné, redémarrer sans MAP, ouvrir Windows CE et copier `IX35Diag\IX35USB9.exe` dans `My Device\Temp`. Lancer la copie. Suivre les fenêtres en validant après chaque attente. Retirer la clé et attendre 10 secondes. À la demande, connecter l’iPhone déverrouillé 20 secondes. À l’étape suivante retirer l’iPhone et attendre 10 secondes. Remettre ensuite la même clé, patienter 10 secondes et valider. Attendre la confirmation du chemin de `USB9-report-NN.txt`. Ne pas brancher le PC.

La copie de Lisa.exe sur la clé contient des messages relatifs à SET_USBMODE, SET_IPODMODE et INIT_USBSELECTOR, ainsi qu’une mention distincte de Set OTG to MSC. Les compteurs V9 vérifient leur présence dans les logiciels installés. Les marqueurs peuvent se recouvrir. Leur proximité ne prouve aucun enchaînement à l’exécution.

La V9 s’appuie sur [FindFirstDevice](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/aa447798%28v%3Dmsdn.10%29) et les liens parents déclarés par Windows CE. Les relevés tree sont pris après chaque validation. Les numéros node et parent n’ont de sens qu’au sein d’un même relevé. Les tags sont des catégories reconnues dans les noms. Comparer les branches USB et stockage entre EMPTY, IPHONE, REMOVE et CONTROL. Un port_hint provient d’un libellé et ne démontre ni le routage électrique ni la numérotation du processeur. Aucun nom brut de périphérique ou identifiant de session dans le rapport. Pas de changement de rôle, d’écriture dans le registre ni de commande au contrôleur.

La [fiche du manuel LG LAN3100EHLM et LAN3104EHLM](https://remont-aud.net/load/car_audio/lg_lan3100ehlm_lan3104ehlm/73-1-0-81065) est accessible, mais le schéma interne n’a pas pu être vérifié. La référence du poste reste indéterminée. Compilation avec ziglang disponible via `python radio/player/build_exe.py radio/launcher/ix35_usb9.c build/IX35USB9.exe`.

## V8 — identification sans téléphone

Essai du 17 décembre 2026 archivé dans `build/HyundaiRaporty/ix35-v8-667ae705a73c.txt`. Rapport terminé sans troncature. Aucun candidat complet parmi les références ciblées. OEMInfo contient Alchemy. Lisa.exe contient GEN15, AU1350 et deux occurrences normalisées de usbselector. Snowball.exe contient LMFL, ELFL et AU1350. Le fichier default.hv de l’image NK contient AU1300 et Alchemy. La lecture de nk.exe est partielle et Mona.exe est inaccessible au chemin testé. Ces indices ne déterminent pas le modèle commercial. Le [catalogue Radio-Express-Service](https://www.radio-express-service.de/hyundai/ix35/) distingue LAN3100EHLM (96560-2Y600TJN) des variantes LAN8900EHLM et LAN8940EHLM. Confirmer la pièce d’origine par le catalogue de pièces du véhicule et vérifier l’unité installée en cas de remplacement.

Véhicule stationné, redémarrer sans MAP et accéder à Windows CE avant de brancher la clé. Fermer toute proposition de mise à jour. Exécuter directement `IX35Diag\IX35USB8.exe` sur la clé, choisir OK et laisser la clé en place jusqu’à la confirmation du chemin de `USB8-report-NN.txt`. Aucune copie dans Temp. Le rapport ASCII doit se terminer par `END USB8`. Les rapports précédents sont conservés.

Privilégier les références complètes dans les sections CE platform et HKLM model fields. La section Software et l’image NK peuvent désigner une famille de logiciels commune à plusieurs postes. Les mentions LAN8900 relevées dans Mona.exe et Snowball.exe de la clé figurent dans des chemins de compilation. Un marqueur seul ne confirme ni la référence commerciale ni le câblage. Les marqueurs peuvent se recouvrir. Le programme conserve uniquement les codes ciblés et les comptes de marqueurs. Un rapport sans candidat reste possible.

Les pistes de comparaison pour la version restylée incluent [LAN3100EHLM et 965602Y600](https://reparlab.com/en/all-kind-of-repairs/lan3100ehlm/) ainsi que [LAN8940EHLM](https://kms-apeldoorn.nl/reparaties/hyundai/ix-35/facelift-vanaf-2013/hyundai-lan-3100-ehlm-navigatie-van). Compilation avec ziglang disponible via `python radio/player/build_exe.py radio/launcher/ix35_usb8.c build/IX35USB8.exe`.

## V7 autonome avec iPhone

Essai du 17 décembre 2026 archivé dans `build/HyundaiRaporty/ix35-v7-f34d676dcd27.txt`. GetIfTable et GetIfEntry concordent sur une seule interface de type 24, bouclage logiciel, MTU 1520. Aucune nouvelle interface ni notification pendant les 83 échantillons de la phase iPhone et les 39 du retrait. La clé témoin a déclenché quatre notifications, avec passage de 39 à 40 entrées actives. Les trois noms reconnus restent DSK1, UWD1 et IPD1. Aucun numéro de port physique disponible. Les deux requêtes d’alimentation ont échoué avec le code 2.

Le Lisa.exe installé (723 456 octets) contient usb_selector et init_usbselector. La recherche de usbselector recouvre aussi init_usbselector. Aucune occurrence du texte « Set OTG to MSC » dans ce relevé. Mona.exe inaccessible au chemin testé. La prochaine vérification utile est le schéma de la référence matérielle exacte, avant toute tentative de changement de rôle.

Sur véhicule stationné, redémarrer le poste sans MAP, ouvrir Windows CE et copier `IX35Diag\IX35USB7.exe` dans `My Device\Temp`. Lancer la copie. À la première demande retirer la clé et attendre 10 secondes avant OK. Attendre la fin de la lecture des fichiers puis brancher l’iPhone déverrouillé au message suivant. Après 20 secondes valider, débrancher le téléphone sur invitation, attendre 10 secondes et valider. Remettre la même clé à la demande, patienter 10 secondes et valider. Attendre la confirmation de sauvegarde de `IX35Diag\USB7-report-NN.txt`. Ne pas brancher le PC au poste.

La copie de Lisa.exe sur la clé (630 272 octets) contient des références à OTG, MSC et au sélecteur USB. Le fichier installé relevé en V6 (723 456 octets) est différent. La V7 cherche les marqueurs sur le poste, y compris dans Mona.exe et Snowball.exe si ces fichiers sont accessibles. Les références du [manuel LG LAN8940EHLM](https://files.elektroda.pl/780871,lg_lan8940ehlm.html) à l’Au1350 et au connecteur USB/iPod en font une piste. La référence du poste réel reste à vérifier. Le [pilote Linux Alchemy](https://github.com/torvalds/linux/blob/master/arch/mips/alchemy/common/usb.c#L277-L281) documente la sélection EHCI ou UDC pour le port 2 de la famille Au1300. L’affectation du connecteur de façade et la numérotation propre à Windows CE restent inconnues.

Les lignes port_device donnent les champs disponibles dans les entrées actives UWD, IPD1 et DSK. Comparer les phases EMPTY et CONTROL pour isoler le stockage apparu lors de la réinsertion de la clé. Un numéro DSK ou un Index ne donne pas le numéro du port physique. Les mesures uwd_dx et ipd_dx sont valides seulement si le code de retour correspondant vaut zéro et la valeur est comprise entre 0 et 4. Aucune commande d’alimentation ni bascule de rôle.

La V7 accepte une capacité de table supérieure à la taille minimale. Les champs réseau ne sont affichés que si GetIfEntry confirme les valeurs de GetIfTable. Vérifier entry_rc, verified et rows. Les codes locaux 6, 7 et 8 indiquent respectivement un décompte incohérent, une ligne inattendue ou une divergence entre les lectures. Un changement transitoire peut entraîner une divergence. Pour compiler, utiliser `python radio/player/build_exe.py radio/launcher/ix35_usb7.c build/IX35USB7.exe` avec ziglang disponible.

## V6 autonome avec iPhone

Essai du 17 décembre 2026 archivé dans `build/HyundaiRaporty/ix35-v6-391967cd5434.txt`. Pendant les 44 échantillons de la phase iPhone et les 23 du retrait, 39 entrées actives et aucune notification. La clé témoin a reproduit les quatre classes de la V5 et fait passer le compteur à 40. Une seule interface dénombrée, une seule ligne IPv4 classée en bouclage, sans changement. Le type de l’interface reste inconnu.

Les deux lectures de GetIfTable ont réussi et annoncé une ligne. Les tailles après appel correspondent aux capacités fournies (9 472 puis 27 524 octets). Le test local d’égalité stricte à 864 octets rejette les deux résultats, ce qui explique le code 13 produit par la V5 dans ces conditions. Ne pas déduire le pas des lignes de la capacité du tampon. Pour aller plus loin, valider la disposition CE indépendamment et vérifier les limites avant décodage.

Suivre les étapes de la V5 ci-dessous avec la copie de `IX35USB6.exe` dans `My Device\Temp`. Après avoir retiré la clé et validé le premier message, attendre la demande de branchement de l’iPhone. La lecture initiale de l’image système peut prendre un moment. Le rapport est enregistré dans `IX35Diag\USB6-report-NN.txt`. Aucun Samsung ni PC requis pendant la mesure.

La V6 relève des valeurs numériques prédéfinies du registre et compte des chaînes prédéfinies dans les fichiers accessibles et dans l’image NK_ActiveSync. Une occurrence indique une piste à vérifier. Elle ne démontre ni le câblage de la prise, ni le chargement du pilote, ni une négociation CarPlay. Le test ne demande aucun changement de rôle USB.

Pour la table réseau, `probe_rc` et `needed` décrivent la demande de taille. Le code 122 peut être normal à cette étape. `table_rc`, `returned`, `sorted_rows` et `sorted_layout` décrivent la première lecture. Si elle échoue ou si la structure est inattendue, la V6 tente une lecture sans tri avec un tampon fixe. Consulter `unsorted_rc`, `unsorted_size`, `announced` et `layout`. La valeur 4294967295 signifie que l’étape a été ignorée.

| layout | Interprétation |
|---|---|
| 0 | Structure acceptée |
| 1 | Fonction absente |
| 2 | Lecture de secours en échec |
| 3 | Taille hors limites |
| 4 | Plus de 32 lignes |
| 5 | Taille incompatible avec les lignes de 860 octets attendues |

Si `ipv4_valid=1`, `loopback` compte les lignes IPv4 de bouclage et `other_ipv4` les autres adresses IPv4 non nulles. Aucune adresse enregistrée. Ces compteurs ne mesurent pas IPv6 et ne permettent pas de conclure à l’absence de NCM.

Compilation avec ziglang disponible dans Python via `python radio/player/build_exe.py radio/launcher/ix35_usb6.c build/IX35USB6.exe`.

## V5 autonome avec iPhone

Essai du 17 décembre 2026, copie locale vérifiée dans `build/HyundaiRaporty/ix35-v5-abc45a3f2155.txt`. Sur les 134 échantillons de la phase IPHONE et les 52 de REMOVE, aucune notification reçue et 39 entrées actives. La clé témoin a produit quatre notifications d’arrivée et le compteur est passé à 40. Une interface réseau comptée à chaque phase. Le détail reste inconnu car `table_rc=13` peut provenir de l’API ou du contrôle de taille local. Lors du prochain diagnostic, séparer les deux retours API du contrôle local et relever les tailles demandée et reçue et le nombre de lignes annoncé avant toute interprétation.

Lancer uniquement la copie de `IX35Diag\IX35USB5.exe` placée dans `My Device\Temp` sous Windows CE, après redémarrage complet sans MAP. Le Samsung reste débranché. Véhicule stationné, suivre les fenêtres dans l’ordre et effectuer la manipulation avant de valider chaque étape.

1. Retirer la clé, garder le port vide 10 secondes et valider.
2. À la demande, connecter l’iPhone déverrouillé avec un câble de données. Le laisser branché 20 secondes puis valider.
3. Débrancher l’iPhone à la demande. Attendre 10 secondes puis valider.
4. Réinsérer la même clé à la demande, attendre 10 secondes et valider. Attendre la confirmation du chemin du rapport avant de retirer la clé.

Le rapport UTF-16 `IX35Diag\USB5-report-NN.txt` est numéroté sans écrasement. Annuler pendant la mesure abandonne le rapport. Les phases EMPTY, IPHONE, REMOVE et CONTROL permettent de comparer le port vide, le téléphone, son retrait et la clé témoin. Les temps sont en millisecondes depuis le début de la mesure. Chaque fenêtre de manipulation permet jusqu’à 240 échantillons espacés d’environ 500 ms. Le programme conserve les changements et les valeurs de début et de fin. Les notifications indiquent la classe d’interface sous forme de 16 octets en ordre mémoire. Le temps inscrit est celui de la lecture de la notification.

Le programme ne prend pas le contrôle du port. Il lit le nombre d’entrées actives et, si disponibles, les notifications Windows CE et la table réseau. Le rapport exclut les noms de périphériques, les adresses et les données échangées. Vérifier les codes de retour avant d’interpréter un zéro. Un code 127 pour une fonction réseau signale une fonction indisponible, 13 pour la table peut signaler une erreur de l’API ou un format inattendu. Seules les huit premières lignes réseau sont détaillées. Une absence de notification, même avec la clé témoin, ne prouve pas une absence de communication USB. Ce diagnostic ne négocie ni changement de rôle ni session CarPlay.

Compilation depuis le dépôt avec ziglang disponible dans Python via `python radio/player/build_exe.py radio/launcher/ix35_usb5.c build/IX35USB5.exe`. Structures de référence Microsoft [DEVDETAIL](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms898286%28v%3Dmsdn.10%29) et [MIB_IFROW](https://learn.microsoft.com/en-us/previous-versions/windows/embedded/ms894611%28v%3Dmsdn.10%29).

## V4 en stationnement

Essai sur ix35 du 17 décembre 2026 consigné dans `build/HyundaiRaporty/ix35-v4-1797525140222353300.json`. Les quatre programmes ont rendu 18 mesures. Les compteurs HLNK relevés indiquent zéro erreur CRC et zéro retransmission. La redirection ADB a été retirée.

Le Samsung communique en AOA 2 avec deux points de terminaison bulk. Les trois classes de fonction déclarées sont Mass_Storage_Class, Serial_Class (par défaut) et USBSER_Class. La seule classe client recensée est Mass_Storage_Class. Les 40 entrées actives sont lisibles. UWD, IPOD, WaveDev, WaveDev2, MALI, NDIS et MPE figurent parmi les pilotes reconnus. Aucune classe NCM reconnue dans les deux branches inspectées. La bascule du port de façade reste à tester avec un iPhone.

GDI indique 800 × 480 en 16 bits. Deux entrées et deux sorties déclarent deux canaux et un masque de formats de 4095. Cette lecture ne détermine pas le routage vers les haut-parleurs ni le comportement de la radio pendant une lecture.

Utiliser la procédure V3 ci-dessous en remplaçant le fichier par `IX35Diag\IX35Bridge4.exe` et la commande par `python tools/ix35_bridge.py probe4`. Le fichier `IX35USB4.exe` correspond à un ancien diagnostic autonome. La V4 conserve la confirmation sur le poste à chaque session et le retour à Android Auto après redémarrage.

Le rapport `build/HyundaiRaporty/ix35-v4-*.json` contient quatre programmes. Les lectures supplémentaires identifient les classes configurées et les pilotes actifs parmi des noms prédéfinis, les descripteurs de la liaison Samsung, les paramètres d’affichage GDI et les capacités déclarées des deux premières entrées et sorties audio. Aucune lecture audio, capture micro ou demande de changement de rôle USB. Les champs `matched` ne recensent que les noms reconnus. Une entrée manquante ne suffit pas à exclure une fonction matérielle. Les mesures du Samsung ne permettent pas de conclure à la compatibilité avec un iPhone.

Pour recompiler depuis le dépôt avec le module Python ziglang disponible, lancer `python radio/player/build_exe.py radio/service/ix35_bridge4.c build/IX35Bridge4.exe`. Le PC accepte les instructions de `OPS4` avec `probe4 --program`. La signature et les programmes sont propres à chaque version.

## V3 en stationnement

Deux sessions validées sur le poste le 17 décembre 2026 avec 3 puis 16 programmes et sans redémarrage entre les deux séries.

1. Arrêter la session Android Auto et son serveur sur le Samsung. Débrancher le téléphone. Redémarrer complètement le poste sans utiliser MAP. Sous Windows CE, copier `IX35Diag\IX35Bridge3.exe` de la clé dans `My Device\Temp`, retirer la clé et exécuter la copie.
2. Brancher le Samsung à la demande du poste, appuyer sur OK et autoriser AA Relay. À « USB pret », attendre. Vérifier le débogage sans fil après le passage en mode accessoire.
3. Sur le PC, vérifier la connexion ADB puis lancer `python tools/ix35_bridge.py probe3`. Attendre « PC prêt » avant de choisir Oui sur le poste. Les trois programmes par défaut mesurent le système, les fichiers et clés de registre USB présélectionnés, puis la liaison à deux instants. Le rapport est enregistré dans `build/HyundaiRaporty/ix35-v3-*.json`.
4. Pour une nouvelle série, choisir Oui à « Refaire une session », laisser le Samsung branché et reprendre à l’étape 3. Pour terminer, choisir Non, valider les messages, débrancher le Samsung et redémarrer complètement le poste avant MAP. Relancer le serveur Android Auto pour l’usage habituel.

Le PC peut composer de 1 à 16 programmes en mémoire par session, chacun limité à 32 instructions. La commande `python tools/ix35_bridge.py probe3 --program mesures.json` accepte par exemple le contenu suivant.

~~~json
[["system","memory","usb"],["link","wait250","link"],["IPOD.dll","UWD","OTG"]]
~~~

Les noms disponibles figurent dans `OPS` de `tools/ix35_bridge.py`. Chaque programme est validé avant exécution. Le poste renvoie les mesures et une copie de la demande. Le PC vérifie cette copie et le CRC avant de conserver le rapport. Le CRC détecte les erreurs de transmission et ne garantit pas l’identité du correspondant. Les programmes sont limités à des lectures et des pauses de 250 ms. Ajouter une nouvelle primitive nécessite une mise à jour du logiciel CE. Aucun transfert de binaire natif par le relais.

Un code d’erreur de lecture concerne le fichier ou la clé demandée. Certains modules intégrés à la ROM ne sont pas accessibles comme fichiers. La présence d’un nom de pilote ne prouve pas une compatibilité CarPlay. L’activation du pilote du mod utilise le registre comme en V2.1.

## V2.1 en stationnement

Essai réussi sur ix35 le 17 décembre 2026 avec le Samsung SM-A256B. Les quatre requêtes de `probe21` ont reçu une réponse et la redirection a été supprimée. Le champ `version` vaut 2 car la V2.1 conserve le protocole V2. Les compteurs de transport sont relevés avant l’envoi de la dernière réponse. Un essai court ne mesure pas la stabilité prolongée.

Le premier essai V2 a établi la liaison USB avec AA Relay, puis ADB est passé hors ligne. La cause exacte reste à confirmer. La V2.1 attend que le Samsung ait changé de mode USB avant de lancer la liaison PC.

1. Arrêter Android Auto et son serveur sur le téléphone. Après redémarrage du poste sans MAP, copier uniquement `IX35Bridge21.exe` dans `My Device\Temp`, retirer la clé et exécuter la copie.
2. Brancher le Samsung à la demande du programme. Valider OK et autoriser AA Relay. À « USB pret », attendre sans toucher Oui.
3. Vérifier le débogage sans fil et la connexion ADB. Contrôler `adb reverse --list` puis lancer `python tools/ix35_bridge.py probe21`. Au signal « PC prêt », valider Oui sur le poste.
4. Si aucune commande n’arrive, garder le Samsung branché, attendre le retour à « USB pret », rétablir ADB et relancer la commande PC avant de valider Oui. Pour sortir, choisir Non. Après le test, débrancher le Samsung et redémarrer complètement le poste avant de reprendre Android Auto.

## V2 initiale en stationnement

Le test `python tools/ix35_bridge.py test-link` vérifie uniquement le trajet PC et Samsung sur un port temporaire. Pour ajouter le poste, la V2 réutilise AA Relay et remplace temporairement le serveur Android Auto par une redirection ADB du port 5277 vers le PC. Les deux modes sont exclusifs.

1. Terminer la session Android Auto et attendre la fin du transfert de rapports. Débrancher le Samsung, conserver le débogage Wi-Fi. Dans les paramètres Android Auto du téléphone, ouvrir le menu ⋮ et arrêter le serveur de l’unité principale s’il tourne.
2. Après un redémarrage complet du poste, accéder à Windows CE sans ouvrir MAP/NAV. Copier uniquement `IX35Diag\IX35Bridge.exe` de la clé vers `My Device\Temp`. Retirer la clé et exécuter la copie. Confirmer puis attendre « Lancez le test PC ».
3. Sur le PC, lancer `python tools/ix35_bridge.py probe` depuis le dépôt. Si le port est occupé, vérifier le serveur Android Auto et les redirections avec `adb reverse --list`. Ne pas brancher le téléphone avant « PC prêt ».
4. Dans les 180 secondes, brancher le Samsung au poste, valider OK sur le poste et autoriser AA Relay sur le téléphone si demandé. Le PC enregistre les quatre réponses dans `build/HyundaiRaporty/ix35-v2-*.json`. En cas d’échec, conserver le message exact de chaque côté.
5. Attendre la fin du script ou l’interrompre avec Ctrl+C. Débrancher le Samsung. Si ADB a été coupé, vérifier après reconnexion que la redirection de test a disparu. Redémarrer complètement le poste avant MAP, puis relancer le serveur Android Auto pour l’usage habituel.

Le programme contrôle la taille et le CRC du pilote 0.7.1, puis utilise le mécanisme du mod pour créer une clé de pilote dans le registre CE et activer le pilote. Celui-ci reste chargé jusqu’au redémarrage. Aucune réinstallation du lanceur. Le PC vérifie la signature de protocole et l’écho de chaque demande. Les seules lectures concernent la version et la disponibilité du poste, la mémoire et l’écran, les compteurs USB et la qualité du transport HLNK. Le Samsung occupe le port USB pendant le test. Aucune interrogation simultanée d’un iPhone.

## Analyse du Dump du 17 décembre 2026 après V9

Copies locales dans `build/dump9`, SHA-256 identiques à la clé. Les 127 sommes de contrôle des enregistrements de NK.bin sont valides. La table ROM contient 170 modules et 58 fichiers.

- Dans NK_ActiveSync, le module au13xx_usbfn.dll (code à 0xC07C1000) exporte UFN_Init, UFN_Open et UFN_IOControl entre autres. Dans default.hv décompressé, AU13XXUSBFN (0x4EBAC) est associé au préfixe UFN et à cette DLL. DefaultClientDriver vaut Serial_Class. Launch80 mentionne ras_usb.exe. Aucune preuve du chargement en démarrage normal ou du routage physique de la prise.
- Lisa.exe installé (723456 octets, MIPS) compare le nom à NTP avant de journaliser la détection ActiveSync (0x2D84C). Le traitement de IDM_SNOWBALL_LISA_INIT_USBSELECTOR (0x32A84 via 0x326E8) et un chemin de retrait (0x2DA38) appellent 0x11E7C avec le même objet et les paramètres 0x1D, 0x6A, 0. Ce sont des paramètres internes de réinitialisation. Leur effet électrique est inconnu.
- Suite à privilégier sur PC avec les fichiers disponibles. Comparer les contrôleurs utilisés par USBware et AU13XXUSBFN, identifier le destinataire du message de Lisa et confronter au schéma de la référence exacte. Aucune commande à envoyer au poste sur la seule foi de ces indices.

### Pilotes et destinataire du sélecteur, seconde passe

Dans Lisa, 0x11E7C relaie vers 0x129E0. La table de classes à 0x755A4 (30 entrées de 40 octets) donne MURPHY à l'indice 29, cohérent avec Murphy.exe dans la liste des programmes. Le code à 0x12AA0 recherche cette fenêtre et prépare le message 0x8064 avec la sous-commande 0x6A et le paramètre 0. Troisième site identifié à 0x5EBC0. Le traitement final reste dans un programme absent du Dump.

Dans NK_ActiveSync, au13xx_usbfn.dll construit 0x14022000 à 0xC07C7FD8 et 0xC07C827C puis utilise 0xB4022000. USBware active les horloges EHCI et OHCI et les interruptions hôtes (0xC09996F4 et 0xC0999868). Aucun accès direct à 0xB4021020 identifié dans ces séquences. Une recherche de construction immédiate de cette adresse ne couvre pas les accès indirects. Voir [carte mémoire](https://github.com/torvalds/linux/blob/master/arch/mips/include/asm/mach-au1x00/au1000.h#L166-L170) et [routage du port 2](https://github.com/torvalds/linux/blob/master/arch/mips/alchemy/common/usb.c#L276-L281).

Attention à la variante de USBware. Section de code à 0xC0991000 dans cette image. Aucun des 91 CRC de radio/service/rom_hashes.h ne correspond aux mêmes décalages depuis ce début de section, ni avec correction de ±4096 octets. La première signature se retrouve à +0xD868 au lieu de +0xEA98. Ne pas transposer les adresses au système actif.

### Dump complet du 17 décembre 2026 — correction de la piste du sélecteur

Les 601 fichiers de build/dump10 ont été comparés par SHA-256 à la clé. NK.bin à la racine (17 227 915 octets, 113 enregistrements à somme vérifiée, 164 modules et 58 fichiers) diffère de NK_ActiveSync/NK.bin. Dans le premier, USBware commence à la base image 0xC0940000, code à +0x1000. Les 91 entrées de radio/service/rom_hashes.h passent en CRC-32 et FNV-1a, dont 3 dans la section décompressée à +0x40000. Cela valide les zones de référence, sans mesure du pilote en RAM. Le module au13xx_usbfn.dll et son entrée de registre repérés dans ActiveSync sont absents de l’inventaire et du registre par défaut de l’image principale. Les pilotes de classe série et stockage y sont présents.

Murphy.map et Murphy.exe ont le même horodatage PE 0x4DE73684. Le message 0x8064 passe par 0x151EC puis Lisa_Msg_Proc à 0x14B5C pour la source Lisa. La sous-commande 0x6A (0x14CEC) mène à 0x14D40 puis CDrvMgr::InitUSBIPODState à 0x11824. Ses deux instructions MIPS sont jr $ra et addiu $v0,$zero,0 en créneau de délai. Retour immédiat, aucun accès matériel. La trace de Lisa ne démontre donc aucune bascule.

Dans drvmgr.dll extrait de NK.bin, MGR_IOControl à 0x100044D4 traite séparément USBEnable (code 1, appel avec 0x46 et 2 ou 3, fonction électrique indéterminée) et ResetUSB (code 9, retour direct à 0x100047A8). Les traces de sélection I2S concernent le chemin audio. Les traces iPod CP ne suffisent pas à identifier une puce compatible CarPlay. Le câblage du port 2 et les conditions du démarrage ActiveSync restent inconnus. Aucun essai de bascule effectué.

### Démarrage ActiveSync et piste Apple — analyse statique du 17 décembre 2026

Les deux registres default.hv indiquent Launch50 MyShell.exe et Launch60 servicesStart.exe. Les deux MyShell référencent Scratchy.exe et USB_enable.exe. L’image ActiveSync ajoute Launch80 ras_usb.exe. Ses chaînes Cnct, AutoCnct et Comm/Ras/Init correspondent au profil Default USB et au périphérique Serial USB de cette image. Cela explique la configuration de la connexion après démarrage. Aucun mécanisme de sélection du fichier alternatif identifié dans System ou les trois chargeurs H15 du pack. Ces derniers contiennent nk.bin en clair. Ce ne sont pas des lectures de la mémoire de démarrage installée. Ne pas déduire une procédure de démarrage par renommage.

Les deux IPOD.dll contiennent des traces UART et DRVMGR_IPOD_IRQ. Dans USBware de l’image principale, la routine 0xC0949BF4 référencée depuis 0xC0946C7C ouvre I2C1: et transmet une structure commençant par 0x30. La signification du champ et le périphérique restent à confirmer. Phaethon15.map identifie auth_notif et uwhu_restart_ipod_authentication. Avec les traces iPod CP de drvmgr, ces indices soutiennent l’hypothèse d’une authentification iPod matérielle sans prouver le modèle du composant, sa version ni la prise en charge CarPlay. Aucun test sur véhicule.

### Vérification croisée des quatre composants

- Phaethon15.map et le PE portent 0x5784598E. Dans auth_notif (0x28884), un chemin avec statut iPod nul et résultat USBware 0x0C positionne giResetCP (0xCCEC0). Dans hw_attach_notif (0x286E0), si ce drapeau vaut 1, CM_SendMessage cible Murphy puis le drapeau est effacé. Phaethon_Msg_Proc de Murphy appelle ResetModule(9) à 0x15154. Le 9 est un numéro de module dans cette fonction, distinct du code de contrôle de ResetUSB. Le programme prévoit un coprocesseur lié à l’authentification iPod. Sa génération et sa présence physique ne sont pas établies.
- Correction I2C1. La commande 2 de I2C_IOControl passe par 0xC08A2BC0. Le premier octet est utilisé comme adresse décalée à gauche pour l’écriture. La longueur à +8 est nulle dans la requête initiale 0x30 de USBware. La branche 0xC08A1DCC retourne alors sans émission. Les routines suivantes de lecture et écriture emploient 0x11 (0xC0949D94 et 0xC0949EB4). L’export IICPortReadWrite_Crypto existe mais ne prouve pas l’identité du composant.
- Scratchy.map et le PE portent 0x5D6F041E. OpenStore et OpenPartition précèdent les appels CreateProcessW visant Lisa.exe (0x11C70, 0x11EC8). Des chemins distincts référencent Explorer et Abraham. Aucun sélecteur NK_ActiveSync identifié.
- AU13XX_USBFN. Les 76 imports COREDLL et 13 CEDDK ont des exports non nuls dans l’image principale, vérification par ordinal ou nom. L’intervalle virtuel ROM [0xC07C0000, 0xC07DC000[ chevauche sdio.dll et au16550_dma.dll de l’image principale. La copie brute ne constitue donc pas un pilote chargeable tel quel. Traces MSF, série et RNDIS, aucun support NCM démontré. Analyse statique uniquement.

### Quatre pistes — résultats complémentaires du 17 décembre 2026

**Coprocesseur.** Murphy ResetModule(9) transmet le numéro 9 dans un octet via la commande 6 de MGR1 (0x11C94). Dans drvmgr.dll, le cas 6 appelle 0x10002A80, dont la table à 0x10002ADC conduit le module 9 à 0x10002D48. Le bit 0 est effacé puis rétabli, avec les paramètres 0x74 et 3, avant la trace « reset iPod CP ». Le handle à 0x10006128 provient de l’ouverture IOE1 (0x10004410–0x10004428). ioexp.dll exporte IOE_IOControl et se désigne comme pilote d’extension d’entrées/sorties I²C. Distinguer cette commande de reset des transferts de données de USBware à 0x11. Aucune lecture de version physique disponible.

**Relocalisation.** Dans l’en-tête ROM E32 du module AU13XX_USBFN, le répertoire de relocalisation annonce RVA 0x19000, longueur 0x1DC0. Les trois sections commencent à 0x1000, 0x16000 et 0x17000. La dernière finit à 0x189DC. Le répertoire annoncé ne se trouve dans aucune des trois sections. Les données de relocalisation ne sont donc pas directement récupérables par le reconstructeur de sections du projet. Cela ne prouve pas leur absence de toute l’image. 489 mots compatibles avec une instruction LUI pour les pages du module et 165 mots dans sa plage virtuelle sont des candidats seulement. Les 89 imports disponibles ne résolvent pas le chevauchement avec SDIO et le pilote série.

**Routage.** Recherche dans les deux NK.bin bruts et les trois chargeurs H15 du pack des constantes 0x14021020 et 0xB4021020 et des constructions MIPS immédiates (LUI puis accès dans les 24 instructions suivantes). Aucun résultat direct. Les mêmes motifs retrouvent les registres de contrôle voisins dans les deux images. La recherche ne couvre pas tous les calculs indirects ni les données compressées. L’emplacement physique de la prise reste inconnu.

**Réseau.** Les deux images contiennent NDIS, TCP/IP, Winsock, PPP, AsyncMac et veim.dll. Le registre décrit VEIM comme un miniport intermédiaire virtuel. Le code de démarrage UFN compare les noms RNDIS, Serial_Class et Mass_Storage_Class (0xC07C508C, 0xC07C50DC, 0xC07C5144). Aucun pilote de classe RNDIS complet ou NCM établi par l’inventaire et les chaînes. Le profil de connexion ActiveSync utilise Serial USB. Voir [Apple, exigences USB de CarPlay](https://developer.apple.com/videos/play/wwdc2017/717/) et [Linux, routage Au1300](https://github.com/torvalds/linux/blob/master/arch/mips/alchemy/common/usb.c#L276-L281).

Priorité pour décider de la suite matérielle : identifier la référence exacte du poste et la révision de carte, puis vérifier le schéma entre la prise et le port 2. Aucun changement de rôle, chargement de pilote ou accès matériel réalisé.

### Recherche documentaire — référence du poste, Au13xx et MFi

- [Radio-Express-Service](https://www.radio-express-service.de/hyundai/ix35/) associe LAN3100EHLM à 96560-2Y600TJN. [Reparlab](https://reparlab.com/en/all-kind-of-repairs/lan3100ehlm/) confirme la racine 965602Y600. Aucun identifiant de ce type retrouvé en clair dans les 601 fichiers. Vérifier l’étiquette avant d’appliquer un schéma.
- [Fiche du manuel LG LAN3100EHLM / LAN3104EHLM](https://remont-aud.net/load/car_audio/lg_lan3100ehlm_lan3104ehlm/73-1-0-81065), archive annoncée de 20,13 Mo. Inscription et test requis, contenu non consulté. Le [manuel LG LAN5200WR1](https://www.scribd.com/document/476256815/lan5200wr1-pdf) fournit des intitulés utiles pour chercher les feuilles USB et iPod CP, mais concerne un autre appareil à Au1320.
- [Fiche RMI Au1300](https://en.wikichip.org/w/images/3/38/RMI-Au1300-PB.pdf) et [code Linux du contrôleur](https://github.com/torvalds/linux/blob/master/arch/mips/alchemy/common/usb.c#L276-L281). ArkLib_au1350 dans les fichiers MAP indique une cible logicielle. La référence du silicium et le routage du port 2 restent à établir. Aucune source publique du pilote Windows CE LG identifiée.
- [Code Apple pour distinguer les générations MFi](https://github.com/apple/HomeKitADK/blob/master/HAP/HAPMFiHWAuth.c). Les versions matérielle et protocolaire sont distinctes. Ni la seule adresse 0x11 ni la fonction de reset ne permettent d’identifier la génération installée. Aucune nomenclature Hyundai spécifique vérifiée.

Sur le schéma exact, suivre la paire D+/D− depuis la prise, identifier les éventuels commutateurs et la commande VBUS, puis relever la référence du circuit iPod CP et la révision de carte.

### Manuel LG AFN75938202 de juin 2013 — conclusion matérielle prioritaire

Ces résultats remplacent les hypothèses Au1350, CP 2.0C et sélecteur hôte/périphérique pour les LAN3100EHLM et LAN3104EHLM décrits. La référence et la révision du poste effectivement installé restent à confirmer. Numéros des pages du PDF original, à partir de 1.

- P. 29 et 32. IC103 Au1354 à 800 MHz. IC104 MFI341S2313, CP 2.0B. Les deux résistances de tirage MODE1 et MODE0 configurent le mode I²C 1/1. Les octets 0x22 et 0x23 donnent l’adresse 7 bits 0x11, cohérente avec USBware. Le dépannage p. 75 confirme le rôle de cette puce pour l’authentification iPod. Compatibilité CarPlay non établie.
- P. 30 et 37. CN801 D+/D− traverse FL1 et SW904 (NLAS7242MUTBG). USB_SEL bas sélectionne AU_USB_HP/HM (N25/N24), haut sélectionne IPOD_RX/TX. IC805 TPS2068DGN commande le 5 V de CN801. Aucun chemin du sélecteur vers AU_USB_DP/DM. Les options R784/R785 marquées NM restent du côté hôte.
- CN802 est dessiné séparément sur AU_USB_DP/DM (T24/T25), AU_VBUS et AU_USB_OTG_ID. La table p. 46 donne NC pour la broche 2, le schéma p. 37 la relie à OTG_ID via R704. Vérifier le montage réel. P. 50, empreinte CN802 à côté de CN1101, bord supérieur de la face composants. L’empreinte ne prouve pas la présence du connecteur ni des résistances.
- Décision pour cette carte : écarter SW904 comme moyen de basculer CN801 sur le contrôleur périphérique. Suspendre les essais de chargement OTG sur CN801. Vérifier la référence du poste et le peuplement de CN802 avant de poursuivre cette voie. Aucune preuve que CN802 permette à lui seul CarPlay. Ne pas ponter les alimentations.

### Recherches complémentaires — CP 2.0B, CN802 et vidéo

1. **Authentification.** La [copie historique R22, §12.1](https://www.scribd.com/document/1095775761/Accessory-Interface-Specification-R22-pdf) admettait 2.0B et 2.0C pour l’authentification générale des accessoires. Ce document ne démontre ni les capacités CarPlay du certificat de la 341S2313 montée sur le poste, ni une prise en charge actuelle. Ne pas décider d’un remplacement sur la seule génération.
2. **CN802.** Le manuel LG p. 30, 37 et 46 et l’image ActiveSync sont cohérents avec une prise de maintenance en périphérique série. Aucun lien explicite avec un déclencheur de démarrage. Aucun chemin hôte initial puis bascule de rôle démontré sur CN802. La configuration NCM demeure absente des inventaires.
3. **Photo.** [ServisNavi, rubrique LAN3110EHNC Santa Fe](https://servisnavi.ru/lg-mobis.html), [photo de la face composants](https://servisnavi.ru/files/2022-01-18-18-32-08.jpg). Marquage FS MAIN EAX64124704 daté 2012.12.14, identique au dessin de la page 50. CN802 est vide à droite du connecteur bleu. Même circuit imprimé, équipement différent possible sur LAN3100EHLM. Aucun cliché vérifié du poste du propriétaire.
4. **Sans fil.** [Apple WWDC17](https://developer.apple.com/videos/play/wwdc2017/717/) décrit Bluetooth avec iAP2, point d’accès Wi-Fi et localisation. Aucun pilote WLAN identifié dans les inventaires Windows CE. Une autre architecture place la réception et le transcodage sur un module externe et conserve écran, audio, micro et commandes sur le poste. [node-CarPlay](https://github.com/rhysmorgan134/node-CarPlay) illustre la distinction entre récepteur USB et convertisseur exigeant déjà CarPlay filaire. Aucun portage Windows CE validé.

**Décision de test.** Comparer sur le lecteur existant des séquences H.264 800×480 identiques en Main puis High avec outils spécifiques au profil High. Vérifier affichage, stabilité, latence, reprise Android Auto. Le [projet d’origine](HOW_IT_WORKS.md) signale une limitation Baseline/Main. Des [captures indépendantes sur CCPA](https://github.com/lvalen91/CPC200-CCPA_resources/blob/main/documentation/02_Protocol_Reference/video_protocol.md) confirment des flux CarPlay High dans plusieurs modes. Un simple changement du niveau déclaré ne convertit pas le profil. Ne pas acheter d’adaptateur ni intervenir sur CN802 sur la seule base de ces recherches.

### Diagnostic vidéo IX35Video v1

Lancer depuis IX35Diag/Video sur la clé en restant à l’arrêt, hors MAP. Le programme utilise les filtres installés dans Hyundai147. Un processus par séquence, délai de surveillance de 25 secondes. Video-NN-0.txt contient les réponses et Video-NN-1.txt à Video-NN-4.txt les journaux DirectShow. Arrêt au premier échec ou refus. Une soumission au décodeur ne prouve pas l’affichage. Croiser les compteurs du rendu et les réponses.

Les trois premières mires utilisent les mêmes 120 images 800 × 480 à 15 i/s, H.264 niveau 3.0, sans trames B, un seul référentiel. Baseline contraint, Main, High puis High plus détaillé. Débits mesurés à la génération environ 140, 129, 130 et 598 kbit/s. Transformées 8 × 8 effectivement utilisées pour les deux High. Aucun essai 3.1 ou 30 i/s. La dernière image reste affichée pendant le délai de fermeture. Les performances CarPlay en temps réel restent à vérifier séparément.

Reproduction sous Windows avec les dépendances du projet, Pillow, imageio-ffmpeg et Unicorn disponibles dans PYTHONPATH. Depuis la racine du dépôt, exécuter les commandes suivantes.

    python tools/ix35_video.py build/IX35Video
    python radio/player/build_exe.py radio/player/src/IX35Video.c build/IX35Video.exe
    python tools/check_ix35_video.py

Copier uniquement l’exécutable et les quatre fichiers HAA ensemble dans un dossier dédié. Le contrôle émulé couvre le lecteur de fichiers et le superviseur, pas les filtres matériels.

### Résultats IX35Video, série 01 du 17 décembre 2026

Rapports archivés sous build/HyundaiRaporty/Video-01-*.txt avec suffixe SHA-256. Les quatre mires de la clé sont identiques aux originaux. Les trois essais lancés se terminent normalement, chacun avec 120 unités envoyées et zéro erreur d’alimentation du filtre. Les nombres de soumissions ITE ne mesurent pas directement les images vues.

| Profil 800 × 480, 15 i/s, niveau 3.0 | Appels pilote | Soumissions ITE | Observation |
|---|---:|---:|---|
| Baseline contraint | 244 | 114 | Fluide |
| Main | 244 | 114 | Fluide |
| High | 6 | 0 | Aucune mire visible |
| High détaillé | — | — | Arrêt prévu après échec |

La trace High ne présente aucun des appels 0x0023200C et 0x00232010 répétés sur les deux témoins. Le graphe et le plan vidéo sont créés. L’échec intervient avant le rendu utile. Le Main et le High sont proches de 130 kbit/s. Le profil annoncé et les outils 8×8 restent à départager. Aucun verdict sur la capacité brute du silicium ou sur 30 i/s. Prochain essai discriminant proposé : comparer le Main fonctionnel avec un flux High valide conservant les mêmes données d’image Main et sans transformée 8×8, puis avec la mire High existante.

### Diagnostic vidéo V2 et contrôle de profil dans DecodeFilter.dll

Module de NK_ActiveSync, base 0x41A20000. Le bloc MIPS à 0x41A9E18C lit profile_idc. Les branches à 0x41A9E19C et 0x41A9E1A8 acceptent 66 et 77. Les autres valeurs déclenchent le message unsupported profile_idc, un drapeau et le code 14. Émulation locale du bloc jusqu’à 0x41A9E2A4 avec journalisation et signalement simulés (build/decoder2/emulate.py). Sur 256 profils au niveau 3.0, seuls Baseline et Main évitent ce signalement. High 100 donne le masque 0x400. Ce contrôle logiciel suffit à expliquer la V1. Il ne démontre ni l’exécution exacte sur le poste, ni les capacités matérielles après le contrôle. Aucun filtre modifié.

Les sept séquences restent à 800 × 480, 15 i/s, niveau 3.0. Les colonnes de comparaison pertinentes sont le profil, CABAC et l’autorisation des transformations 8×8. Les essais 3 et 4 sont de vrais SPS High avec paramètres 4:2:0 8 bits et sans matrice personnalisée. Les unités d’image et PPS sont conservées. Les images décodées par FFmpeg sont identiques octet pour octet aux témoins Main et Baseline respectifs.

| Essai | Description | Débit approximatif |
|---|---|---:|
| 1 | Main V1, CABAC | 129 kbit/s |
| 2 | Main détaillé, CABAC | 598 kbit/s |
| 3 | Même contenu codé que 1 avec SPS High, sans 8×8 | 129 kbit/s |
| 4 | Baseline V1 avec SPS High, sans CABAC ni 8×8 | 140 kbit/s |
| 5 | High avec 8×8, sans CABAC | 141 kbit/s |
| 6 | High V1 avec 8×8 et CABAC | 130 kbit/s |
| 7 | Copie exacte de 1 pour vérifier la reprise | 129 kbit/s |

Si 1 et 7 passent et 3 échoue, l’en-tête High suffit à provoquer l’échec sur cette chaîne. Si 3 et 4 passent mais 5 et 6 échouent, examiner la transformée 8×8. Si 7 échoue, envisager un état persistant du décodeur. Le contrôle 2 varie aussi le contenu, il ne mesure pas un seuil de débit. Les réponses négatives aux essais 2 à 6 autorisent la suite. Un échec du témoin 1, une erreur technique ou un délai dépassé interrompent la série. Rapports dans IX35Diag/Video2/VidV2-NN-0.txt et journaux 1 à 7.

Génération depuis la racine avec les mires V1 dans build/IX35Video et les dépendances de la V1.

    python tools/ix35_video2.py
    python radio/player/build_exe.py radio/player/src/IX35Video2.c build/IX35Video2.exe
    python tools/check_ix35_video.py --v2

Copier ensemble l’exécutable et les sept fichiers HAA. Ne pas remplacer le dossier V1.

### Résultats IX35Video V2, série 01 du 17 décembre 2026

Les huit rapports complets sont archivés sous build/HyundaiRaporty/VidV2-01-*.txt avec suffixes SHA-256. Les sept fichiers HAA de la clé correspondent aux originaux. Chaque essai a envoyé 120 unités sans erreur et s’est terminé normalement. En 800 × 480 à 15 i/s, niveau 3.0, les essais Main 1, 2 et 7 sont fluides selon le conducteur, avec 244 appels au pilote et 114 soumissions ITE chacun. Les quatre High 3 à 6 restent invisibles avec six appels au pilote et zéro soumission ITE. Les soumissions ne sont pas un comptage des images vues.

Comparaison directe des unités NAL 1 et 3 : seuls les quatre SPS diffèrent. L’en-tête High suffit à provoquer le rejet même sans transformée 8×8. La réussite du 7 confirme la reprise en Main. Résultat cohérent avec le contrôle logiciel de profil. La prise en charge matérielle des outils High et le fonctionnement à 30 i/s restent inconnus. Pour la suite, examiner les paramètres réels du flux cible avant tout essai de conversion ou transcodage.

### Reprise — V3 prête sur la clé, essai véhicule à faire

IX35Diag/Video3/IX35Video3.exe utilise les sept mires V2 inchangées. Exécuter uniquement sur la clé. Le filtre privé IX35Dec3.dll est reconstruit avec cerom.h depuis le NK ActiveSync local (build/decoder2/rebuild.c et readrom.h). Original 1074176 octets, CRC32 4C5F1A88, FNV-1a E164AE60. tools/ix35_video3.py remplace dans la copie le seul octet à 0x7D590 (RVA 0x7E190), 0x42 par 0x64. Ce contrôle admet Main et High au lieu de Baseline et Main sur les 256 valeurs émulées au niveau 3.0. Le contrôle amont à 0x41A98E50 journalise encore un avertissement. Aucun changement de syntaxe SPS ni de décodage matériel. Pas de modification du filtre installé. Le lecteur contrôle le chemin chargé et l’instruction 0x240B0064 avant création du filtre. Les contrôles MIPS simulés de tools/check_ix35_video.py --v3 ont réussi, DirectShow et matériel à vérifier sur place.

Prochaine session : analyser VidV3-NN-0.txt et les journaux 1 à 7. Vérifier V3 private path confirmed et V3 profile instruction avant de conclure. Comparer les appels décodeur et soumissions ITE à V2, en particulier 1/3 puis 3/6 et la reprise 7. Un échec de chargement ou du premier témoin invalide la comparaison. Un échec High ne prouve pas une limite matérielle. Aucun essai V3 réalisé sur véhicule avant remise de la clé.

### Résultats IX35Video V3 du 18 décembre 2026

Série 01, 8 rapports archivés dans build/HyundaiRaporty/VidV3-01-*.txt. Les 10 fichiers du kit correspondent aux originaux. Les 7 processus confirment le chargement de la copie privée et l’instruction 0x240B0064. Chaque essai envoie 120 unités sans erreur. Aucune modification du filtre installé.

| Essais | Affichage V2 puis V3 | Appels pilote V3 | Soumissions ITE V3 |
|---|---|---:|---:|
| 1, 2 et 7 Main | fluide puis fluide | 244 | 114 |
| 3 et 4 High sans 8×8 | noir puis fluide | 244 | 114 |
| 5 et 6 High avec 8×8 | noir puis noir | 10 | 0 |

Les compteurs sont par essai. Sur 5 et 6, quatre appels 0x0023200C apparaissent, aucun 0x00232010. Les deux tests ont le même résultat avec ou sans CABAC. Le passage du premier contrôle est confirmé. Les essais désignent le mode 8×8 comme prochain point à isoler, sans distinguer le drapeau PPS de l’utilisation effective des transformées ni le logiciel du matériel. Comparer à données d’image identiques deux flux High dont l’un autorise 8×8 sans jamais l’utiliser. Vérifier également les outils réellement utilisés par le flux CarPlay cible. Aucun test de projection réelle ni à 30 i/s.

### V4 — distinguer le signalement 8×8 de son utilisation

Kit IX35Diag/Video4, exécutable IX35Video4.exe, même IX35Dec3.dll privée que V3. Les traces « V3 private path confirmed » et « V3 profile instruction » concernent cette DLL. Rapports VidV4-NN-0.txt à VidV4-NN-7.txt. Compteurs BSA et MPE ajoutés pour le test entier, au-delà des 96 premières opérations détaillées. Aucune nouvelle modification du filtre.

| Test | Encodage |
|---|---|
| 1 et 7 | Main de référence V3 |
| 2 | High, images indépendantes I16, PPS sans extension |
| 3 | Même flux avec extension PPS et transform_8x8_mode_flag à 0 |
| 4 | Identique au 3 avec ce seul bit à 1, sans transformation 8×8 effective |
| 5 | High intra avec 8×8 effectif (20,1 % rapportés par x264) |
| 6 | Reprise du test 6 V3, High avec images prédictives et 8×8 |

800 × 480, 15 i/s, 120 images, niveau 3.0, CABAC. Les essais 2–4 ont la même empreinte SHA-256 des images décodées par FFmpeg. Pour 3/4, un bit diffère dans chacune des 120 unités. Si 2 échoue, les contrôles suivants ne permettent pas d’isoler le drapeau (toutes les images sont IDR, débit voisin de 1,57 Mbit/s). Si 2 passe et 3 échoue, examiner l’extension PPS. Si 3 passe et 4 échoue, la simple autorisation suffit sur ces mires. Si 4 passe mais 5 et 6 échouent, examiner l’emploi réel du 8×8 et les autres différences d’encodage avant toute conclusion sur le matériel.

Analyse du module ActiveSync, base 0x41A20000. Les instructions 0x41A9B358–374 lisent deux bits et les stockent à +0x38DB et +0x38DC. Le calcul du nombre de matrices (6 + 2 fois le premier bit) concorde avec le drapeau PPS 8×8. Le premier bit est recopié à +0x496 puis +0x21 (0x41A9983C et 0x41A90F64). Le libellé Bad8x8 de la table d’erreurs ne démontre aucun déclenchement. 0x23200C et 0x232010 correspondent respectivement aux soumissions MAE BSA et MPE. En V3, essais 5/6, quatre BSA et zéro MPE, sans preuve de la cause matérielle.

Reproduction avec le kit V3 conservé dans build/IX35Video3 et les dépendances des versions précédentes.

    python tools/ix35_video4.py
    python radio/player/build_exe.py radio/player/src/IX35Video4.c build/IX35Video4.exe
    python tools/check_ix35_video.py --v4

Copier le nouvel exécutable avec les fichiers produits dans build/IX35Video4. Le test émulé ne simule pas les moteurs vidéo du poste.

### Résultats IX35Video V4 du 18 décembre 2026

Série 01 complète, huit rapports archivés sous build/HyundaiRaporty/VidV4-01-*.txt. Dix fichiers du kit vérifiés. Chaque test charge le filtre privé V3 attendu et envoie 120 unités sans échec déclaré. Compteurs de soumission par essai, distincts des images effectivement affichées.

| Essais | BSA | MPE | ITE | Observation |
|---|---:|---:|---:|---|
| 1 et 7 Main | 119 | 119 | 114 | Fluide |
| 2, 3 et 4 High I16 | 119 | 119 | 118 | Fluide |
| 5 High intra avec 8×8 | 119 | 0 | 0 | Aucune image |
| 6 High prédictif avec 8×8 | 4 | 0 | 0 | Aucune image |

Les fichiers 3 et 4 diffèrent uniquement par un bit du PPS dans chacune des 120 unités. Autoriser les transformées 8×8 sans les utiliser fonctionne. Les deux flux qui les emploient échouent avant toute soumission MPE observée. Le test 5 contient 120 images IDR, le 6 seulement quatre. Les nombres de soumissions BSA sont compatibles avec une reprise à chaque IDR, sans le prouver. L’échec ne permet pas de départager logiciel et matériel. Examiner le traitement du retour BSA avant MPE et comparer des encodages à paramètres identiques sauf 8×8. Éviter de masquer ce bit sur un flux qui utilise effectivement la syntaxe correspondante.

### Vidéo V5 — retour BSA et essais appariés

Dans les 326 appels BSA détaillés de V4, les 64 premiers octets restent identiques avant et après. Le filtre privé passe une structure de 144 octets à DeviceIoControl (RVA 0x4210, appel 0x6ad8, contexte + 0x38). Les chaînes de diagnostic et le code identifient BSA STATUS à +0x68 dans la requête, MAILBOX1 à 3 à +0x78/7c/80 et BITCOUNTER à +0x84. À 0x6b44–0x6b74, le filtre peut ajouter le bit 0x10 après le retour selon le compteur. À 0x6b9c la valeur 0x80 saute le chemin de comptage des erreurs. Le chemin détaillé conditionnel appelle 0x1248 avec 32 (MAEFailed) à 0x6cc4. La table à 0xbed04 contient aussi 14 (UnsupportedMedia) et 39 (Bad8x8). Aucun de ces codes n’est confirmé sur le véhicule. L’appel MPE à 0x67e8 est distinct et le lien causal reste à établir.

Vidéo V5 relève l’état brut avant et au retour, les trois boîtes et le compteur sur les 128 premières soumissions. Les codes internes aux RVA 0x103520/24 (premier si nul et dernier) sont échantillonnés avant chaque BSA et au nettoyage, donc un code temporaire peut échapper au relevé. La DLL privée reste celle de V3.

Tests 1 et 7 Main, 2 High I16 autorisant le 8×8 sans usage, 3/4 High tout IDR, 5/6 High GOP 30. Dans chaque paire, même source et réglages x264 medium sauf 8x8dct. SPS identiques, PPS différant du seul bit 8×8, tranches réencodées. Les images décodées des témoins sans 8×8 sont identiques avant et après harmonisation des en-têtes (SHA-256 YUV). x264 rapporte 20,1 % intra pour le 4 et 11,9 % intra, 18,2 % inter pour le 6. Comparer les tests 3 et 5 aux 4 et 6 avant d’attribuer l’échec au 8×8. Un échec du 3 orienterait aussi vers les modes intra 4×4 absents du 2.

Génération par tools/ix35_video5.py, compilation de IX35Video5.c par radio/player/build_exe.py et validation par tools/check_ix35_video.py --v5. Émulation MIPS avec retour BSA synthétique, scénarios du superviseur et fichiers complets et tronqués réussis. Les 10 fichiers sur la clé sont vérifiés par SHA-256. Résultats réels en attente.

#### Résultats sur le poste — V5 série 01

Les huit rapports complets ont été archivés dans build/HyundaiRaporty. Les sept essais ont envoyé 120 unités sans échec signalé par la source. Le superviseur enregistre cinq lectures fluides et deux écrans noirs.

| Essai | BSA | MPE | Soumissions ITE | État BSA brut | 16 bits bas de MAILBOX2 |
|---|---:|---:|---:|---|---:|
| 1 Main | 119 | 119 | 114 | 119 × 0x80 | 1 500 |
| 2 High I16, PPS autorisant le 8×8 | 119 | 119 | 118 | 119 × 0x80 | 1 500 |
| 3 High intra sans 8×8 | 119 | 119 | 118 | 119 × 0x80 | 1 500 |
| 4 High intra avec 8×8 | 119 | 0 | 0 | 101 × 0x80, 18 × 0xB0 | 364–928 |
| 5 High GOP 30 sans 8×8 | 119 | 119 | 114 | 119 × 0x80 | 1 500 |
| 6 High GOP 30 avec 8×8 | 4 | 0 | 0 | 2 × 0x80, 2 × 0xB0 | 717–1 224 |
| 7 Main | 119 | 119 | 114 | 119 × 0x80 | 1 500 |

Tous les appels DeviceIoControl réussissent au sens du BOOL. Les codes internes premier et dernier restent à zéro aux points de mesure. Le retour 0x80 apparaît aussi sur des essais en échec. La partie basse de MAILBOX2 distingue les 595 soumissions des essais réussis des 123 des essais noirs. Elle correspond à 1 500 dans tous les réussis, soit exactement 50 × 30 macroblocs pour une image de 800 × 480. Dans le code à 0x6b38–0x6b74, le filtre ajoute cette valeur à un cumul et compare conditionnellement le résultat au champ attendu. Un écart peut ajouter le bit 0x10 après la mesure. La signification matérielle exacte de MAILBOX2 et la condition de passage au MPE restent à confirmer.

Les deux paires appariées situent l'échec sur le chemin qui traite les flux utilisant les transformées 8×8. La lecture High sans 8×8 est observée avec CABAC, avec des images prédictives et avec des modes intra 4×4 dans les mires appropriées. Les résultats s'appliquent au filtre privé V3 et aux paramètres vidéo essayés. Ils ne départagent pas le filtre, le pilote et le matériel.

### Vidéo V6 — reprise après des images de la série 8×8

Le désassemblage du filtre privé relie le compteur V5 au contrôle du logiciel. À la RVA 0x6b44, il ajoute les 16 bits bas de MAILBOX2 au cumul. Si le bit 1 des indicateurs de contexte est actif, il compare le cumul au champ à +0x1c de la structure pointée par le contexte. Un écart ajoute 0x10 à l’état local, après le relevé du retour brut, puis un état différent de 0x80 emprunte le chemin d’erreur. Le filtre marque alors un indicateur sur l’objet pointé. La fonction de soumission MPE, distincte, a ses propres conditions de rejet. Le relevé V5 ne montre ni les conditions de la comparaison ni quel test de la chaîne aval écarte les images dans chaque cas.

Les témoins Main encadrent cinq séquences High tout IDR. Les cinq ont rigoureusement les mêmes SPS et PPS que le test 4 de la V5, avec l’option 8×8 activée. Le témoin I16 reprend les tranches du test 2 de la V5 avec les en-têtes harmonisés, y compris les décalages de quantification chroma. Les séquences mixtes réutilisent des unités entières, sans modifier les tranches. Toutes les images mixtes correspondent, empreintes FFmpeg à l’appui, aux images des deux témoins V6.

| 2 | Témoin I16 |
|---|---|
| 3 | Série V5 avec 8×8 sur toute la mire |
| 4 | Image 31 issue de cette série |
| 5 | Images 31 à 60 issues de cette série |
| 6 | Images 1 à 30 issues de cette série |

La V6 conserve les relevés V5 et ajoute, sur les 128 premiers appels de chaque type, l’ordre des appels BSA/MPE et le numéro de l’unité en cours d’envoi côté source. Cette unité donne un repère temporel, car une file d’attente peut décaler le traitement. Examiner si le compteur remonte à 1 500 puis si les appels MPE reprennent après la transition.

Génération par tools/ix35_video6.py. Tests des sept fichiers FFmpeg et du superviseur en émulation MIPS réussis, avec retours BSA et MPE simulés. Les dix fichiers du kit USB sont vérifiés par SHA-256. La DLL privée est identique à celle de la V5.

#### Résultats sur le poste — V6 série 01

Les huit rapports bruts sont archivés dans build/HyundaiRaporty. Le superviseur affiche sept réussites à cause d'une réponse saisie par erreur au test 3. Correction du propriétaire pour ce test, lecture fluide non et image visible non. Bilan corrigé de six réponses favorables sur sept, avec des images écartées dans les essais mixtes. Les sept essais ont envoyé 120 unités et chacun comporte 119 appels BSA.

| Essai | Appels BSA sous 1 500, numérotés à partir de 1 | MAILBOX2 bas sur ces appels | MPE | ITE |
|---|---|---:|---:|---:|
| 1 Main | Aucun | | 119 | 114 |
| 2 High I16 | Aucun | | 119 | 118 |
| 3 Série 8×8 intégrale | 1–119 | 364–928 | 0 | 0 |
| 4 Une image de la série 8×8 | 31 | 608 | 118 | 117 |
| 5 Série 8×8 au milieu | 31–60 | 405–828 | 89 | 88 |
| 6 Série 8×8 au départ | 1–30 | 364–795 | 89 | 88 |
| 7 Main | Aucun | | 119 | 114 |

Sur les 833 appels BSA, chacun des 653 appels à 1 500 est immédiatement suivi d'une soumission MPE dans la séquence des appels du décodeur. Les 180 appels sous 1 500 n'en ont aucune immédiatement après. Le MPE reprend au premier retour BSA à 1 500 après chaque plage. Les rapports n'impriment pas le repère source côté BSA malgré son échantillonnage. L'alignement utilise l'ordre des appels BSA/MPE et le repère source MPE, qui a un décalage d'une unité par rapport au rang BSA dans cette série. Tous les codes internes échantillonnés sont à zéro et aucun BOOL n'indique d'échec. Les résultats caractérisent des pertes locales avec reprise sur les IDR saines et des en-têtes constants. La cause du comptage incomplet et le comportement de la reprise avec des images prédictives restent à établir.

### Vidéo V7 — reprise sur les images prédictives

Les essais 2 à 6 reprennent les deux flux High de la V5 au même SPS, avec 120 images, 4 IDR aux positions 1, 31, 61 et 91, aucune image B et une seule référence. L'essai 2 reprend les tranches sans 8×8. L'essai 3 reprend les tranches de la série 8×8. L'essai 4 prend la tranche P 11 seule de cette série, le 5 les P 11 à 16, et le 6 l'IDR 1 seule. Chaque unité porte le PPS adapté à sa tranche. Les tranches P des deux encodages ont été produites avec des références reconstruites qui peuvent différer. Le montage peut donc produire un écart visuel jusqu'à l'IDR suivante, y compris si le décodage reprend sur une image P. Le test vise la reprise des soumissions et l'apparition d'une image. Les PPS changent eux aussi dans les essais mixtes, ce qui doit rester pris en compte dans l'interprétation.

Le rapport imprime le numéro d'unité envoyé par la source aussi bien pour le BSA que pour le MPE. Cet index peut être en avance sur l'image traitée. Examiner si le compteur BSA revient à 1 500 et si une soumission MPE suit avant l'IDR 31 aux essais 4 à 6. Comparer aux témoins Main 1 et 7 et au témoin High 2.

Génération par tools/ix35_video7.py. FFmpeg confirme la cadence IDR/P, les PPS par paquet et le décodage des 120 images. Dans les flux mixtes, les empreintes des images retrouvent exactement celles du témoin à l'IDR suivante. Les tests V7 et V6 passent en émulation. Les dix fichiers du kit USB sont vérifiés par SHA-256 et la DLL privée correspond à celle de la V6.

#### Résultats sur le poste — V7 série 01

Les huit rapports complets ont été archivés dans build/HyundaiRaporty. Chaque essai a envoyé 120 unités. Les essais 1, 2 et 7 sont fluides et totalisent chacun 119 BSA, 119 MPE et 114 ITE. Le test 3 reste noir. Ses quatre sorties BSA correspondent aux repères source des quatre IDR (2, 32, 62 et 92), sans MPE ni ITE.

| Essai | Observation du propriétaire | BSA / MPE / ITE | Premier compteur BSA incomplet | Repère source de reprise BSA/MPE |
|---|---|---|---|---|
| 4 | Saut d'environ 10 à 30 | 100 / 99 / 94 | 427 au repère 12 | 32 |
| 5 | Saut d'environ 10 à 30 | 100 / 99 / 94 | 427 au repère 12 | 32 |
| 6 | Première image remarquée vers 40 | 90 / 89 / 84 | 717 au repère 2 | 32 |

Le repère source correspond à l'unité en cours d'envoi, avec un décalage d'une unité par rapport à l'image attendue aux transitions. Le repère 32 correspond à la reprise côté décodeur sur l'IDR 31. Le numéro 40 provient de l'observation à l'écran. Les traces ITE n'identifient pas individuellement les images affichées et ne permettent pas de mesurer cet écart.

Dans les essais 4 et 5, aucun BSA aux repères 13 à 31, y compris au retour des P sans 8×8. La première P perturbée suffit à interrompre le GOP observé. Dans l'essai 6, aucun BSA aux repères 3 à 31 après l'échec de l'IDR initiale. La reprise sur l'IDR 31 rend à nouveau les P suivantes lisibles. Dans les trois essais, l'appel qui retourne un compteur incomplet renvoie quand même le statut brut 0x80. Aucun BOOL ne signale d'échec et les codes internes échantillonnés restent à zéro. Résultats propres à ces GOP de 30, avec une seule référence. Les essais mixtes changent de PPS et ne localisent pas la règle de rejet ni le défaut exact dans le traitement du 8×8.

### Vidéo V8 — localisation par tranches

Dans l'essai 4 de la V7, la P 11 incomplète renvoie MAILBOX1 = 2 398 et BITCOUNTER = 3 976 avec 427 dans les 16 bits bas de MAILBOX2. L'IDR initiale incomplète de l'essai 6 renvoie 65 208 et 82 888 avec 717. Dans le témoin High sans 8×8, BITCOUNTER moins MAILBOX1 est compris entre 0 et 23. Deux des quatre retours incomplets de l'essai 3 ont MAILBOX1 égal à BITCOUNTER. L'écart entre ces deux champs est un indice dans certains cas. Leur signification matérielle exacte reste à déterminer.

La V8 compare six flux High tout IDR en trois paires, sans puis avec 8×8. Les tranches commencent à [0] pour les tests 2/3, [0, 750] pour les tests 4/5 et [0, 400, 750, 1150] pour les tests 6/7. Les deux flux de chaque paire partagent le SPS et les mêmes champs PPS hormis le drapeau 8×8. La source et les réglages x264 sont communs au sein de chaque paire, avec des tranches réencodées. La répartition des modes évolue aussi quand on modifie le découpage. x264 indique 20,1 %, 21,0 % et 24,7 % de transformées intra 8×8 dans les tests 3, 5 et 7. Le test 1 reste le témoin Main.

Le rapport imprime des lignes BSA et MPE compactes et peut garder 512 mesures de chaque type par essai. Les valeurs sont décimales, avec les deux moitiés de MAILBOX2 conservées dans le mot brut. Comparer les témoins multi-tranches aux retours incomplets avant de décider si MAILBOX2 indique une position absolue, une progression locale ou une autre valeur. Le repère d'envoi source peut devancer l'image effectivement traitée. L'essai mesure si le découpage déplace le point de perte et si des tranches suivantes passent.

FFmpeg vérifie les limites des tranches des 120 images, le SPS, le PPS et le décodage. Tests du superviseur en émulation et du 480e relevé BSA réussis. Les dix fichiers du kit USB sont vérifiés par SHA-256 et la DLL privée correspond à celle de la V7.

#### Résultats sur le poste — V8 série 01

Les huit rapports complets ont été archivés dans build/HyundaiRaporty. Chaque essai a envoyé ses 120 unités. Les essais 1, 2, 4 et 6 sont fluides. Les essais 3, 5 et 7 restent noirs, avec zéro MPE et zéro ITE. Les trois témoins High totalisent chacun 119 MPE et 118 ITE. Aucune erreur BOOL et aucun code interne non nul n'ont été observés.

Les témoins permettent d'interpréter MAILBOX2 sur ces flux. Le mot bas donne la progression locale en macroblocs. Le mot haut correspond à l'indice du dernier macrobloc dans l'image, compté depuis zéro. Pour deux tranches, les couples (bas, haut) sont (750, 749) et (750, 1499). Pour quatre, ils sont (400, 399), (350, 749), (400, 1149) et (350, 1499). Le début de tranche se retrouve par haut − bas + 1. Cette formule retrouve exclusivement les premiers indices vérifiés dans les tranches par FFmpeg, y compris sur les appels incomplets. Le repère source peut regrouper la fin d'une image et le début de la suivante. Ne pas l'utiliser seul pour sommer les progressions d'une image ni assimiler la soumission MPE adjacente à la dernière tranche.

| Essai High 8×8 | Début de tranche | Appels BSA | Traités (sur attendus) | Tranches complètes |
|---|---:|---:|---|---:|
| 3, une tranche | 0 | 119 | 364 à 928 sur 1 500 | 0 |
| 5, deux tranches | 0 | 120 | 364 à 635 sur 750 | 0 |
| 5, deux tranches | 750 | 58 | 43 à 254 sur 750 | 0 |
| 7, quatre tranches | 0 | 120 | 364 à 400 sur 400 | 113 |
| 7, quatre tranches | 400 | 114 | 14 à 49 sur 350 | 0 |
| 7, quatre tranches | 750 | 11 | 60 à 144 sur 400 | 0 |
| 7, quatre tranches | 1150 | 8 | 105 à 186 sur 350 | 0 |

Dans le test 7, le dernier macrobloc signalé pour la deuxième tranche va de 413 à 448. La première tranche se termine souvent et certaines tranches plus loin dans l'image sont soumises même si une autre reste incomplète. Aucun flux 8×8 n'atteint le MPE dans cette série. Tous les retours 0xB0 ont MAILBOX1 égal à BITCOUNTER, mais des retours 0x80 existent avec ce même cas ou avec une tranche incomplète. Ni l'état brut ni l'égalité des compteurs ne suffisent à classer un retour. Le découpage localise la progression mais modifie aussi les décisions d'encodage. La correspondance avec le premier macrobloc réellement encodé en 8×8 et l'origine du défaut restent à déterminer.

### Vidéo V9 — mesure du premier macrobloc 8×8

Les tests 2 à 7 répètent chacun la même image 120 fois. Les paires 2/3 et 4/5 déplacent une bande texturée dans une image à une tranche. La paire 6/7 reprend la bande basse avec quatre tranches. Chaque paire conserve les mêmes en-têtes sauf le bit d'autorisation 8×8 du PPS. Le test 1 reste le témoin Main animé. La question visuelle distingue une mire fixe entière, partielle ou invisible.

Une compilation locale de FFmpeg 7.1.1 ajoute le marqueur 8 au troisième caractère de la grille de débogage mb_type lorsque le bit MB_TYPE_8x8DCT est présent. C'est l'état du décodeur logiciel après lecture de la syntaxe, et pas une localisation déduite du placement de la texture ni du drapeau du PPS. Pour reconstruire le décodeur minimal WSL, activer ffmpeg, les bibliothèques avformat, avcodec, avfilter et swscale, les protocoles file et pipe, le démultiplexeur, parseur et décodeur h264, wrapped_avframe, le multiplexeur null et les filtres null et format. Dans mpegutils.c, inclure h264_parse.h puis substituer le marqueur au caractère d'entrelacement quand le bit est présent. Dans h264dec.c, rendre l'appel de ff_print_debug_info2 disponible sans le composant MPEGVIDEO. Ajouter mpegutils.o et aom_film_grain.o aux objets du décodeur H.264 pour cette compilation minimale. Passer le chemin WSL de l'exécutable à tools/ix35_video9.py.

PREMIERS-8X8.csv consigne les indices mesurés. Le premier 8×8 est stable sur les 120 images aux indices 900 pour le test 3, 1 400 pour le test 5 et 1 151 pour le test 7. Dans le test 7, les trois premières tranches ont zéro macrobloc 8×8 et la dernière commence à 1 150. Les indices commencent à zéro. Comparer le dernier macrobloc signalé par le mot haut de MAILBOX2 à l'indice du premier macrobloc 8×8 et à son prédécesseur immédiat. Un retour antérieur à ces deux positions ou une poursuite au-delà permettent de mettre à l'épreuve l'hypothèse d'un arrêt sur le premier 8×8. La référence logicielle ne mesure pas les étapes internes de l'accélérateur.

Le décodage, le nombre de tranches, les en-têtes et les premiers indices sont vérifiés sur les mires. Les tests du superviseur en émulation passent et les onze fichiers de la clé ont été vérifiés par SHA-256. La DLL privée correspond à celle de la V8.

#### Résultats sur le poste — V9 série 01

Les huit rapports complets ont été archivés dans build/HyundaiRaporty. Les mires 2, 4 et 6 sans 8×8 ont été vues en entier. La référence Main du test 1 est fluide. Les mires 3, 5 et 7 avec 8×8 restent noires et ne déclenchent aucun MPE ni ITE. Les sept essais ont envoyé 120 unités. Les fichiers vidéo de la clé correspondent aux originaux du PC.

| Essai | Premier macrobloc 8×8 selon FFmpeg | Dernier index signalé par le BSA | Écart |
|---|---:|---|---|
| 3 | 900 | 910 une fois, 943 sur 118 retours | +10, +43 |
| 5 | 1 400 | 1 401 une fois, 1 408 sur 118 retours | +1, +8 |
| 7, dernière tranche | 1 151 | 1 155 une fois, 1 173 sur 118 retours | +4, +22 |

Le BSA signale systématiquement une position au-delà du premier macrobloc 8×8. La retombée incomplète suit la zone où apparaît le 8×8 quand elle est déplacée. L'hypothèse d'un arrêt exactement sur son premier macrobloc n'est pas compatible avec le compteur observé. Ce dernier renseigne la progression déclarée et ne garantit ni un décodage correct ni l'acceptation de ces macroblocs. Il reste à départager un arrêt retardé, une erreur de lecture dans la zone ou une autre cause liée à la syntaxe produite.

Dans le test 7, les trois tranches sans 8×8 atteignent chacune leur indice de fin sur les 120 appels de chaque tranche. Seule la quatrième reste incomplète, sur les 119 appels observés. Les trois tests noirs totalisent 356 retours 0xB0 dans les tranches incomplètes et un retour 0x80, celui qui signale 1 155. Les codes internes relevés restent nuls et aucun BOOL n'indique d'échec. Les flux sont réencodés, donc le placement des 8×8 ne constitue pas le seul changement dans les tranches entre les mires.

### Vidéo V10 — comparaison CABAC et CAVLC

Les premiers essais V3 obtenaient déjà un écran noir en CABAC et en CAVLC avec du 8×8. La comparaison mélangeait des flux prédictifs et ne relevait ni la progression détaillée du BSA ni la position des macroblocs. La V10 utilise la même image fixe en tout IDR. Les clips 2 et 3 reprennent à l'identique les clips CABAC à quatre tranches de la V9. Les clips 4/5 et 6/7 sont les deux paires CAVLC à quatre tranches et à une tranche. Chaque paire a un témoin sans 8×8, le même SPS et un PPS différant seulement par le bit d'autorisation 8×8. FFmpeg valide les 120 images, la syntaxe des en-têtes et le découpage. Le test 1 reste le témoin Main animé.

PREMIERS-8X8.csv est produit par le décodeur de référence instrumenté de la V9. Dans le test 3, la dernière tranche a 133 à 145 macroblocs 8×8 par image et commence à en utiliser à l'indice 1 151. Dans le test 5, le troisième segment contient deux macroblocs en 8×8, dont le premier à 1 056. Le quatrième en contient un à 1 156. Dans le test 7, la tranche unique en contient deux, avec un premier à 1 056. Ces positions sont stables sur les 120 images. Le changement de codage entropique modifie aussi les décisions d'encodage. La comparaison portera sur la présence d'un arrêt en CAVLC, son repère et les transitions vers MPE, sans exiger une position d'arrêt identique à CABAC.

La V10 conserve les traces BSA/MPE par tranche et ajoute les 36 mots de la requête BSA (144 octets), avant et après DeviceIoControl, pour les 16 premiers appels. Les lignes décimales sont indexées par le numéro global d'appel. Le retour brut 0xB0 dans V9 apparaît déjà après DeviceIoControl et avant l'ajout conditionnel du bit 0x10 dans le filtre. Les captures V10 permettent de comparer les différences entre les requêtes des deux voies. Les tests V10 et V9 passent en émulation et la capture des mots avant et après retour simulé est vérifiée. Les onze fichiers du kit USB sont vérifiés par SHA-256. La DLL privée est identique à celle de V9.

#### Résultats sur le poste — V10 série 01

Les huit rapports complets ont été archivés dans build/HyundaiRaporty et les fichiers du kit correspondent aux originaux du PC. Les tests 1, 2, 4 et 6 sont visibles en entier. Chaque témoin High sans 8×8 atteint 119 soumissions MPE et 118 ITE. Les trois tests qui utilisent le 8×8 restent noirs sans MPE ni ITE. Les 120 unités ont été envoyées dans chaque essai, sans erreur BOOL ni code interne non nul.

| Essai avec 8×8 | Tranche qui s'interrompt | Premier 8×8 | Dernier index signalé | État BSA brut |
|---|---|---:|---|---|
| 3 CABAC, quatre tranches | 1 150–1 499 | 1 151 | 1 155 une fois, 1 173 sur 118 retours | 0x80 une fois, puis 0xB0 |
| 5 CAVLC, quatre tranches | 750–1 149 | 1 056 | 1 095 une fois, 1 083 sur 119 retours | 0x02 une fois, puis 0x91 |
| 7 CAVLC, une tranche | 0–1 499 | 1 056 | 1 095 une fois, 1 083 sur 118 retours | 0x02 une fois, puis 0x91 |

L'essai CABAC reproduit la V9. Dans l'essai 5, les deux premières tranches ont été traitées entièrement. La quatrième n'a jamais été soumise au BSA. L'arrêt habituel se situe 27 positions après le premier 8×8 et au même indice absolu dans les deux flux CAVLC malgré le découpage différent. Le premier retour incomplet CAVLC a MAILBOX1 à 0xDEADBEEF dans les deux essais. Cet emplacement reste à la valeur sentinelle et ne permet pas de calculer l'écart de compteurs pour ces deux appels.

Les 112 captures BSA de 144 octets présentent toutes exactement les mêmes huit mots modifiés par l'appel, de +0x68 à +0x84. Avant l'appel, les 16 structures sont byte à byte identiques dans les paires 2/3 (CABAC) et 6/7 (CAVLC). Les trois premières le sont également dans la paire 4/5, puis les séquences divergent après l'absence de la quatrième tranche. L'égalité porte sur la structure et non sur les données qu'elle référence. Les différences des premiers descripteurs CABAC/CAVLC sont aux offsets +0x24, +0x28 et +0x30. Leur rôle exact n'est pas établi.

Le blocage est reproduit avec les deux codages entropiques et avec seulement deux macroblocs 8×8 par image au test 7. Le résultat désigne le traitement déclenché par le 8×8 ou les données associées en aval du descripteur observé. Il reste à examiner les tables et les flux pointés par la commande avant d'attribuer le défaut au filtre, au pilote ou au matériel.

### Vidéo V11 — données référencées par les requêtes BSA

Le module mae_bsa.dll a été extrait du NK_ActiveSync présent dans le dossier Dump. Dans le module extrait, BSA_IOControl à la RVA 0x1320 vérifie le mot 0x03210090 et la commande 0x23200C, puis transmet la requête à la routine 0x1000. Cette routine charge les champs +0x24/+0x28 puis +0x2c/+0x30 dans les mêmes registres de données, avec une sélection différente. Les messages des deux chemins nomment respectivement IRAM et DRAM. Les autres valeurs de la requête, notamment +0x40, +0x48, +0x54 et +0x58, sont programmées dans des registres distincts avant de lancer le traitement. Les noms et formats précis de ces données restent à établir.

Dans le filtre privé, la routine MEM1: reçoit la correspondance dans les mots 1 à 3 d'une requête de 32 octets de code 0x220404. La V11 a interprété ces mots dans l'ordre adresse physique, adresse virtuelle et taille. L'analyse hors véhicule ci-dessous établit l'ordre inverse pour les deux adresses. La V11 ne retient que le résultat réussi provenant du site d'appel de la première allocation MAE (adresse de retour RVA 0x3bc0). Elle invalide cette correspondance au début de la libération 0x220408 sur le même handle. Pour les 16 premières soumissions BSA, elle tente une lecture avant l'appel via la correspondance validée. Les adresses hors allocation, les plages trop longues ou non entièrement lisibles d'après VirtualQuery sont écartées. Aucune adresse physique n'est déréférencée directement.

Chaque ligne BSA window contient l'appel, l'offset du champ, son adresse de bus, le nombre d'octets lus, leur empreinte FNV-1a 32 bits et jusqu'aux 128 premiers octets. Pour +0x24 et +0x2c, la longueur vient du mot associé, avec un plafond de 16 Kio. Pour les quatre autres champs, le relevé couvre 128 octets. Les empreintes de ces quatre fenêtres ne représentent donc pas la totalité de chaque tampon. Les commandes et compteurs V10 restent enregistrés. La série rejoue les sept fichiers V10 identiques, ce qui permet de séparer les observations de la V11 des différences d'encodage.

Le test MIPS simulé valide l'allocation MEM1:, la traduction, le hachage du contenu et le rejet d'une adresse sous la base ou au bord de l'allocation. Le superviseur et les clips passent en émulation. Les onze fichiers de la clé sont vérifiés par SHA-256. La réussite de la lecture de ces fenêtres sur le véhicule reste à vérifier.

#### Résultats sur le poste — V11 série 01

Les huit rapports complets ont été archivés dans build/HyundaiRaporty et les fichiers du kit de la clé correspondent aux originaux du PC. Les essais 1, 2, 4 et 6 sont visibles en entier. Les essais 3, 5 et 7 restent noirs, sans soumission MPE. Comme en V10, le dernier index habituel est 1 173 en CABAC et 1 083 en CAVLC. La série n'a pas changé le comportement du décodage.

Dans les sept processus, MEM1: retourne une allocation de 32 Mio. Le rapport V11 étiquette 0x010D0000 comme physique et 0x36000000 comme virtuelle, alors que le pilote renvoie les deux adresses dans l'ordre inverse. Les 672 plages BSA sont comprises dans [0x36000000, 0x38000000[. La V11 ne les accepte que dans la plage qu'elle croit physique, [0x010D0000, 0x030D0000[. Son filtre rejette donc systématiquement les fenêtres avant VirtualQuery, bien que l'API soit disponible. Les zéros du rapport marquent une absence de lecture et ne décrivent pas les données.

L'analyse initiale a conduit à accepter la plage 0x36000000 comme virtuelle dans la V12. Cette hypothèse est corrigée dans l'analyse hors véhicule ci-dessous. Aucune comparaison des empreintes IRAM, DRAM ou des autres données référencées n'a été possible avec ces rapports.

### Vidéo V12 — capture virtuelle, série courte

La V12 accepte directement les adresses comprises dans la plage virtuelle MAE renvoyée par MEM1:. Elle conserve en second recours la traduction des adresses comprises dans la plage physique associée. La totalité de la fenêtre doit rester dans la plage déclarée et dans une région lisible confirmée par VirtualQuery. Les lignes BSA window indiquent maintenant pourquoi chaque fenêtre est lue ou ignorée avec un code de résultat. La collecte reste limitée aux 16 premières commandes BSA de chaque essai.

Le kit réduit la durée sur véhicule à deux mires fixes, prises à l'identique dans la V11. Le test 1 est l'ancien test 6 (CAVLC sans 8×8) et le test 2 l'ancien test 7 (CAVLC avec deux macroblocs 8×8 par image, premier à 1 056). La charge vidéo est d'environ 16 secondes, auxquelles s'ajoutent le lancement, la fermeture et les réponses aux questions. La comparaison vise les empreintes des mêmes champs et la correspondance des extraits avec les tranches encodées.

L'émulation vérifie la lecture virtuelle directe, la traduction physique, le rejet hors plage, le rejet d'une fenêtre qui déborde et le rejet d'une page protégée. Elle vérifie aussi le déroulement témoin visible puis mire noire. La V11 passe toujours ses tests. Les cinq fichiers présents sur la clé sont vérifiés par SHA-256. Les deux clips et la DLL sont identiques aux références V11.

#### Résultats sur le poste — V12 série 01

Les trois rapports complets ont été archivés dans build/HyundaiRaporty. Les deux tests ont envoyé 120 unités et soumis 119 requêtes BSA chacun. Le témoin sans 8×8 s'affiche en entier avec 119 MPE et 118 ITE. La mire 8×8 est noire sans MPE ni ITE. Son BSA reproduit exactement la V11, avec 118 retours à l'index 1 083 et état 0x91, et un retour à 1 095 et état 0x02.

Les deux rapports montrent une allocation MEM1: de 32 Mio, avec les mêmes adresses que la V11 et les mêmes libellés inversés. Les 192 fenêtres ont franchi les contrôles d'adresse et de longueur puis reçu le code 4. Ce code regroupe un retour de VirtualQuery de taille différente de celle attendue, un état non commité, une protection rejetée ou une région qui ne couvre pas toute la fenêtre. La V12 ne journalise pas ces valeurs séparément. Zéro octet a été lu et aucune empreinte de tampon ne peut être comparée. La V12 dépasse donc le blocage de traduction V11, mais les captures restent en échec au contrôle suivant.

Analyse PC du mempool.dll extrait. BSA et MEM1: partagent une zone gérée par le pilote. Dans la branche de l'allocation 0x220404, la routine à la RVA 0x1528 appelle les exports coredll GetCallerVMProcessId puis VirtualAllocCopyEx. Elle place la base créée dans le champ virtuel renvoyé. Cela fournit une piste pour analyser la visibilité de cette projection depuis le processus. Le code 4 ne permet pas de décider quelle condition exacte échoue, ni d'établir que la zone est illisible. Toute nouvelle mesure doit d'abord distinguer le résultat brut de VirtualQuery, l'état, la protection et la taille de région. L'absence de capture concerne l'outil de diagnostic et ne remet pas en cause les résultats vidéo sans 8×8.

#### Projection MAE — analyse hors véhicule après la V12

Le contrat de l'IOCTL 0x220404 suit l'ordre virtuel, physique, taille dans les mots 1 à 3, immédiatement après un mot de gestion. Au site RVA 0x185c de mempool.dll, la branche d'allocation passe la sortie +4 pour la base virtuelle et la sortie +8 pour la base physique. La routine RVA 0x1528 résout GetCallerVMProcessId puis VirtualAllocCopyEx. Elle place la valeur renvoyée par VirtualAllocCopyEx au premier emplacement et la base physique issue du descripteur interne au deuxième (RVA 0x15d0–0x15e0). Les cibles des deux imports ont été vérifiées par les tables d'exports coredll de l'image. Le filtre privé donne une confirmation indépendante. Pour son message « MAE memory va %p pa %08X », il passe le mot +4 en premier, puis le mot +8 (RVA 0x3c24–0x3c58).

Avec les valeurs des rapports, la base virtuelle du processus est 0x010D0000 et la base physique du BSA 0x36000000. Par exemple 0x36003200 doit être vérifiée par VirtualQuery à 0x010D3200. Le rejeu des requêtes sur PC confirme que les 672 fenêtres V11 et les 192 fenêtres V12 tombent intégralement dans l'allocation avec cette traduction. Les adresses virtuelles effectivement couvertes vont de 0x010D0000 à 0x02ACE29F. La V11 a tenté la traduction inverse et a ignoré les plages. La V12 a interrogé les adresses physiques directement.

La routine noyau de requête de pages à 0x8dc1ea18 est identique dans les deux images locales. Elle attend 28 octets et emploie les offsets de la structure utilisés par la V12. En émulation MIPS de cette routine, une page valide non cachée en lecture-écriture renvoie 28 octets, MEM_COMMIT et une protection 0x204, que le filtre V12 accepte. Une page de garde synthétique renvoie 0x304 et le filtre la rejette. Ces tests vérifient l'ABI et le traitement des protections, avec des tables de pages simulées. Les rapports V12 n'identifient pas la valeur brute renvoyée par VirtualQuery sur le poste, donc la réussite d'une lecture corrigée reste à vérifier. Aucune modification du kit sur la clé ni essai véhicule pendant cette analyse.

### Vidéo V13 — ordre des adresses corrigé

La sonde lit maintenant la réponse MEM1: dans l'ordre adresse virtuelle du processus, adresse physique et taille. Si une requête désigne la plage physique, la base virtuelle et le décalage forment l'adresse à vérifier. La V13 peut également reconnaître une adresse déjà virtuelle dans la plage déclarée. La vérification de lisibilité et la limite de lecture restent actives. Les lignes BSA window indiquent aussi l'adresse virtuelle vérifiée, le nombre d'octets renvoyé par VirtualQuery, son code d'erreur en cas d'échec et la base, la taille, l'état et la protection de la région lorsqu'ils sont disponibles.

La V13 reprend les deux mires CAVLC de la V12, avec la même DLL. La première est le témoin sans 8×8. La seconde contient deux macroblocs 8×8 par image. L'émulation couvre le résultat MEM1: dans l'ordre réel, le passage de 0x36003200 à 0x010D3200, la lecture directe d'une adresse virtuelle et les refus hors plage, de page protégée et d'échec de VirtualQuery. Les suites V13 et V12 passent. Les cinq fichiers sur la clé sont vérifiés par SHA-256. La lecture sur le poste reste à confirmer.

#### Résultats sur le poste — V13 série 01

Les trois rapports complets ont été archivés dans build/HyundaiRaporty. Les deux fichiers vidéo et le kit correspondent aux originaux du PC. Les 192 fenêtres ont été lues. Dans les deux essais, VirtualQuery renvoie 28 octets, MEM_COMMIT et la protection 0x204. Toutes les adresses vérifient VA = 0x010D0000 + adresse BSA − 0x36000000. Le témoin sans 8×8 est intégralement visible et atteint 119 soumissions MPE. La mire 8×8 reste noire sans MPE. Le BSA indique 1 083 dans 118 retours et 1 095 une fois, comme en V12.

| Offset dans la requête BSA | Observation des 16 captures par essai |
|---|---|
| +0x24 (chargement IRAM) | Les 32 empreintes des 10 392 octets valent 0x7CC9E5A9. Le préfixe et l'empreinte complète correspondent au bloc CAVLC embarqué à la RVA 0xBA07C de DecodeFilter.dll. La routine de copie, RVA 0x70DCC–0x70DEC, copie 0xA26 mots. |
| +0x2C (chargement DRAM) | Les empreintes des 9 088 octets diffèrent dans les 16 comparaisons. Dans les 128 octets visibles, les seules différences se trouvent aux offsets 0x08 et 0x21. L'octet 0x21 vaut 0 dans le témoin et 1 avec 8×8. |
| +0x58 (liste d'entrée) | Le premier mot correspond à une adresse dans la zone MAE. Le second contient un marqueur haut et une longueur de tranche, cohérente avec les longueurs des NAL des mires après retrait de l'en-tête. Le préfixe varie à l'octet 0x04 entre les essais. L'adresse interne donnée par ce descripteur n'est pas le tampon capturé à +0x58. |
| +0x40, +0x48, +0x54 | Les préfixes ne correspondent pas aux débuts des tranches des deux mires. Les différences observées dépendent des tampons réutilisés et ne suffisent pas à localiser une corruption en amont. |

Le filtre lit transform_8x8_mode_flag dans l'extension du PPS à la RVA 0x7B364, place le bit dans l'état PPS à +0x38DB, le recopie dans l'état de décodage à +0x496 (RVA 0x7983C–0x79840), puis l'écrit à l'offset 0x21 de la zone DRAM (RVA 0x70F64–0x70F68). Son acheminement correct est ainsi confirmé par la trace de code et les octets capturés. Les deux essais chargent le même programme IRAM CAVLC et des paramètres distincts. Cela élimine une mauvaise transmission du bit à cette étape pour ces mires. La V13 observe un descripteur d'entrée, pas l'intégralité des données de tranche qu'il référence, et ne départage pas le programme embarqué, ses paramètres restants, le pilote et le matériel. Aucun nouvel essai véhicule n'est nécessaire pour établir ces constats.

#### Reconstruction hors véhicule du contenu référencé

Le producteur de la liste d'entrée du BSA est identifié à la RVA 0x71B4–0x720C. Il écrit un couple adresse physique et longueur pour chaque segment, puis pose le bit 31 de la longueur sur le dernier. Le champ +0x58 de la requête désigne cette liste. Le bloc de tranche est préparé par la routine CAVLC à la RVA 0x7080C, qui écrit dans le tampon de tranche et transmet sa longueur à la RVA 0x7458. Son appelant enlève aussi quatre octets et les éventuels zéros finaux pour calculer le paramètre de taille en bits à DRAM +0x08 (RVA 0x714CC–0x71500).

Le script tools/ix35_v13_reconstruct.py utilise les positions d'en-tête relevées par FFmpeg pour amorcer le lecteur de bits, puis exécute la routine MIPS originale en émulation. Avec une frontière Annex B simulée, les longueurs reconstruites concordent exactement avec les 32 longueurs des descripteurs sur le poste, y compris les 16 octets supplémentaires pour chaque tranche avec 8×8. Sans frontière simulée, 31 concordent et la première tranche témoin diffère d'un octet. Le premier octet divergent de la paire reconstruite est à l'index 625 ou 626 selon la parité de l'image. Le résultat confirme la structure du descripteur et la cohérence des longueurs. Les états du lecteur sont reconstruits et les données de second niveau n'ont pas été lues sur le véhicule. L'identité octet à octet entre reconstruction et mémoire du poste reste indéterminée.

Conséquence pour CarPlay. Le décodage vidéo local est indépendant de la bascule USB et de l'ouverture d'une session iAP2/NCM. Pour les LAN3100EHLM et LAN3104EHLM du schéma LG, CN801 passe par le port hôte ou les signaux iPod et CN802 porte les signaux du contrôleur périphérique séparément. La variante matérielle réelle reste à vérifier. Le succès du profil High sans 8×8 sur les mires à 15 i/s n'établit ni la prise en charge du flux réel ni les performances en projection. La voie avec récepteur et conversion externes reste à prototyper. Analyse PC seule, aucun changement sur la clé.

### Prototype vidéo CarPlay avec récepteur externe

Le prototype tools/carplay_prototype utilise node-carplay 4.1.0 comme adaptateur vidéo d'un récepteur de type Carlinkit AutoKit/CCPA. FFmpeg réencode en H.264 Main niveau 3.0, CABAC sans 8×8, à 800 × 480 et 15 images/s. Le flux peut être envoyé à un lecteur TCP ou enregistré dans un clip HAA pour le lecteur IX35CarPlayClip de Windows CE. L'exécutable utilise les filtres Hyundai147 pour le profil Main.

Sur PC, la mire V13 qui emploie le 8×8 a été réencodée et ses 120 images de sortie décodées. Le flux reçu en TCP local est identique octet à octet à celui produit en fichier. La lecture du conteneur HAA et le superviseur ont été testés en émulation. L'import du pilote USB a réussi. Le dongle et l'iPhone, le transport direct vers le poste et les fonctions audio et tactiles restent à valider ou à intégrer. La procédure est dans tools/carplay_prototype/README.fr.md.

#### Première capture CarPlay réelle sur PC

Le récepteur Carlinkit USB 1314:1521 fonctionne sur Windows avec WinUSB sur l'interface 0. Le pilote Node ouvre le récepteur, reçoit l'événement de connexion CarPlay puis la vidéo de l'iPhone. La commande de capture du prototype a produit 120 unités à 800 × 480 et 15 images/s. Le profil de sortie et le décodage complet ont été vérifiés avec FFmpeg. Les fichiers locaux se trouvent dans build/CarPlayCapture-01. Le HAA correspond exactement au H.264 validé. Ce résultat valide la chaîne vidéo iPhone, récepteur externe et transcodage PC. La lecture de cette capture sur l'ix35 et la diffusion directe jusqu'au poste restent à vérifier.

#### Lecture de la capture CarPlay sur le poste

Les deux rapports CarPV de la série 01 sont archivés dans build/HyundaiRaporty. Le fichier HAA de la clé correspond exactement à la capture PC. Le graphe vidéo s'ouvre et le lecteur envoie les 120 unités à 15 images/s sans échec déclaré. Les traces relèvent 116 soumissions d'adresse d'image acceptées et 114 soumissions ITE, avec progression régulière sur les huit secondes. Aucun échec BOOL du décodeur ni de l'ITE.

Le propriétaire signale avoir vu l'écran CarPlay et ne pas avoir distingué si l'image bougeait. Sur PC, FFmpeg décode 120 images, dont 118 distinctes par empreinte. Les changements marqués se concentrent entre les images 7 et 21, environ 0,4 à 1,3 seconde. Après ce passage, les différences d'une image à l'autre sont faibles. Le clip est une séquence filmée depuis le flux CarPlay et présente surtout un écran stable. L'essai valide la lecture locale sur le poste d'une véritable capture iPhone réencodée en Main sans 8×8. La liaison en direct, le son et les commandes restent à intégrer ou à vérifier.

### Prototype de réception CarPlay en direct sur le poste

Le chemin utilise le Carlinkit relié au PC, le transcodeur Main sans 8×8 et la redirection ADB Wi-Fi existante vers le port 5277 du Samsung. AA Relay achemine le flux par USB HLNK en mode 0. Le serveur reconnaît la signature IX35CP1 avant d'envoyer l'en-tête CPV1 et les unités vidéo. Le binaire IX35CarPlayLive réutilise l'activation USB gardée du diagnostic. Il vérifie la taille des unités, le profil Main niveau 3.0 et les en-têtes des IDR. Il alimente le lecteur IX35CarPlayView dans une mémoire partagée dédiée et renvoie ses compteurs au PC. Le son et le retour tactile restent hors de ce prototype.

Les deux exécutables sont compilés. Le test PC tools/carplay_prototype/check_live.py a transmis les 120 unités de la vraie capture par TCP au parseur du binaire MIPS émulé. Toutes les unités reçues étaient identiques et le compteur de refus était nul. Les rejets hors format, hors taille et à profil différent ont été testés ainsi que la reprise sur une IDR. La passerelle V4 compile toujours et les tests HLNK ont réussi lors du rejeu. Le premier lancement de ces tests a montré un échec intermittent dans le mode fichiers, mode distinct de la vidéo. Le pont ADB Wi-Fi et USB du Samsung, la lecture en direct et la latence restent à vérifier ensemble sur le véhicule.

Le kit vérifié est sur la clé sous IX35Diag/CarPlayLive. Les instructions et les deux modes vidéo réelle et relecture sont dans tools/carplay_prototype/README.fr.md.

### Détection du Carlinkit branché directement au poste

Le rapport complet `build/HyundaiRaporty/carlink-usb-408698af2d80.txt` compare le port vide, le Carlinkit seul et la clé USB témoin. Le port vide et le Carlinkit présentent les mêmes 39 nœuds. La phase Carlinkit dure environ 39 secondes et comporte 77 échantillons, sans notification d’arrivée. La clé témoin donne quatre notifications et un quarantième nœud marqué USB et STORAGE. Aucune interface réseau supplémentaire n’apparaît.

Le Carlinkit ne produit aucun périphérique visible par ce diagnostic Windows CE. Les observations ne couvrent pas les transactions USB internes, l’alimentation ni un éventuel rejet de l’interface par USBware. Répéter ce test avec la même méthode ne départagerait pas ces hypothèses. La piste pour une intégration sans PC ni Samsung est de déterminer comment observer l’énumération côté hôte USB, puis de vérifier les descripteurs du dongle avant de développer un client. La compatibilité du flux H.264 High niveau 3.1 avec le poste reste un problème séparé.

#### Analyse USBware sur PC

L’image principale `build/dump10/NK.bin` est identique à la copie `Dump/NK.bin` de la clé. Le module USBware analysé est celui de l’image principale, version 3.5.14.64. La copie reconstruite `build/dump9/stdusbware.dll.mem` a pour SHA-256 `ff4c10126d7115abfe7270353a88992e9171259be69ff16d960d9317ca9264f2`. Les chaînes et leurs emplacements sont repérés dans l’analyse REA `ev_c019b942335306adbd2f171ae108b54fa9535af94ecae58b0b917a85768a0be0`.

Le désassemblage confirme que le message « No driver was found for this device » est émis par un chemin distinct de « Device creation failed ». Dans la routine commençant à `0xC0960398`, le code lit VID, PID et version dans le descripteur déjà en mémoire, crée un nœud interne puis appelle la sélection du pilote. Le sélecteur parcourt des pilotes internes de même type, appelle les fonctions de correspondance et retient le meilleur résultat positif. Un retour non nul de la voie de rattachement rejoint la trace « No driver » à `0xC0960524`. Cette branche confirme la possibilité d’un périphérique traité par USBware sans pilote finalement rattaché. Elle ne prouve pas qu’elle a été prise pour le Carlinkit. Le texte couvre aussi un échec renvoyé pendant le rattachement et ne permet pas à lui seul d’identifier la raison exacte.

Une autre routine compare le budget du port à la demande du descripteur de configuration USB, exprimée en unités de 2 mA. Si la demande excède le budget, le code prend une branche d’échec distincte qui peut tracer le port, la configuration, les mA demandés et les mA disponibles. Les deux messages passent par le même formateur. Sa cible correspond à `NKDbgPrintfW`, vérifiée via l’import et l’export COREDLL de l’image. Ce chemin explique pourquoi un rapport fondé uniquement sur les notifications Windows CE ne contient pas ces messages. La disponibilité d’une sortie de débogage sur le poste réel reste à vérifier.

L’inventaire Windows du Carlinkit `1314:1521` conserve une interface constructeur `FF/F0/00` traitée par WinUSB et, pour une configuration déjà vue, une interface de stockage `08/06/50` distincte. Un éventuel nœud de stockage n’établirait pas l’accès à l’interface qui porte la vidéo et le tactile. Le dongle n’était pas visible en direct sur le PC pendant cette analyse, donc la demande d’alimentation du descripteur et le profil exact au moment de l’essai sur le poste restent inconnus.

Priorité pour un prochain essai matériel. Chercher une trace existante de débogage USBware ou observer les transactions USB entre le poste et le dongle. La lecture des descripteurs suivie d’une sélection de configuration établirait que la détection a progressé au-delà du branchement. Le message USBware de budget ou de rattachement préciserait ce qui s’est produit ensuite. Aucun changement sur la clé ni sur le véhicule pour cette analyse.

#### Diagnostic ciblé USBware

`IX35Diag/IX35USBwareTrace.exe` vérifie la copie installée du pilote Hyundai147 avant d’activer son observateur USBware. Le lanceur crée sa propre entrée de chargement dans le registre et réutilise le pilote installé. Il n’ouvre pas de canal de transfert USB, ne lance aucune négociation AOA et ne remplace aucun pilote. Redémarrer le poste après l’essai pour libérer l’observateur. Le format du rapport a été vérifié en émulation MIPS avec des réponses simulées pour le port vide, le Carlinkit, un doublon de notification, le stockage et une réponse d’interface invalide.

Le rapport `USBwareTrace-report-NN.txt` compare le port vide, le Carlinkit seul et la clé USB témoin. Il indique si le Carlinkit atteint la sélection de pilote côté USBware et relève son descripteur de périphérique et sa classe d’interface lorsqu’ils sont observés. Ce diagnostic ne récupère pas les messages textuels de `NKDbgPrintfW`, le descripteur de configuration complet ni le courant demandé. Une absence du Carlinkit, même avec la clé témoin observée, situe la limite avant ou en dehors de ce point de mesure.

Le rapport complet `build/HyundaiRaporty/usbware-trace-38549e88fb9d.txt` confirme que le Carlinkit atteint la sélection de pilote sur le poste. L’observateur voit le VID:PID `1314:1521`, la révision `0409` et l’interface 0 de classe constructeur `FF/F0/00`. Il relève deux instantanés Carlinkit, dont un au début de la transition vers la clé. Le témoin SanDisk `0781:5581` est vu en `08/06/50`. L’observateur a effectué 263 lectures sans erreur de l’interface de diagnostic et le rapport se termine par un arrêt retenu au statut 131.

Le compteur de rattachement nul concerne les clients du mod Android Auto. Il ne prouve pas l’absence de tout pilote pour ce périphérique. Le dernier descripteur de configuration complet du rapport appartient au témoin. Aucun transfert avec le Carlinkit n’a été tenté. Il reste à cibler l’interface constructeur pour obtenir ses deux endpoints bulk et à vérifier qu’un client compatible peut les ouvrir. Le flux vidéo brut demeure un chantier séparé.

#### Endpoints mesurés et préparation du client

Sur Windows, le Carlinkit `1314:1521` présente la configuration 1, l’interface 0, l’alternative 0 et la classe `FF/F0/00`. Il expose deux endpoints bulk de 512 octets par paquet. Le poste recevra sur `0x81` et enverra sur `0x01`. Le descripteur observé annonce un périphérique autoalimenté et une demande de courant nulle. Cela décrit les valeurs annoncées au PC. L’alimentation réelle sur le poste n’a pas été mesurée.

Le client de banc `node tools/carplay_prototype/carlink_usb.mjs --claim` a revendiqué puis libéré l’interface avec WinUSB. Les deux endpoints étaient exposés et aucun transfert bulk n’a été lancé par le test. Le module `radio/service/carlink_usb.h` sélectionne exclusivement cette interface et gère la fermeture des pipes, y compris si l’ouverture du second échoue. Le test natif `check_carlink_usb.c` couvre le profil attendu, la configuration tronquée, les descriptions d’endpoints invalides et le retour à l’état fermé.

L’adaptateur USBware du poste reste à intégrer et à tester. Le client natif existant du mod est limité à l’accessoire Android après sa négociation. La voie Carlinkit doit avoir son propre rattachement à l’interface constructeur et ses propres vérifications de présence et de fermeture, tout en réutilisant le contexte d’exécution prévu par USBware. À ce stade, le diagnostic et le pilote installés sont inchangés.

#### Raccordement USBware et test d’ouverture

La variante de compilation `IX35_CARLINK_PIPE_TEST` rattache exclusivement le Carlinkit `1314:1521`. Elle compare les endpoints du descripteur de configuration à ceux des objets USBware, puis vérifie de nouveau le périphérique et le rattachement dans la file de travail USBware prévue par le mod. Elle ouvre `0x81` et `0x01` et ferme immédiatement les deux canaux. Les commandes de négociation et de transfert du pilote Android Auto sont refusées dans cette variante. Le pilote expérimental est prévu dans un dossier distinct sur le poste, `\Storage Card\CarlinkUSB\IX35CarlinkHost.dll`. Le pilote Android Auto installé reste en place.

Le pilote normal, le pilote expérimental et le lanceur ont d’abord été compilés en objets MIPS avec Clang. Les validations de descripteurs et de fermeture partielle ont été exécutées sur PC. Le pilote expérimental a ensuite été lié avec l’outil Microsoft du paquet portable [Windows CE Better Tools](https://github.com/MelonameDaBlueKid/WindowsCE-BetterTools/tree/3e9c58f8e79fb12511a79c519f46cb52e3fd2e8e), extrait localement dans `build/WindowsCE-BetterTools`. Le script `radio/service/build_carlink_pipe_test.ps1` accepte désormais le linker partagé dans `bin/I386`. Il vérifie la présence des outils et génère un lanceur associé à la taille et au CRC de la DLL. L’en-tête PE, les dix exports, les imports COREDLL déjà présents dans le pilote stock et la table de relocalisation ont été vérifiés. Le chargement sur le poste et l’ouverture des endpoints n’ont pas encore été testés sur le véhicule.

Le kit compilé vérifié se lance depuis la racine de la clé avec `Lancer-Test-Carlinkit.exe`. Le lanceur contrôle les deux fichiers sous `IX35Diag`, copie la DLL dans `\Storage Card\CarlinkUSB`, copie le test dans `\Temp` et le démarre. Le test demande ensuite de retirer la clé. Le rapport `CarlinkPipes-report-NN.txt` est enregistré dans `IX35Diag` après retrait du dongle. La version source reste accessible dans `IX35Diag\CarlinkPipes-Preparation`.

Préférence pour les prochains essais du projet. Fournir un exécutable à lancer depuis la clé, avec la vérification des fichiers et la copie automatisées. Réutiliser `radio/launcher/test_installer.h` lorsque le test a besoin d’installer des fichiers ou de poursuivre depuis Temp après retrait de la clé. Le lanceur Carlinkit a été testé en émulation MIPS pour la première copie, la répétition, un kit incomplet et la récupération après échec d’un remplacement.

L’essai du 20 décembre 2026 valide l’ouverture des deux canaux bulk par USBware sur le poste, ainsi que l’exécution du lanceur depuis la clé. Le rapport `build/HyundaiRaporty/carlink-pipes-0e6b58a0a42b.txt` confirme le rattachement de l’interface 0 `FF/F0/00` du Carlinkit `1314:1521`, avec 512 octets par paquet sur `0x81` et `0x01`. Les deux appels d’ouverture retournent zéro. Le test signale la fermeture immédiate des deux canaux, puis un retrait du périphérique et un arrêt retenu au statut 131. Le rapport est complet et les 246 lectures du diagnostic n’ont rencontré aucune erreur.

Le prochain essai USB portera sur un court échange aller-retour entre le poste et le dongle. La bibliothèque utilisée sur PC fournit une requête d’ouverture et une réponse qui annonce les paramètres choisis par le dongle. Un essai ciblé peut vérifier le premier transfert dans chaque sens avant de passer à la vidéo ou de connecter l’iPhone. Le test d’ouverture actuel n’échange aucun message avec le dongle.

L’essai d’échange a transmis les 44 octets de la requête `Open` sur `0x01` et reçu 16 octets sur `0x81`. Les deux transferts se sont terminés avec un statut USB nul. L’en-tête reçu porte la signature AutoKit attendue, annonce 113 octets de données et indique le type `24` (`HiCarLink` dans node-carplay), avec un complément de type valide. Le test attendait le type `1` et s’est arrêté avant de lire les données du premier message. `Exchange passed=0` indique que la réponse `Open` n’a pas été validée. La liaison USB a déjà transféré des données dans les deux sens. La prochaine évolution devra consommer les messages de démarrage avant de chercher la réponse `Open`, avec des limites de taille et de durée. Rapport complet dans `build/HyundaiRaporty/carlink-exchange-c51589254fe2.txt`.

Le déclenchement automatique a ensuite été validé dans `build/HyundaiRaporty/carlink-exchange-7023905d8d00.txt`. La réponse `Open` arrive en onzième position après dix messages de démarrage. Les 44 octets sortants et les 28 octets de la réponse finale ont été transférés sans erreur USB. La réponse annonce 800 × 480 à 30 images/s et une taille maximale de paquet applicatif de 49 152 octets. L’iPhone et le flux vidéo restent à tester sur la liaison directe.

L’essai vidéo direct est documenté dans `build/HyundaiRaporty/carlink-video-f83363d069e3.txt`. Après la réponse `Open`, le poste a reçu la connexion de type CarPlay et trois messages vidéo complets en 800 × 480. Les préfixes H.264 montrent les paramètres SPS et PPS et une image IDR dans le premier message, puis des unités vidéo non IDR dans les deux suivants. Le rapport est complet sans erreur de lecture du diagnostic. Cet essai ne mesure ni le profil de chaque trame ni la cadence réelle et ne soumet pas la vidéo au décodeur du poste.

L’essai d’affichage de la série 01 a reçu et soumis huit unités au filtre privé V3. Le journal confirme le chargement de ce filtre, le raccordement DirectShow et huit unités livrées sans erreur de soumission. Aucune soumission ITE n’est relevée et le propriétaire observe un écran noir. FFmpeg décode les huit images archivées sans erreur sur PC. Le flux est High 3.1 avec CABAC et un PPS autorisant les transformées 8×8. Ce PPS seul ne prouve pas l’utilisation de transformées 8×8 dans les images. La réception s’arrête ensuite sur un en-tête vidéo valide annonçant 50 820 octets, au-dessus de la limite de 49 152 octets du test. Le rapport, le journal et l’extrait d’origine sont dans `build/HyundaiRaporty/CarlinkDisplay-01`.

#### Décodage logiciel de la capture directe

L’extrait `build/HyundaiRaporty/CarlinkDisplay-02/CarlinkDisplay-report-02.h264` contient 24 images H.264 High 3.1. Une compilation de FFmpeg 7.1.1 qui compte `MB_TYPE_8x8DCT` à la sortie du décodeur retrouve des transformées 8×8 dans 23 images sur 24. La première image en utilise une dès le premier macrobloc et le maximum observé est de 403 macroblocs sur une image. Le constat se fonde sur la syntaxe décodée, au-delà du bit d’autorisation dans le PPS. Supprimer ce bit ou changer l’étiquette de profil invaliderait l’interprétation du flux.

OpenH264 2.6.0 (`652bdb7719f30b52b08e506645a7322ff1b2cc6f`), construit sans assembleur, a décodé les 24 images en YUV 4:2:0 à 800 × 480 sur PC. La même version compilée en ELF MIPS32 et exécutée avec QEMU utilisateur a produit 13 824 000 octets, identiques octet pour octet à la sortie PC. Empreinte SHA-256 `a325e7497d55e9daedaee81203900bd347083b64e4aaa0c5e116f6a329df50db`. Le résultat prouve le décodage logiciel de cette capture sous MIPS émulé. Le binaire dépend de l’ABI Linux et son temps d’exécution ne mesure pas celui du poste.

La compilation MIPS32 sans instruction flottante (`-mcpu=mips32+soft_float`, Zig 0.13.0) a également décodé les 24 images sous QEMU 7.2.0 avec le profil CPU 4Kc. La sortie est identique à la référence PC. La variante hard-float utilisée pour le premier essai ne fonctionne pas sur ce profil CPU. Les compilations et les outils sont isolés dans `~/ix35-codec-check` sous WSL. Le build FFmpeg instrumenté émet 24 lignes à la fin de la lecture après des lignes supplémentaires pendant le sondage du flux. Le script local `build/CarlinkCodec/instrument.py` reproduit le comptage.

La suite vise un lecteur WinCE utilisant le décodeur logiciel et un rendu direct de ses images YUV ou après conversion en RGB565. Le premier essai du port doit décoder cette capture depuis le stockage et mesurer le temps de décodage, le temps de rendu et le nombre d’images produites. Intégrer ensuite l’entrée Carlinkit si le budget de calcul est suffisant. Aucun nouveau test véhicule ni changement de clé pendant cette étape.

#### Lecteur WinCE avec OpenH264

`tools/build_openh264_ce.py` compile le décodeur d'OpenH264 2.6.0 (`652bdb7719f30b52b08e506645a7322ff1b2cc6f`, sources hors dépôt) en MIPS II sans FPU, avec `radio/player/openh264/runtime.c` à la place de la bibliothèque C++ et des threads, et le lecteur `radio/player/src/IX35Decode.c`. Le seul import est COREDLL. Affichage par `SetDIBitsToDevice` en RGB565, repli en gris 8 bits si le poste refuse.

```
python tools/build_openh264_ce.py build/openh264-ce build/OpenH264-Kit/Lancer-Test-OpenH264.exe
python tools/check_openh264_player.py build/OpenH264-Kit build/openh264-ce/check
```

Ne pas regrouper les objets avec `ld.lld -r` : sur MIPS (relocations REL), le programme obtenu plantait au premier décodage, sous QEMU comme sous Unicorn. La liaison directe de tous les objets a supprimé le plantage.

Vérifications sur PC : les mêmes objets, avec des appels système Linux (`radio/player/openh264/host_qemu.c`), sous `qemu-mipsel -cpu 4Kc` ; le `.exe` CE sous Unicorn avec COREDLL simulé. Les 24 images ont le même CRC-32 que la référence PC. La dernière image ne sort qu'avec `FlushFrame` en fin de flux. Sous Unicorn, le tas du lecteur culmine à environ 12 Mio. La cadence et l'affichage sur le poste restent à mesurer : la clé porte `Lancer-Test-OpenH264.exe` et `IX35Diag\OpenH264\`, rapport `OpenH264-report-NN.txt`.
