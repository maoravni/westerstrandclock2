# Westerstrand clock controller

ESPHome firmware for a TTGO T-Display that acts as a master clock for a Westerstrand 113160-02 TC movement. It gets the time over SNTP and uses an L298N H-bridge to send a 24 V wired DCF77 time code. The movement decodes that code and sets its own hands.

## Wiring

| From | To |
| --- | --- |
| 24 V supply + | L298N `+12V` |
| 24 V supply - | L298N `GND` |
| T-Display `5V` | L298N `5V` |
| T-Display `GND` | L298N `GND` |
| T-Display GPIO 25 | L298N `IN1` |
| T-Display GPIO 26 | L298N `IN2` |
| L298N `OUT1` and `OUT2` | Movement TC pins |

- Remove the L298N 5V-enable jumper before connecting 24 V. The onboard regulator is only rated up to 12 V.
- Leave the `ENA` jumper on.
- Power the T-Display over USB-C.
- The L298N loses roughly 2 V, so the movement sees about 22 V.

## Setup and flashing

1. Install ESPHome: `uv tool install esphome` or `pip install esphome`.
2. Copy `secrets.example.yaml` to `secrets.yaml` and fill in your own values.
3. Connect the T-Display over USB and run:

   ```sh
   esphome run westerstrand-clock.yaml
   ```

   On Windows, set a short toolchain path first in PowerShell:

   ```powershell
   $env:ESPHOME_ESP_IDF_PREFIX = 'C:\ESPHome\idf'
   ```

4. Join the `Westerstrand Clock` hotspot using `hotspot_password` from `secrets.yaml`. Open `192.168.4.1` if the setup page does not appear, then choose your Wi-Fi network.
5. In Home Assistant, add the discovered ESPHome device and enter `api_key` from `secrets.yaml`.

Later updates can be sent over the air with the same `esphome run` command.

## Web interface

Open the IP address shown on the T-Display in a browser to use the same controls without Home Assistant. The page has no login, so anyone on that network can change the settings.

## Home Assistant controls

- **Clock output** turns the movement's supply on or off.
- **Transmit time code** turns the time-code pulses on or off while keeping the movement powered. Turn it off and press **Restart clock** to hold the hands at the 12:00 home position.
- **Restart clock** cuts power for 1 minute to reset the movement.
- **Time zone** selects the local time sent to the clock.
- **Automatic daylight saving** applies the selected zone's daylight-saving rules. Turn it off to stay on standard time all year.
- **Reverse polarity** swaps the output polarity.
- **TC-POL mode** reverses the voltage during each pulse instead of dropping it to 0 V.
- **Display backlight** controls the T-Display screen.
- **Status** and **Last transmitted time** show what the controller is sending.

To change the available time zones, add a `timezones:` list of IANA names under `westerstrand_tc` in `westerstrand-clock.yaml`.

## Startup

The controller applies steady power while it waits for the time, then starts sending at the next minute boundary. The movement moves its hands to 12:00, waits for a valid time code, and then advances to the current time. Allow several minutes.

If the movement stays at 12:00 after about 10 minutes, try **Reverse polarity** and press **Restart clock**. If that does not help, try **TC-POL mode** with each polarity.

## Testing the encoder

```sh
g++ -std=c++17 -o test_dcf77 tests/test_dcf77.cpp components/westerstrand_tc/dcf77.cpp
./test_dcf77
```
