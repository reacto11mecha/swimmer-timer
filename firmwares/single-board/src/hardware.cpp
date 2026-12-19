#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>
#include "config.h"

extern volatile bool flagPlaySound;

HardwareSerial mySerial(2);
DFRobotDFPlayerMini myDFPlayer;

static bool dfPlayerReady = false;

void hardware_init() {
    mySerial.begin(9600, SERIAL_8N1, DFPLAYER_RX, DFPLAYER_TX);
    Serial.println("[AUDIO] Inisialisasi DFPlayer...");

    if (!myDFPlayer.begin(mySerial)) {
        Serial.println("[AUDIO] Gagal menemukan DFPlayer!");
        dfPlayerReady = false;
    } else {
        dfPlayerReady = true;
        myDFPlayer.volume(30); // Volume maksimal (0-30)
        Serial.println("[AUDIO] DFPlayer siap!");
    }
}

void hardware_loop() {
    if (flagPlaySound) {
        flagPlaySound = false;
        if (dfPlayerReady) {
            myDFPlayer.play(1);
        } else {
            Serial.println("[AUDIO] Trigger suara diabaikan (DFPlayer tidak siap).");
        }
    }
}
