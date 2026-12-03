# CC1101 FieldKit ESP32

Portage du firmware ESP8266 courant du dépôt Cypher CC1101. La console série à
115200 bauds et l'interface Web en point d'accès WiFi utilisent les mêmes
commandes que la version ESP8266. Ce dossier cible un ESP32 classique
(ESP32-WROOM-32 / ESP32 Dev Module) ; il n'est pas configuré pour ESP32-C3,
S2 ou S3.
Le profil utilise une partition applicative de 3 Mo et suppose une carte avec
au moins **4 Mo de mémoire flash**.

## Périphériques optionnels

Configuration utilisée dans [peripherals.ino](./peripherals.ino) pour l'écran
OLED ELEGOO 0,96″ **SSD1306 128×64 I2C** proposé, le PN532, les modules IR et
trois boutons. Le code détecte l'absence de l'OLED ou du PN532 au démarrage.

| Module | Connexion ESP32 | Notes |
| --- | --- | --- |
| OLED SSD1306 | SDA GPIO21, SCL GPIO22, 3V3, GND | Adresse 0x3C ou 0x3D |
| PN532 en mode I2C | SDA GPIO21, SCL GPIO22, IRQ GPIO35, RST GPIO32 | Adresse 0x24 ; régler les sélecteurs du module sur I2C |
| KY-022 récepteur IR | signal GPIO34, 3V3, GND | Récepteur IR 38 kHz |
| KY-005 émetteur IR | signal GPIO25, alimentation compatible, GND | Vérifier la tension requise par le module exact |
| Bouton précédent | GPIO33 → GND | `INPUT_PULLUP` interne |
| Bouton suivant | GPIO36 → GND | Résistance externe 10 kΩ vers 3V3 obligatoire |
| Bouton OK | GPIO39 → GND | Résistance externe 10 kΩ vers 3V3 obligatoire |
| LED 1 à 4 | GPIO13, 14, 16, 17 → résistance → LED → GND | Résistance de limitation pour chaque LED |

Les GPIO34–39 de l'ESP32 classique ne fournissent pas de pull-up interne.
Vérifier que le PN532 I2C accepte des niveaux logiques **3,3 V** avant de le
connecter à l'ESP32 ; utiliser un convertisseur de niveau si son bus I2C est
tiré au 5 V. L'alimentation et la masse doivent être communes.

Sur l'OLED, les boutons précédent/suivant changent de page et OK lance l'action
indiquée. Les LED signalent alimentation, CC1101 détecté, mode radio actif et
événement NFC/IR récent. Commandes série ou Web supplémentaires : `peripherals`,
`nfc`, `irlast`, `irplay`. Le rejeu IR utilise la dernière trame capturée en
mémoire, sans stockage persistant. La lecture PN532 affiche seulement l'UID
ISO14443A : aucune émulation ou écriture NFC n'est annoncée.

## Câblage

| CC1101 | ESP32 DevKit | Fonction |
| --- | --- | --- |
| VCC | 3V3 | Alimentation 3,3 V uniquement |
| GND | GND | Masse commune |
| SCK | GPIO18 | SPI |
| SO / MISO | GPIO19 | SPI |
| SI / MOSI | GPIO23 | SPI |
| CSN | GPIO5 | Sélection SPI |
| GDO0 | GPIO27 | Données et modes RAW |
| GDO2 | GPIO26 | Signal GDO2 |

Ces valeurs sont définies au début de
[cc1101-tool-esp32.ino](./cc1101-tool-esp32.ino). Le PCB d'origine est prévu
pour le WEMOS D1 Mini et ne convient pas directement à l'ESP32.

## Compiler et téléverser

Avec `arduino-cli`, depuis le dossier parent du sketch :

```sh
arduino-cli compile --profile esp32dev cc1101-tool-esp32
arduino-cli upload -p COMx --profile esp32dev cc1101-tool-esp32
```

Remplacer `COMx` par le port série. Le profil de [sketch.yaml](./sketch.yaml)
installe le cœur ESP32 3.0.7. Le pilote SmartRC 2.5.7 est inclus dans
[src/](./src) avec sa [licence](./LICENSE-SmartRC.txt), donc aucune bibliothèque
radio supplémentaire n'est à installer. Dans l'IDE Arduino, installer le cœur
ESP32 3.0.7, choisir **ESP32 Dev Module**, ouvrir
[cc1101-tool-esp32.ino](./cc1101-tool-esp32.ino), puis compiler.

Depuis la racine du dépôt, PlatformIO peut aussi construire ce port avec :

```sh
pio run
pio run -t upload
pio device monitor
```

La configuration [platformio.ini](../platformio.ini) télécharge automatiquement
la plateforme ESP32. Le code du pilote reste fourni localement.

Après démarrage, connecter le moniteur série à 115200 bauds et envoyer
`status` ou `help`. Le point d'accès utilise le SSID `cc1101`, le mot de passe
`cc1101-esp32` et l'adresse `http://192.168.1.100`. Changer le mot de passe
dans le sketch avant utilisation hors laboratoire.

## Portée de la vérification

Les API WiFi et WebServer, les broches SPI/GDO, la source d'aléa et les appels
au watchdog ont été adaptés à l'ESP32. Le sketch et le pilote inclus compilent
avec `arduino-cli compile --profile esp32dev cc1101-tool-esp32` (ESP32 core
3.0.7). Les modes RAW restent pilotés par
logiciel et leurs durées exactes dépendent de la charge WiFi : vérifier les
signaux à l'oscilloscope ou à l'analyseur logique avant tout essai RF.

Émettre uniquement sur les fréquences, puissances et matériels pour lesquels
vous disposez d'une autorisation. Le brouillage RF est interdit dans de
nombreux pays.
