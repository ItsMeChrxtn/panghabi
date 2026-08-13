#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>

#define NUM_SENSORS 4

LiquidCrystal_I2C lcd(0x27, 16, 4);

// FIX LCD 16x4
byte rowOffset16x4[] = {0x00, 0x40, 0x10, 0x50};

// ULTRASONIC - SEPARATE TRIG/ECHO
const int trigPins[NUM_SENSORS] = {2, 4, 6, 8};
const int echoPins[NUM_SENSORS] = {3, 5, 7, 9};

// BUZZERS
const int buzzer1 = 10;
const int buzzer2 = 11;

// DETECTION: less than 15cm = detected
const int thresholdDistance = 15;

bool waitRelease = false;

// KEYPAD 3x2 MODE
// 1 2 3 = Pattern select
// 4 = Start, 5 = Stop, 6 = Back
const byte ROWS = 2;
const byte COLS = 3;

char keys[ROWS][COLS] = {
  {'1', '2', '3'},
  {'4', '5', '6'}
};

byte rowPins[ROWS] = {12, 13};
byte colPins[COLS] = {A0, A1, A2};

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

enum SystemState {
  MENU_STATE,
  GUIDE_STATE,
  RUN_STATE
};

SystemState currentState = MENU_STATE;

// PATTERNS
const int pattern1[] = {1, 3, 2, 4};
const int pattern2[] = {1, 2, 3, 4};
const int pattern3[] = {4, 3, 2, 1, 4, 1, 2, 3, 4, 1};

const int* activePattern = nullptr;
int activePatternLength = 0;

int selectedPattern = 0;
int currentStep = 0;

// LCD
void lcdSetCursor16x4(byte col, byte row) {
  lcd.command(0x80 | (col + rowOffset16x4[row]));
}

void lcdPrintLine(byte row, String text) {
  lcdSetCursor16x4(0, row);
  lcd.print("                ");
  lcdSetCursor16x4(0, row);

  if (text.length() > 16) text = text.substring(0, 16);
  lcd.print(text);
}

// SENSOR
long readDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);

  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) return 999;

  return duration * 0.034 / 2;
}

bool isPedalDetected(int i) {
  long d1 = readDistance(trigPins[i], echoPins[i]);
  delay(10);
  long d2 = readDistance(trigPins[i], echoPins[i]);

  return (d1 > 1 && d1 < thresholdDistance &&
          d2 > 1 && d2 < thresholdDistance);
}

bool allReleased() {
  for (int i = 0; i < NUM_SENSORS; i++) {
    if (isPedalDetected(i)) return false;
  }
  return true;
}

// BUZZER
void buzOff() {
  digitalWrite(buzzer1, LOW);
  digitalWrite(buzzer2, LOW);
}

void beepError() {
  digitalWrite(buzzer1, HIGH);
  digitalWrite(buzzer2, HIGH);
  delay(150);
  buzOff();
}

void beepCorrect() {
  digitalWrite(buzzer1, HIGH);
  delay(50);
  digitalWrite(buzzer1, LOW);
}

// UI
void showMenu() {
  lcd.clear();
  lcdPrintLine(0, "Select Pattern");
  lcdPrintLine(1, "1 Plain");
  lcdPrintLine(2, "2 Zigzag");
  lcdPrintLine(3, "3 Diamond");
}

void showGuide(int p) {
  lcd.clear();

  if (p == 1) {
    lcdPrintLine(0, "P1 Plain");
    lcdPrintLine(1, "1-3-2-4");
  }
  else if (p == 2) {
    lcdPrintLine(0, "P2 Zigzag");
    lcdPrintLine(1, "1-2-3-4");
  }
  else if (p == 3) {
    lcdPrintLine(0, "P3 Diamond");
    lcdPrintLine(1, "4-3-2-1");
  }

  lcdPrintLine(3, "4Go 6Back");
}

void showStep() {
  lcd.clear();
  lcdPrintLine(0, "P" + String(selectedPattern));
  lcdPrintLine(1, "Step " + String(currentStep + 1) + "/" + String(activePatternLength));
  lcdPrintLine(2, "Next: " + String(activePattern[currentStep]));
  lcdPrintLine(3, "5 Stop");
}

// PATTERN
void startPattern(int p) {
  currentStep = 0;
  waitRelease = false;
  buzOff();

  if (p == 1) {
    activePattern = pattern1;
    activePatternLength = sizeof(pattern1) / sizeof(pattern1[0]);
  }
  else if (p == 2) {
    activePattern = pattern2;
    activePatternLength = sizeof(pattern2) / sizeof(pattern2[0]);
  }
  else if (p == 3) {
    activePattern = pattern3;
    activePatternLength = sizeof(pattern3) / sizeof(pattern3[0]);
  }

  showStep();
}

void stopPattern() {
  activePattern = nullptr;
  activePatternLength = 0;
  selectedPattern = 0;
  currentStep = 0;
  waitRelease = false;

  buzOff();
  showMenu();
  currentState = MENU_STATE;
}

void runPattern() {
  if (activePattern == nullptr) return;

  if (waitRelease) {
    if (allReleased()) {
      waitRelease = false;
    }
    return;
  }

  int expected = activePattern[currentStep];

  for (int i = 0; i < NUM_SENSORS; i++) {
    if (isPedalDetected(i)) {
      int pressed = i + 1;

      if (pressed == expected) {
        beepCorrect();

        currentStep++;
        if (currentStep >= activePatternLength) {
          currentStep = 0;
        }

        showStep();
        waitRelease = true;
        return;
      }
      else {
        beepError();
        waitRelease = true;
        return;
      }
    }
  }
}

// SETUP
void setup() {
  Serial.begin(9600);

  for (int i = 0; i < NUM_SENSORS; i++) {
    pinMode(trigPins[i], OUTPUT);
    pinMode(echoPins[i], INPUT);
    digitalWrite(trigPins[i], LOW);
  }

  pinMode(buzzer1, OUTPUT);
  pinMode(buzzer2, OUTPUT);
  buzOff();

  lcd.init();
  lcd.backlight();
  lcd.clear();

  showMenu();
}

// LOOP
void loop() {
  char key = keypad.getKey();

  if (currentState == MENU_STATE) {
    if (key == '1' || key == '2' || key == '3') {
      selectedPattern = key - '0';
      showGuide(selectedPattern);
      currentState = GUIDE_STATE;
    }
  }

  else if (currentState == GUIDE_STATE) {
    if (key == '4') {
      startPattern(selectedPattern);
      currentState = RUN_STATE;
    }
    else if (key == '6') {
      showMenu();
      currentState = MENU_STATE;
    }
  }

  else if (currentState == RUN_STATE) {
    if (key == '5') {
      stopPattern();
      return;
    }

    runPattern();
  }
}