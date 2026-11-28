# DIY Airspeed Meter (ESP32 + MS4525DO + pitot tube)

A simple handheld airspeed meter built from an ESP32, an MS4525DO differential pressure sensor with a pitot tube, and a 0.96" OLED screen. I built it to check a leaf blower that claims 200 mph on the box.

▶️ **Watch the build video on YouTube:** https://www.youtube.com/watch?v=IFCskbpM5aY

[![DIY Airspeed Meter video](https://img.youtube.com/vi/IFCskbpM5aY/maxresdefault.jpg)](https://www.youtube.com/watch?v=IFCskbpM5aY)

![Full wiring diagram](images/full_wiring_diagram.png)

## Parts

- ESP32 DevKit V1
- MS4525DO airspeed sensor kit (sensor board, pitot tube, cable, two silicone tubes)
- 0.96" OLED display, NFP1315 (SSD1306, 128x64, I2C)
- Breadboards (2) and jumper wires
- USB cable for the ESP32

## Wiring

Both boards share the same two I2C wires.

| From | To ESP32 |
|---|---|
| Sensor 5V | VIN (5V) |
| Sensor GND | GND |
| Sensor SDA | D21 |
| Sensor SCL | D22 |
| OLED VCC | **3V3 (never VIN)** |
| OLED GND | GND |
| OLED SDA | D21 |
| OLED SCL | D22 |

Match pins by their printed labels, not by position. The OLED's pin order is different from the sensor's.

**Tip:** if the speed stays at 0 or goes negative when you blow into the pitot tube, swap the two silicone tubes on the sensor.

## Software

1. Install the [Arduino IDE](https://www.arduino.cc/en/software) and the ESP32 board package (Boards Manager, search "esp32" by Espressif).
2. Install the library **Adafruit SSD1306** (Sketch > Include Library > Manage Libraries). Say yes when it offers to install **Adafruit GFX** too.
3. Open `airspeed_v2_mph/airspeed_v2_mph.ino`, pick your ESP32 board and port, and upload.

### Using it

- On power-up it zeroes the sensor for 2 seconds. Keep the pitot tube out of any wind while it does.
- Press the **BOOT** button any time to re-zero and reset the max speed.
- The screen shows current speed, max speed, and the raw pressure in pascals. The same data prints to the Serial Monitor at 115200 baud.

### Settings (top of the sketch)

| Setting | Default | What it does |
|---|---|---|
| `USE_MPH` | `true` | `false` shows km/h instead of mph |
| `AIR_DENSITY` | `1.20` | Air density in kg/m³ |
| `DEADBAND_PA` | `3.0` | Pressures below this show as 0 |
| `SMOOTHING` | `0.3` | 0 to 1, smaller is smoother |
| `UPDATE_MS` | `200` | Screen and serial update interval |

If the screen stays blank, change `OLED_ADDR` from `0x3C` to `0x3D`.

## How it works

The pitot tube faces into the wind. Its front hole feels the moving air pushing in (total pressure), and its side holes feel only the still air pressure (static pressure). The MS4525DO measures the difference between the two, and the speed comes from Bernoulli's equation:

```
speed = sqrt(2 × pressure difference / air density)
```

## Test results

| Test | Measured |
|---|---|
| Hair dryer | about 35 mph |
| Leaf blower (claims 200 mph) | about 70 mph average, 73 mph peak |

## License

MIT. See [LICENSE](LICENSE).
