#include <SoftwareSerial.h>
#include <TinyGPS.h>
#include <LiquidCrystal_I2C.h>

// =====================================================
// PIN DEFINITIONS
// =====================================================

#define BUTTON_PIN 7
#define BUZZER_PIN 8
#define GREEN_LED  9
#define RED_LED    10

// =====================================================
// GPS
// GY-GPS6MV2 / NEO-6M
//
// GPS TX -> Arduino D4
// GPS RX -> Arduino D5 (optional)
// =====================================================

SoftwareSerial gpsSerial(4, 5);
TinyGPS gps;

// =====================================================
// LCD
// =====================================================

LiquidCrystal_I2C lcd(0x27, 16, 2);

// =====================================================
// EMERGENCY CONTACTS
// CHANGE / ADD NUMBERS HERE
// Use international format. Add or remove lines freely;
// the count is calculated automatically.
// =====================================================

const char* emergencyContacts[] = {
  "+2637XXXXXXXX",
  "+2637XXXXXXXX",
};

const int CONTACT_COUNT =
  sizeof(emergencyContacts) / sizeof(emergencyContacts[0]);

// Pause between consecutive SMS sends (SIM800L needs a breather)
const unsigned long SMS_GAP_DELAY = 2000;

// How long each emergency call rings before it is hung up
const unsigned long CALL_RING_TIME = 10000;

// Pause between consecutive calls
const unsigned long CALL_GAP_DELAY = 2000;

// =====================================================
// TIMING SETTINGS
// =====================================================

const unsigned long BUTTON_HOLD_TIME = 2000;
const unsigned long MODULE_CHECK_INTERVAL = 2000;
const unsigned long GPS_COMM_TIMEOUT = 3000;

// =====================================================
// MODULE STATUS
// =====================================================

bool gsmReady = false;
bool gpsReady = false;
bool systemReady = false;

// =====================================================
// BUTTON STATUS
// =====================================================

bool buttonWasPressed = false;
unsigned long buttonPressStart = 0;

// =====================================================
// TIMERS
// =====================================================

unsigned long lastGPSData = 0;
unsigned long lastModuleCheck = 0;

// =====================================================
// DISPLAY STATES
// =====================================================

enum DisplayState {

  DISPLAY_NONE,

  DISPLAY_READY,

  DISPLAY_GSM_ERROR,

  DISPLAY_GPS_ERROR,

  DISPLAY_BOTH_ERROR,

  DISPLAY_HOLD,

  DISPLAY_EMERGENCY,

  DISPLAY_CHECKING_GSM,

  DISPLAY_GETTING_GPS,

  DISPLAY_SENDING_SMS,

  DISPLAY_ALERT_SENT,

  DISPLAY_ALERT_FAILED
};

DisplayState currentDisplay = DISPLAY_NONE;


// =====================================================
// SETUP
// =====================================================

void setup() {

  // ---------------------------------------------------
  // BUTTON
  // ---------------------------------------------------

  pinMode(BUTTON_PIN, INPUT_PULLUP);


  // ---------------------------------------------------
  // BUZZER
  // ---------------------------------------------------

  pinMode(BUZZER_PIN, OUTPUT);

  noTone(BUZZER_PIN);


  // ---------------------------------------------------
  // LEDs
  // ---------------------------------------------------

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, HIGH);


  // ---------------------------------------------------
  // LCD
  // ---------------------------------------------------

  lcd.init();
  lcd.backlight();

  showStartup();


  // ---------------------------------------------------
  // GPS
  // ---------------------------------------------------

  gpsSerial.begin(9600);


  // ---------------------------------------------------
  // SIM800L
  // Hardware Serial
  // D0 = RX
  // D1 = TX
  // ---------------------------------------------------

  Serial.begin(9600);


  delay(1000);


  // Force first module check
  lastModuleCheck = 0;
}


// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

  // ---------------------------------------------------
  // ALWAYS PROCESS GPS
  // ---------------------------------------------------

  processGPS();


  // ---------------------------------------------------
  // READ BUTTON
  // ---------------------------------------------------

  bool buttonPressed =
    (digitalRead(BUTTON_PIN) == LOW);


  // ===================================================
  // BUTTON JUST PRESSED
  // ===================================================

  if (buttonPressed && !buttonWasPressed) {

    buttonWasPressed = true;

    buttonPressStart = millis();


    // Only allow emergency activation when
    // the system is ready.

    if (systemReady) {

      showHoldMessage();
    }
  }


  // ===================================================
  // BUTTON STILL BEING HELD
  // ===================================================

  if (buttonPressed && buttonWasPressed) {

    // Keep GPS alive
    processGPS();


    // Check if button has been held for 2 seconds

    if (systemReady &&
        millis() - buttonPressStart >= BUTTON_HOLD_TIME) {


      // Prevent the same press from
      // triggering emergency repeatedly.

      buttonWasPressed = false;


      // Trigger emergency

      emergencyAlert();


      // Force another module check afterwards

      lastModuleCheck = millis();
    }
  }


  // ===================================================
  // BUTTON RELEASED
  // ===================================================

  if (!buttonPressed && buttonWasPressed) {

    unsigned long pressDuration =
      millis() - buttonPressStart;


    buttonWasPressed = false;


    // -------------------------------------------------
    // SHORT PRESS
    // -------------------------------------------------

    if (pressDuration < BUTTON_HOLD_TIME) {

      // Immediately determine the correct
      // system state.

      checkModules();
    }
  }


  // ===================================================
  // IDLE MODULE MONITORING
  // ===================================================

  // Don't allow the module checker to overwrite
  // the HOLD BUTTON screen while the button is pressed.

  if (!buttonPressed &&
      millis() - lastModuleCheck >= MODULE_CHECK_INTERVAL) {

    lastModuleCheck = millis();

    checkModules();
  }
}


// =====================================================
// PROCESS GPS
// =====================================================

void processGPS() {

  while (gpsSerial.available()) {

    char c = gpsSerial.read();

    gps.encode(c);

    // GPS module is communicating
    lastGPSData = millis();
  }
}


// =====================================================
// CHECK BOTH MODULES
// =====================================================

void checkModules() {

  // Process GPS before checking GSM
  processGPS();


  // Check GPS communication
  checkGPSCommunication();


  // Check GSM
  checkGSMCommunication();


  // Process GPS again
  processGPS();


  // ===================================================
  // BOTH MODULES AVAILABLE
  // ===================================================

  if (gsmReady && gpsReady) {

    systemReady = true;

    showReady();

    return;
  }


  // ===================================================
  // MODULE FAILURE
  // ===================================================

  systemReady = false;


  if (!gsmReady && !gpsReady) {

    showBothError();

  }

  else if (!gsmReady) {

    showGSMError();

  }

  else if (!gpsReady) {

    showGPSError();
  }
}


// =====================================================
// CHECK GPS COMMUNICATION
// =====================================================

void checkGPSCommunication() {

  if (lastGPSData > 0 &&
      millis() - lastGPSData <= GPS_COMM_TIMEOUT) {

    gpsReady = true;

  }

  else {

    gpsReady = false;
  }
}


// =====================================================
// CHECK SIM800L
// =====================================================

void checkGSMCommunication() {

  gsmReady = false;


  // ---------------------------------------------------
  // TEST COMMUNICATION
  // ---------------------------------------------------

  clearSIM800Buffer();

  Serial.println("AT");

  String response =
    readSIM800Response(1000);


  if (response.indexOf("OK") < 0) {

    return;
  }


  // ---------------------------------------------------
  // CHECK SIM CARD
  // ---------------------------------------------------

  clearSIM800Buffer();

  Serial.println("AT+CPIN?");

  response =
    readSIM800Response(1000);


  if (response.indexOf("READY") < 0) {

    return;
  }


  // ---------------------------------------------------
  // CHECK NETWORK REGISTRATION
  // ---------------------------------------------------

  clearSIM800Buffer();

  Serial.println("AT+CREG?");

  response =
    readSIM800Response(1200);


  // Registered on home network

  if (response.indexOf("+CREG: 0,1") >= 0 ||
      response.indexOf("+CREG: 1,1") >= 0) {

    gsmReady = true;

    return;
  }


  // Registered while roaming

  if (response.indexOf("+CREG: 0,5") >= 0 ||
      response.indexOf("+CREG: 1,5") >= 0) {

    gsmReady = true;

    return;
  }


  gsmReady = false;
}


// =====================================================
// READ SIM800L RESPONSE
// =====================================================

String readSIM800Response(
  unsigned long timeout
) {

  String response = "";

  unsigned long start = millis();


  while (millis() - start < timeout) {

    while (Serial.available()) {

      char c = Serial.read();

      response += c;


      if (response.indexOf("OK") >= 0) {

        return response;
      }


      if (response.indexOf("ERROR") >= 0) {

        return response;
      }
    }


    // Keep GPS processing
    processGPS();
  }


  return response;
}


// =====================================================
// CLEAR SIM800L SERIAL BUFFER
// =====================================================

void clearSIM800Buffer() {

  while (Serial.available()) {

    Serial.read();
  }
}


// =====================================================
// EMERGENCY ALERT
// =====================================================

void emergencyAlert() {

  systemReady = false;


  // Turn off ready LED

  digitalWrite(GREEN_LED, LOW);

  digitalWrite(RED_LED, LOW);


  // ---------------------------------------------------
  // EMERGENCY MESSAGE
  // ---------------------------------------------------

  showEmergency();


  // ---------------------------------------------------
  // 5 SECOND BUZZER
  // ---------------------------------------------------

  unsigned long buzzerStart =
    millis();


  // 2 kHz tone
  // Works with passive piezo buzzers

  tone(BUZZER_PIN, 2000);


  while (millis() - buzzerStart < 5000) {

    processGPS();

    delay(10);
  }


  noTone(BUZZER_PIN);


  // ---------------------------------------------------
  // CHECK GSM
  // ---------------------------------------------------

  showCheckingGSM();


  checkGSMCommunication();


  if (!gsmReady) {

    failureIndicator();

    return;
  }


  // ---------------------------------------------------
  // GET GPS FIX
  // ---------------------------------------------------

  showGettingGPS();


  float latitude = 0;

  float longitude = 0;

  unsigned long age = 0;

  bool gpsFix = false;


  unsigned long gpsStart =
    millis();


  // Wait up to 20 seconds for GPS fix

  while (millis() - gpsStart < 20000) {

    processGPS();


    gps.f_get_position(
      &latitude,
      &longitude,
      &age
    );


    if (
      age < 5000 &&
      latitude != TinyGPS::GPS_INVALID_F_ANGLE &&
      longitude != TinyGPS::GPS_INVALID_F_ANGLE
    ) {

      gpsFix = true;

      break;
    }


    delay(10);
  }


  // ===================================================
  // CREATE SMS
  // ===================================================

  String message = "";


  message += "EMERGENCY ALERT - NEIGHBOURWATCH DEVICE!\n";

  message +=
    "Emergency button activated.\n";


  // ---------------------------------------------------
  // GPS AVAILABLE
  // ---------------------------------------------------

  if (gpsFix) {

    message += "Location:\n";


    message +=
      String(latitude, 6);

    message += ",";


    message +=
      String(longitude, 6);


    message += "\nMap:\n";


    message +=
      "https://maps.google.com/?q=";


    message +=
      String(latitude, 6);


    message += ",";


    message +=
      String(longitude, 6);
  }


  // ---------------------------------------------------
  // GPS NOT AVAILABLE
  // ---------------------------------------------------

  else {

    message +=
      "GPS LOCATION UNAVAILABLE.";
  }


  // ---------------------------------------------------
  // SEND SMS
  // ---------------------------------------------------

  int sentCount = 0;

  for (int i = 0; i < CONTACT_COUNT; i++) {

    showSendingSMS(i + 1, CONTACT_COUNT);

    // One retry per contact if the first attempt fails
    bool ok = sendSMS(emergencyContacts[i], message);

    if (!ok) {

      delay(1000);

      ok = sendSMS(emergencyContacts[i], message);
    }

    if (ok) {

      sentCount++;
    }

    // Small gap before the next recipient
    if (i < CONTACT_COUNT - 1) {

      unsigned long gapStart = millis();

      while (millis() - gapStart < SMS_GAP_DELAY) {

        processGPS();
      }
    }
  }


  // ---------------------------------------------------
  // CALL EVERY CONTACT (rings 10 s, then hangs up)
  // Calls are made even if an SMS failed.
  // ---------------------------------------------------

  for (int i = 0; i < CONTACT_COUNT; i++) {

    showCalling(i + 1, CONTACT_COUNT);

    callContact(emergencyContacts[i]);

    if (i < CONTACT_COUNT - 1) {

      unsigned long gapStart = millis();

      while (millis() - gapStart < CALL_GAP_DELAY) {

        processGPS();
      }
    }
  }


  // Success if at least one contact received the alert

  if (sentCount > 0) {

    successIndicator(sentCount, CONTACT_COUNT);
  }

  else {

    failureIndicator();
  }
}


// =====================================================
// SEND SMS
// =====================================================

bool sendSMS(const char* number, String message) {

  clearSIM800Buffer();


  // ---------------------------------------------------
  // SMS TEXT MODE
  // ---------------------------------------------------

  Serial.println("AT+CMGF=1");


  if (!waitForResponse("OK", 3000)) {

    return false;
  }


  // ---------------------------------------------------
  // SMS RECIPIENT
  // ---------------------------------------------------

  Serial.print("AT+CMGS=\"");

  Serial.print(number);

  Serial.println("\"");


  // Wait for >
  if (!waitForResponse(">", 5000)) {

    return false;
  }


  // ---------------------------------------------------
  // MESSAGE
  // ---------------------------------------------------

  Serial.print(message);


  // CTRL + Z
  Serial.write(26);


  // ---------------------------------------------------
  // WAIT FOR SMS RESULT
  // ---------------------------------------------------

  String response = "";

  unsigned long start =
    millis();


  while (millis() - start < 15000) {

    while (Serial.available()) {

      char c = Serial.read();

      response += c;


      // Successful SMS

      if (
        response.indexOf("+CMGS:") >= 0 &&
        response.indexOf("OK") >= 0
      ) {

        return true;
      }


      // SMS failed

      if (
        response.indexOf("ERROR") >= 0
      ) {

        return false;
      }
    }


    // Keep GPS alive

    processGPS();
  }


  return false;
}


// =====================================================
// CALL CONTACT
// Dials, rings for CALL_RING_TIME, then hangs up.
// Stops early if the call is answered/rejected/busy.
// =====================================================

void callContact(const char* number) {

  clearSIM800Buffer();


  // Voice call (the ";" is required for voice)

  Serial.print("ATD");

  Serial.print(number);

  Serial.println(";");


  String response = "";

  unsigned long start = millis();


  while (millis() - start < CALL_RING_TIME) {

    while (Serial.available()) {

      char c = Serial.read();

      response += c;
    }


    // Call ended by the other side before the timer

    if (response.indexOf("NO CARRIER") >= 0 ||
        response.indexOf("BUSY") >= 0 ||
        response.indexOf("NO ANSWER") >= 0 ||
        response.indexOf("ERROR") >= 0) {

      break;
    }


    // Keep GPS alive
    processGPS();
  }


  // Hang up / decline

  Serial.println("ATH");

  waitForResponse("OK", 2000);
}


// =====================================================
// WAIT FOR SIM800L RESPONSE
// =====================================================

bool waitForResponse(
  String expected,
  unsigned long timeout
) {

  String response = "";

  unsigned long start =
    millis();


  while (millis() - start < timeout) {

    while (Serial.available()) {

      char c = Serial.read();

      response += c;


      if (
        response.indexOf(expected) >= 0
      ) {

        return true;
      }


      if (
        response.indexOf("ERROR") >= 0
      ) {

        return false;
      }
    }


    // Keep GPS alive

    processGPS();
  }


  return false;
}


// =====================================================
// LCD: STARTUP
// =====================================================

void showStartup() {

  lcd.clear();

  lcd.setCursor(0, 0);

  lcd.print("Bjorn");

  lcd.setCursor(0, 1);

  lcd.print("INITIALISING");

  currentDisplay =
    DISPLAY_NONE;
}


// =====================================================
// LCD: READY
// =====================================================

void showReady() {

  // LED state

  digitalWrite(RED_LED, LOW);

  digitalWrite(GREEN_LED, HIGH);


  // IMPORTANT:
  // Always redraw READY.
  // This fixes the HOLD BUTTON screen
  // remaining after a short press.

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("ALERT");


  lcd.setCursor(0, 1);

  lcd.print("SYSTEM READY");


  currentDisplay =
    DISPLAY_READY;
}


// =====================================================
// LCD: HOLD BUTTON
// =====================================================

void showHoldMessage() {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("HOLD BUTTON");


  lcd.setCursor(0, 1);

  lcd.print("2 SEC = ALERT");


  currentDisplay =
    DISPLAY_HOLD;
}


// =====================================================
// LCD: GSM ERROR
// =====================================================

void showGSMError() {

  digitalWrite(GREEN_LED, LOW);

  digitalWrite(RED_LED, HIGH);


  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("SYSTEM NOT READY");


  lcd.setCursor(0, 1);

  lcd.print("GSM ERROR");


  currentDisplay =
    DISPLAY_GSM_ERROR;
}


// =====================================================
// LCD: GPS ERROR
// =====================================================

void showGPSError() {

  digitalWrite(GREEN_LED, LOW);

  digitalWrite(RED_LED, HIGH);


  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("SYSTEM NOT READY");


  lcd.setCursor(0, 1);

  lcd.print("GPS ERROR");


  currentDisplay =
    DISPLAY_GPS_ERROR;
}


// =====================================================
// LCD: BOTH ERROR
// =====================================================

void showBothError() {

  digitalWrite(GREEN_LED, LOW);

  digitalWrite(RED_LED, HIGH);


  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("SYSTEM NOT READY");


  lcd.setCursor(0, 1);

  lcd.print("GSM + GPS ERROR");


  currentDisplay =
    DISPLAY_BOTH_ERROR;
}


// =====================================================
// LCD: EMERGENCY
// =====================================================

void showEmergency() {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("!!! EMERGENCY !!!");


  lcd.setCursor(0, 1);

  lcd.print("ALERT ACTIVATED");


  currentDisplay =
    DISPLAY_EMERGENCY;
}


// =====================================================
// LCD: CHECKING GSM
// =====================================================

void showCheckingGSM() {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("CHECKING GSM...");


  lcd.setCursor(0, 1);

  lcd.print("PLEASE WAIT");


  currentDisplay =
    DISPLAY_CHECKING_GSM;
}


// =====================================================
// LCD: GETTING GPS
// =====================================================

void showGettingGPS() {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("GETTING GPS FIX");


  lcd.setCursor(0, 1);

  lcd.print("PLEASE WAIT");


  currentDisplay =
    DISPLAY_GETTING_GPS;
}


// =====================================================
// LCD: SENDING SMS
// =====================================================

void showSendingSMS(int current, int total) {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("SENDING SMS ");

  lcd.print(current);

  lcd.print("/");

  lcd.print(total);


  lcd.setCursor(0, 1);

  lcd.print("PLEASE WAIT");


  currentDisplay =
    DISPLAY_SENDING_SMS;
}


// =====================================================
// LCD: CALLING
// =====================================================

void showCalling(int current, int total) {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("CALLING ");

  lcd.print(current);

  lcd.print("/");

  lcd.print(total);


  lcd.setCursor(0, 1);

  lcd.print("PLEASE WAIT");


  currentDisplay =
    DISPLAY_SENDING_SMS;
}


// =====================================================
// SUCCESS
// =====================================================

void successIndicator(int sent, int total) {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("ALERT SENT");


  lcd.setCursor(0, 1);

  lcd.print(sent);

  lcd.print("/");

  lcd.print(total);

  lcd.print(" DELIVERED");


  currentDisplay =
    DISPLAY_ALERT_SENT;


  // ---------------------------------------------------
  // FLASH GREEN LED
  // ---------------------------------------------------

  for (int i = 0; i < 5; i++) {

    digitalWrite(GREEN_LED, HIGH);

    delay(400);


    digitalWrite(GREEN_LED, LOW);

    delay(400);
  }


  // Return to monitoring

  systemReady = false;

  currentDisplay =
    DISPLAY_NONE;

  lastModuleCheck =
    millis();
}


// =====================================================
// FAILURE
// =====================================================

void failureIndicator() {

  lcd.clear();


  lcd.setCursor(0, 0);

  lcd.print("ALERT FAILED");


  lcd.setCursor(0, 1);

  lcd.print("TRY AGAIN");


  currentDisplay =
    DISPLAY_ALERT_FAILED;


  // ---------------------------------------------------
  // FLASH RED LED
  // ---------------------------------------------------

  for (int i = 0; i < 10; i++) {

    digitalWrite(RED_LED, HIGH);

    delay(250);


    digitalWrite(RED_LED, LOW);

    delay(250);
  }


  // Return to monitoring

  systemReady = false;

  currentDisplay =
    DISPLAY_NONE;

  lastModuleCheck =
    millis();
}