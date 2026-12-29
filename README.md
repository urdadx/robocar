# robocar

### A remote controlled robot car made with esp32 + raspberry pi. (WIP)
<p align="center">
  <img src="phase0.jpeg" alt="The robocar: Raspberry Pi with camera, ESP32, L298N driver and AA pack on a clear chassis" width="66%">
  <img src="controller.jpg" alt="The phone controller: live camera, joystick, wheel gauges and status dock" width="30%">
</p>

Drive the car from your phone with live video from its camera. The ESP32 drives the motors; a Go server on the Raspberry Pi serves the controller page, streams the camera over WebRTC, and relays the joystick to the ESP32.

## Wiring

| ESP32   | L298N |
|---------|-------|
| GPIO 25 | ENA   |
| GPIO 26 | IN1   |
| GPIO 27 | IN2   |
| GPIO 14 | IN3   |
| GPIO 33 | IN4   |
| GPIO 13 | ENB   |
| GND     | GND   |

Camera servo: signal to GPIO 15, red to VIN (5V), brown to GND. Drag the video sideways to turn it; double-tap to centre.

Remove the ENA/ENB jumpers on the L298N.

## Run

```bash
make secrets   # then put your Wi-Fi details in firmware/robocar/secrets.h
make flash     # upload to the ESP32 over USB
make pi        # build the server and install it on the Pi (PI=<ssh host>)
```

Open `http://pi.local` on the same Wi-Fi. `make dev` runs the server locally with a test-pattern camera.

Tuning is in [`firmware/robocar/config.h`](firmware/robocar/config.h).

## Credits

Joystick art: [Kenney](https://kenney.nl/assets/mobile-controls) (CC0). Font: [Inter](https://rsms.me/inter/) (SIL OFL); title font [Roguepunk](https://www.fontspace.com/roguepunk-font-f170439) (personal use, not included: put it at `server/web/fonts/Roguepunk.ttf`; `make flash` also builds it into the ESP32's backup page). Icons: [Solar](https://icones.js.org/collection/solar) by 480 Design (CC BY 4.0).
