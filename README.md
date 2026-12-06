# NeighbourWatch Panic Alarm

An Arduino-based emergency panic button for low-cost community alerting. Holding the button for two seconds starts an alert sequence that:

1. Sounds the buzzer for five seconds.
2. Checks the SIM800L and waits up to 20 seconds for a fresh GPS fix.
3. Builds an SMS with coordinates and a Google Maps link, or reports that GPS is unavailable.
4. Sends the SMS to each configured contact, retrying once after a failed attempt.
5. Calls each contact and hangs up after ten seconds.
6. Shows the outcome on the LCD and status LEDs.

The device is designed to operate without Wi-Fi. It requires GPS satellite reception and mobile-network coverage.

## How the button works

The panic button is connected to Arduino Nano digital pin 7. The input uses the Arduino's internal pull-up resistor:

- **Button not pressed:** pin 7 reads HIGH.
- **Button pressed:** pin 7 is connected to GROUND and reads LOW.
- **Valid GPS fix:** the firmware creates an SMS containing coordinates and a Google Maps link.
- **No GPS fix:** the firmware sends an SMS stating that GPS location is unavailable.
- **SMS accepted by GSM modem:** the LCD and green LED indicate success.
- **SMS or GSM failure:** the LCD and red LED indicate failure.

The button must be held for two seconds to prevent accidental activation.

## Hardware

| Component | Arduino connection | Purpose |
|---|---|---|
| Arduino Nano | Main controller | Runs button, GPS, GSM, and buzzer logic |
| Neo-6M GPS | Software serial D4 RX / D5 TX | Receives NMEA location data |
| SIM800L GSM | Hardware serial D0 RX / D1 TX | Sends SMS and calls contacts |
| Panic button | D7 and GND | Starts the alert when held for two seconds |
| Piezo buzzer | D8 and GND | Sounds for five seconds when an alert is triggered |
| Green / red LEDs | D9 / D10 | Ready and alert-status indicators |
| 16x2 I2C LCD | A4 SDA / A5 SCL | Shows device status and alert progress |
| Power supply | 5 V or appropriate regulated supply | Powers the system and modules |

## Wiring diagram

![Firmware wiring schematic](docs/diagrams/firmware-hardware.svg)

The wiring guide and extracted system/alert-flow diagrams are in [Wiring and schematic guide](docs/wiring.md).

### Important electrical notes

- Do **not** connect the Arduino 5 V output directly to the SIM800L's supply unless it can provide enough current. The SIM800L can draw several amperes in bursts.
- Use a regulated supply rated for at least 2 A, with a large low-ESR capacitor across the SIM800L supply pins.
- Share a common ground between the Arduino, GPS module, SIM800L module, and power supply.
- Use a voltage divider or level converter on Arduino-to-SIM800L connections if required by the selected SIM800L breakout board.
- The GPS and SIM800L antennas must be suitable for the intended modules and placed away from enclosed metal surfaces.
- Insert an active SIM card with credit and roaming/network capability before testing.

## Pin configuration

| Function | Pin |
|---|---:|
| Panic button | D7 |
| GPS RX | D4 |
| GPS TX | D5 |
| Piezo buzzer | D8 |
| Green LED | D9 |
| Red LED | D10 |
| SIM800L RX | D0 |
| SIM800L TX | D1 |
| LCD SDA | A4 |
| LCD SCL | A5 |

The firmware uses the Nano's hardware serial pins D0/D1 for the SIM800L. These pins are also shared with USB serial, so disconnect the GSM module while uploading firmware if it interferes with programming.

## Alert sequence

1. The device starts GPS and GSM serial communication.
2. The firmware reads the panic button continuously.
3. A press triggers only after the button is held for two seconds.
4. The buzzer sounds for five seconds.
5. The firmware checks the GSM module, then samples GPS for up to 20 seconds.
6. A message is created:

   ```text
   EMERGENCY ALERT
   Emergency button activated.
   Location: -18.000000,32.000000
   Map: https://maps.google.com/?q=-18.000000,32.000000
   ```

7. The SIM800L receives SMS configuration and recipient AT commands.
8. The SMS is sent to every configured emergency contact, with one retry for failed sends.
9. The firmware calls each contact for up to ten seconds.
10. The LCD and LEDs indicate whether any SMS was sent successfully.

The example coordinates above are placeholders. GPS hardware determines the real location. A missing GPS fix does not prevent an SMS; the message states that location is unavailable.

## Response timing

The report sets a 30-second target, but the current firmware may take longer: it can wait 20 seconds for GPS, retry SMS sends, and place a 10-second call to each contact. Actual duration also depends on GSM response time and the number of contacts.

## Software libraries

The firmware stack is:

- Arduino core for Arduino Nano.
- `TinyGPS` for Neo-6M NMEA parsing.
- `SoftwareSerial` for GPS communication.
- `LiquidCrystal_I2C` for the 16x2 status display.
- Arduino `tone()` and `noTone()` for buzzer operation.
- SIM800 AT commands for SMS and voice calls over the hardware serial port.

The complete sketch is in [`firmware/NeighbourWatch_Panic_Alarm/NeighbourWatch_Panic_Alarm.ino`](firmware/NeighbourWatch_Panic_Alarm/NeighbourWatch_Panic_Alarm.ino). The code-paste note is at [`docs/firmware-paste-note.md`](docs/firmware-paste-note.md).

## Testing plan

| Test | Expected result |
|---|---|
| Button held for two seconds | Alert sequence starts once |
| Valid GPS fix | Latitude, longitude, and Maps link are generated |
| GPS unavailable | Device sends an alert stating that location is unavailable |
| SMS transmission | Modem reports SMS submission result |
| GSM unreachable | LCD and red LED indicate failure |
| Short button press | No alert is triggered |
| Power interruption | SIM800L remains protected from voltage drop and is retried safely |
| Buzzer | Sounds for five seconds when emergency alert is triggered |

## Safety and privacy

- Do not place the SMS recipient on the public internet or in publicly committed configuration files.
- Store real emergency numbers in local firmware configuration only.
- Set a controlled test number before testing; do not test against unconfirmed or production emergency contacts.
- Inform all recipients before live testing.
- GPS location and emergency messages are sensitive personal data.
- The SIM800L voice-call behavior should comply with local emergency-service laws. It is not a replacement for calling an official emergency number.

## Repository contents

- `README.md` - project overview and operation guide.
- `docs/wiring.md` - detailed wiring and schematic notes.
- `docs/firmware-paste-note.md` - note describing the pasted firmware and safe configuration.
- `docs/diagrams/firmware-hardware.svg` - wiring schematic matching the pasted firmware.
- `docs/diagrams/alert-flow.png` - extracted firmware flowchart.
- `docs/diagrams/system-overview.png` - extracted system overview.
- `firmware/NeighbourWatch_Panic_Alarm/NeighbourWatch_Panic_Alarm.ino` - Arduino firmware sketch.

The shared sketch uses placeholder contact numbers and a generic location label. Replace these locally before deploying the device.