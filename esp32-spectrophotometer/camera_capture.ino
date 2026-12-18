#include "esp_camera.h"

// Camera model for Wrover Kit
#define CAMERA_MODEL_WROVER_KIT

// Define camera pins for Wrover Kit
camera_config_t config = {
  .pin_pwdn = -1,      // Power down is not used
  .pin_reset = -1,     // Software reset
  .pin_xclk = 21,      // XCLK pin
  .pin_sccb_sda = 26,  // I2C SDA pin
  .pin_sccb_scl = 27,  // I2C SCL pin
  .pin_d7 = 35,        // D7 pin
  .pin_d6 = 34,        // D6 pin
  .pin_d5 = 39,        // D5 pin
  .pin_d4 = 36,        // D4 pin
  .pin_d3 = 19,        // D3 pin
  .pin_d2 = 18,        // D2 pin
  .pin_d1 = 5,         // D1 pin
  .pin_d0 = 4,         // D0 pin
  .pin_vsync = 25,     // VSYNC pin
  .pin_href = 23,      // HREF pin
  .pin_pclk = 22,      // PCLK pin
  .xclk_freq_hz = 20000000, // 20MHz XCLK
  .ledc_timer = LEDC_TIMER_0,
  .ledc_channel = LEDC_CHANNEL_0,
  .pixel_format = PIXFORMAT_JPEG,
  .frame_size = FRAMESIZE_VGA,    // possible resolutions; can be FRAMESIZE_ + QVGA|CIF|VGA|SVGA|XGA|SXGA|UXGA
  .jpeg_quality = 10,              // Lower number means higher quality
  .fb_count = 2,                  // 2 buffers required for CAMERA_GRAB_LATEST
  .grab_mode = CAMERA_GRAB_LATEST // Always overwrite old frames with the newest one
};

void setup() {
  // Start Serial communication
  Serial.begin(115200);
  while (!Serial) { delay(10); }

  // Initialize the camera once at startup
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return;
  }

  Serial.println("Camera ready! Type 'c' and press Enter to capture an image.");
}

void loop() {
  // Check if data has been typed into the Serial Monitor
  if (Serial.available() > 0) {
    String command = Serial.readStringUntil('\n');
    command.trim(); // Remove any extra spaces or newline characters (\r, \n)

    if (command.equalsIgnoreCase("c") || command.equalsIgnoreCase("capture")) {
      takeAndPrintPhoto();
    } else if (command.length() > 0) {
      Serial.println("Unknown command. Type 'c' and press Enter to take a picture.");
    }
  }
}

void takeAndPrintPhoto() {
  // 1. Discard the stale frame currently sitting in the DMA buffer
  camera_fb_t *fb = esp_camera_fb_get();
  if (fb) {
    esp_camera_fb_return(fb);
    fb = NULL;
  }

  // 2. Capture the fresh, live image
  fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    return;
  }

  // Send image buffer over serial as ASCII hex
  for (size_t i = 0; i < fb->len; i++) {
    if (fb->buf[i] < 16) {
      Serial.print("0");  // Padding for single digit hex values
    }
    Serial.print(fb->buf[i], HEX);
    if ((i + 1) % 32 == 0) {
      Serial.println();  // New line for better readability
    } else {
      Serial.print(" ");
    }
  }
  Serial.println();

  esp_camera_fb_return(fb);  // Return frame buffer to free memory
}
