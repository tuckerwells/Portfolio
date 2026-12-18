# Tucker Wells — Engineering Portfolio Code

Code for projects in my portfolio. I'm a Mechanical Engineering student at UCLA.

| Folder | Project | Language |
|---|---|---|
| [`e1rk-rocket-avionics/`](e1rk-rocket-avionics/) | E1RK rocket flight computer (Feather M0, BMP390 barometer, ICM20649 IMU, GPS and RFM95 LoRa telemetry) | Arduino C++ |
| [`esp32-spectrophotometer/`](esp32-spectrophotometer/) | Physics 4BL final project: ESP32 camera spectrophotometer that captures spectra to test the Beer–Lambert law | Arduino C++ |
| [`m20p-co2-emissions-analysis/`](m20p-co2-emissions-analysis/) | M20P (Python) final project: what drives vehicle CO₂ emissions, using the Kaggle "CO2 Emission by Vehicles" (Canada) dataset | Python / Jupyter |

## esp32-spectrophotometer

`camera_capture.ino` runs on an ESP32 Wrover Kit camera board that sits inside a dark box. Type `c` in the Serial Monitor (115200 baud) and the board captures one VGA JPEG. It sends the image back as hex over serial, so it can be rebuilt and analyzed on a computer. It throws away the stale frame in the buffer first, so every capture is a fresh image.
