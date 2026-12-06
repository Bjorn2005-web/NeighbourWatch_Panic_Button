# Wiring and schematic guide

The wiring schematic below matches the current Arduino sketch. The two extracted diagrams provide a system overview and alert-flow reference.

![System overview](diagrams/system-overview.png)

![Firmware wiring schematic](diagrams/firmware-hardware.svg)

![Alert flow](diagrams/alert-flow.png)

## Pin assignments

| Device | Signal | Nano pin |
|---|---|---:|
| Panic button | Switch to GND, `INPUT_PULLUP` | D7 |
| Neo-6M GPS | TX to Arduino RX | D4 |
| Neo-6M GPS | RX from Arduino TX (optional) | D5 |
| Piezo buzzer | Signal | D8 |
| Green status LED | Through current-limiting resistor | D9 |
| Red status LED | Through current-limiting resistor | D10 |
| SIM800L | TX to Arduino RX | D0 / RX |
| SIM800L | RX from Arduino TX | D1 / TX |
| I2C LCD | SDA | A4 |
| I2C LCD | SCL | A5 |

Join the grounds of all modules and power supplies.

## Panic button

Connect one terminal of the normally-open button to D7 and the other terminal to GND. The sketch configures D7 with `INPUT_PULLUP`, so it reads HIGH while idle and LOW while pressed. The button must remain pressed for two seconds to trigger an alert.

## Neo-6M GPS

| Neo-6M | Nano |
|---|---|
| VCC | Supply supported by your GPS breakout |
| GND | Common GND |
| TX | D4 |
| RX | D5 (optional) |

The sketch starts GPS serial at 9600 baud using `SoftwareSerial(4, 5)`. Place the antenna where it has a clear view of the sky. The device can send an alert without a GPS fix, but the SMS will say the location is unavailable.

## SIM800L GSM

| SIM800L | Connection |
|---|---|
| VCC | Independent regulated supply, typically 3.7-4.2 V and capable of 2 A burst current |
| GND | Common GND |
| TX | Nano D0 / RX |
| RX | Nano D1 / TX, with level shifting if required |

The sketch uses the Nano hardware serial port (`Serial`) at 9600 baud. D0 and D1 are also connected to the USB serial interface; disconnect the SIM800L while uploading if it prevents programming. The GSM module needs an active SIM with network registration and airtime. Follow the specific breakout board's voltage and logic-level requirements.

## LCD

Connect a 16x2 I2C LCD to 5 V, GND, A4 (SDA), and A5 (SCL). The sketch expects I2C address `0x27`; adjust that address in the code if the LCD backpack uses a different one.

## LEDs and buzzer

Connect the green LED to D9 and the red LED to D10, each through a suitable current-limiting resistor (for example 330 ohms). Connect the piezo buzzer signal to D8 and its other terminal to GND. The sketch sounds the buzzer for five seconds at the start of an emergency alert; the LCD and LEDs report the eventual SMS result.

## Power and safety

- Do not power a SIM800L directly from the Nano 5 V pin. GSM transmission can draw high-current bursts and reset or damage an undersized supply.
- Use a regulated supply suitable for your SIM800L breakout and connect its ground to Nano GND.
- Add local bulk capacitance near the GSM module as recommended by its hardware documentation.
- Verify voltage compatibility for GPS, LCD, and GSM logic pins before connecting them.
- Do not test live alerts until the contact numbers have been configured and recipients know a test is being performed.

## Alert behavior

1. The firmware monitors the button and requires a two-second hold.
2. The buzzer sounds for five seconds.
3. The GSM modem is checked, then GPS is sampled for up to 20 seconds.
4. The sketch sends an SMS to each configured contact, retrying a failed send once.
5. It calls each contact and hangs up after ten seconds.
6. The LCD and LEDs indicate whether any SMS was sent successfully.

The sketch determines GPS-module communication by checking for received serial data. A communicating GPS module can still lack a satellite fix; in that case, the alert text reports that GPS location is unavailable.
