# CC1101 FieldKit ESP32

Firmware pour **ESP32 DevKit / ESP32-WROOM-32** avec **CC1101**, écran OLED
128×64 I2C, boutons et LED. Les modules **KY-022**, **KY-005** et **PN532**
sont pris en charge dans le sketch ESP32.
Le dépôt contient un seul firmware cible ESP32 : console série à 115200 bauds,
point d'accès WiFi avec interface Web, configuration radio, scan, réception,
transmission, capture et rejeu RAW. Les commandes du projet Cypher d'origine
sont conservées dans le port.

## Démarrage

Le [guide ESP32](./cc1101-tool-esp32/README.md) fournit le câblage complet,
les instructions de flash et les limites de vérification. Pour un ESP32
DevKit / WROOM :

| CC1101 | ESP32 |
| --- | --- |
| VCC / GND | 3V3 / GND |
| SCK / MISO / MOSI / CSN | GPIO18 / GPIO19 / GPIO23 / GPIO5 |
| GDO0 / GDO2 | GPIO27 / GPIO26 |

Le CC1101 doit être alimenté en **3,3 V**.

## Modules additionnels

Le [guide de câblage](./cc1101-tool-esp32/README.md) détaille les broches OLED,
boutons, LED, infrarouge et PN532. L'écran visé est un **SSD1306 I2C** à
l'adresse 0x3C ou 0x3D. Le PN532 doit être configuré en **I2C**. Les fonctions
IR enregistrent un signal reçu et peuvent le réémettre à 38 kHz ; la fonction
NFC affiche l'UID d'une carte ISO14443A. L'interface locale fournit des pages
d'état, de réception/scan Sub-GHz, NFC et IR.

Ce projet n'exécute pas le firmware officiel Flipper Zero. Ce dernier cible le
STM32WB55 et des périphériques différents. Pour couvrir ses autres fonctions,
il faut notamment ajouter un module RFID 125 kHz, une interface iButton 1-Wire,
une carte microSD, une alimentation portable et, pour les fonctions USB natives,
une carte ESP32-S2/S3 ou du matériel USB supplémentaire. Le PN532 n'offre pas
une équivalence complète avec le ST25R3916 du Flipper Zero. Voir la
[documentation matérielle officielle](https://docs.flipper.net/zero/development/hardware/tech-specs).

### PlatformIO

Depuis la racine du dépôt :

```sh
pio run
pio run -t upload
pio device monitor
```

La configuration est dans [platformio.ini](./platformio.ini).

### Arduino CLI ou IDE

Depuis la racine du dépôt :

```sh
arduino-cli compile --profile esp32dev cc1101-tool-esp32
arduino-cli upload -p COMx --profile esp32dev cc1101-tool-esp32
```

Le profil [sketch.yaml](./cc1101-tool-esp32/sketch.yaml) télécharge le cœur
ESP32 3.0.7 et les bibliothèques OLED, NFC et IR. Le pilote **SmartRC-CC1101-Driver-Lib 2.5.7** est inclus dans
[src/](./cc1101-tool-esp32/src) avec sa
[licence](./cc1101-tool-esp32/LICENSE-SmartRC.txt). WiFi, WebServer, EEPROM
et SPI proviennent du cœur Arduino ESP32. Aucun autre pilote radio n'est à installer.

Le sketch principal est
[cc1101-tool-esp32.ino](./cc1101-tool-esp32/cc1101-tool-esp32.ino).
Le point d'accès par défaut utilise le SSID `cc1101`, le mot de passe
`cc1101-esp32` et l'adresse `http://192.168.1.100` ; modifier le mot de passe
avant un usage hors laboratoire.

## Vérification

Le firmware avec OLED, IR et NFC compile avec le cœur ESP32 3.0.7 :
environ 1,11 Mo de programme (35 % de la partition applicative de 3 Mo) et
52 Ko de variables globales (15 % de la RAM).
Les essais avec les périphériques réels restent à effectuer, notamment pour
mesurer le timing des modes RAW et valider le modèle exact de l'OLED.

## Origine et usage

Portage du firmware [Cypher CC1101 Jammer](https://github.com/dkyazzentwatwa/cypher-cc1101-jammer)
de dkyazzentwatwa, issu du projet mcore1976/cc1101-tool. L'historique Git
du projet source est conservé par le fork ; les fichiers propres au PCB et
au firmware ESP8266 ont été retirés de cette branche ESP32.

N'émettre que sur des fréquences, puissances et appareils autorisés. Le
brouillage radio est interdit dans de nombreux pays.
