# Smart Garage (ESP32 + ESP32-CAM)

An automated parking-garage prototype that runs entirely on two ESP32 boards, with no laptop involved.

## How it works
- A regular ESP32 creates the `SmartGarage` Wi-Fi access point, manages parking spots, a servo gate, an OLED display, LEDs and a buzzer, and serves a live status page.
- An ESP32-CAM watches arriving cars. Each car carries a color card (red = A1, green = A2, blue = A3, yellow = A4, orange = A5).
- The camera classifies the card color on-board and sends `GET /scan?code=A1` (etc.) to the controller, which opens the gate and updates the spot status.

## Why color cards instead of QR?
The first version tried QR codes with the quirc library, but reads were not reliable enough on this hardware/lighting. Color cards were the practical fix, and the report states this honestly.

## Hardware
- ESP32 development board (controller)
- ESP32-CAM AI Thinker (camera)
- Servo (external 5V, common ground), OLED (I2C), green/red LEDs, buzzer

## Status
College project prototype. This repository currently contains the camera sketch; the controller sketch will be added. Replace `CHANGE_ME` in the camera sketch with the access-point password used by your controller.

## 3D Simulation
An interactive 3D simulation of this prototype is in [`simulation/index.html`](simulation/index.html). Download the repository and open that file in any browser — no internet or installation needed. Drag to rotate the 3D view. It simulates the project logic only and is not connected to real hardware.
