#include "funshield.h"
#include "input.h"

constexpr int diodePins[]   = { led1_pin, led2_pin, led3_pin, led4_pin };
constexpr int buttonPins[]  = { button1_pin, button2_pin, button3_pin };
constexpr int buttonsCount  = sizeof(buttonPins) / sizeof(buttonPins[0]);
constexpr int diodesCount   = sizeof(diodePins)  / sizeof(diodePins[0]);

constexpr unsigned long debounceTime = 10;
constexpr unsigned long firstRepeatDelay = 1000;
constexpr unsigned long repeatInterval = 300;
constexpr unsigned long baud_rate = 9600;

constexpr int displayPositions = 4;
constexpr unsigned long scrollInterval = 300;
constexpr byte emptyGlyph = 0b11111111;

constexpr int minimumDisplayDigit = 0;
constexpr int maximumDisplayDigit = 9;

constexpr byte dotPosition = 0b01111111;

constexpr byte letters[] = {
  0b10001000, 0b10000011, 0b11000110, 0b10100001,
  0b10000110, 0b10001110, 0b10000010, 0b10001001,
  0b11111001, 0b11100001, 0b10000101, 0b11000111,
  0b11001000, 0b10101011, 0b10100011, 0b10001100,
  0b10011000, 0b10101111, 0b10010010, 0b10000111,
  0b11000001, 0b11100011, 0b10000001, 0b10110110,
  0b10010001, 0b10100100
};

class Timer {
 private:
  unsigned long prev_ = 0, interval_ = 0;
 public:
  void start(unsigned long interval, unsigned long now) {
    interval_ = interval;
    prev_     = now;
  }
  bool hasEllapsed(unsigned long now) {
    if (now - prev_ >= interval_) {
      prev_ += interval_;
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
    showGlyph(emptyGlyph, (1 << displayPositions) - 1);
  }

  void showGlyph(byte segs, byte posMask) {
    digitalWrite(latch_pin, LOW);
    shiftOut(data_pin, clock_pin, MSBFIRST, segs);
    shiftOut(data_pin, clock_pin, MSBFIRST, posMask);
    digitalWrite(latch_pin, HIGH);
  }

  void showDigit(int d, byte posMask, bool dot = false) {
    if (d < minimumDisplayDigit || d > maximumDisplayDigit) return;
    byte g = digits[d];
    if (dot) g &= dotPosition;
    showGlyph(g, posMask);
  }

  void showChar(char symbol, byte posMask) {
    byte glyph = emptyGlyph;

    if (isDigit(symbol)) {
      showDigit(symbol - '0', posMask);
    } else if (isAlpha(symbol)) {
      int idx;
      if (isLowerCase(symbol)) {
        idx = symbol - 'a';
      } else {
        idx = symbol - 'A';
      }
      glyph = letters[idx];
      showGlyph(glyph, posMask);
    } else {
      showGlyph(emptyGlyph, posMask);
    }
  }
};

class TextDisplay : public Display {
 private:
  char buf_[displayPositions];
  int  scanPos_ = 0;

 public:
  void initialize() {
    Display::initialize();
    clearDisplay();
  }

  void clearDisplay() {
    for (int i = 0; i < displayPositions; ++i)
      buf_[i] = ' ';
  }

  void shiftLeft(){
    char *p = buf_;
    char *last = buf_ + displayPositions;

    while (p + 1 < last){
      *p = *(p + 1);
      ++p;
    }

    *p = ' ';
  }

  void setRightmostChar(char c) {
    buf_[displayPositions - 1] = c;
  }

  char get(int pos) const {
    if (pos >= 0 && pos < displayPositions) {
      return buf_[pos];
    }
    return ' ';
  }

  void update() {
    byte mask = 1 << scanPos_;
    showChar(buf_[scanPos_], mask);
    scanPos_ = (scanPos_ + 1) % displayPositions;
  }
};

class RunningMessage {
 private:
  const char* msg_ = 0;
  const char* ptr_ = 0;
  Timer tmr_;

 public:
  void initialize(unsigned long now) {
    msg_ = 0;
    ptr_ = 0;
    tmr_.start(scrollInterval, now);
  }

  void start(const char* m, unsigned long now, TextDisplay& d) {
    msg_ = m;
    ptr_ = m;
    d.clearDisplay();
    tmr_.start(scrollInterval, now);
  }

  bool update(unsigned long now, TextDisplay& d) {
    if (!tmr_.hasEllapsed(now)) return false;

    if (msg_) {
      if (*ptr_) {
        d.shiftLeft();
        d.setRightmostChar(*ptr_++);
        return false;
      } else {
        d.shiftLeft();
        d.setRightmostChar(' ');
        bool allSpaces = true;
        for (int i = 0; i < displayPositions; ++i) {
          if (d.get(i) != ' ') {
            allSpaces = false;
            break;
          }
        }
        if (allSpaces) {
          msg_ = 0;
          ptr_ = 0;
          return true;
        }
        return false;
      }
    }
    return false;
  }
};

SerialInputHandler inputHandler;
TextDisplay textDisplay;
RunningMessage scroller;

void beingScrolled(unsigned long now){
  const char* m0 = inputHandler.getMessage();
  scroller.start(m0, millis(), textDisplay); 
}

void setup() {
  Serial.begin(baud_rate);
  textDisplay.initialize();
  inputHandler.initialize();
  scroller.initialize(millis());

  beingScrolled(millis());
}

void loop() {
  unsigned long now = millis();
  inputHandler.updateInLoop();

  if (scroller.update(now, textDisplay)) {
    beingScrolled(now);
  }

  textDisplay.update();
}
