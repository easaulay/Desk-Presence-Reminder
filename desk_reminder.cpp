#include <iostream>

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"

using namespace std;

// ==========================================
// PIN CONNECTIONS
// ==========================================

// Distance sensor
const uint TRIG_PIN = 13;
const uint ECHO_PIN = 14;

// LEDs
const uint GREEN_PIN = 15;
const uint YELLOW_PIN = 12;
const uint RED_PIN = 11;

// Passive buzzer through transistor driver
const uint BUZZER_PIN = 10;

// ==========================================
// DEMONSTRATION SETTINGS
// ==========================================

const float DETECTION_DISTANCE_CM = 30.0f;

// Yellow reminder after 10 seconds.
const uint64_t REMINDER_TIME_US = 10 * 1000000ULL;

// Red alert after 15 seconds.
const uint64_t ALERT_TIME_US = 15 * 1000000ULL;

// Alert melody lasts 10 seconds.
const uint64_t ALERT_MELODY_TIME_US = 10 * 1000000ULL;

// Break celebration lasts 3 seconds.
const uint64_t CELEBRATION_TIME_US = 3 * 1000000ULL;

// ==========================================
// DISTANCE SENSOR CLASS
// ==========================================

class DistanceSensor {
private:
    uint trig;
    uint echo;

public:
    DistanceSensor(uint trigPin, uint echoPin)
        : trig(trigPin), echo(echoPin) {

        gpio_init(trig);
        gpio_set_dir(trig, GPIO_OUT);
        gpio_put(trig, 0);

        gpio_init(echo);
        gpio_set_dir(echo, GPIO_IN);
    }

    // Returns distance in cm, or -1 if no valid echo arrives.
    float readDistance() {
        gpio_put(trig, 1);
        sleep_us(10);
        gpio_put(trig, 0);

        uint64_t waitStart = time_us_64();

        while (!gpio_get(echo)) {
            if (time_us_64() - waitStart >= 30000) {
                return -1.0f;
            }
        }

        uint64_t echoStart = time_us_64();

        while (gpio_get(echo)) {
            if (time_us_64() - echoStart >= 30000) {
                return -1.0f;
            }
        }

        uint64_t duration = time_us_64() - echoStart;

        return duration * 0.0343f / 2.0f;
    }
};

// ==========================================
// LED CLASS
// ==========================================

class LED {
private:
    uint pin;

public:
    LED(uint ledPin) : pin(ledPin) {
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_OUT);
        gpio_put(pin, 0);
    }

    void set(bool on) {
        gpio_put(pin, on);
    }
};

// ==========================================
// PASSIVE BUZZER CLASS
// ==========================================

class PassiveBuzzer {
private:
    uint pin;
    uint slice;
    uint16_t wrap;

    const float divider = 125.0f;

public:
    PassiveBuzzer(uint buzzerPin) : pin(buzzerPin) {
        gpio_set_function(pin, GPIO_FUNC_PWM);

        slice = pwm_gpio_to_slice_num(pin);

        pwm_set_clkdiv(slice, divider);

        setToneHz(1000);

        pwm_set_gpio_level(pin, 0);
        pwm_set_enabled(slice, true);
    }

    // Set the frequency for a musical note.
    void setToneHz(uint32_t frequency) {
        uint32_t period = static_cast<uint32_t>(
            clock_get_hz(clk_sys) / divider / frequency
        );

        if (period < 2) {
            period = 2;
        }

        wrap = static_cast<uint16_t>(period - 1);

        pwm_set_wrap(slice, wrap);
    }

    void set(bool on) {
        if (on) {
            pwm_set_gpio_level(pin, (wrap + 1) / 2);
        }
        else {
            pwm_set_gpio_level(pin, 0);
        }
    }
};

// ==========================================
// OPERATING STATES
// ==========================================

enum class State {
    SEAT_EMPTY,
    SEAT_OCCUPIED,
    BREAK_REMINDER,
    EXTENDED_ALERT,
    BREAK_CELEBRATION
};

// ==========================================
// CONTROLLER CLASS
// ==========================================

class DeskReminderController {
private:
    DistanceSensor sensor;

    LED green;
    LED yellow;
    LED red;
    PassiveBuzzer buzzer;

    State state = State::SEAT_EMPTY;

    uint64_t occupiedStart = 0;
    uint64_t alertStart = 0;
    uint64_t celebrationStart = 0;

    uint64_t lastReadingTime = 0;
    uint64_t lastValidTime = 0;
    uint64_t lastPrintTime = 0;

    float lastDistance = -1.0f;
    bool occupied = false;

    void changeState(State newState, uint64_t now) {
        if (newState == state) {
            return;
        }

        state = newState;

        switch (state) {
            case State::SEAT_EMPTY:
                cout << "State: Seat empty" << endl;
                break;

            case State::SEAT_OCCUPIED:
                occupiedStart = now;
                cout << "State: Seat occupied" << endl;
                break;

            case State::BREAK_REMINDER:
                cout << "State: Break reminder" << endl;
                break;

            case State::EXTENDED_ALERT:
                alertStart = now;

                cout << "State: Extended sitting alert" << endl;
                cout << "Alert melody playing" << endl;
                break;

            case State::BREAK_CELEBRATION:
                celebrationStart = now;

                cout << "State: Break celebration" << endl;
                cout << "Break taken! Great job moving." << endl;
                break;
        }
    }

public:
    DeskReminderController()
        : sensor(TRIG_PIN, ECHO_PIN),
          green(GREEN_PIN),
          yellow(YELLOW_PIN),
          red(RED_PIN),
          buzzer(BUZZER_PIN) {
    }

    void update() {
        uint64_t now = time_us_64();

        // Read the sensor approximately every 100 ms.
        if (now - lastReadingTime >= 100000) {
            lastReadingTime = now;

            float distance = sensor.readDistance();
            now = time_us_64();

            if (distance >= 2.0f && distance <= 400.0f) {
                lastDistance = distance;
                lastValidTime = now;

                occupied =
                    distance <= DETECTION_DISTANCE_CM;
            }
            else if (lastValidTime != 0 &&
                     now - lastValidTime >= 2000000) {

                occupied = false;
                lastDistance = -1.0f;
            }
        }

        // Update the operating state.
        if (state == State::BREAK_CELEBRATION) {
            // Finish the celebration before returning to monitoring.
            if (now - celebrationStart >= CELEBRATION_TIME_US) {
                if (occupied) {
                    changeState(State::SEAT_OCCUPIED, now);
                }
                else {
                    changeState(State::SEAT_EMPTY, now);
                }
            }
        }
        else if (!occupied) {
            if (state == State::EXTENDED_ALERT) {
                // Celebrate when the user moves away after the alert.
                changeState(State::BREAK_CELEBRATION, now);
            }
            else {
                changeState(State::SEAT_EMPTY, now);
            }
        }
        else if (state == State::SEAT_EMPTY) {
            changeState(State::SEAT_OCCUPIED, now);
        }
        else {
            uint64_t sittingTime = now - occupiedStart;

            if (sittingTime >= ALERT_TIME_US) {
                changeState(State::EXTENDED_ALERT, now);
            }
            else if (sittingTime >= REMINDER_TIME_US) {
                changeState(State::BREAK_REMINDER, now);
            }
        }

        // ==================================
        // LED OUTPUTS
        // ==================================

        bool greenOn = false;

        if (state == State::SEAT_OCCUPIED) {
            greenOn = true;
        }
        else if (state == State::BREAK_CELEBRATION) {
            // Flash green during the celebration.
            greenOn = ((now - celebrationStart) / 250000) % 2 == 0;
        }

        green.set(greenOn);

        yellow.set(state == State::BREAK_REMINDER);

        bool redOn =
            state == State::EXTENDED_ALERT &&
            ((now / 500000) % 2 == 0);

        red.set(redOn);

        // ==================================
        // BUZZER MELODIES
        // ==================================

        bool buzzerOn = false;

        if (state == State::EXTENDED_ALERT &&
            now - alertStart < ALERT_MELODY_TIME_US) {

            // Repeating alert melody.
            const uint32_t alertNotes[] = {
                523,
                659,
                784,
                659
            };

            uint32_t noteIndex =
                ((now - alertStart) / 300000) % 4;

            buzzer.setToneHz(alertNotes[noteIndex]);
            buzzerOn = true;
        }
        else if (state == State::BREAK_CELEBRATION &&
                 now - celebrationStart < CELEBRATION_TIME_US) {

            // Short, rising celebration tune.
            const uint32_t celebrationNotes[] = {
                523,
                659,
                784,
                1047
            };

            uint32_t noteIndex =
                ((now - celebrationStart) / 300000) % 4;

            buzzer.setToneHz(celebrationNotes[noteIndex]);

            // Add short gaps between notes for a beat.
            uint64_t notePosition =
                (now - celebrationStart) % 300000;

            buzzerOn = notePosition < 220000;
        }

        buzzer.set(buzzerOn);

        // ==================================
        // SERIAL MONITOR OUTPUT
        // ==================================

        if (now - lastPrintTime >= 1000000) {
            lastPrintTime = now;

            if (lastDistance >= 0) {
                cout << "Distance: "
                     << lastDistance
                     << " cm" << endl;
            }
            else {
                cout << "Distance: no valid reading" << endl;
            }
        }
    }
};

// ==========================================
// MAIN PROGRAM
// ==========================================

int main() {
    stdio_init_all();

    DeskReminderController controller;

    while (true) {
        controller.update();
        sleep_ms(1);
    }
}
