# ESP32 Clock

ESP32 Clock is a small desktop clock project built around a CJMCU Beetle board using an ATmega32U4 microcontroller. It displays the current Hong Kong time on a 4-digit TM1637 LED display, then cycles through temperature and humidity readings from an SHT45 sensor.

## Hardware

- CJMCU Beetle (ATmega32U4)
- PCF8563 real-time clock module
- SHT45 temperature and humidity sensor
- TM1637 4-digit LED display

The PCF8563 keeps the time when power is unavailable, and the project periodically synchronizes it with the connected Windows PC using a USB serial connection and PowerShell. Display brightness changes automatically between daytime and nighttime.
