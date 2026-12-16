#include <RH_RF95.h>
#include <SPI.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Servo.h>
    
    
#define TX_INTERVAL 60000
#define RFM95_CS    12
#define RFM95_RST   7
#define RFM95_INT   6
#define RF95_FREQ   902.9f

//sensor and actuator pins    
const int waterTriggerPin = 4;
const int waterEchoPin    = 5;
const int turbidityPin    = A0;
const int temperaturePin  = 2;
const int foodTriggerPin  = 9;
const int foodEchoPin     = A1;
const int servoPin        = 3;

//system settings
const int SERVO_REST = 0;
const int SERVO_FAR  = 90;
const unsigned long SWEEP_INTERVAL  = 600;
const unsigned long DISPENSE_TIME   = 3600;
const unsigned long STATUS_INTERVAL = 30000;
const float LOW_FOOD_LEVEL = 21.0;

//Hardware objects
RH_RF95 rf95(RFM95_CS, RFM95_INT);
OneWire temperatureWire(temperaturePin);
DallasTemperature waterTemperatureSensor(&temperatureWire);
Servo foodDispenserServo;

//watchdog timer
void enableWatchdog() {
  GCLK->GENDIV.reg = GCLK_GENDIV_ID(2) | GCLK_GENDIV_DIV(4);
  GCLK->GENCTRL.reg = GCLK_GENCTRL_ID(2) | GCLK_GENCTRL_GENEN |
                      GCLK_GENCTRL_SRC_OSCULP32K | GCLK_GENCTRL_DIVSEL;
  while (GCLK->STATUS.bit.SYNCBUSY);
  GCLK->CLKCTRL.reg = GCLK_CLKCTRL_ID_WDT | GCLK_CLKCTRL_GEN_GCLK2 | GCLK_CLKCTRL_CLKEN;
  while (GCLK->STATUS.bit.SYNCBUSY);
  WDT->CTRL.reg = 0;
  while (WDT->STATUS.bit.SYNCBUSY);
  WDT->CONFIG.reg = WDT_CONFIG_PER_8K;
  while (WDT->STATUS.bit.SYNCBUSY);
  WDT->CTRL.reg = WDT_CTRL_ENABLE;
  while (WDT->STATUS.bit.SYNCBUSY);
}

void resetWatchdog() {
  while (WDT->STATUS.bit.SYNCBUSY);
  WDT->CLEAR.reg = WDT_CLEAR_CLEAR_KEY;
}

//LoRa functions
void initLoRaRadio() {
  pinMode(RFM95_RST, OUTPUT);
  digitalWrite(RFM95_RST, HIGH);
  delay(10);
  digitalWrite(RFM95_RST, LOW);
  delay(10);
  digitalWrite(RFM95_RST, HIGH);
  delay(10);

  if (!rf95.init()) {
    SerialUSB.println("RH_RF95 init failed");
    return;
  }

  rf95.setFrequency(RF95_FREQ);
  rf95.setSpreadingFactor(7);
  rf95.setSignalBandwidth(125000);
  rf95.setCodingRate4(5);
  rf95.setPayloadCRC(true);
  rf95.setTxPower(20, false);
  SerialUSB.println("LoRa init Successful");
}

void sendLoRaPayload(const char* str) {
  resetWatchdog();
  rf95.send((uint8_t*)str, strlen(str));
  rf95.waitPacketSent();
  SerialUSB.print("LoRa TX sent: ");
  SerialUSB.println(str);
}

void sendTelemetry() {
  resetWatchdog();
  float tempF = readWaterTempF();
  resetWatchdog();
  delay(60);
  float food = readDistance(foodTriggerPin, foodEchoPin);
  resetWatchdog();
  delay(60);
  float water = readDistance(waterTriggerPin, waterEchoPin);
  resetWatchdog();
  delay(60);
  int turbidity = analogRead(turbidityPin);
  String payloadTempStr;
  String payloadFoodStr;
  String payloadWaterStr;

  //check if values are within range
  if (tempF < -100.0f) {
    payloadTempStr = "ERR";
  } else {
    payloadTempStr = String(tempF, 2);
  }
  if (food < 0.0f) {
    payloadFoodStr = "ERR";
  } else {
    payloadFoodStr = String(food, 2);
  }
  if (water < 0.0f) {
    payloadWaterStr = "ERR";
  } else {
    payloadWaterStr = String(water, 2);
  }
  
  String payloadStr = payloadTempStr + "," + String(turbidity) + "," + payloadFoodStr + "," + payloadWaterStr; 

  SerialUSB.print("Sending payload: ");
  SerialUSB.println(payloadStr);
  sendLoRaPayload(payloadStr.c_str());
}

void pollLoRaCommands() {
  if(!rf95.available()) {
    return;
  }

  uint8_t buf[32];
  uint8_t len = sizeof(buf) - 1;
  if (!rf95.recv(buf, &len) || len == 0) {
    return;
  }
  buf[len] = '\0';

  if (strcmp((char*)buf, "FEED") == 0) {
    SerialUSB.println("LoRa RX command: FEED");
    dispenseFood();
  }
}

//error logging
void logError(int errorId, const char* component, const char* message) {
  SerialUSB.print("ERROR E");
  if (errorId < 10) SerialUSB.print('0');
  SerialUSB.print(errorId);
  SerialUSB.print(" | ");
  SerialUSB.print(component);
  SerialUSB.print(" | ");
  SerialUSB.println(message);
}

//sensor functions
float readDistance(int triggerPin, int echoPin) {
  digitalWrite(triggerPin, LOW);
  delayMicroseconds(2);
  digitalWrite(triggerPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(triggerPin, LOW);
  long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) return -1;
  return duration * 0.0343 / 2.0;
}

float readWaterTempF() {
  waterTemperatureSensor.requestTemperatures();
  float tempC = waterTemperatureSensor.getTempCByIndex(0);
  if (tempC == DEVICE_DISCONNECTED_C) {
    return -999.0f;
  }
  return tempC * 9.0f / 5.0f + 32.0f;
}

//food dispensing
void stopDispenser() {
  foodDispenserServo.write(SERVO_REST);
  delay(500);
  resetWatchdog();
  foodDispenserServo.detach();
}

void startDispenser() {
  foodDispenserServo.attach(servoPin);
  foodDispenserServo.write(SERVO_REST);
  delay(300);
}

void dispenseFood() {
  SerialUSB.println("Dispensing for 5 seconds...");
  startDispenser();
  unsigned long dispenseStartTime = millis();
  unsigned long lastSweepTime = 0;
  bool atFar = false;

  while (millis() - dispenseStartTime < DISPENSE_TIME) {
    resetWatchdog();
    //os_runloop_once();
    if (millis() - lastSweepTime >= SWEEP_INTERVAL) {
      lastSweepTime = millis();
      atFar = !atFar;
      foodDispenserServo.write(atFar ? SERVO_FAR : SERVO_REST);
    }
  }

  stopDispenser();
  SerialUSB.println("Done.");

  float foodDistance = readDistance(foodTriggerPin, foodEchoPin);
  if (foodDistance > LOW_FOOD_LEVEL) {
    SerialUSB.println("** LOW FOOD ");
  }
}

//status updates
void printSystemStatus() {
  float foodDistance = readDistance(foodTriggerPin, foodEchoPin);
  resetWatchdog();
  delay(60);
  float waterDistance = readDistance(waterTriggerPin, waterEchoPin);
  resetWatchdog();
  waterTemperatureSensor.requestTemperatures();
  float waterTemperatureC = waterTemperatureSensor.getTempCByIndex(0);
  int turbidity = analogRead(turbidityPin);

  SerialUSB.println("-------- STATUS --------");
  SerialUSB.print("Food level : ");
  if (foodDistance < 0) {
    SerialUSB.println("N/A");
    logError(4, "FOOD_SENSOR", "no echo");
  } else {
    SerialUSB.print(foodDistance, 1);
    SerialUSB.print(" cm");
    if (foodDistance > LOW_FOOD_LEVEL) SerialUSB.print(" ** LOW FOOD ");
    SerialUSB.println();
  }

  SerialUSB.print("Water level: ");
  if (waterDistance < 0) {
    SerialUSB.println("N/A");
    logError(3, "WATER_SENSOR", "no echo");
  } else {
    SerialUSB.print(waterDistance, 1);
    SerialUSB.println(" cm");
  }

  SerialUSB.print("Water temp : ");
  if (waterTemperatureC == DEVICE_DISCONNECTED_C) {
    SerialUSB.println("N/A");
    logError(1, "TEMP_SENSOR", "sensor not detected");
  } else {
    SerialUSB.print(waterTemperatureC, 1);
    SerialUSB.print(" C / ");
    SerialUSB.print(waterTemperatureC * 9.0 / 5.0 + 32.0, 1);
    SerialUSB.println(" F");
  }

  SerialUSB.print("Turbidity  : ");
  SerialUSB.println(turbidity);
}

//serial commands
void handleCommand(char* command) {
  for (char* p = command; *p; p++) {
    *p = tolower((unsigned char)*p);
  }

  if (!strcmp(command, "feed")) {
    dispenseFood();
  } else if (!strcmp(command, "send")) {
    SerialUSB.println("Sending TX...");
    sendTelemetry();
  } else if (!strcmp(command, "status")) {
    printSystemStatus();
  } else if (!strcmp(command, "wdttest")) {
    SerialUSB.println("Hanging; expect reset in ~8 s");
    while (true) {}
  } else if (command[0] != '\0') {
    SerialUSB.println("Commands: feed, send, status, wdttest");
  }
}

void readSerialCommands() {
  static char commandBuffer[32];
  static int commandLength = 0;
  while (SerialUSB.available()) {
    char c = SerialUSB.read();
    if (c == '\r') continue;
    if (c == '\n') {
      commandBuffer[commandLength] = 0;
      handleCommand(commandBuffer);
      commandLength = 0;
    } else if (commandLength < 31) {
      commandBuffer[commandLength++] = c;
    }
  }
}

//setup and loop
void setup() {
  SerialUSB.begin(115200);
  unsigned long serialWaitStart = millis();
  while (!SerialUSB && millis() - serialWaitStart < 3000) delay(10);

  bool watchdogReset = PM->RCAUSE.reg & PM_RCAUSE_WDT;

  pinMode(LED_BUILTIN, OUTPUT);
  waterTemperatureSensor.begin();
  pinMode(waterTriggerPin, OUTPUT);
  pinMode(waterEchoPin, INPUT);
  pinMode(foodTriggerPin, OUTPUT);
  pinMode(foodEchoPin, INPUT);

  initLoRaRadio();
  enableWatchdog();

  SerialUSB.println("SMART PET FEEDER READY");
  SerialUSB.println("Type 'feed' to dispense for 10 seconds.");
  if (watchdogReset) {
    logError(10, "MCU", "watchdog reset occurred; servo stopped (safe state)");
  }

  printSystemStatus();
}

void loop() {
  resetWatchdog();
  pollLoRaCommands();
  readSerialCommands();

  static unsigned long lastStatusTime = 0;
  if (millis() - lastStatusTime >= STATUS_INTERVAL) {
    lastStatusTime = millis();
    printSystemStatus();
  }

  static unsigned long lastTx = 0;
  if (millis() - lastTx >= TX_INTERVAL) {
    lastTx = millis();
    sendTelemetry();
  }
}