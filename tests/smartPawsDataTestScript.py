import random

import time

 

from iotc.models import Command, Property

from iotc import IoTCClient, IOTCConnectType, IOTCEvents

from tests.config import SCOPE_ID, DEVICE_ID, DEVICE_KEY

scopeId = SCOPE_ID

device_id = DEVICE_ID

device_key = DEVICE_KEY

 
# Helper to build a ping-pong (ramp up, then ramp down) sequence that
# crosses trigger and reset thresholds cleanly on each full cycle.
def make_ping_pong_cycle(low, high, step=1):
    up = list(range(low, high + 1, step))
    down = list(range(high - step, low - 1, -step))
    return up + down


def rotate_list(seq, offset):
    if not seq:
        return seq
    shift = offset % len(seq)
    return seq[shift:] + seq[:shift]


# WaterTemp: 65 -> 80 -> 65 (triggers >= 75, resets <= 70)
temp_cycle = list(range(65, 81)) + list(range(79, 64, -1))

# FoodDistance & WaterLevel: cover 10..22 so both trigger (> 16) and reset (<= 13)
distance_base = make_ping_pong_cycle(11, 18, step=1)
food_cycle = rotate_list(distance_base, 0)
water_cycle = rotate_list(distance_base, 5)

# WaterTurbidity: cover 650..900 (step 25) so it drops < 750 to trigger and rises > 825 to reset
turbidity_cycle = make_ping_pong_cycle(650, 900, step=25)

step_idx = 0
latest_telemetry = {
    "WaterTemp": temp_cycle[0],
    "FoodDistance": food_cycle[0],
    "WaterLevel": water_cycle[0],
    "WaterTurbidity": turbidity_cycle[0],
}


def get_next_telemetry(idx):
    # Add small jitter (-0.25..+0.25) on float distances while keeping step progression clear
    food_val = round(food_cycle[idx % len(food_cycle)] + random.uniform(-0.25, 0.25), 2)
    water_val = round(water_cycle[idx % len(water_cycle)] + random.uniform(-0.25, 0.25), 2)
    temp_val = temp_cycle[idx % len(temp_cycle)]
    turb_val = turbidity_cycle[idx % len(turbidity_cycle)]

    return {
        "WaterTemp": temp_val,
        "FoodDistance": food_val,
        "WaterLevel": water_val,
        "WaterTurbidity": turb_val,
    }


def on_commands(command: Command):
    print(f"{command.name} command was sent")

    if command.name == "SendData":
        iotc.send_telemetry(latest_telemetry)
        print(f"Telemetry sent successfully: {latest_telemetry}")

    command.reply()


iotc = IoTCClient(
    device_id,
    scopeId,
    IOTCConnectType.IOTC_CONNECT_DEVICE_KEY,
    device_key,
)

iotc.connect()
iotc.on(IOTCEvents.IOTC_COMMAND, on_commands)

iotc.send_property({
    "LastTurnedOn": time.time(),
    "LastCommandReceived": time.time(),
})

while iotc.is_connected():
    latest_telemetry = get_next_telemetry(step_idx)
    iotc.send_telemetry(latest_telemetry)
    print(f"[Step {step_idx}] Telemetry sent: {latest_telemetry}")
    step_idx += 1
    time.sleep(10)
# def on_commands(command: Command):

#      print(f"{command.name} command was sent")

#      if command.name == "SendData":
#           iotc.send_telemetry({

#          'WaterTemp': random.randint(0, 1),
#          'FoodDistance': random.randint(0, 1),
#          'WaterLevel': random.randint(0, 1)

#      })

#      print("Telemetry sent successfully")

#      command.reply()

 

# iotc = IoTCClient(

#      device_id,

#      scopeId,

#          IOTCConnectType.IOTC_CONNECT_DEVICE_KEY,

#          device_key)

  

# iotc.connect()

 
# iotc.on(IOTCEvents.IOTC_COMMAND, on_commands)


# iotc.send_property({

#      "LastTurnedOn": time.time(),
#      "LastCommandReceived": time.time()

# })

 

# while iotc.is_connected():

#      iotc.send_telemetry({

#           'WaterTemp': random.randint(65, 80),
#           'FoodDistance': random.randint(0, 1),
#           'WaterLevel': random.randint(0, 1)

#      })

#      time.sleep(10)