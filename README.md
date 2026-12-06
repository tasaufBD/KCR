# KidsBot

A small, friendly robot for kids, built around a single ESP32-S3. It has an animated face on an OLED, a head that looks around, and it drives around while you steer it from a phone. It also connects to a voice LLM to talk to the kids, tells story.

<!--photo-->

## The problem

Kids around 4 to 6 love robots, and they love it even more when the robot reacts to them. Most toy robots at that level are either expensive, locked down, or just play the same canned sounds. I wanted something cheap, hackable, and built from parts I already had, where I can change how it behaves and keep adding features over time.

## What it does today

- **A face with moods.** A 1.3" OLED shows six expressions (neutral, happy, sad, angry, surprised, sleepy). The eyes blink and glance around on their own, and the mouth moves while a sound plays.
- **A head that reacts.** A servo turns the head slowly while idle, and each mood has its own little gesture, like a wiggle when happy or a shake when angry.
- **Phone control.** The robot makes its own WiFi network, so no router is needed. Open a page on your phone and you get a joystick, expression buttons, a horn, a headlight switch, and a speed slider.
- **Differential drive.** Two DC motors on an L298N, with a speed cap and gentle acceleration so it doesn't lurch at a child.
- **Sound and light.** A buzzer plays a short tune for each expression, and three LEDs breathe or flash to match the mood.
- **Safety stops.** The motors stop if the phone disconnects or no drive command arrives for half a second.

## What's next

The audio side is built but not wired into the software yet. A Bluetooth earbud plus an amplifier on the robot plays sound from a phone or laptop. The plan is for that host device to run recorded clips and an LLM for voice Q&A, and to talk to the robot over the same WebSocket the phone uses, so it can set expressions and sync the mouth to speech.

## Hardware

- ESP32-S3 board (no camera used)
- 1.3" SH1106 I2C OLED (128x64)
- Micro servo for the head
- L298N motor driver and two DC motors
- Red, yellow and green LEDs
- Buzzer, and an LED headlight switched with a BC547
- Optional: a BC547 wired across a Bluetooth module's play/pause button

## Pins

| Part | GPIO |
|---|---|
| OLED SDA / SCL | 21 / 47 |
| Head servo | 14 |
| LEDs (red / yellow / green) | 2 / 41 / 42 |
| Buzzer | 1 |
| Headlight | 17 |
| Bluetooth play/pause | 18 |
| L298N: ENA, IN1, IN2 | 4, 5, 6 |
| L298N: ENB, IN3, IN4 | 7, 15, 16 |

The full wiring notes are in the comment at the top of the sketch.

## Getting it running

1. Install the Arduino-ESP32 core 3.x (I used 3.3.5 with Arduino IDE 2.3.7).
2. Install two libraries from the Library Manager: **U8g2** and **WebSockets** by Markus Sattler.
3. Open `kids_robot_v2/kids_robot_v2.ino`, pick your ESP32-S3 board, and upload.
4. Join the WiFi network **KidsBot** (the password is in the sketch, so change it) and open `http://192.168.4.1`.

If your phone drops the network because it has no internet, tell it to stay connected.

## Notes

- Keep the speed slider low around small children, and always supervise.
- If a wheel spins the wrong way, flip `LEFT_INVERT` or `RIGHT_INVERT` in the sketch.
- If you have an active buzzer instead of a passive one, set `BUZZER_PASSIVE` to `0`.

## Versions

- **v1:** face, head servo and LEDs.
- **v2:** everything on one ESP32-S3, with WiFi control, motors, buzzer and headlight.
- **Next:** host-linked voice and AI.
