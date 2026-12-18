/***************************************************************************
  Feather M0 Adalogger Sensor Logger + LoRa TX + GPS

  BMP3XX/BMP390/BMP388  -> Hardware SPI, CS = 9
  microSD               -> Hardware SPI, CS = 4
  RFM95 LoRa            -> Hardware SPI, CS = 5, RST = 6, INT/DIO0 = 13
  ICM20649              -> I2C
  GPS                   -> Serial1 at 9600 baud

  Logs CSV to data.csv
  Sends CSV over LoRa
  Prints readable data to Serial Monitor

  GREEN pin 8:
  - ON  = BMP + ICM + GPS stream + SD write + radio transmit worked recently
  - OFF = something failed

  GPS FIX: GPS serial is now drained on EVERY loop iteration, not just
  inside the timed sample window. This matches the working minimal sketch
  and prevents NMEA sentences from piling up unread between samples.
 ***************************************************************************/

#include <Wire.h>
#include <SPI.h>
#include <SdFat.h>
#include <RH_RF95.h>

#include <Adafruit_Sensor.h>
#include <Adafruit_ICM20X.h>
#include <Adafruit_ICM20649.h>
#include <Adafruit_BMP3XX.h>

#include <TinyGPS++.h>

// ==================== LED PINS ====================
#define GREEN_LED 8

// Do NOT use LED_BUILTIN / pin 13 in this sketch
// because RFM95_INT is also pin 13.

// ==================== BMP3XX SPI SETTINGS ====================
#define BMP_CS 9
#define SEALEVELPRESSURE_HPA 1013.25

// ==================== SD CARD SETTINGS ====================
#define SD_CS_PIN 4

SdFat SD;
File32 dataFile;

SdSpiConfig sdConfig(SD_CS_PIN, SHARED_SPI, SD_SCK_MHZ(4), &SPI);

// ==================== RFM95 RADIO SETTINGS ====================
#define RFM95_CS 5
#define RFM95_RST 6
#define RFM95_INT 13

#define RF95_FREQ 915.0

RH_RF95 rf95(RFM95_CS, RFM95_INT);

// ==================== SENSOR OBJECTS ====================
Adafruit_BMP3XX bmp;
Adafruit_ICM20649 icm;
TinyGPSPlus gps;

// ==================== STATUS FLAGS ====================
bool bmp_found = false;
bool icm_found = false;
bool sd_found = false;
bool radio_found = false;
bool gps_stream_found = false;

// ==================== LOG FILE ====================
const char filename[] = "data.csv";

// ==================== TIMING ====================
unsigned long lastGoodTime = 0;
unsigned long lastGPSCharTime = 0;
unsigned long lastSampleTime = 0;

const unsigned long GREEN_HOLD_MS = 250;
const unsigned long SAMPLE_INTERVAL_MS = 200;  // 5 Hz logging/transmit target

// ==================== HELPER FUNCTIONS ====================
void deselectAllSPI() {
  digitalWrite(BMP_CS, HIGH);
  digitalWrite(SD_CS_PIN, HIGH);
  digitalWrite(RFM95_CS, HIGH);
}

// Drain every available GPS byte into TinyGPS++.
// Called on EVERY loop iteration so NMEA sentences never pile up unread.
void readGPSStream() {
  while (Serial1.available() > 0) {
    char c = Serial1.read();
    gps.encode(c);
    lastGPSCharTime = millis();
    gps_stream_found = true;
  }
}

// Safe float-to-string helper for snprintf on ARM.
// Converts NaN/Inf to the literal string "nan" / "inf" so the
// fixed-size CSV buffer never overflows or produces garbage.
void floatToStr(char *buf, size_t buflen, float val, int decimals) {
  if (isnan(val))      { strncpy(buf, "nan", buflen); return; }
  if (isinf(val))      { strncpy(buf, "inf", buflen); return; }
  snprintf(buf, buflen, "%.*f", decimals, val);
}

void doubleToStr(char *buf, size_t buflen, double val, int decimals) {
  if (isnan(val))      { strncpy(buf, "nan", buflen); return; }
  if (isinf(val))      { strncpy(buf, "inf", buflen); return; }
  snprintf(buf, buflen, "%.*f", decimals, (float)val);
}

void setup() {
  Serial.begin(115200);
  Serial1.begin(9600);  // GPS hardware serial

  pinMode(GREEN_LED, OUTPUT);
  digitalWrite(GREEN_LED, LOW);

  while (!Serial) {
    delay(10);
  }

  delay(100);

  Serial.println();
  Serial.println("==============================================");
  Serial.println("FEATHER M0 LOGGER + LORA TX + GPS BOOTING");
  Serial.println("==============================================");
  Serial.println();

  // ==================== CHIP SELECT SETUP ====================
  pinMode(BMP_CS, OUTPUT);
  pinMode(SD_CS_PIN, OUTPUT);
  pinMode(RFM95_CS, OUTPUT);

  deselectAllSPI();

  // ==================== RADIO RESET PIN ====================
  pinMode(RFM95_RST, OUTPUT);
  digitalWrite(RFM95_RST, HIGH);

  SPI.begin();

  // ==================== I2C START ====================
  Serial.println("Starting I2C...");
  Wire.begin();
  Serial.println("I2C started.");
  Serial.println();

  // ==================== GPS SERIAL CHECK ====================
  // Mirror the working sketch: just wait up to 2 s for any byte to arrive.
  Serial.println("Checking GPS Serial1 stream...");

  unsigned long gpsStart = millis();
  while (millis() - gpsStart < 2000) {
    readGPSStream();
    if (gps_stream_found) break;
  }

  if (gps_stream_found) {
    Serial.println("GPS serial data detected.");
  } else {
    Serial.println("No GPS serial data detected yet.");
    Serial.println("Code will keep running, but green LED will stay off until GPS data arrives.");
  }

  Serial.println();

  // ==================== BMP3XX INIT ====================
  Serial.println("Initializing BMP3XX/BMP390/BMP388 over hardware SPI...");

  deselectAllSPI();
  delay(5);

  bmp_found = bmp.begin_SPI(BMP_CS);

  if (!bmp_found) {
    Serial.println("BMP INIT FAILED.");
  } else {
    Serial.println("BMP Found!");

    bmp.setTemperatureOversampling(BMP3_OVERSAMPLING_8X);
    bmp.setPressureOversampling(BMP3_OVERSAMPLING_4X);
    bmp.setIIRFilterCoeff(BMP3_IIR_FILTER_COEFF_3);
    bmp.setOutputDataRate(BMP3_ODR_50_HZ);

    Serial.println("BMP configured.");
  }

  deselectAllSPI();
  Serial.println();

  // ==================== ICM20649 INIT ====================
  Serial.println("Initializing ICM20649 over I2C...");

  icm_found = icm.begin_I2C();

  if (!icm_found) {
    Serial.println("ICM20649 INIT FAILED.");
  } else {
    Serial.println("ICM20649 Found.");
  }

  Serial.println();

  // ==================== SD CARD INIT ====================
  Serial.println("Initializing SD card...");

  deselectAllSPI();
  delay(5);

  if (!SD.begin(sdConfig)) {
    Serial.println("SD INIT FAILED.");
    sd_found = false;
  } else {
    Serial.println("SD initialized.");
    sd_found = true;
  }

  deselectAllSPI();

  // ==================== CREATE CSV HEADER ====================
  if (sd_found) {
    bool fileExists = SD.exists(filename);

    dataFile = SD.open(filename, FILE_WRITE);

    if (dataFile) {
      if (!fileExists) {
        dataFile.println(
          "time_ms,"
          "gps_time_utc,"
          "gps_date,"
          "gps_lat,"
          "gps_lng,"
          "gps_alt_m,"
          "gps_speed_mph,"
          "gps_course_deg,"
          "gps_sats,"
          "gps_hdop,"
          "gps_fix_valid,"
          "bmp_temp_C,"
          "bmp_pressure_hPa,"
          "bmp_altitude_m,"
          "icm_temp_C,"
          "accel_x_mps2,"
          "accel_y_mps2,"
          "accel_z_mps2,"
          "gyro_x_radps,"
          "gyro_y_radps,"
          "gyro_z_radps"
        );
      }

      dataFile.close();

      Serial.print("Logging to ");
      Serial.println(filename);
    } else {
      Serial.println("Could not open data.csv for writing.");
      sd_found = false;
    }
  }

  deselectAllSPI();

  // ==================== RADIO INIT ====================
  Serial.println();
  Serial.println("Initializing RFM95 LoRa radio...");

  deselectAllSPI();

  digitalWrite(RFM95_RST, LOW);
  delay(10);
  digitalWrite(RFM95_RST, HIGH);
  delay(10);

  if (!rf95.init()) {
    Serial.println("LoRa radio init failed.");
    radio_found = false;
  } else {
    Serial.println("LoRa radio init OK.");
    radio_found = true;

    if (!rf95.setFrequency(RF95_FREQ)) {
      Serial.println("Radio setFrequency failed.");
      radio_found = false;
    } else {
      Serial.print("Radio frequency set to ");
      Serial.print(RF95_FREQ);
      Serial.println(" MHz");
    }

    if (radio_found) {
      rf95.setTxPower(23, false);
      Serial.println("Radio TX power set to 23 dBm.");
    }
  }

  deselectAllSPI();

  Serial.println();

  if (bmp_found && icm_found && sd_found && radio_found) {
    Serial.println("Startup good: BMP + ICM + SD + RADIO found.");
  } else {
    Serial.println("Startup issue: one or more devices failed.");
  }

  digitalWrite(GREEN_LED, LOW);

  Serial.println();
  Serial.println("==============================================");
  Serial.println("SETUP COMPLETE. Starting loop.");
  Serial.println("==============================================");
  Serial.println();
}

void loop() {
  // *** KEY FIX ***
  // Drain GPS serial on EVERY pass through loop(), unconditionally.
  // The original code only called readGPSStream() at the top and then
  // returned early — so between sample windows the NMEA stream piled up
  // in the hardware FIFO and TinyGPS++ never parsed it.
  readGPSStream();

  unsigned long now = millis();

  // Update LED while waiting for the next sample window
  if (now - lastSampleTime < SAMPLE_INTERVAL_MS) {
    digitalWrite(GREEN_LED,
      (millis() - lastGoodTime < GREEN_HOLD_MS) ? HIGH : LOW);
    return;  // come back immediately so readGPSStream() runs again
  }

  lastSampleTime = now;

  bool bmp_ok = false;
  bool icm_ok = false;
  bool gps_ok = false;
  bool sd_ok = false;
  bool radio_ok = false;

  // ==================== DEFAULT VALUES ====================
  float bmp_temp = NAN;
  float bmp_pressure = NAN;
  float bmp_altitude = NAN;

  float icm_temp = NAN;
  float ax = NAN, ay = NAN, az = NAN;
  float gx = NAN, gy = NAN, gz = NAN;

  // ==================== GPS VALUES ====================
  char gpsTime[16] = "00:00:00";
  char gpsDate[16] = "00/00/0000";

  double gpsLat = NAN;
  double gpsLng = NAN;
  double gpsAlt = NAN;
  double gpsSpeed = NAN;
  double gpsCourse = NAN;
  unsigned long gpsSats = 0;
  double gpsHdop = NAN;
  int gpsFixValid = 0;

  // GPS is "ok" if we have received a byte within the last 3 seconds
  if (gps_stream_found && (millis() - lastGPSCharTime < 3000)) {
    gps_ok = true;
  }

  if (gps.time.isValid()) {
    snprintf(gpsTime, sizeof(gpsTime), "%02d:%02d:%02d",
             gps.time.hour(), gps.time.minute(), gps.time.second());
  }

  if (gps.date.isValid()) {
    snprintf(gpsDate, sizeof(gpsDate), "%02d/%02d/%04d",
             gps.date.month(), gps.date.day(), gps.date.year());
  }

  if (gps.location.isValid()) {
    gpsLat = gps.location.lat();
    gpsLng = gps.location.lng();
    gpsFixValid = 1;
  }

  if (gps.altitude.isValid())  gpsAlt    = gps.altitude.meters();
  if (gps.speed.isValid())     gpsSpeed  = gps.speed.mph();
  if (gps.course.isValid())    gpsCourse = gps.course.deg();
  if (gps.satellites.isValid()) gpsSats  = gps.satellites.value();
  if (gps.hdop.isValid())      gpsHdop   = gps.hdop.hdop();

  // ==================== BMP READ ====================
  deselectAllSPI();
  delay(2);

  if (bmp_found) {
    if (bmp.performReading()) {
      bmp_ok = true;
      bmp_temp     = bmp.temperature;
      bmp_pressure = bmp.pressure / 100.0;
      bmp_altitude = bmp.readAltitude(SEALEVELPRESSURE_HPA);
    } else {
      Serial.println("BMP read failed.");
    }
  } else {
    Serial.println("BMP skipped because init failed.");
  }

  deselectAllSPI();

  // ==================== ICM READ ====================
  if (icm_found) {
    sensors_event_t accel, gyro, temp;
    icm.getEvent(&accel, &gyro, &temp);
    icm_ok   = true;
    icm_temp = temp.temperature;
    ax = accel.acceleration.x;
    ay = accel.acceleration.y;
    az = accel.acceleration.z;
    gx = gyro.gyro.x;
    gy = gyro.gyro.y;
    gz = gyro.gyro.z;
  } else {
    Serial.println("ICM skipped because init failed.");
  }

  // ==================== BUILD CSV LINE ====================
  // Use dtostrf-based helpers so NaN/Inf never overflow the buffer on ARM.
  char s_lat[14], s_lng[14], s_alt[10], s_spd[10], s_crs[10], s_hdop[10];
  char s_btemp[10], s_bpres[12], s_balt[10];
  char s_itemp[10], s_ax[10], s_ay[10], s_az[10];
  char s_gx[10], s_gy[10], s_gz[10];

  doubleToStr(s_lat,   sizeof(s_lat),   gpsLat,    6);
  doubleToStr(s_lng,   sizeof(s_lng),   gpsLng,    6);
  doubleToStr(s_alt,   sizeof(s_alt),   gpsAlt,    2);
  doubleToStr(s_spd,   sizeof(s_spd),   gpsSpeed,  2);
  doubleToStr(s_crs,   sizeof(s_crs),   gpsCourse, 2);
  doubleToStr(s_hdop,  sizeof(s_hdop),  gpsHdop,   2);

  floatToStr(s_btemp,  sizeof(s_btemp), bmp_temp,     2);
  floatToStr(s_bpres,  sizeof(s_bpres), bmp_pressure, 2);
  floatToStr(s_balt,   sizeof(s_balt),  bmp_altitude, 2);
  floatToStr(s_itemp,  sizeof(s_itemp), icm_temp,     2);
  floatToStr(s_ax,     sizeof(s_ax),    ax,           2);
  floatToStr(s_ay,     sizeof(s_ay),    ay,           2);
  floatToStr(s_az,     sizeof(s_az),    az,           2);
  floatToStr(s_gx,     sizeof(s_gx),    gx,           4);
  floatToStr(s_gy,     sizeof(s_gy),    gy,           4);
  floatToStr(s_gz,     sizeof(s_gz),    gz,           4);

  char line[320];
  snprintf(line, sizeof(line),
    "%lu,%s,%s,%s,%s,%s,%s,%s,%lu,%s,%d,%s,%s,%s,%s,%s,%s,%s,%s,%s,%s",
    now,
    gpsTime, gpsDate,
    s_lat, s_lng, s_alt, s_spd, s_crs,
    gpsSats, s_hdop, gpsFixValid,
    s_btemp, s_bpres, s_balt,
    s_itemp,
    s_ax, s_ay, s_az,
    s_gx, s_gy, s_gz
  );

  // ==================== NICE SERIAL PRINT ====================
  Serial.println();
  Serial.print("Time ms: "); Serial.println(now);

  Serial.print("GPS UTC: "); Serial.print(gpsTime);
  Serial.print(" | Date: "); Serial.print(gpsDate);
  Serial.print(" | Fix: "); Serial.print(gpsFixValid ? "VALID" : "NO FIX");
  Serial.print(" | Lat/Lng: "); Serial.print(s_lat); Serial.print(", "); Serial.print(s_lng);
  Serial.print(" | GPS Alt: "); Serial.print(s_alt); Serial.print(" m");
  Serial.print(" | Speed: "); Serial.print(s_spd); Serial.print(" mph");
  Serial.print(" | Course: "); Serial.print(s_crs); Serial.print(" deg");
  Serial.print(" | Sats: "); Serial.print(gpsSats);
  Serial.print(" | HDOP: "); Serial.println(s_hdop);

  Serial.print("BMP Temp: "); Serial.print(s_btemp);
  Serial.print(" C | Pressure: "); Serial.print(s_bpres);
  Serial.print(" hPa | BMP Altitude: "); Serial.print(s_balt); Serial.println(" m");

  Serial.print("ICM Temp: "); Serial.print(s_itemp); Serial.println(" C");

  Serial.print("Accel X: "); Serial.print(s_ax);
  Serial.print(" | Y: "); Serial.print(s_ay);
  Serial.print(" | Z: "); Serial.print(s_az); Serial.println(" m/s^2");

  Serial.print("Gyro X: "); Serial.print(s_gx);
  Serial.print(" | Y: "); Serial.print(s_gy);
  Serial.print(" | Z: "); Serial.print(s_gz); Serial.println(" rad/s");

  Serial.print("CSV/radio line: "); Serial.println(line);

  // ==================== SD WRITE ====================
  deselectAllSPI();
  delay(2);

  if (sd_found) {
    dataFile = SD.open(filename, FILE_WRITE);
    if (dataFile) {
      dataFile.println(line);
      dataFile.close();
      sd_ok = true;
      Serial.println("Data written to SD.");
    } else {
      Serial.println("Error opening data.csv.");
    }
  } else {
    Serial.println("SD skipped because init failed.");
  }

  deselectAllSPI();

  // ==================== RADIO TRANSMIT ====================
  deselectAllSPI();
  delay(2);

  if (radio_found) {
    rf95.send((uint8_t *)line, strlen(line));
    rf95.waitPacketSent();
    radio_ok = true;
    Serial.println("Radio packet sent.");
  } else {
    Serial.println("Radio skipped because init failed.");
  }

  deselectAllSPI();

  // ==================== GREEN STATUS LED ====================
  if (bmp_ok && icm_ok && gps_ok && sd_ok && radio_ok) {
    lastGoodTime = millis();
    Serial.println("STATUS: ALL GOOD. Green LED ON.");
  } else {
    Serial.println("STATUS: FAIL. Green LED OFF.");
    if (!bmp_ok)   Serial.println(" - BMP failed");
    if (!icm_ok)   Serial.println(" - ICM failed");
    if (!gps_ok)   Serial.println(" - GPS stream missing");
    if (!sd_ok)    Serial.println(" - SD failed");
    if (!radio_ok) Serial.println(" - Radio failed");
  }

  digitalWrite(GREEN_LED,
    (millis() - lastGoodTime < GREEN_HOLD_MS) ? HIGH : LOW);

  Serial.println("--------------------------------------------------");
}