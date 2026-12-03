// Optional hardware for the ESP32 field kit: OLED, three buttons, four LEDs,
// an IR receiver/transmitter and a PN532 in I2C mode. Each bus is probed so
// the CC1101 console and web UI still work when a peripheral is unplugged.
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_PN532.h>
#include <IRremoteESP8266.h>
#include <IRrecv.h>
#include <IRsend.h>

static constexpr uint8_t PIN_I2C_SDA = 21;
static constexpr uint8_t PIN_I2C_SCL = 22;
static constexpr uint8_t PIN_PN532_IRQ = 35;   // input-only GPIO; PN532 drives IRQ
static constexpr uint8_t PIN_PN532_RESET = 32;
static constexpr uint8_t PIN_IR_RX = 34;       // input-only GPIO
static constexpr uint8_t PIN_IR_TX = 25;
static constexpr uint8_t PIN_BUTTON_PREV = 33;
static constexpr uint8_t PIN_BUTTON_NEXT = 36; // needs an external 10k pull-up
static constexpr uint8_t PIN_BUTTON_OK = 39;   // needs an external 10k pull-up
static constexpr uint8_t LED_PINS[4] = {13, 14, 16, 17};
static constexpr uint8_t OLED_WIDTH = 128;
static constexpr uint8_t OLED_HEIGHT = 64;
static constexpr uint16_t IR_RAW_CAPACITY = 256;

static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
static Adafruit_PN532 nfc(PIN_PN532_IRQ, PIN_PN532_RESET, &Wire);
static IRrecv irReceiver(PIN_IR_RX, 1024, 15, true);
static IRsend irSender(PIN_IR_TX);
static bool oledReady = false;
static bool nfcReady = false;
static bool localRadioPresent = false;
static uint8_t menuPage = 0;
static unsigned long nextUiUpdate = 0;
static unsigned long nextNfcPoll = 0;
static unsigned long lastIrEvent = 0;
static unsigned long lastNfcEvent = 0;
static uint16_t lastIrRaw[IR_RAW_CAPACITY] = {};
static uint16_t lastIrRawLength = 0;
static uint64_t lastIrValue = 0;
static uint8_t lastIrBits = 0;
static char lastNfcUid[24] = "none";
static bool buttonPrevWasDown = false;
static bool buttonNextWasDown = false;
static bool buttonOkWasDown = false;
static unsigned long lastButtonAt = 0;

static bool i2cPresent(uint8_t address)
{
    Wire.beginTransmission(address);
    return Wire.endTransmission() == 0;
}

static void runLocalCommand(const char *command)
{
    char line[BUF_LENGTH];
    strncpy(line, command, sizeof(line) - 1);
    line[sizeof(line) - 1] = '\0';
    exec(line);
}

static void pollNfc(void)
{
    if (!nfcReady) return;
    uint8_t uid[7];
    uint8_t length = 0;
    if (!nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &length, 40)) return;
    if (length == 0 || length > sizeof(uid)) return;
    char *cursor = lastNfcUid;
    for (uint8_t i = 0; i < length; ++i) {
        snprintf(cursor, 3, "%02X", uid[i]);
        cursor += 2;
    }
    *cursor = '\0';
    lastNfcEvent = millis();
    out->print(F("[NFC] ISO14443A UID "));
    out->println(lastNfcUid);
}

static void pollIr(void)
{
    decode_results result;
    if (!irReceiver.decode(&result)) return;
    lastIrValue = result.value;
    lastIrBits = result.bits;
    lastIrRawLength = 0;
    if (result.rawlen <= 1 || result.rawlen - 1 > IR_RAW_CAPACITY) {
        Serial.println(F("[IR] Signal too long for replay buffer"));
        irReceiver.resume();
        return;
    }
    // rawbuf[0] is the leading gap, not a pulse to replay.
    for (uint16_t i = 1; i < result.rawlen; ++i) {
        uint32_t usec = static_cast<uint32_t>(result.rawbuf[i]) * kRawTick;
        lastIrRaw[lastIrRawLength++] = usec > UINT16_MAX ? UINT16_MAX : usec;
    }
    lastIrEvent = millis();
    Serial.printf("[IR] protocol=%d bits=%u value=0x%llX raw=%u\n",
                  static_cast<int>(result.decode_type), lastIrBits,
                  static_cast<unsigned long long>(lastIrValue), lastIrRawLength);
    irReceiver.resume();
}

static void replayIr(void)
{
    if (!lastIrRawLength) {
        out->println(F("[IR] No captured signal to replay"));
        return;
    }
    irReceiver.disableIRIn();
    irSender.sendRaw(lastIrRaw, lastIrRawLength, 38);
    irReceiver.enableIRIn();
    out->println(F("[IR] Last captured signal sent at 38 kHz"));
}

static void renderLocalUi(void)
{
    if (!oledReady) return;
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 0);
    oled.println(F("CC1101 FieldKit ESP32"));
    oled.drawLine(0, 10, 127, 10, SSD1306_WHITE);
    oled.setCursor(0, 15);
    switch (menuPage) {
        case 0:
            oled.println(F("STATUS"));
            oled.print(F("Radio: ")); oled.println(localRadioPresent ? F("OK") : F("absent"));
            oled.print(F("Mode: ")); oled.println(modeName());
            oled.print(F("Freq: ")); oled.print(currentFreq, 2); oled.println(F(" MHz"));
            break;
        case 1:
            oled.println(F("SUB-GHZ RX"));
            oled.print(F("Mode: ")); oled.println(modeName());
            oled.println(F("OK: start / stop"));
            break;
        case 2:
            oled.println(F("SCAN 433-435 MHz"));
            oled.print(F("Best: ")); oled.print(scanBestFreq, 2); oled.println(F(" MHz"));
            oled.println(F("OK: start / stop"));
            break;
        case 3:
            oled.println(F("NFC ISO14443A"));
            oled.print(F("PN532: ")); oled.println(nfcReady ? F("OK") : F("absent"));
            oled.print(F("UID: ")); oled.println(lastNfcUid);
            oled.println(F("OK: read once"));
            break;
        case 4:
            oled.println(F("INFRARED"));
            oled.print(F("Bits: ")); oled.println(lastIrBits);
            oled.print(F("Raw: ")); oled.println(lastIrRawLength);
            oled.println(F("OK: replay last"));
            break;
        default:
            oled.println(F("STOP RADIO"));
            oled.println(F("OK: stop mode"));
            break;
    }
    oled.setCursor(0, 56);
    oled.print(F("< PREV  NEXT >  OK"));
    oled.display();
}

static void handleButton(uint8_t pin, bool &wasDown, int8_t action)
{
    bool down = digitalRead(pin) == LOW;
    if (down && !wasDown && millis() - lastButtonAt >= 180) {
        lastButtonAt = millis();
        if (action < 0) menuPage = (menuPage + 5) % 6;
        else if (action > 0) menuPage = (menuPage + 1) % 6;
        else {
            switch (menuPage) {
                case 1: runLocalCommand(activeMode == MODE_RX ? "x" : "rx"); break;
                case 2: runLocalCommand(activeMode == MODE_SCAN ? "x" : "scan 433 435"); break;
                case 3: pollNfc(); break;
                case 4: replayIr(); break;
                case 5: runLocalCommand("x"); break;
                default: break;
            }
        }
        renderLocalUi();
    }
    wasDown = down;
}

static void peripheralsSetup(void)
{
    localRadioPresent = ELECHOUSE_cc1101.getCC1101();
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    Wire.setClock(100000);
    uint8_t oledAddress = i2cPresent(0x3C) ? 0x3C : (i2cPresent(0x3D) ? 0x3D : 0);
    if (oledAddress) oledReady = oled.begin(SSD1306_SWITCHCAPVCC, oledAddress);
    if (i2cPresent(0x24)) {
        nfc.begin();
        nfcReady = nfc.getFirmwareVersion() != 0;
        if (nfcReady) nfc.SAMConfig();
    }
    pinMode(PIN_BUTTON_PREV, INPUT_PULLUP);
    pinMode(PIN_BUTTON_NEXT, INPUT);
    pinMode(PIN_BUTTON_OK, INPUT);
    for (uint8_t pin : LED_PINS) { pinMode(pin, OUTPUT); digitalWrite(pin, LOW); }
    irReceiver.enableIRIn();
    irSender.begin();
    Serial.printf("[PERIPHERALS] OLED=%s PN532=%s IR=ready\n",
                  oledReady ? "ready" : "absent", nfcReady ? "ready" : "absent");
    renderLocalUi();
}

static void peripheralsLoop(void)
{
    pollIr();
    handleButton(PIN_BUTTON_PREV, buttonPrevWasDown, -1);
    handleButton(PIN_BUTTON_NEXT, buttonNextWasDown, 1);
    handleButton(PIN_BUTTON_OK, buttonOkWasDown, 0);
    if (millis() >= nextUiUpdate) {
        nextUiUpdate = millis() + 350;
        if (oledReady) renderLocalUi();
        digitalWrite(LED_PINS[0], HIGH); // power
        digitalWrite(LED_PINS[1], localRadioPresent ? HIGH : LOW);
        digitalWrite(LED_PINS[2], activeMode != MODE_IDLE ? HIGH : LOW);
        digitalWrite(LED_PINS[3], (lastIrEvent && millis() - lastIrEvent < 500) ||
                                  (lastNfcEvent && millis() - lastNfcEvent < 500));
    }
    if (menuPage == 3 && nfcReady && millis() >= nextNfcPoll) {
        nextNfcPoll = millis() + 600;
        pollNfc();
    }
}

static bool peripheralCommand(const char *command, char *args)
{
    (void)args;
    if (strcmp(command, "nfc") == 0) {
        if (nfcReady) pollNfc(); else out->println(F("[NFC] PN532 not detected"));
        return true;
    }
    if (strcmp(command, "irlast") == 0) {
        out->print(F("[IR] bits=")); out->print(lastIrBits);
        out->print(F(" raw=")); out->println(lastIrRawLength);
        return true;
    }
    if (strcmp(command, "irplay") == 0) { replayIr(); return true; }
    if (strcmp(command, "peripherals") == 0) {
        out->print(F("OLED=")); out->print(oledReady ? F("ready") : F("absent"));
        out->print(F(" PN532=")); out->print(nfcReady ? F("ready") : F("absent"));
        out->print(F(" last UID=")); out->println(lastNfcUid);
        return true;
    }
    return false;
}
