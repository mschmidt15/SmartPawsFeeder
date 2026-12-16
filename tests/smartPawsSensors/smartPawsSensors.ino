#include <OneWire.h>
#include <DallasTemperature.h>
#include <Servo.h>
//====================================================
// PIN DEFINITIONS
//====================================================
// Water Ultrasonic Sensor
const int waterTriggerPin = 4;
const int waterEchoPin = 5;
// Water Turbidity Sensor
const int turbidityPin = A0;
// Water Temperature Sensor
const int temperaturePin = 2;
// Food Ultrasonic Sensor
const int foodTriggerPin = 9;
const int foodEchoPin = A1;
// Food Servo Motor
const int servoPin = 3;

//====================================================
// SYSTEM SETTINGS
//====================================================
// SG90 positional servo - sweeps between two positions while feeding, then returns to rest.
const int SERVO_REST = 0; // closed position
const int SERVO_FAR = 90; // opened position
const unsigned long SWEEP_INTERVAL = 600; // ms to wait before swapping direction
// feed interval
const unsigned long DISPENSE_TIME = 10000; // 10 seconds
// Sensor status interval
const unsigned long STATUS_INTERVAL = 5000; // 30 seconds
// Food Reservoir Settings
const float LOW_FOOD_LEVEL = 21.0; // cm

//====================================================
// HARDWARE OBJECTS
//====================================================
OneWire temperatureWire(temperaturePin);
DallasTemperature waterTemperatureSensor(&temperatureWire);
Servo foodDispenserServo;
//====================================================
// WATCHDOG TIMER
// SAMD21 registers, ~8 s timeout
//====================================================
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
//====================================================
// ERROR LOGGING
// Format: ERROR E<id> | <component> | <message>
//====================================================
void logError(int errorId, const char* component, const char* message) {
SerialUSB.print("ERROR E");
if (errorId < 10) SerialUSB.print('0');
SerialUSB.print(errorId);
SerialUSB.print(" | ");
SerialUSB.print(component);
SerialUSB.print(" | ");
SerialUSB.println(message);
}
//====================================================
// SENSOR FUNCTIONS
//====================================================
// Reads an ultrasonic sensor (cm), returns -1 if no echo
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

//====================================================
// FOOD DISPENSING
//====================================================
// Returns the servo to rest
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
// Sweeps the SG90 back and forth for DISPENSE_TIME (10 s), then returns it to rest.
// No reservoir check: it always dispenses when asked.
void dispenseFood() {
SerialUSB.println("Dispensing for 10 seconds...");
startDispenser();
unsigned long dispenseStartTime = millis();
unsigned long lastSweepTime = 0;
bool atFar = false;
while (millis() - dispenseStartTime < DISPENSE_TIME) {
resetWatchdog();
if (millis() - lastSweepTime >= SWEEP_INTERVAL) {
lastSweepTime = millis();
atFar = !atFar;
foodDispenserServo.write(atFar ? SERVO_FAR : SERVO_REST);
}
}
stopDispenser();
SerialUSB.println("Done.");
// Warn if the tank is low, but only after feeding=
float foodDistance = readDistance(foodTriggerPin, foodEchoPin);
if (foodDistance > LOW_FOOD_LEVEL) {
SerialUSB.println("** LOW FOOD ");
}
}
//====================================================
// STATUS
//====================================================
void printSystemStatus() {
// Read all sensors
float foodDistance = readDistance(foodTriggerPin, foodEchoPin);
resetWatchdog();
delay(60);
float waterDistance = readDistance(waterTriggerPin, waterEchoPin);
resetWatchdog();
waterTemperatureSensor.requestTemperatures();
float waterTemperatureC = waterTemperatureSensor.getTempCByIndex(0);
int turbidity = analogRead(turbidityPin);
// Print readings
SerialUSB.println("-------- STATUS --------");
SerialUSB.print("Food level : ");
if (foodDistance < 0) {
SerialUSB.println("N/A");
logError(4, "FOOD_SENSOR", "no echo");
} else {
SerialUSB.print(foodDistance, 1);
SerialUSB.print(" cm");
if (foodDistance > LOW_FOOD_LEVEL) {
SerialUSB.print(" ** LOW FOOD ");
}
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
SerialUSB.print("Turbidity : ");
SerialUSB.println(turbidity);
}

//====================================================
// SERIAL COMMANDS
//====================================================
void handleCommand(char* command) {
// Convert to lowercase
//for (char* p = command; p; p++) p = tolower(p);
if (!strcmp(command, "feed")) {
dispenseFood();
}
else if (!strcmp(command, "wdttest")) {
SerialUSB.println("Hanging; expect reset in ~8 s");
while (true) {}
}
else if (command) {
SerialUSB.println("Commands: feed, wdttest");
}
}
// Collects characters from the serial port until a full line arrives
void readSerialCommands() {
static char commandBuffer[32];
static int commandLength = 0;
while (SerialUSB.available()) {
char c = SerialUSB.read();
if (c == '\r') continue;
if (c == ' ') {
commandBuffer[commandLength] = 0;
handleCommand(commandBuffer);
commandLength = 0;
}
else if (commandLength < 31) {
commandBuffer[commandLength++] = c;
}
}
}

//====================================================
// SETUP
//====================================================
void setup() {
// Servo is NOT attached at startup, so it receives no signal and stays still
SerialUSB.begin(9600);
// Wait up to 3 s for the serial monitor so the feeder still runs without a PC
unsigned long serialWaitStart = millis();
while (!SerialUSB && millis() - serialWaitStart < 3000) delay(10);
bool watchdogReset = PM->RCAUSE.reg & PM_RCAUSE_WDT;
waterTemperatureSensor.begin();
pinMode(waterTriggerPin, OUTPUT);
pinMode(waterEchoPin, INPUT);
pinMode(foodTriggerPin, OUTPUT);
pinMode(foodEchoPin, INPUT);
enableWatchdog();
SerialUSB.println("SMART PET FEEDER ready.");
SerialUSB.println("Type 'feed' to dispense for 10 seconds.");
if (watchdogReset) {
logError(10, "MCU", "watchdog reset occurred; servo stopped (safe state)");
}
printSystemStatus();
}

//====================================================
// MAIN LOOP
//====================================================
void loop() {
resetWatchdog();
readSerialCommands();
static unsigned long lastStatusTime = 0;
if (millis() - lastStatusTime >= STATUS_INTERVAL) {
lastStatusTime = millis();
printSystemStatus();
}
}