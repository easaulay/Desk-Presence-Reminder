# Desk Presence and Movement Reminder

**Easa · CET 2411 · Raspberry Pi Pico 2 W**

I built this reminder for students and desk workers who lose track of time while working. The timer starts when an object enters the seating area. Leaving early resets it, so time spent away from the desk does not count toward the next reminder.

![Breadboard prototype showing the ultrasonic sensor and Pico 2 W](prototype.jpg)

## Try the demo

Point the sensor into an open area. Hold a hand about 15 cm in front of it to simulate sitting down. The short intervals below are for a classroom demonstration.

| Action or elapsed time | What to expect |
|---|---|
| Clear the area beyond 30 cm | All LEDs and the buzzer are off. |
| Place a hand 2–30 cm away | Green turns on and timing begins. |
| Hold for 10 seconds total | Yellow replaces green. |
| Hold for 15 seconds total | Red flashes and a four-note melody plays for up to 10 seconds. Red keeps flashing while occupied. |
| Move away after the alert starts | Green flashes and a rising tune plays for 3 seconds. Monitoring resumes. |

Leaving before the red alert skips the celebration. Change the constants under **Demonstration settings** in the source to adjust the range and intervals, then rebuild and flash.

## Hardware and wiring

Use a Pico 2 W, an HC-SR04 ultrasonic module, three LEDs with individual current-limiting resistors, a passive buzzer, an NPN transistor driver (2N2222A), a diode, resistors, a breadboard, jumpers and a USB data cable. Pin numbers below are GPIO numbers.

| Pico | Connection |
|---|---|
| GP13 | Sensor TRIG |
| GP14 | Sensor ECHO through a voltage divider: ECHO → 1 kΩ → GP14 junction → 2 kΩ → GND |
| GP15 | Green LED through series resistor |
| GP12 | Yellow LED through series resistor |
| GP11 | Red LED through series resistor |
| GP10 | PWM signal to transistor base through 1 kΩ |
| VBUS | Sensor 5 V supply when USB powered |
| GND | Shared ground for sensor, divider, LED cathodes and transistor emitter |

The transistor switches the negative side of the buzzer. Use the buzzer's rated supply with a series current-limiting resistor and a reverse-biased protection diode across the buzzer (band toward positive). Keep the 5 V echo signal off the GPIO by using the divider.

## Build and upload

1. Install the Raspberry Pi Pico extension for VS Code and its Pico C/C++ SDK and Arm tools. Alternatively, install CMake, Ninja and the Arm GNU embedded toolchain, then clone the [Pico SDK](https://github.com/raspberrypi/pico-sdk) with submodules: `git clone --recurse-submodules https://github.com/raspberrypi/pico-sdk.git`. TinyUSB is needed for serial output.
2. Open the folder containing CMakeLists.txt. In a terminal with the tools on PATH, run the following, replacing the SDK path with your installation folder:

   ```sh
   cmake -S . -B build -G Ninja -DPICO_BOARD=pico2_w -DPICO_SDK_PATH="C:/path/to/pico-sdk"
   cmake --build build
   ```

3. Hold BOOTSEL while connecting the Pico over USB. Release it when the drive appears. Copy `build/desk_reminder.uf2` onto the drive. The Pico restarts automatically.
4. Open the Pico USB serial port in VS Code at 115200 baud. Watch for distance reports once per second and state messages whenever the state changes.

## Software and physical checks

All four classes are in [desk_reminder.cpp](desk_reminder.cpp). No separate project headers are needed. DistanceSensor measures the echo pulse, LED switches each light, PassiveBuzzer generates PWM notes, and DeskReminderController coordinates the five states using elapsed time.

| Physical test | Observed result |
|---|---|
| Move across the detection boundary | 23.05 cm registered occupied; 31.14 cm registered empty. |
| Hold a hand in range | The green LED gave way to yellow and the monitor printed “Break reminder.” |
| Continue holding | The red LED flashed and the alert melody played. |
| Withdraw after the alert | The celebration ran and the monitor printed “Break taken! Great job moving.” |

The sensor measures objects, not people. A bag can trigger the timer. A reading of 180 cm is valid but outside the occupied zone. The controller samples about every 100 ms and tolerates missing echoes for about two seconds after a valid reading.
