# Tucker Wells — Engineering Portfolio Code

Mechanical Engineering | UCLA Saumeuli School of Engineering

| Folder | Project | Language |
|---|---|---|
| [`e1rk-rocket-avionics/`](e1rk-rocket-avionics/) | E1RK rocket flight computer (Feather M0, BMP390 barometer, ICM20649 IMU, GPS and RFM95 LoRa telemetry) | Arduino C++ |
| [`esp32-spectrophotometer/`](esp32-spectrophotometer/) | Physics 4BL final project: ESP32 camera spectrophotometer that captures spectra to test the Beer–Lambert law | Arduino C++ |
| [`m20p-co2-emissions-analysis/`](m20p-co2-emissions-analysis/) | M20P (Python) final project: what drives vehicle CO₂ emissions, using the Kaggle "CO2 Emission by Vehicles" (Canada) dataset | Python / Jupyter |

## e1rk-rocket-avionics

`fullcode.ino` is the flight code that ran on our team's avionics board for the June 7, 2026 UCLA ENGR 1RK launch. A Feather M0 Adalogger samples the GPS, BMP390 barometer and ICM20649 IMU at 5 Hz and builds a 21-field CSV line each time. It logs every line to the SD card and sends it to the ground station over RFM95 LoRa for live telemetry. A status LED stays on only while every subsystem is working, which gives a quick check on the pad.

## esp32-spectrophotometer

`camera_capture.ino` runs on an ESP32 Wrover Kit camera board that sits inside a dark box. Type `c` in the Serial Monitor (115200 baud) and the board captures one VGA JPEG. It sends the image back as hex over serial, so it can be rebuilt and analyzed on a computer. It throws away the stale frame in the buffer first, so every capture is a fresh image.

## m20p-co2-emissions-analysis

`co2_analysis.ipynb` uses pandas, NumPy and matplotlib to study how engine size, cylinder count, vehicle class, transmission and fuel type relate to the rated CO₂ emissions of 6,281 vehicles. Engine size turned out to be the strongest design factor (r = 0.855), with cylinder count close behind, while transmission type barely matters on its own. To run it, put the Kaggle CSV next to the notebook and run all cells.
