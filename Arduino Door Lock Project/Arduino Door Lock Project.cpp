#include <LiquidCrystal.h>
#include "rfid1.h"
#include <Servo.h>

const String authorizedID[] = { "A996D805", "B2C3D4E5" };
const int userCount = 2;
const String password = "yo123";

// Pins
const int redLED = 48;
const int greenLED = 51;
const int button = A3;
const int buzzer = A4;
const int servoPin = A5;

// Objects
Servo myServo;
LiquidCrystal lcd(2, 3, 4, 5, 6, 7);
RFID1 rfid;

// Global Variables
bool isLocked = true;
bool removeState = 0;
String banList[10];
int banCount = 0;
int invalidCount = 0;

void setup() {
    Serial.begin(9600);
    rfid.begin(8, 13, 11, 12, 10, 9);
    delay(200);
    rfid.init();

    lcd.begin(16, 2);
    displayState();

    pinMode(redLED, OUTPUT);
    pinMode(greenLED, OUTPUT);
    pinMode(button, INPUT_PULLUP);
    pinMode(buzzer, OUTPUT);

    myServo.attach(servoPin);
    myServo.write(0);
}

void loop() {
    String scannedID = "";
    int usedSerial = 0;
    // Doorbell Button
    if (digitalRead(button) == LOW) {
        doorBell();
    }

    //Emergency Mode
    if (invalidCount >= 5) {
        Serial.println("Emergency Mode!");
        Serial.println("");
        emergencyMode();
    }

    //Read Serial Input
    if (Serial.available() > 0) {
        readSerial(usedSerial, scannedID);
    }

    // Scan RFID Card
    uchar str[MAX_LEN];
    uchar status = rfid.request(PICC_REQIDL, str);
    if (status != MI_OK) {
        return;
    }

    status = rfid.anticoll(str);
    if (status == MI_OK) {
        scanID(str, scannedID);
    }

    // Process ID
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("ID: " + scannedID);
    bool foundMatch = false;
    for (int i = 0; i < userCount; i++) {
        if (scannedID == authorizedID[i]) {
            foundMatch = true;
            break;
        }
    }

    if (foundMatch) {
        //Check if ID is banned
        if (banCount == 0) {
            accessGranted(scannedID, usedSerial);
        }
        else {
            for (int i = 0; i < banCount; ++i) {
                Serial.println(banList[i]);
                if (scannedID == banList[i]) {
                    invalidCount += 5;
                    Serial.println("Banned card ID: " + banList[i] + " was scanned");
                    accessDenied(scannedID, usedSerial, password);
                    break;
                }
                accessGranted(scannedID, usedSerial);
            }
        }
    }
    else {
        ++invalidCount;
        accessDenied(scannedID, usedSerial, password);
    }

    delay(1000);
    displayState();

    rfid.halt();
}

//Functions
void displayState() {
    lcd.clear();
    lcd.print("Ready to Scan");
    lcd.setCursor(0, 1);
    lcd.print(isLocked ? "Status: Locked" : "Status: Unlocked");
}

void doorBell() {
    lcd.clear();
    lcd.print("Ring...Ring...");
    tone(buzzer, 1000, 400);
    delay(500);
    tone(buzzer, 800, 500);
    delay(500);
    displayState();
}

void emergencyMode() {
    lcd.clear();
    lcd.print("Emergency Mode!");
    for (int i = 0; i < 3; ++i) { //adjustable number of beeps
        digitalWrite(redLED, HIGH);
        tone(buzzer, 1000, 400);
        delay(500);
        digitalWrite(redLED, LOW);
    }
    invalidCount = 0;
    displayState();
}

void removeID(String banList[], int cardNumber) {
    ++banCount;
    removeState = 0;
    for (int i = 0; i < banCount; ++i) {
        if (banList[i] == "") {
            banList[i] = authorizedID[cardNumber - 1];
            Serial.print("ID: ");
            Serial.print(banList[i]);
            Serial.println(" has been banned!");
        }
    }
}

void readSerial(int usedSerial, String scannedID) {
    String input = Serial.readStringUntil('\n');
    usedSerial = 1;
    Serial.println();

    if (input == "remove") {
        if (removeState == 0) {
            removeState = 1;
            Serial.println("Removing next input ID from access");
        }
        else {
            removeState = 0;
            Serial.println("No longer removing next input");
        }
    }
    else if (removeState == 1) {
        int cardNumber = input.toInt();
        removeID(banList, cardNumber);
    }
    else if (input == password) {
        lcd.setCursor(0, 1);
        lcd.print("Access Granted!");
        accessGranted(scannedID, usedSerial);
        delay(1000);
        displayState();
    }
    else {
        accessDenied(scannedID, usedSerial, input);
        delay(1000);
        displayState();
    }
}

void scanID(uchar* str, String& scannedID) {
    for (int i = 0; i < 4; i++) {
        if (str[i] < 0x10) {
            scannedID += "0";
        }
        scannedID += String(str[i], HEX);
    }
    scannedID.toUpperCase();
}

void accessGranted(String scannedID, int usedSerial) {
    if (usedSerial) {
        Serial.println("Correct Password!");
        Serial.print("Serial Input: ");
        Serial.println(password);
    }
    else {
        Serial.println("Valid ID: ");
        Serial.println(scannedID);
    }

    digitalWrite(greenLED, HIGH);
    tone(buzzer, 1500, 150);
    toggleLock();
    digitalWrite(greenLED, LOW);
}

void accessDenied(String scannedID, int usedSerial, String serialInput) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Access Denied!");

    if (usedSerial) {
        Serial.println("Incorrect Password!");
        Serial.print("Serial Input: ");
        Serial.println(serialInput);
        Serial.println("Please Try Again!");
        Serial.println();
    }
    else {
        Serial.println("Invalid ID: ");
        Serial.println(scannedID);
        Serial.println();
    }

    digitalWrite(redLED, HIGH);
    tone(buzzer, 300, 200);
    delay(200);
    tone(buzzer, 300, 200);
    delay(200);
    digitalWrite(redLED, LOW);
}

void toggleLock() {
    if (isLocked) {
        lcd.clear();
        lcd.print("Unlocking Door...");
        Serial.println("Unlocking Door...");
        Serial.println();

        myServo.write(180);
        isLocked = false;
    }
    else {
        lcd.clear();
        lcd.print("Locking Door...");
        Serial.println("Locking Door...");
        Serial.println();

        myServo.write(0);
        isLocked = true;
    }
    delay(200);
}