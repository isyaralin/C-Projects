#include "funshield.h"


constexpr int diodePins[] = {led1_pin, led2_pin, led3_pin, led4_pin};
constexpr int buttonPins[] = {button1_pin, button2_pin, button3_pin};
constexpr int buttonsCount = sizeof(buttonPins) / sizeof(buttonPins[0]);
constexpr int diodesCount = sizeof(diodePins) / sizeof(diodePins[0]);

constexpr unsigned long firstRepeatDelay = 1000;
constexpr unsigned long repeatInterval = 300;
constexpr unsigned long debounceTime = 10;
constexpr unsigned long baud_rate = 9600;

constexpr int displayDigits = 4;

constexpr byte glyphMask = 0b11111111;
constexpr byte positionMask = (1 << displayDigits) - 1;

constexpr int buttonForIncrement = 0;
constexpr int buttonForDecrement = 1;
constexpr int buttonForNext = 2;

constexpr int minimumDisplayDigit = 0;
constexpr int maximumDisplayDigit = 9;

constexpr int baseOfDisplay = 10;
constexpr int digitBase = 10;

//RULE 410 + 411 + 412
constexpr int powerForDifferentBases(int base, int exponent) {
   return (exponent == 0) ? 1 : base * powerForDifferentBases(base, exponent - 1);
}

constexpr int maxValue = powerForDifferentBases(baseOfDisplay, displayDigits);

int powerOfTwo(int exponent) {
    return 1 << exponent;
}

class Display {
public:
    void initialize() {
        pinMode(latch_pin, OUTPUT);
        pinMode(clock_pin, OUTPUT);
        pinMode(data_pin, OUTPUT);
        clear();
        
    }

    void clear() {
        showGlyph(glyphMask, positionMask);
    }

    void showDigit(int digit, int positionMask) {
        if (digit < minimumDisplayDigit || digit > maximumDisplayDigit) {
            return;
        }
        showGlyph(digits[digit], positionMask);
    }

    void showGlyph(byte glyphMask, byte positionMask) {
        digitalWrite(latch_pin, LOW);
        shiftOut(data_pin, clock_pin, MSBFIRST, glyphMask);
        shiftOut(data_pin, clock_pin, MSBFIRST, positionMask);
        digitalWrite(latch_pin, HIGH);
    }
};

class Timer {
private:
    unsigned long previousMillis_ = 0;
    unsigned long interval_ = 0;

public:
    void start(unsigned long interval, unsigned long currentMillis) {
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

class Button {
private:
    int buttonNumber_;
    bool currentState_;
    bool lastState_;
    unsigned long lastDebounceTime_ = 0;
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
            debounceTimer_.start(debounceTime, currentMillis);
        }

        if (debounceTimer_.hasEllapsed(currentMillis)) {
            if (physicalState != currentState_) {
                currentState_ = physicalState;
                if (currentState_) {
                    repeatTimer_.start(firstRepeatDelay, currentMillis);
                    firstRepeatHappened_ = false;
                    return true;
                }
            }
        }

        lastState_ = physicalState;

        if (currentState_ && repeatTimer_.hasEllapsed(currentMillis)) {
            if (!firstRepeatHappened_) {
                firstRepeatHappened_ = true;
                repeatTimer_.start(repeatInterval, currentMillis);
            }
            return true;
        }
        return false;
    }
};


class Counter {
private:
    int counterValue_;
    int selectedOrder_;

public:
    Counter() : counterValue_(0), selectedOrder_(0) {}

    void increment() {
        counterValue_ = (counterValue_ + powerForDifferentBases(baseOfDisplay, selectedOrder_)) % maxValue;
    }

    void decrement() {
        counterValue_ = (counterValue_ - powerForDifferentBases(baseOfDisplay, selectedOrder_) + maxValue) % maxValue;
    }

    void goNextDigit() {
        selectedOrder_ = (selectedOrder_ + 1 + displayDigits) % displayDigits;
    }

    int getCounterValue() const {
        return counterValue_;
    }

    int getSelectedOrder() const {
        return selectedOrder_;
    }
};

Display display;
Button buttons[buttonsCount];
Counter counter;  

void displayDigit(int value, int order) {
    int digit = (value / powerForDifferentBases(baseOfDisplay, order)) % digitBase;
    int physicalPosition = (displayDigits - 1) - order;
    display.showDigit(digit, 1 << physicalPosition);
}

void setup() {
    display.initialize();
    for (int i = 0; i < buttonsCount; i++) {
        buttons[i].initialize(i);
    }
    Serial.begin(baud_rate);
}

void loop() {
    unsigned long currentMillis = millis();

    if (buttons[buttonForIncrement].check(currentMillis)) {  
        counter.increment();
    }
    if (buttons[buttonForDecrement].check(currentMillis)) {  
        counter.decrement();
    }
    if (buttons[buttonForNext].check(currentMillis)) {  
        counter.goNextDigit();
    }

    displayDigit(counter.getCounterValue(), counter.getSelectedOrder());
}
