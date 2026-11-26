# ColdChain Guard: Medicine/Vaccine Fridge Temperature Logger

**Tier: B (hardware)** · ESP32 · DHT22 · DS3231 RTC · 16x2 I2C LCD · LittleFS logging

Vaccines and many medicines (insulin, some eye drops and antibiotics) must be stored between **2 °C and 8 °C**.
Too warm or too cold and they silently stop working. Pharmacies and health centres must **prove** the
temperature stayed safe. That proof is called **cold-chain monitoring**.

ColdChain Guard:
- reads the temperature every **10 s** and shows it on an LCD
- **ignores short trips outside the range** (fridge door opened) for up to **5 minutes**
- raises an **ALARM** (red LED + buzzer) if the temperature stays outside 2-8 °C for longer
- has a button that **silences the buzzer** (the red LED stays on until it's safe again)
- detects a **failed sensor** (3 bad readings in a row)
- keeps a **timestamped CSV log** in the ESP32's own flash memory (survives power cuts)
- prints a **report**: min, max, number of excursions, total time outside the range

Builds on the DHT22 + DS3231 + LCD parts from my SmartMedBox project.

## Parts (approx. ₹)
| Part | Qty | ₹ |
|---|---|---|
| ESP32 DevKit V1 | 1 | 350 |
| DHT22 (AM2302) temperature/humidity sensor | 1 | 180 |
| DS3231 RTC module (with coin cell) | 1 | 120 |
| 16x2 LCD + I2C backpack | 1 | 200 |
| Green + red LED with 220 Ω, active buzzer, push button | - | 40 |

## Wiring
| Device pin | ESP32 |
|---|---|
| DHT22 VCC / GND / DATA | 3V3 / GND / GPIO 4 (10 kΩ pull-up DATA→3V3 if your module has none) |
| DS3231 VCC / GND / SDA / SCL | 3V3 / GND / GPIO 21 / GPIO 22 |
| LCD VCC / GND / SDA / SCL | 5V / GND / GPIO 21 / GPIO 22 (shared I2C bus) |
| Green LED / Red LED | GPIO 25 / GPIO 26 (each through 220 Ω) |
| Buzzer + | GPIO 27 |
| Button | GPIO 14 ↔ GND |

## Build and run
1. Arduino IDE: board **ESP32 Dev Module**. Libraries: **DHT sensor library**, **Adafruit Unified Sensor**, **RTClib**, **LiquidCrystal I2C**.
2. Upload `firmware/coldchain/coldchain.ino`. The RTC is set automatically from your PC's time on the first upload.
3. Open the Serial Monitor (115200) and type:
   - `s` for the summary report
   - `d` to dump the log as CSV (copy it into Excel)
   - `c` to clear the log

**Demo without a fridge:** put the sensor in a box with ice packs to bring it into range, then take it out.
To see the alarm quickly, change `grace_s = 300` to `30` in `coldchain_logic.h`.

**Unit tests (PC, no hardware):**
```
cd tests
g++ -std=c++17 -I../firmware/coldchain test_coldchain_logic.cpp -o test && ./test
# 30 checks passed, 0 failed
```

## Files
| File | Purpose |
|---|---|
| `firmware/coldchain/coldchain.ino` | Hardware: DHT22, RTC, LCD, LEDs, buzzer, flash log, serial commands |
| `firmware/coldchain/coldchain_logic.h` | The brain: range check, 5-minute grace, alarm, acknowledge, statistics |
| `tests/test_coldchain_logic.cpp` | 6 tests: normal, door opened, power cut, too cold, repeat alarm, sensor fault |

## Honest limits / next steps
- DHT22 accuracy is about ±0.5 °C. A DS18B20 probe on a cable is better inside a real fridge.
- Next steps: send alarms by SMS/Telegram, or post readings to the **IoT Sensor API** (software project S1).
