#include "funshield.h"

constexpr int diodePins[] = {led1_pin, led2_pin, led3_pin, led4_pin};
constexpr int diodesCount = sizeof(diodePins) / sizeof(diodePins[0]);
constexpr unsigned long stepInterval = 300;

class Diode {
private:
    int diodeNumber_;
    bool currentState_;

public:
    void initialize(int diodeNumber) {
        diodeNumber_ = diodeNumber;
        pinMode(diodePins[diodeNumber_], OUTPUT);
        change(false);
    }

    void change(bool newState) {
        currentState_ = newState;
        digitalWrite(diodePins[diodeNumber_], newState ? LOW : HIGH);
    }

    bool getState() const {
        return currentState_;
    }
};

class Timer {
private:
    unsigned long previousMillis_;
    unsigned long interval_;

public:
    void begin(unsigned long interval) { 
        previousMillis_ = millis();
        interval_ = interval;
    }

    bool hasElapsed() {
        unsigned long currentMillis = millis();
        if (currentMillis - previousMillis_ >= interval_) {
            previousMillis_ += interval_;
            return true;
        }
        return false;
    }
};

Diode diodes[diodesCount];
Timer timer; 
int currentLED = 0;
bool movingUp = true;

void updateLEDPosition() {
    diodes[currentLED].change(false);

    if (movingUp) {
        if (currentLED < diodesCount - 1) {
            currentLED += 1;
        } else {
            movingUp = false;
            currentLED -= 1;
        }
    } else {
        if (currentLED > 0) {
            currentLED -= 1;
        } else {
            movingUp = true;
            currentLED += 1;
        }
    }

    diodes[currentLED].change(true);
}

void setup() {
    for (int i = 0; i < diodesCount; ++i) {
        diodes[i].initialize(i);
    }
    diodes[currentLED].change(true);
    timer.begin(stepInterval);  
}

void loop() {
    if (timer.hasElapsed()) {
        updateLEDPosition();
    }
}
