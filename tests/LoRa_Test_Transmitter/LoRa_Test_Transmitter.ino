#include <SPI.h>
#include <RH_RF95.h>

#define RFM95_CS   12
#define RFM95_RST  7
#define RFM95_INT  6
#define RF95_FREQ  902.9f

RH_RF95 rf95(RFM95_CS, RFM95_INT);

void setup() {
  SerialUSB.begin(115200);
  delay(1500);

  pinMode(RFM95_RST, OUTPUT);
  digitalWrite(RFM95_RST, HIGH);
  delay(10);
  digitalWrite(RFM95_RST, LOW);
  delay(10);
  digitalWrite(RFM95_RST, HIGH);
  delay(10);

  if (!rf95.init()) {
    SerialUSB.println("SAMD21 RH_RF95 init failed");
    while (true) delay(1000);
  }

  rf95.setFrequency(RF95_FREQ);
  rf95.setSpreadingFactor(7);
  rf95.setSignalBandwidth(125000);
  rf95.setCodingRate4(5);
  rf95.setTxPower(20, false);

  SerialUSB.println("SAMD21 RH_RF95 TX ready");
}

void loop() {
  const char* msg = "72.50";
  rf95.send((uint8_t*)msg, strlen(msg));
  rf95.waitPacketSent();
  SerialUSB.print("Sent: ");
  SerialUSB.println(msg);
  delay(30000);
}