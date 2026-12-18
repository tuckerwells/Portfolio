# E1RK Rocket — Flight Computer

`fullcode.ino` is the flight code that ran on our rocket's avionics board for the June 7, 2026 launch (UCLA ENGR 1RK).

## Hardware
| Part | Connection |
|---|---|
| Adafruit Feather M0 Adalogger (microcontroller and microSD) | SD on SPI, CS = 4 |
| BMP390 barometer | SPI, CS = 9 |
| ICM20649 accelerometer and gyroscope | I2C |
| GPS module | Serial1, 9600 baud |
| RFM95 LoRa radio, 915 MHz | SPI, CS = 5, RST = 6, INT = 13 |
| Status LED | pin 8 |

## What it does
- Samples every sensor at **5 Hz**: GPS position, altitude, speed and fix; barometric pressure, temperature and altitude; 3-axis acceleration and rotation rate.
- Builds one 21-field CSV line per sample. It writes the line to `data.csv` on the SD card and also sends it to the ground station over LoRa for live telemetry.
- Reads the GPS serial stream on every loop pass, not just at sample time, so NMEA sentences don't pile up and the GPS keeps its fix.
- Shares one SPI bus among the barometer, SD card and radio by deselecting every chip before each transfer.
- Writes NaN or infinite readings as `nan` or `inf`, so a failed sensor can't overflow the fixed-size packet buffer.
- Keeps the green LED on only while every subsystem (barometer, IMU, GPS, SD and radio) is working, which gives a quick check on the pad.

## Libraries
RadioHead (`RH_RF95`), SdFat, Adafruit BMP3XX, Adafruit ICM20X, Adafruit Unified Sensor, TinyGPS++.

This was a team project in UCLA ENGR 1RK (Spring 2026).
