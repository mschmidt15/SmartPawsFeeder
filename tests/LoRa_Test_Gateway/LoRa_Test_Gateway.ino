#include <SPI.h>
#include <RH_RF95.h>

#define LORA_SS_PIN   16
#define LORA_DIO0_PIN 26
#define LORA_FREQ_MHZ 902.9f

// Subclass RH_RF95 so we can write SX1276 register 0x39 (RegSyncWord)
class LoRaSyncRF95 : public RH_RF95 {
public:
  LoRaSyncRF95(uint8_t slaveSelectPin = SS, uint8_t interruptPin = 2)
      : RH_RF95(slaveSelectPin, interruptPin) {}

  void setSyncWordReg(uint8_t syncWord) {
    spiWrite(0x39, syncWord);
  }

  uint8_t getSyncWordReg() {
    return spiRead(0x39);
  }
};

LoRaSyncRF95 rf95(LORA_SS_PIN, LORA_DIO0_PIN);

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("=== Minimal RH_RF95 RX Test ===");

  if (!rf95.init()) {
    Serial.println("ERROR: rf95.init() failed. Check SS, DIO0, and SPI pins.");
    while (true) {
      delay(1000);
    }
  }

  rf95.setFrequency(LORA_FREQ_MHZ);
  rf95.setSpreadingFactor(7);
  rf95.setSignalBandwidth(125000);
  rf95.setCodingRate4(5);
  rf95.setPayloadCRC(true);
  rf95.setSyncWordReg(0x34); // Match LMIC public LoRaWAN sync word

  Serial.print("Radio ready | Freq: ");
  Serial.print(LORA_FREQ_MHZ, 1);
  Serial.print(" MHz | SF7 | BW 125 kHz | SyncWord: 0x");
  Serial.println(rf95.getSyncWordReg(), HEX);
  Serial.println("Waiting for LoRa packets...");
}

void loop() {
  if (!rf95.available()) {
    return;
  }

  uint8_t buf[64];
  uint8_t len = sizeof(buf) - 1;

  if (!rf95.recv(buf, &len)) {
    Serial.println("rf95.recv() returned false");
    return;
  }

  buf[len] = '\0';

  Serial.print("RX [");
  Serial.print(len);
  Serial.print(" bytes] RSSI=");
  Serial.print(rf95.lastRssi());
  Serial.print(" dBm | SNR=");
  Serial.print(rf95.lastSNR());
  Serial.print(" dB | Data='");
  Serial.print((char*)buf);
  Serial.println("'");
}