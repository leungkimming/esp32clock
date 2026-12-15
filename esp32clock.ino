#include <Wire.h>
#include "RTClib.h"
#include "Adafruit_SHT4x.h"
#include <TM1637Display.h>
#include <Keyboard.h>
// The onboard LED on the CJMCU Beetle (ATmega32U4) is connected to Pin 13
const int ledPin = 13;
// True I2C pins (PCF8563 + SHT45)
// remarked for CJMCU Beetle Arduino Leonardo / AVR has fixed i2c pins, just Wire.begin(), no need for SDA/SCL

// TM1637 2-wire pins (Separate from I2C!) for CJMCU Beetle
#define TM1637_CLK 14 //MI
#define TM1637_DIO 16 //MO

// Hi Wonder i2c address and command register
#define HIWONDER_ADDR 0x34
#define HIWONDER_COMMAND_REG 0x64

sensors_event_t humidity, temp;
unsigned long pctime = 0;
uint32_t lastTimeSync = 0;
uint32_t lastSyncAttemptTime = 0;
RTC_PCF8563 rtc;
Adafruit_SHT4x sht4 = Adafruit_SHT4x();
TM1637Display display(TM1637_CLK, TM1637_DIO);
const uint32_t I2C_TIMEOUT_US = 25000;

// Custom 7-segment characters for degree symbol (°) and 'H'
const uint8_t SEG_DEGREE = SEG_A | SEG_B | SEG_F | SEG_G;               // °
const uint8_t SEG_H      = SEG_B | SEG_C | SEG_E | SEG_F | SEG_G;       // H

void recoverI2cDevices() {
  Serial.println("I2C recovery");
  Wire.begin();
  Wire.setWireTimeout(I2C_TIMEOUT_US, true);
  Wire.clearWireTimeoutFlag();

  bool rtcReady = rtc.begin(&Wire);
  bool rtcTimedOut = Wire.getWireTimeoutFlag();
  Wire.clearWireTimeoutFlag();
  if (rtcReady && !rtcTimedOut) {
    rtc.start();
    rtcTimedOut = Wire.getWireTimeoutFlag();
    Wire.clearWireTimeoutFlag();
  }

  bool shtReady = sht4.begin(&Wire);
  bool shtTimedOut = Wire.getWireTimeoutFlag();
  if (shtReady && !shtTimedOut) {
    sht4.setPrecision(SHT4X_HIGH_PRECISION);
    sht4.setHeater(SHT4X_NO_HEATER);
  }

  if (!rtcReady || rtcTimedOut || !shtReady || shtTimedOut) {
    Serial.println("I2C recovery incomplete");
  }
  Wire.clearWireTimeoutFlag();
}

bool readRtc(DateTime &now) {
  Wire.clearWireTimeoutFlag();
  now = rtc.now();
  bool timedOut = Wire.getWireTimeoutFlag();
  bool valid = now.year() >= 2000 && now.year() <= 2099 &&
               now.month() >= 1 && now.month() <= 12 &&
               now.day() >= 1 && now.day() <= 31 &&
               now.hour() < 24 && now.minute() < 60 && now.second() < 60;
  if (timedOut || !valid) {
    recoverI2cDevices();
    return false;
  }
  return true;
}

bool readSht4() {
  Wire.clearWireTimeoutFlag();
  bool readSucceeded = sht4.getEvent(&humidity, &temp);
  bool timedOut = Wire.getWireTimeoutFlag();
  if (!readSucceeded || timedOut) {
    recoverI2cDevices();
    return false;
  }
  return true;
}


void blink(int times) {
  for (int i=times; i > 0; i--) {
    digitalWrite(ledPin,HIGH);
    delay(100);
    digitalWrite(ledPin,LOW);
    delay(100);
  }
  delay(400);
}

uint8_t readSerialTimeSync() {
  if (Serial.available() > 0) {
    if (Serial.peek() == 'T') {
      Serial.read(); // Consume 'T'
      long receivedTime = Serial.parseInt();
      if (receivedTime >= 1700000000L) {
        pctime = (unsigned long)receivedTime;
        return 1;
      }
    } else {
      Serial.read(); // Clear stray bytes
    }
  }
  return 0;
}
void triggerKeyboardTimeSync() {
  // Clear last result or corrupted data first.
  while (Serial.available() > 0) {
    Serial.read();
  }
  // Press Win + R
  Keyboard.press(KEY_LEFT_GUI);
  Keyboard.press('r');
  delay(100);
  Keyboard.releaseAll();
  delay(500); // Wait for Run box to open
  // Keyboard.print("powershell -w hidden -c \"$p=(Get-CimInstance Win32_SerialPort|?{$_.PNPDeviceID -match '2341'}).DeviceID;$e=[DateTimeOffset]::UtcNow.ToUnixTimeSeconds()+28800;$s=New-Object System.IO.Ports.SerialPort $p,115200;$s.Open();$s.Write('T'+$e);$s.Close()\"");
  Keyboard.print("powershell -w hidden -c \"$p=(Get-CimInstance Win32_SerialPort|?{$_.PNPDeviceID -match '2341'}).DeviceID;$e=[DateTimeOffset]::UtcNow.ToUnixTimeSeconds()+28800;$s=New-Object System.IO.Ports.SerialPort $p,115200;$s.Open();$s.Write('T'+$e);$s.Close()\"");
  delay(100);
  Keyboard.write(KEY_RETURN);
}

uint8_t readHiWonderCommand() {
  Wire.beginTransmission(HIWONDER_ADDR); // i2c address 0x34
  Wire.write(HIWONDER_COMMAND_REG); // Select register 0x64
  Wire.endTransmission(false); // Send repeated start
  //blink(1);

  Wire.requestFrom(HIWONDER_ADDR, 1); // Read 1 byte
  //blink(2);
  if (Wire.available()) {
    //blink(3);
    return Wire.read();
  }
  return 0;
}

// void syncTime() {
//   // emulate usb keyboard to send PC commands to return date/time
//   int done = 0;
//   while (done == 0) { // repeat until success
//     triggerKeyboardTimeSync();
//     blink(1);
//     if (readSerialTimeSync()) {
//       blink(2);
//       if (pctime >= 1700000000) { // Sanity check
//         rtc.adjust(DateTime(pctime));
//         done = 1;
//         Serial.println("datetime set from PC");
//         blink(3);
//       }
//     } else {
//       delay(30000); // retry after 30 seconds
//     }
//   }
// }

void setup() {
  // 1. Begin
  Serial.begin(115200);
  delay(1000);
  Serial.println("Begin");
  blink(1);

  // 2. Initialize TM1637 Display (Brightness: 0x00 to 0x07)
  display.setBrightness(0x00);
  display.clear();
  Serial.println("TM1637 set");
  blink(2);

  // 3. Initialize I2C Bus
  //Wire.begin(I2C_SDA, I2C_SCL);
  // for CJMCU Beetle
  Wire.begin();
  Wire.setWireTimeout(I2C_TIMEOUT_US, true);
  Serial.println("i2c begin");
  blink(3);

  // 4. Initialize SHT45 (i2c address 0x44)
  if (!sht4.begin(&Wire)) {
    Serial.println("ERROR: SHT45 not found!");
    //while (1) delay(10);
  } else {
    sht4.setPrecision(SHT4X_HIGH_PRECISION);
    sht4.setHeater(SHT4X_NO_HEATER);
    Serial.println("SHT45 set");
    blink(4);
  }

  // 5. Initialize PCF8563 RTC (i2c address 0x51)
  if (!rtc.begin(&Wire)) {
    Serial.println("ERROR: PCF8563 not found!");
    //while (1) delay(10);
  } else {
    if (rtc.lostPower()) {
      rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
      Serial.println("RTC lost power detected");
    }
    rtc.start();
    Serial.println("PCF8563 RTC started");
    blink(5);
  }
  //syncTime();
}

void loop() {
  // check sync time event from Hi Wonder
  uint8_t cmd = 0; //readHiWonderCommand();
  DateTime now;
  bool rtcAvailable = readRtc(now);
  uint32_t currentTime = rtcAvailable ? now.unixtime() : 0;
  bool syncOverdue = rtcAvailable &&
                     (lastTimeSync == 0 || currentTime - lastTimeSync > 86400UL) &&
                     currentTime - lastSyncAttemptTime >= 3600UL;
  if (rtcAvailable && (cmd == 1 || syncOverdue)) {
    triggerKeyboardTimeSync();
    lastSyncAttemptTime = currentTime;
    delay(800);
    blink(1);
    Serial.println("triggered sync");
  }
  // read time from PC after sync time event
  if (readSerialTimeSync()) {
    if (pctime >= 1700000000) { // Sanity check
      Wire.clearWireTimeoutFlag();
      rtc.adjust(DateTime(pctime));
      if (Wire.getWireTimeoutFlag()) {
        recoverI2cDevices();
      } else {
        lastTimeSync = (uint32_t)pctime;
        blink(2);
      }
    }
  }
  // Adjust brightness
  if (readRtc(now)) {
    display.setBrightness((now.hour() >= 7) ? 0x02 : 0x00);
  }

  // ==========================================
  // 1. GET & DISPLAY TIME (HH:MM) for 10 seconds
  // ==========================================
  // Blink the center colon (0x40) every 500ms for 10 seconds
  int displayTime;
  uint8_t colonMask;
  for (int i = 0; i < 20; i++) {
    if (!readRtc(now)) {
      break;
    }
    displayTime = (now.hour() * 100) + now.minute();
    colonMask = (i % 2 == 0) ? 0x40 : 0x00;
    // showNumberDecEx(number, colon_bitmask, leading_zeros)
    display.showNumberDecEx(displayTime, colonMask, true);
    delay(500);
  }

  // ==========================================
  // 2. GET & DISPLAY TEMPERATURE (e.g., 25.4°) for 3 seconds
  // ==========================================
  // Multiply by 10 to get 3 digits (e.g., 25.4 -> 254), leaving 4th digit for '°'
  if (readSht4()) {
    int tempTenths = round(temp.temperature * 10);
    uint8_t tempData[4];
    tempData[0] = display.encodeDigit((tempTenths / 100) % 10);
    tempData[1] = display.encodeDigit((tempTenths / 10) % 10) | 0x80; // 0x80 turns on decimal point if module supports it
    tempData[2] = display.encodeDigit(tempTenths % 10);
    tempData[3] = SEG_DEGREE;
    display.setSegments(tempData);
    delay(3000);
  }

  // ==========================================
  // 3. GET & DISPLAY HUMIDITY (e.g., 62.5H) for 3 seconds
  // ==========================================
  if (readSht4()) {
    int humTenths = round(humidity.relative_humidity * 10);
    uint8_t humData[4];
    humData[0] = display.encodeDigit((humTenths / 100) % 10);
    humData[1] = display.encodeDigit((humTenths / 10) % 10) | 0x80;
    humData[2] = display.encodeDigit(humTenths % 10);
    humData[3] = SEG_H;
    display.setSegments(humData);
    delay(3000);
  }
}