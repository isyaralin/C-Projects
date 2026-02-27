#include "funshield.h"

constexpr int diodePins[] = {led1_pin, led2_pin, led3_pin, led4_pin};
constexpr int buttonPins[] = {button1_pin, button2_pin, button3_pin};
constexpr int buttonsCount = sizeof(buttonPins) / sizeof(buttonPins[0]);
constexpr int diodesCount = sizeof(diodePins) / sizeof(diodePins[0]);

constexpr unsigned long firstRepeatDelay = 1000;
constexpr unsigned long repeatInterval = 300;
constexpr unsigned long debounceTime = 10;
constexpr unsigned long baud_rate = 9600;
constexpr int millisecondsPerSecond = 1000;

constexpr int displayDigits = 4;
constexpr byte glyphMask = 0b11111111;
constexpr byte positionMask = (1 << displayDigits) - 1;
constexpr byte decimalGlyph = 0b01111111;

constexpr int buttonForIncrement = 0;
constexpr int buttonForDecrement = 1;
constexpr int buttonForNext = 2;

constexpr int minimumDisplayDigit = 0;
constexpr int maximumDisplayDigit = 9;
constexpr int baseOfDisplay = 10;


constexpr int decimalDotPos = 1;

constexpr int power(int base, int exponent) {
    return (exponent == 0) ? 1 : base * power(base, exponent - 1);
}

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
    Timer debounceTimer_;
    Timer repeatTimer_;
    bool firstRepeatHappened_ = false;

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

    void showDigit(int digit, int positionMask, bool dotActivated = false) {
        if (digit < minimumDisplayDigit || digit > maximumDisplayDigit) return;
        byte glyph = digits[digit];
        if (dotActivated) glyph &= decimalGlyph;
        showGlyph(glyph, positionMask);
    }

    void showGlyph(byte glyphMask, byte positionMask) {
        digitalWrite(latch_pin, LOW);
        shiftOut(data_pin, clock_pin, MSBFIRST, glyphMask);
        shiftOut(data_pin, clock_pin, MSBFIRST, positionMask);
        digitalWrite(latch_pin, HIGH);
    }
};

class NumericDisplay : public Display {
private:
    bool isDecimal_;
    bool isActive_;
    int dotPosition_;
    int numberValue_;
    int currentPosition_;
    int highestOrder_;

    void calculateOrders() {
        highestOrder_ = 0;
        int current = numberValue_;
        while (current >= baseOfDisplay) {
            highestOrder_++;
            current /= baseOfDisplay;
        }
        if (!isDecimal_ && dotPosition_ > highestOrder_) {
            highestOrder_ = dotPosition_;
        }
    }

public:
    void initialize() {
        Display::initialize();
        currentPosition_ = 0;
        isActive_ = false;
    }

    void setNumber(int newNumber) {
        numberValue_ = newNumber;
        isDecimal_ = true;                
        isActive_ = true;
        dotPosition_ = decimalDotPos; 
        calculateOrders();
    }

    void setNumber(int newNumber, int dotPosition) {
        numberValue_ = newNumber;
        dotPosition_ = dotPosition;
        isActive_ = true;
        isDecimal_ = false;               
        calculateOrders();
    }

    void deactivate() {
        isActive_ = false;
        clear();
    }

    void update() {
        if (!isActive_) return;

        if (currentPosition_ <= highestOrder_) {
            int digit = (numberValue_ / power(baseOfDisplay, currentPosition_)) % baseOfDisplay;
            bool dot = !isDecimal_ && (currentPosition_ == dotPosition_);
            int physicalPosition = (displayDigits - 1) - currentPosition_;
            showDigit(digit, 1 << physicalPosition, dot);
        } else {
            clear();
        }

        currentPosition_ = (currentPosition_ + 1) % displayDigits;
    }
};

enum class StopwatchState {
    stopState,
    runState,
    lapState
};

class Stopwatch {
private:
    StopwatchState state_ = StopwatchState::stopState;
    unsigned long startTime_ = 0;
    unsigned long elapsedTime_ = 0;
    unsigned long lapStateDisplayTime_ = 0;
    NumericDisplay& display_;

    int getDisplayValue() {
        unsigned long total = 0;
        if (state_ == StopwatchState::runState) {
            total = elapsedTime_ + (millis() - startTime_);
        } else if (state_ == StopwatchState::lapState) {
            total = lapStateDisplayTime_;
        } else if (state_ == StopwatchState::stopState) {
            total = elapsedTime_;
        }
        
        int divider = millisecondsPerSecond / power(baseOfDisplay, decimalDotPos);
        return total / divider;
    }

public:
    Stopwatch(NumericDisplay& display) : display_(display) {}

    void updateDisplay() {
        int value = getDisplayValue();
        display_.setNumber(value, decimalDotPos);
    }

    void handleButtonPresses(Button* buttons, unsigned long currentMillis) {
        if (buttons[buttonForIncrement].check(currentMillis)) {
            handleStartStop();
        }
        if (buttons[buttonForDecrement].check(currentMillis)) {
            handleLapUnlap();
        }
        if (buttons[buttonForNext].check(currentMillis)) {
            handleReset();
        }
    }

    void handleStartStop() {
        if (state_ == StopwatchState::stopState) {
            startTime_ = millis();
            state_ = StopwatchState::runState;
        } else if (state_ == StopwatchState::runState) {
            elapsedTime_ += millis() - startTime_;
            state_ = StopwatchState::stopState;
        }
    }

    void handleLapUnlap() {
        if (state_ == StopwatchState::runState) {
            lapStateDisplayTime_ = elapsedTime_ + (millis() - startTime_);
            state_ = StopwatchState::lapState;
        } else if (state_ == StopwatchState::lapState) {
            state_ = StopwatchState::runState;
        }
    }

    void handleReset() {
        if (state_ == StopwatchState::stopState) {
            elapsedTime_ = 0;
        }
    }
};

NumericDisplay display;
Button buttons[buttonsCount];
Stopwatch stopwatch(display);

void setup() {
    display.initialize();
    for (int i = 0; i < buttonsCount; i++) {
        buttons[i].initialize(i);
    }
    Serial.begin(baud_rate);
}

void loop() {
    unsigned long currentMillis = millis();

    stopwatch.handleButtonPresses(buttons, currentMillis);

   
    stopwatch.updateDisplay();

    display.update();
}
