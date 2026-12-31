# Smart door lock

A door lock that opens in three ways: an RFID card, a PIN on the keypad, or a phone over Wi-Fi. A PIC18F4580 microcontroller runs the lock, and an ESP32 adds the web page.

![The prototype: PIC18F4580, LCD, RFID reader, clock, servo and ESP32](docs/prototype.jpg)

## How it works

- **PIC18F4580:** reads the card and the keypad, shows messages on the LCD and turns the servo that moves the lock. The firmware is written in C with its own drivers for the LCD, keypad, RFID reader, clock and servo.
- **ESP32:** makes its own Wi-Fi network with a small web page. Its OPEN and CLOSE buttons send `1` or `0` to the PIC over a serial line.
- **Opening:** the door opens for 1.5 seconds, then closes by itself. A wrong PIN or an unknown card is refused, with a message on the LCD.
- **Waiting:** the LCD shows the time from a DS3231 clock.

To use the keypad, press `#`, type the PIN and press `#` again. `*` cancels.

![Keypad, LCD and servo](docs/keypad-and-lcd.jpg)

## Wiring

| Part | Connected to the PIC18F4580 (8 MHz crystal) |
|---|---|
| 16x2 LCD, 4-bit mode | RS to RD0, E to RD1, D4–D7 to RD2–RD5 |
| 4x3 keypad | Rows to RB0–RB3, columns to RB4–RB6 |
| RC522 RFID reader | SCK to RC3, MISO to RC4, MOSI to RC5, SDA to RA5, RST to RA4 |
| DS3231 clock | SCL to RA0, SDA to RA1, with 4.7k pull-ups |
| Servo | RC2 |
| ESP32 | RC6 to GPIO13 through a voltage divider, RC7 to GPIO12 |

![Schematic of the PIC side](docs/schematic.png)

The Proteus schematic shows the PIC side. The RFID reader and the ESP32 are not drawn in it.

## Build it

1. **Change the secrets first:** the PIN (`PASS`) and the card number (`uid_allowed`) in `pic/main.c`, and the Wi-Fi password (`AP_PASS`) in `esp32/esp32.ino`.
2. **PIC:** open the `pic` folder as a project in MPLAB X, build it with the XC8 compiler and program the PIC18F4580.
3. **ESP32:** open `esp32/esp32.ino` in the Arduino IDE with ESP32 board support, and upload it.
4. **Phone:** join the Wi-Fi network `SmartLock_AP` and open `192.168.4.1`.

## Limits

This is a breadboard prototype. The PIN and the card number are stored in the code, and anyone on the lock's Wi-Fi network can open the door from the web page, so it is not ready for a real door.

## Folders

- `pic/`: firmware for the PIC18F4580 (MPLAB X project)
- `esp32/`: web page and Wi-Fi for the ESP32
- `proteus/`: circuit simulation file
- `docs/`: photos and schematic
