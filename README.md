# SmartPawsFeeder

Automated pet feeder system using a SAMD21 feeder node, an ESP32 LoRa gateway, Azure IoT Central, and Azure Logic Apps for sensor alerts.

## Repository Structure
- `SmartPaws_SAMD21/` – SAMD21 actuator and sensor node code
- `Azure_IoT_Central_ESP32/` – ESP32 LoRa-to-Azure IoT Central gateway firmware
- `tests/` – test code for simulating telemetry and alerts, as well as TX and RX nodes
- `logic_apps/` – Azure Logic Apps alert workflow definitions

## Configuration
Credentials and device keys are kept out of Git using local, git-ignored config files:
- Copy `Azure_IoT_Central_ESP32/config.example.h` to `Azure_IoT_Central_ESP32/config.h` and fill in your Wi-Fi and Azure IoT Central values.
- Copy `tests/config_example.py` to `tests/config.py` and fill in your device credentials.
-  Update `logic_apps/` files to include your own Azure aubsciption IDs, desired email address, resource group name, app IDs, and DTDL template IDs