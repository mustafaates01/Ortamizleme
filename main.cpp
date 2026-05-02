#include <Arduino.h>

#define TEMP_PIN PA0
#define LIGHT_PIN PA1

#define FAN_PIN PA6
#define LED_PIN PA8
#define BUTTON_PIN PA9

#define SDA_PIN PB7
#define SCL_PIN PB6

#define MPU_ADDR 0x68
#define OLED_ADDR 0x3C

bool systemMode = true;
bool lastButton = HIGH;

int temperature = 0;
int lightValue = 0;
int fanPWM = 0;
bool motionDetected = false;

unsigned long lastRead = 0;
int pwmCounter = 0;

// -------- I2C --------

void i2cDelay() { delayMicroseconds(5); }

void sdaHigh() { pinMode(SDA_PIN, INPUT_PULLUP); }
void sdaLow() { pinMode(SDA_PIN, OUTPUT); digitalWrite(SDA_PIN, LOW); }

void sclHigh() { pinMode(SCL_PIN, INPUT_PULLUP); }
void sclLow() { pinMode(SCL_PIN, OUTPUT); digitalWrite(SCL_PIN, LOW); }

void i2cStart() {
  sdaHigh(); sclHigh(); i2cDelay();
  sdaLow(); i2cDelay();
  sclLow();
}

void i2cStop() {
  sdaLow(); sclHigh(); i2cDelay();
  sdaHigh();
}

void i2cWrite(byte data) {
  for (int i = 0; i < 8; i++) {
    if (data & 0x80) sdaHigh(); else sdaLow();
    sclHigh(); i2cDelay(); sclLow();
    data <<= 1;
  }
  sdaHigh(); sclHigh(); i2cDelay(); sclLow();
}

byte i2cRead(bool ack) {
  byte data = 0;
  sdaHigh();
  for (int i = 0; i < 8; i++) {
    data <<= 1;
    sclHigh();
    if (digitalRead(SDA_PIN)) data |= 1;
    sclLow();
  }
  if (ack) sdaLow(); else sdaHigh();
  sclHigh(); i2cDelay(); sclLow();
  sdaHigh();
  return data;
}

// -------- OLED --------

void oledCmd(byte c) {
  i2cStart();
  i2cWrite(OLED_ADDR << 1);
  i2cWrite(0x00);
  i2cWrite(c);
  i2cStop();
}

void oledData(byte d) {
  i2cStart();
  i2cWrite(OLED_ADDR << 1);
  i2cWrite(0x40);
  i2cWrite(d);
  i2cStop();
}

void oledInit() {
  delay(100);

  oledCmd(0xAE);
  oledCmd(0xD5); oledCmd(0x80);
  oledCmd(0xA8); oledCmd(0x3F);
  oledCmd(0xD3); oledCmd(0x00);
  oledCmd(0x40);
  oledCmd(0x8D); oledCmd(0x14);
  oledCmd(0x20); oledCmd(0x00);
  oledCmd(0xA1);
  oledCmd(0xC8);
  oledCmd(0xDA); oledCmd(0x12);
  oledCmd(0x81); oledCmd(0xCF);
  oledCmd(0xD9); oledCmd(0xF1);
  oledCmd(0xDB); oledCmd(0x40);
  oledCmd(0xA4);
  oledCmd(0xA6);
  oledCmd(0xAF);
}

void oledClear() {
  for (int page = 0; page < 8; page++) {
    oledCmd(0xB0 + page);
    oledCmd(0x00);
    oledCmd(0x10);
    for (int i = 0; i < 128; i++) oledData(0x00);
  }
}

void oledSetCursor(int page, int col) {
  oledCmd(0xB0 + page);
  oledCmd(0x00 + (col & 0x0F));
  oledCmd(0x10 + ((col >> 4) & 0x0F));
}

void oledClearPage(int page) {
  oledSetCursor(page, 0);
  for (int i = 0; i < 128; i++) oledData(0x00);
}

void oledSend5(byte a, byte b, byte c, byte d, byte e) {
  oledData(a); oledData(b); oledData(c); oledData(d); oledData(e);
  oledData(0x00);
}

void oledChar(char c) {
  switch (c) {
    case '0': oledSend5(0x3E,0x51,0x49,0x45,0x3E); break;
    case '1': oledSend5(0x00,0x42,0x7F,0x40,0x00); break;
    case '2': oledSend5(0x42,0x61,0x51,0x49,0x46); break;
    case '3': oledSend5(0x21,0x41,0x45,0x4B,0x31); break;
    case '4': oledSend5(0x18,0x14,0x12,0x7F,0x10); break;
    case '5': oledSend5(0x27,0x45,0x45,0x45,0x39); break;
    case '6': oledSend5(0x3C,0x4A,0x49,0x49,0x30); break;
    case '7': oledSend5(0x01,0x71,0x09,0x05,0x03); break;
    case '8': oledSend5(0x36,0x49,0x49,0x49,0x36); break;
    case '9': oledSend5(0x06,0x49,0x49,0x29,0x1E); break;

    case 'A': oledSend5(0x7E,0x11,0x11,0x11,0x7E); break;
    case 'D': oledSend5(0x7F,0x41,0x41,0x22,0x1C); break;
    case 'E': oledSend5(0x7F,0x49,0x49,0x49,0x41); break;
    case 'F': oledSend5(0x7F,0x09,0x09,0x09,0x01); break;
    case 'G': oledSend5(0x3E,0x41,0x49,0x49,0x7A); break;
    case 'H': oledSend5(0x7F,0x08,0x08,0x08,0x7F); break;
    case 'I': oledSend5(0x00,0x41,0x7F,0x41,0x00); break;
    case 'L': oledSend5(0x7F,0x40,0x40,0x40,0x40); break;
    case 'M': oledSend5(0x7F,0x02,0x0C,0x02,0x7F); break;
    case 'N': oledSend5(0x7F,0x04,0x08,0x10,0x7F); break;
    case 'O': oledSend5(0x3E,0x41,0x41,0x41,0x3E); break;
    case 'P': oledSend5(0x7F,0x09,0x09,0x09,0x06); break;
    case 'S': oledSend5(0x46,0x49,0x49,0x49,0x31); break;
    case 'T': oledSend5(0x01,0x01,0x7F,0x01,0x01); break;
    case 'U': oledSend5(0x3F,0x40,0x40,0x40,0x3F); break;
    case 'Y': oledSend5(0x07,0x08,0x70,0x08,0x07); break;

    case ':': oledSend5(0x00,0x36,0x36,0x00,0x00); break;
    case ' ': oledSend5(0x00,0x00,0x00,0x00,0x00); break;
    default:  oledSend5(0x00,0x00,0x00,0x00,0x00); break;
  }
}

void oledPrint(const char* text) {
  while (*text) {
    oledChar(*text++);
  }
}

void updateOLEDTask() {
  static unsigned long lastOled = 0;
  static int line = 0;

  if (millis() - lastOled < 80) return;
  lastOled = millis();

  char buf[22];

  if (line == 0) {
    oledClearPage(0);
    oledSetCursor(0, 0);
    snprintf(buf, sizeof(buf), "MODE:%s", systemMode ? "AUTO" : "OFF");
    oledPrint(buf);
  }

  else if (line == 1) {
    oledClearPage(2);
    oledSetCursor(2, 0);
    snprintf(buf, sizeof(buf), "TEMP:%d", temperature);
    oledPrint(buf);
  }

  else if (line == 2) {
    oledClearPage(4);
    oledSetCursor(4, 0);
    snprintf(buf, sizeof(buf), "LIGHT:%d FAN:%d", lightValue, fanPWM);
    oledPrint(buf);
  }

  else if (line == 3) {
    oledClearPage(6);
    oledSetCursor(6, 0);
    snprintf(buf, sizeof(buf), "MOTION:%s", motionDetected ? "YES" : "NO");
    oledPrint(buf);
  }

  line++;
  if (line > 3) line = 0;
}

// -------- MPU --------

void mpuWrite(byte reg, byte val) {
  i2cStart();
  i2cWrite(MPU_ADDR << 1);
  i2cWrite(reg);
  i2cWrite(val);
  i2cStop();
}

int16_t mpuRead16(byte reg) {
  i2cStart();
  i2cWrite(MPU_ADDR << 1);
  i2cWrite(reg);

  i2cStart();
  i2cWrite((MPU_ADDR << 1) | 1);

  byte h = i2cRead(true);
  byte l = i2cRead(false);

  i2cStop();
  return (h << 8) | l;
}

// -------- Sensors --------

void readSensors() {
  temperature = map(analogRead(TEMP_PIN), 0, 1023, 0, 50);
  lightValue = analogRead(LIGHT_PIN);

  int16_t ax = mpuRead16(0x3B);
  int16_t ay = mpuRead16(0x3D);
  int16_t az = mpuRead16(0x3F);

  long motion = abs(ax) + abs(ay) + abs(az);
  motionDetected = motion > 25000;
}

// -------- Control --------

void controlSystem() {
  if (systemMode && temperature > 30) {
    fanPWM = map(temperature, 30, 50, 80, 255);
  } else {
    fanPWM = 0;
  }

  digitalWrite(LED_PIN, systemMode && motionDetected);
}

// -------- PWM --------

void softwarePWM() {
  pwmCounter++;
  if (pwmCounter > 255) pwmCounter = 0;

  digitalWrite(FAN_PIN, pwmCounter < fanPWM);
  delayMicroseconds(100);
}

// -------- Setup --------

void setup() {
  Serial.begin(9600);

  pinMode(LED_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  oledInit();
  oledClear();

  mpuWrite(0x6B, 0x00);

  Serial.println("System Started");
}

// -------- Loop --------

void loop() {
  softwarePWM();

  bool btn = digitalRead(BUTTON_PIN);

  if (lastButton == HIGH && btn == LOW) {
    systemMode = !systemMode;
    delay(200);
  }

  lastButton = btn;

  if (millis() - lastRead >= 1000) {
    lastRead = millis();

    readSensors();
    controlSystem();

    Serial.print("MODE:");
    Serial.print(systemMode ? "AUTO" : "OFF");

    Serial.print(" TEMP:");
    Serial.print(temperature);

    Serial.print(" LIGHT:");
    Serial.print(lightValue);

    Serial.print(" FAN:");
    Serial.print(fanPWM);

    Serial.print(" MOTION:");
    Serial.println(motionDetected ? "YES" : "NO");
  }

  updateOLEDTask();
}