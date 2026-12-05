# Bake Queue: Phone Ordering and "Now Serving" System

A small ordering system for **Sunday Bake Club** that runs on **one ESP32 and one TFT screen**. It needs no router, no PC and no app.

1. The ESP32 creates its own WiFi called **SundayBakeClub**.
2. Customers join it with their phones. The order page opens by itself.
3. They pick baked goods, type their name and get a **ticket number**.
4. The order shows up on the **TFT**.
5. Press **PREPARING** when you start making it. The order turns yellow on the TFT, and the customer's phone says **"Your order is being prepared!"**.
6. Press **DONE/SERVING** when it's ready. The TFT shows **NOW SERVING #N** and flashes, and the customer's phone says **"Your order is ready!"** and vibrates.
7. Pressed the wrong button? Press **UNDO** to go back one step.

## Activities combined

| Activity | Used for |
|---|---|
| **WiFi** | ESP32 hotspot (access point mode) and web server with the order page. A DNS server makes the page pop up when a phone joins |
| **SPI** | ILI9341 TFT: "NOW SERVING #N" on top, waiting orders below (next one highlighted), queue count, phones connected |
| **Serial** | Owner console in the Serial Monitor: `PREP`, `NEXT`, `UNDO`, `READY <number>`, `LIST`, `MENU`, `CLEAR`. Uses `readStringUntil('\n')` and `toInt()` from the Serial activity |

Bonus: digital pins (3 push buttons as inputs, optional buzzer output).

## Hardware

- 1 × ESP32 DevKit
- 1 × ILI9341 SPI TFT (same one from Act 5)
- 3 × push buttons (tactile switches)
- 1 × active buzzer (optional)

## Wiring

| Part | Pin | ESP32 |
|---|---|---|
| **TFT** | VCC | 3.3V |
| | GND | GND |
| | CS | GPIO 5 |
| | RESET | 3.3V |
| | DC | GPIO 15 |
| | SDI (MOSI) | GPIO 23 |
| | SCK | GPIO 18 |
| | LED | 3.3V |
| **PREPARING button** | one leg | GPIO 32 |
| | other leg | GND |
| **DONE/SERVING button** | one leg | GPIO 33 |
| | other leg | GND |
| **UNDO button** | one leg | GPIO 26 |
| | other leg | GND |
| **Buzzer** (optional) | + | GPIO 25 |
| | − | GND |

The buttons need no resistors: the code turns on the ESP32's internal pull-ups (`INPUT_PULLUP`). On a 4-leg tactile button, use two legs on **opposite corners** (diagonal) so you're sure they're on different sides of the switch.

## Libraries (Sketch → Include Library → Manage Libraries)

- **Adafruit GFX Library** (+ Adafruit BusIO)
- **Adafruit ILI9341**

WiFi, WebServer and DNSServer come with the ESP32 board package.

## Upload

1. Put `bake_queue.ino` in a folder named `bake_queue`.
2. Select **ESP32 Dev Module** and the COM port, then upload.
3. Serial Monitor (115200) shows `BAKE QUEUE READY`.

To change the menu, edit the `MENU[]` list near the top. Each line is: category (card on the phone), small label (`classic` / `flavored`, or empty), name, option (box size) and price. The phone page and the kitchen screen update by themselves.

## Demo (for the presentation)

1. Show the TFT ("No orders yet", NOW SERVING "--").
2. Ask 3 or 4 classmates to join the **SundayBakeClub** WiFi and order. If the page doesn't pop up, they open **http://192.168.4.1**.
3. Orders appear on the TFT with a beep. The first one is highlighted as **NEXT**.
4. Press **PREPARING**. Order #1 turns yellow on the TFT, and that classmate's phone says "Your order is being prepared!".
5. Press **DONE/SERVING**. The TFT flashes **NOW SERVING #1**, and that classmate's phone shows "Your order is ready!". Everyone else's phone updates how many orders are ahead of them.
6. Press **UNDO**. Order #1 goes back to preparing, to show how mistakes are fixed. Press **DONE/SERVING** again.
7. In the Serial Monitor (115200, "Newline" line ending): `LIST` shows all orders, `READY 3` serves order #3 out of turn, `MENU` prints the menu, `CLEAR` resets, `REDRAW` restarts the screen. `PREP`, `NEXT` and `UNDO` work like the 3 buttons.

## Troubleshooting

| Problem | Fix |
|---|---|
| TFT white | Check CS 5, DC 15, SCK 18, SDI 23 |
| Screen turns white | The code now runs the TFT at 20 MHz, ignores presses faster than 0.3 s, and restarts the screen by itself after button spam. If it still happens, type `REDRAW` in the Serial Monitor, use shorter wires, and make sure TFT VCC and LED are on 3.3V with a solid GND |
| A button does nothing | Check it's wired to the right GPIO and GND; try the diagonal legs; test with the matching Serial command (`PREP`, `NEXT`, `UNDO`) |
| Serial commands do nothing | Set the Serial Monitor line ending to **Newline** and baud to **115200** |
| Page doesn't open by itself | Open http://192.168.4.1. Turn off mobile data if the phone keeps leaving the WiFi |
| iPhone says "No Internet Connection" | Tap **Use Without Internet** or stay connected; the page still works |
