# Firmware code note

The complete Arduino sketch is in [`firmware/NeighbourWatch_Panic_Alarm/NeighbourWatch_Panic_Alarm.ino`](../firmware/NeighbourWatch_Panic_Alarm/NeighbourWatch_Panic_Alarm.ino).

The shared contact numbers and fixed street address were replaced with placeholders/generic text before adding the sketch. Set real emergency contacts locally before use; do not commit private phone numbers or credentials.

The sketch expects these libraries in the Arduino IDE:

- TinyGPS
- LiquidCrystal_I2C
- SoftwareSerial (included with the Arduino AVR core)

The board and pin configuration are documented in the [wiring guide](wiring.md). Confirm the SIM800L voltage requirements and disconnect it from Nano pins D0/D1 during firmware upload if it interferes with USB serial.
