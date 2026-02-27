#include "funshield.h"

constexpr int diodePins[] = {led1_pin, led2_pin, led3_pin, led4_pin};
constexpr int buttonPins[] = {button1_pin, button2_pin, button3_pin};
constexpr int buttonsCount = sizeof(buttonPins) / sizeof(buttonPins[0]);
constexpr int diodesCount = sizeof(diodePins) / sizeof(diodePins[0]);

constexpr int maxCounterValue = 1 << diodesCount;

constexpr unsigned long firstRepeatDelay = 1000;
constexpr unsigned long repeatInterval = 300;
constexpr unsigned long debounceTime = 10;

constexpr int buttonForIncrement = 0;
constexpr int buttonForDecrement = 1;

class Timer {
private:
    unsigned long previousMillis_;
    unsigned long interval_;

public:
    void begin(unsigned long interval, unsigned long currentMillis) {
        interval_ = interval;
        previousMillis_ = currentMillis;
    }

    bool hasEllapsed(unsigned long currentMillis) {
        if ((currentMillis - previousMillis_) >= interval_) {
            previousMillis_ += interval_;
            return true;
        }
        return false;
    }
};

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
};

class Button {
private:
    int buttonNumber_;
    bool currentState_;
    bool lastState_;
    unsigned long lastDebounceTime_;
    Timer repeatTimer_;
    Timer debounceTimer_;
    bool firstRepeatHappened_;

public:
    void initialize(int buttonNumber) {
        buttonNumber_ = buttonNumber;
        pinMode(buttonPins[buttonNumber_], INPUT);
        currentState_ = false;
        lastState_ = false;
        firstRepeatHappened_ = false;
    }

    bool check(unsigned long currentMillis) {
        bool physicalState = digitalRead(buttonPins[buttonNumber_]) == LOW;

        if (physicalState != lastState_) {
            debounceTimer_.begin(debounceTime, currentMillis);
        }

      
        if (debounceTimer_.hasEllapsed(currentMillis)) {
            if (physicalState != currentState_) {
                currentState_ = physicalState;
                if (currentState_) {
                    repeatTimer_.begin(firstRepeatDelay, currentMillis);
                    firstRepeatHappened_ = false;
                    return true;
                }
            }
        }

        lastState_ = physicalState;

        if (currentState_) {
            if (repeatTimer_.hasEllapsed(currentMillis)) {
                if (!firstRepeatHappened_) {
                    firstRepeatHappened_ = true;
                    repeatTimer_.begin(repeatInterval, currentMillis);
                }
                return true;
            }
        }

        return false;
    }
};

class Counter {
  private:
    int value_;
    int maxCountVal_;
public:

    void initialize(int initialValue = 0, int maxCount = maxCounterValue) {
        value_ = initialValue;
        maxCountVal_ = maxCount;
    }

    void increment() {
        value_ = (value_ + 1) % maxCountVal_;
    }

    void decrement() {
        value_ = (value_ - 1 + maxCountVal_) % maxCountVal_;
    }

    int returnValue() {
        return value_;
    }
};

Diode diodes[diodesCount];
Button buttons[buttonsCount];
Counter counter;

void updateDisplay(int value) {
    for (int i = 0; i < diodesCount; i++) {
        bool state = ((value >> (diodesCount - 1 - i)) & 1) == 1;
        diodes[i].change(state);
    }
}

void setup() {
    for (int i = 0; i < diodesCount; i++) {
        diodes[i].initialize(i);
    }
    for (int i = 0; i < buttonsCount; i++) {
        buttons[i].initialize(i);
    }

    counter.initialize();
    updateDisplay(counter.returnValue());
}

void loop() {
    unsigned long currentMillis = millis();
    bool needChangeDisplay = false;

    if (buttons[buttonForIncrement].check(currentMillis)) {
        counter.increment();
        needChangeDisplay = true;
    }

    if (buttons[buttonForDecrement].check(currentMillis)) {
        counter.decrement();
        needChangeDisplay = true;
    }

    if (needChangeDisplay){
      updateDisplay(counter.returnValue());
    }
}
