/**************************************************************************

  MIDI Muppet Max Config - universal firmware for MIDI Muppet Max (four
  buttons) and MIDI Muppet HX (two buttons), set up from the web editor over USB
  ======================================================================

  Based on MIDI Muppet HX by Matthias Wientapper
  https://github.com/mattzzw/midi_muppet_hx_2btn

  Copyright (C) 2026 Jon Solberg

  This program is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with this program. If not, see <https://www.gnu.org/licenses/>.

  ------------------------------------------------------------------------
  The HX Stomp modes and MIDI helpers come from MIDI Muppet HX, used
  under the following licence:

  BSD 3-Clause License

  Copyright (c) 2020, Matthias Wientapper
  All rights reserved.

  Redistribution and use in source and binary forms, with or without
  modification, are permitted provided that the following conditions are met:

  1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

  2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

  3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

  THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
  AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
  IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
  DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
  FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
  DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
  SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
  CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
  OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
  OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

  ------------------------------------------------------------------------

  Hardware (same as the other MIDI Muppet Max sketches)
  --------
  - Buttons 1-4      D2, D3, D6, D8 (to ground, internal pull-ups)
  - LED green / red  D4, D5 (bicolor LED, common cathode or common anode,
                     red dimmable)
  - MIDI out         TX (D1)
  - Board: Arduino Nano or Pro Mini, ATmega168 or ATmega328P,
    16 MHz (5 V) or 8 MHz (3.3 V Pro Mini) - build with the matching board setting
  - No extra libraries needed.
  - Also runs on the original two button MIDI Muppet HX (switches on D2 = UP
    and D3 = DN, same LED pins); choose "MIDI Muppet HX (two buttons)" in the editor.

  How it is set up
  ----------------
  All settings live in EEPROM and are written by the web editor:
  https://jonsolberg.github.io/midi_muppet_max/

  When the editor opens the USB port, the Arduino restarts. For the first
  1.5 seconds after power-up the firmware listens on USB at 115200 baud
  (57600 on 8 MHz boards).
  If the editor says hello it stays in setup mode (LED blinks green/red);
  otherwise it switches the serial port to MIDI speed and works as a
  foot switch. Nothing is sent to the MIDI socket while it listens.

  Setup protocol (text lines, newline terminated)
  -----------------------------------------------
  MM?          -> MM4 <firmware version> <168|328> <header size> <MHz> <max pages>
  R            -> C <setup as hex: header + pages>
  W <addr> <hex>  -> OK | ERR <reason>  (writes up to 32 bytes of the setup to
                                         EEPROM, addr = byte offset in 4 hex digits)
  S            -> OK | ERR invalid    (checks the written setup and starts using it;
                                       an invalid setup is replaced by the defaults)
  D            -> OK                  (back to defaults)
  L <1|2>      -> OK                  (flash green / red)
  Q            -> BYE                 (leave setup mode, start as foot switch)
  While in setup mode the firmware reports button presses as
  P <button 1-4> <1 down | 0 up>

  Profiles
  --------
  Generic:   every button has a short and a long press action.
  HX Stomp:  buttons 1 and 2 work as UP / DN of the original MIDI Muppet HX
             (scroll, footswitch, snapshot, looper and tuner modes, hold
             both to change mode); buttons 3 and 4 use their actions.

  Setup layout (EEPROM from address 0)
  ------------
  Header, 20 bytes: 'M' '4' version profile channel flags brightness long-press
  position[4] tempo(2) clock-flags pages checksum(2) 0 0. Then one block of 160
  bytes per page: 8 presses (switch 1 short, 1 long, 2 short …) of 4 commands
  each. The checksum is the 16-bit sum of 0x5A5A and every other byte of the
  header and the pages in use. Setups from firmware 1–7 are converted at start-up.

  Pages
  -----
  With more than one page, holding switches 1 and 2 together goes to the next
  page and holding 3 and 4 to the previous one (the LED flashes yellow once per
  page number). A switch that acts on press waits 60 ms for its neighbour, so
  that stepping on both doesn't send its command first. Page commands go to a
  page from any press. The pedal starts on page 1.

  Commands (5 bytes: type, channel, a, b, c; channel 0 = the global one)
  --------
  0 none
  1 Program Change       a = program
  2 Control Change       a = controller, b = value
  3 CC toggle            a = controller, b = first press, c = second press
  4 CC momentary         a = controller, b = on press, c = on release
                         (short press only; the button then has no long press)
  5 Next program         a = first, b = last (wraps around)
  6 Previous program     a = first, b = last (wraps around)
  7 HX tuner             toggles the HX Stomp tuner (CC 68) and, in the
                         HX Stomp profile, the tuner mode
  8 Bank + Program       a = program, b = bank (CC 0), for pedals with more
                         than 128 presets (Strymon Iridium, TimeLine)
  9 Tap tempo            sets the MIDI clock tempo from the time between taps
                         (and starts the clock if it is stopped)
 10 MIDI clock on/off    starts or stops sending MIDI clock
 11 Set tempo            a + b * 128 = tempo in BPM (and starts the clock)
 12 Go to page           a = page (0 = page 1)
 13 Next page / 14 Previous page (wraps around)

  MIDI clock
  ----------
  The pedal can send MIDI clock (24 ticks per quarter note) so that delays,
  loopers and drum machines follow one tempo. The start tempo and whether the
  clock runs from power-up are set in the editor; tap tempo, Set tempo and
  MIDI clock on/off change it while you play. Optionally Start/Stop is sent
  when the clock is switched on and off, and the LED blinks in time.

**************************************************************************/

#include <EEPROM.h>

#define FW_VERSION 8

// ---------------------------------------------------------------- pins
const uint8_t BTN_PINS[4] = {2, 3, 6, 8};
#define LED_GRN 4
#define LED_RED 5

// ---------------------------------------------------------------- config
#define CFG_ADDR      0
#define CFG_SIZE      20          // the header, kept in RAM; the pages are read from EEPROM
#define CFG_VERSION   3
#define PAGE_SIZE     160         // 8 presses x 4 commands x 5 bytes
#define PRESS_SIZE    20
#define CMDS          4
#define HX_MODE_ADDR  E2END       // last HX Stomp mode, kept between power-ups
#define MAX_PAGES     ((E2END + 1 - CFG_SIZE - 1) / PAGE_SIZE > 4 ? 4 : (E2END + 1 - CFG_SIZE - 1) / PAGE_SIZE)

enum { P_MAGIC0 = 0, P_MAGIC1, P_VERSION, P_PROFILE, P_CHANNEL, P_FLAGS,
       P_RED, P_LONG, P_POS, P_BPM_LO = 12, P_BPM_HI, P_CLOCK, P_PAGES, P_SUM_LO, P_SUM_HI };

#define PROFILE_GENERIC 0
#define PROFILE_HX      1

#define FLAG_LED_FEEDBACK 0x01
#define FLAG_HX_LOOPER    0x02
#define FLAG_TWO_SWITCHES 0x04   // original two button MIDI Muppet HX: only switches 1 and 2
#define FLAG_LED_INVERTED 0x08   // common anode LED: a colour is lit when its pin is LOW
#define FLAG_LED_HOLD     0x10   // generic profile: LED lit only while a switch is held
#define FLAG_IDLE_GLOW    0x20   // generic profile: faint red when idle, shows the pedal is on

#define CLOCK_RUN         0x01   // send MIDI clock from power-up
#define CLOCK_STARTSTOP   0x02   // send Start / Stop when the clock is switched on / off
#define CLOCK_LED         0x04   // generic profile: the LED blinks green on every beat
#define BPM_MIN 30
#define BPM_MAX 300

enum { A_NONE = 0, A_PC, A_CC, A_CC_TOGGLE, A_CC_MOMENTARY, A_PC_NEXT, A_PC_PREV, A_HX_TUNER, A_PC_BANK,
       A_TAP, A_CLOCK, A_TEMPO, A_PAGE, A_PAGE_NEXT, A_PAGE_PREV };

uint8_t cfg[CFG_SIZE];

// HX Stomp profile modes (declared here so the Arduino IDE prototypes work)
enum modes_t {SCROLL, SNAPSHOT, FS, LOOPER, TUNER};
modes_t MODE, LAST_MODE, MODE_BEFORE_SNAPSHOT;
enum lmodes_t {PLAY, RECORD, OVERDUB, STOP};
lmodes_t LPR_MODE = STOP;

uint8_t page = 0;                       // the page in use (0 = page 1)
uint8_t pages() { return cfg[P_PAGES]; }

// A command: press = button * 2 + (0 short, 1 long), cmd 0-3
uint16_t cmdAddr(uint8_t pg, uint8_t press, uint8_t cmd) {
  return CFG_SIZE + pg * PAGE_SIZE + press * PRESS_SIZE + cmd * 5;
}
void readCmd(uint8_t pg, uint8_t press, uint8_t cmd, uint8_t *p) {
  uint16_t a = cmdAddr(pg, press, cmd);
  for (uint8_t i = 0; i < 5; i++) p[i] = EEPROM.read(a + i);
}
uint8_t cmdType(uint8_t press, uint8_t cmd) { return EEPROM.read(cmdAddr(page, press, cmd)); }

uint16_t setupSize(const uint8_t *c) { return CFG_SIZE + c[P_PAGES] * PAGE_SIZE; }

// 16-bit sum over the header (without the checksum) and the pages, as stored in EEPROM
uint16_t checksum(const uint8_t *c) {
  uint16_t s = 0x5A5A;
  for (uint8_t i = 0; i < CFG_SIZE; i++) if (i != P_SUM_LO && i != P_SUM_HI) s += c[i];
  for (uint16_t a = CFG_SIZE; a < setupSize(c); a++) s += EEPROM.read(CFG_ADDR + a);
  return s;
}

uint16_t cfgBpm(const uint8_t *c) { return c[P_BPM_LO] | (c[P_BPM_HI] << 8); }

bool configValid(const uint8_t *c) {
  uint16_t sum = checksum(c);
  return c[P_MAGIC0] == 'M' && c[P_MAGIC1] == '4' && c[P_VERSION] == CFG_VERSION &&
         c[P_CHANNEL] <= 15 && c[P_PROFILE] <= PROFILE_HX && c[P_PAGES] >= 1 && c[P_PAGES] <= MAX_PAGES &&
         cfgBpm(c) >= BPM_MIN && cfgBpm(c) <= BPM_MAX &&
         c[P_SUM_LO] == (sum & 0xFF) && c[P_SUM_HI] == (sum >> 8);
}

void saveHeader() {
  uint16_t sum = checksum(cfg);
  cfg[P_SUM_LO] = sum & 0xFF; cfg[P_SUM_HI] = sum >> 8;
  for (uint8_t i = 0; i < CFG_SIZE; i++) EEPROM.update(CFG_ADDR + i, cfg[i]);
}

void writeCmd(uint8_t pg, uint8_t press, uint8_t cmd, uint8_t type, uint8_t ch, uint8_t a, uint8_t b, uint8_t c) {
  uint16_t ad = cmdAddr(pg, press, cmd);
  const uint8_t v[5] = {type, ch, a, b, c};
  for (uint8_t i = 0; i < 5; i++) EEPROM.update(ad + i, v[i]);
}

void clearPage(uint8_t pg) {
  for (uint8_t i = 0; i < PAGE_SIZE; i++) EEPROM.update(CFG_ADDR + CFG_SIZE + pg * PAGE_SIZE + i, 0);
}

void baseHeader() {
  memset(cfg, 0, CFG_SIZE);
  cfg[P_MAGIC0] = 'M'; cfg[P_MAGIC1] = '4'; cfg[P_VERSION] = CFG_VERSION;
  cfg[P_PROFILE] = PROFILE_GENERIC;
  cfg[P_FLAGS] = FLAG_LED_FEEDBACK | FLAG_HX_LOOPER;
  cfg[P_RED] = 64;
  cfg[P_LONG] = 80;  // 800 ms
  cfg[P_BPM_LO] = 120;                    // 120 BPM, clock off
  cfg[P_PAGES] = 1;
  for (uint8_t i = 0; i < 4; i++) cfg[P_POS + i] = 3 - i;   // top row 4 3, bottom row 2 1 (editor picture only)
}

// Defaults: the same presets as the RC-500 / Terraform sketches, one page
void defaultConfig() {
  baseHeader();
  clearPage(0);
  const uint8_t progs[4][2] = {{1, 5}, {0, 4}, {3, 7}, {2, 6}};
  for (uint8_t b = 0; b < 4; b++) {
    writeCmd(0, b * 2, 0, A_PC, 0, progs[b][0], 0, 0);
    writeCmd(0, b * 2 + 1, 0, A_PC, 0, progs[b][1], 0, 0);
  }
  saveHeader();
}

// A setup saved by firmware 1-6 (version 1, 53 bytes) or 7 (version 2, 56 bytes):
// one command per press at bytes 12-51. It becomes page 1, with the clock settings
// of version 2 (or 120 BPM, clock off), and the HX Stomp mode moves to its new place.
bool convertOldSetup() {
  uint8_t old[56];
  for (uint8_t i = 0; i < 56; i++) old[i] = EEPROM.read(CFG_ADDR + i);
  if (old[0] != 'M' || old[1] != '4' || (old[2] != 1 && old[2] != 2)) return false;
  uint8_t n = old[2] == 1 ? 52 : 55, s = 0x5A;
  for (uint8_t i = 0; i < n; i++) s += old[i];
  if (old[n] != s) return false;
  uint8_t hxMode = EEPROM.read(100);
  baseHeader();
  memcpy(cfg + P_PROFILE, old + 3, 9);          // profile, channel, flags, brightness, long press, positions
  if (old[2] == 2) { cfg[P_BPM_LO] = old[52]; cfg[P_BPM_HI] = old[53]; cfg[P_CLOCK] = old[54]; }
  clearPage(0);
  for (uint8_t press = 0; press < 8; press++) {
    const uint8_t *a = old + 12 + press * 5;
    writeCmd(0, press, 0, a[0], a[1], a[2], a[3], a[4]);
  }
  EEPROM.update(HX_MODE_ADDR, hxMode);
  saveHeader();
  return configValid(cfg);
}

void loadConfig() {
  for (uint8_t i = 0; i < CFG_SIZE; i++) cfg[i] = EEPROM.read(CFG_ADDR + i);
  if (configValid(cfg)) return;
  if (convertOldSetup()) return;
  defaultConfig();
}

// ---------------------------------------------------------------- MIDI
void midiProgChange(uint8_t ch, uint8_t p) {
  Serial.write(0xc0 | (ch & 0x0f));
  Serial.write(p & 0x7f);
}

void midiCtrlChange(uint8_t ch, uint8_t c, uint8_t v) {
  Serial.write(0xb0 | (ch & 0x0f));
  Serial.write(c & 0x7f);
  Serial.write(v & 0x7f);
}

uint8_t globalCh() { return cfg[P_CHANNEL]; }
void cc(uint8_t c, uint8_t v) { midiCtrlChange(globalCh(), c, v); }

// ---------------------------------------------------------------- MIDI clock
// 24 ticks per quarter note, timed with micros(). Real-time bytes may be sent
// between the bytes of other messages, so a tick never waits for anything.
bool clockRunning = false;
uint16_t bpm = 120;
uint32_t tickUs = 2500000UL / 120;       // microseconds per tick: 60 s / (bpm * 24)
uint32_t nextTick = 0;
uint8_t tickInBeat = 0;                  // 0 = the tick that starts a beat
unsigned long beatAt = 0;                // millis() of the last beat, for the LED

void setTempo(uint16_t t) {
  if (t < BPM_MIN) t = BPM_MIN;
  if (t > BPM_MAX) t = BPM_MAX;
  bpm = t;
  tickUs = 2500000UL / t;
}

// Starts the beat now: the next tick goes out at once and counts as beat 1
void restartBeat() { nextTick = micros(); tickInBeat = 0; }

void clockStart() {
  if (clockRunning) return;
  if (cfg[P_CLOCK] & CLOCK_STARTSTOP) Serial.write(0xFA);   // Start
  clockRunning = true;
  restartBeat();
}

void clockStop() {
  if (!clockRunning) return;
  clockRunning = false;
  if (cfg[P_CLOCK] & CLOCK_STARTSTOP) Serial.write(0xFC);   // Stop
}

void serviceClock() {
  if (!clockRunning) return;
  uint32_t now = micros();
  if ((int32_t)(now - nextTick) < 0) return;
  Serial.write(0xF8);
  if (tickInBeat == 0) beatAt = millis();
  if (++tickInBeat >= 24) tickInBeat = 0;
  nextTick += tickUs;
  if ((int32_t)(now - nextTick) > (int32_t)tickUs) nextTick = now + tickUs;   // fell behind: no burst of ticks
}

// Tap tempo: the average of the last three gaps between taps, a pause of
// more than two seconds starts over. Every tap also starts the beat.
#define TAP_RESET_MS 2000
unsigned long lastTap = 0;
uint16_t tapGaps[3];
uint8_t tapCount = 0;

void tapTempo() {
  unsigned long now = millis();
  unsigned long gap = now - lastTap;
  lastTap = now;
  if (tapCount && gap <= TAP_RESET_MS && gap >= 60000UL / BPM_MAX / 2) {
    for (uint8_t i = 2; i > 0; i--) tapGaps[i] = tapGaps[i - 1];
    tapGaps[0] = gap;
    uint8_t n = tapCount < 3 ? tapCount : 3;
    uint32_t sum = 0;
    for (uint8_t i = 0; i < n; i++) sum += tapGaps[i];
    setTempo((60000UL * n + sum / 2) / sum);
    if (tapCount < 3) tapCount++;
  } else {
    tapCount = 1;                        // first tap: only starts the beat
  }
  if (!clockRunning) clockStart();
  restartBeat();
}

// delay() that keeps the clock going
void wait(uint16_t ms) {
  unsigned long start = millis();
  while (millis() - start < ms) serviceClock();
}

// ---------------------------------------------------------------- LED
// Flashes run in the background so buttons never wait for the LED.
uint8_t flashLed = 0, flashLeft = 0;     // flashLeft counts on+off halves
unsigned long flashNext = 0;
#define FLASH_MS 70
#define LED_BOTH 0xFF                   // yellow: both colours

// LED levels are 0 (off) to 255 (full). Red (D5) is dimmed with hardware PWM;
// green (D4) has no PWM pin, so Timer2 switches it in software (about 490 Hz).
bool ledInverted() { return cfg[P_FLAGS] & FLAG_LED_INVERTED; }
uint8_t brightness() { return cfg[P_RED] ? cfg[P_RED] : 1; }
uint8_t curGreen = 255, curRed = 255;   // 255 + 1 = "unknown" at start, see leds()
bool ledsKnown = false;
bool greenOn = false;
volatile uint8_t greenDuty = 0;

inline void greenPin(bool lit) {
  if (lit != ledInverted()) PORTD |= _BV(4); else PORTD &= ~_BV(4);   // D4 = PD4
}

ISR(TIMER2_OVF_vect)  { uint8_t d = greenDuty; if (d && d < 255) greenPin(true); }
ISR(TIMER2_COMPB_vect) { uint8_t d = greenDuty; if (d && d < 255) greenPin(false); }

void initGreenPwm() {
  TCCR2A = _BV(WGM21) | _BV(WGM20);   // fast PWM, the OC2 pins stay disconnected
  TCCR2B = _BV(CS22) | _BV(CS20);     // clock / 128
  OCR2B = 0;
  TIMSK2 = _BV(TOIE2) | _BV(OCIE2B);
}

void applyGreen(uint8_t level) {
  greenDuty = level;
  OCR2B = level;
  if (level == 0) greenPin(false);
  else if (level == 255) greenPin(true);
}

void applyRed(uint8_t level) {
  if (!ledInverted()) {
    if (level == 0) digitalWrite(LED_RED, LOW);
    else if (level == 255) digitalWrite(LED_RED, HIGH);
    else analogWrite(LED_RED, level);
  } else {                                      // common anode: low = lit
    if (level == 0) digitalWrite(LED_RED, HIGH);
    else analogWrite(LED_RED, 255 - level);
  }
}

// Sets both colours, touching the pins only when something changes
void leds(uint8_t green, uint8_t red) {
  if (!ledsKnown || green != curGreen) applyGreen(green);
  if (!ledsKnown || red != curRed) applyRed(red);
  curGreen = green; curRed = red; ledsKnown = true;
}

void ledGreen(bool on) { greenOn = on; leds(on ? brightness() : 0, curRed); }
void ledRed(bool on) { leds(curGreen, on ? brightness() : 0); }

// Faint red when idle, if chosen: 1/16 of the brightness, at least just visible
uint8_t glowLevel() {
  if (!(cfg[P_FLAGS] & FLAG_IDLE_GLOW)) return 0;
  uint8_t g = brightness() / 16;
  return g ? g : 1;
}

// Flashes for a program change, counted from the number shown in the editor (0–127):
// 1, 5, 9 … flash once, 2, 6 … twice, 3, 7 … three times, 4, 8 … and 0 four times.
uint8_t pcFlashes(uint8_t prog) { return (prog + 3) % 4 + 1; }

void flash(uint8_t led, uint8_t times) {
  if (!(cfg[P_FLAGS] & FLAG_LED_FEEDBACK) || times == 0) return;
  flashLed = led;
  flashLeft = times * 2;
  flashNext = millis();
}

bool flashing() { return flashLeft > 0; }

void updateFlash() {
  if (!flashLeft || (long)(millis() - flashNext) < 0) return;
  bool on = (flashLeft % 2) == 0;
  ledGreen(false); ledRed(false);
  if (on) {
    if (flashLed == LED_RED) ledRed(true);
    else if (flashLed == LED_BOTH) { ledRed(true); ledGreen(true); }
    else ledGreen(true);
  }
  flashLeft--;
  flashNext = millis() + FLASH_MS;
}

// Blocking flash, used only at power-up
void flashBlocking(uint8_t led, uint8_t times, uint16_t ms) {
  for (uint8_t i = 0; i < times; i++) {
    if (led == LED_RED) ledRed(true); else ledGreen(true);
    wait(ms);
    ledGreen(false); ledRed(false);
    wait(ms);
  }
}

// ---------------------------------------------------------------- buttons
#define DEBOUNCE_MS 20

struct Button {
  bool down;            // debounced state
  bool raw;
  unsigned long changed;
  unsigned long downAt;
  bool longDone;        // long press already handled (or skipped) for this press
  bool pending;         // acts on press, waiting CHORD_WAIT_MS for its neighbour
  bool chord;           // part of a page chord: does nothing on its own
  bool chordDone;       // the chord already changed the page
};
Button btn[4];

uint16_t longMs() { return cfg[P_LONG] < 20 ? 200 : cfg[P_LONG] * 10; }

void (*onDown)(uint8_t b);
void (*onUp)(uint8_t b);
void (*onLong)(uint8_t b);

uint8_t switches() { return (cfg[P_FLAGS] & FLAG_TWO_SWITCHES) ? 2 : 4; }

void initButtons() {
  for (uint8_t i = 0; i < 4; i++) {
    pinMode(BTN_PINS[i], INPUT_PULLUP);
    btn[i].raw = btn[i].down = (digitalRead(BTN_PINS[i]) == LOW);
    btn[i].changed = millis();
    btn[i].longDone = true;   // a button held at power-up does nothing
  }
}

void readButtons() {
  unsigned long now = millis();
  for (uint8_t i = 0; i < switches(); i++) {
    Button &b = btn[i];
    bool raw = digitalRead(BTN_PINS[i]) == LOW;
    if (raw != b.raw) { b.raw = raw; b.changed = now; }
    if (raw != b.down && now - b.changed >= DEBOUNCE_MS) {
      b.down = raw;
      if (raw) { b.downAt = now; b.longDone = false; b.pending = b.chord = b.chordDone = false; onDown(i); }
      else onUp(i);
    }
    if (b.down && !b.longDone && now - b.downAt >= longMs()) {
      b.longDone = true;
      onLong(i);
    }
  }
}

// ---------------------------------------------------------------- actions
uint8_t program[16];            // last program sent on each MIDI channel, for next/previous
uint8_t toggled[16];            // state of CC toggle commands: one bit per page, press and command
bool flashedThisPress;          // only the first command of a press flashes the LED

void hxToggleTuner();

bool toggleBit(uint8_t pg, uint8_t press, uint8_t cmd) {
  uint8_t i = (pg * 8 + press) * CMDS + cmd;
  toggled[i >> 3] ^= _BV(i & 7);
  return toggled[i >> 3] & _BV(i & 7);
}

void feedback(uint8_t led, uint8_t times) {
  if (flashedThisPress) return;
  flashedThisPress = true;
  flash(led, times);
}

void setPage(uint8_t p) {
  page = p % pages();
  flashedThisPress = false;
  feedback(LED_BOTH, page + 1);          // yellow, once per page number
}

// Runs one command. 'released' is true when a momentary switch goes up.
void runCmd(uint8_t pg, uint8_t press, uint8_t cmd, const uint8_t *p, bool released) {
  uint8_t ch = p[1] ? p[1] - 1 : globalCh();
  uint8_t led = (press & 1) ? LED_RED : LED_GRN;
  uint8_t &prog = program[ch];

  switch (p[0]) {
    case A_PC:
      prog = p[2];
      midiProgChange(ch, prog);
      feedback(led, pcFlashes(prog));
      break;
    case A_PC_BANK:
      midiCtrlChange(ch, 0, p[3]);      // bank select first, then the program
      prog = p[2];
      midiProgChange(ch, prog);
      feedback(led, pcFlashes(prog));
      break;
    case A_CC:
      midiCtrlChange(ch, p[2], p[3]);
      feedback(led, 1);
      break;
    case A_CC_TOGGLE: {
      bool on = toggleBit(pg, press, cmd);
      midiCtrlChange(ch, p[2], on ? p[3] : p[4]);
      feedback(on ? LED_GRN : LED_RED, 1);
      break;
    }
    case A_CC_MOMENTARY:
      midiCtrlChange(ch, p[2], released ? p[4] : p[3]);
      if (!released) feedback(led, 1);
      break;
    case A_PC_NEXT:
    case A_PC_PREV: {
      uint8_t lo = min(p[2], p[3]), hi = max(p[2], p[3]);
      if (prog < lo || prog > hi) prog = (p[0] == A_PC_NEXT) ? lo : hi;
      else if (p[0] == A_PC_NEXT) prog = (prog >= hi) ? lo : prog + 1;
      else prog = (prog <= lo) ? hi : prog - 1;
      midiProgChange(ch, prog);
      feedback(led, pcFlashes(prog));
      break;
    }
    case A_HX_TUNER:
      if (cfg[P_PROFILE] == PROFILE_HX) hxToggleTuner();
      else { midiCtrlChange(ch, 68, 0); feedback(led, 2); }
      break;
    case A_TAP:
      tapTempo();
      feedback(LED_GRN, 1);
      break;
    case A_CLOCK:
      if (clockRunning) { clockStop(); feedback(LED_RED, 1); }
      else { clockStart(); feedback(LED_GRN, 1); }
      break;
    case A_TEMPO:
      setTempo(p[2] | (p[3] << 7));
      if (!clockRunning) clockStart();
      restartBeat();
      feedback(led, 1);
      break;
    case A_PAGE:      setPage(p[2]); break;
    case A_PAGE_NEXT: setPage(page + 1); break;
    case A_PAGE_PREV: setPage(page + pages() - 1); break;
  }
}

// Runs every command of a press, in order. A page command changes the page for
// the switches, but the rest of this press still comes from the page it started on.
void runAction(uint8_t press, bool released) {
  uint8_t pg = page, p[5];
  flashedThisPress = false;
  for (uint8_t cmd = 0; cmd < CMDS; cmd++) {
    readCmd(pg, press, cmd, p);
    if (p[0] == A_NONE) continue;
    runCmd(pg, press, cmd, p, released);
  }
}

bool pressUsed(uint8_t press) {
  for (uint8_t cmd = 0; cmd < CMDS; cmd++) if (cmdType(press, cmd) != A_NONE) return true;
  return false;
}
bool isMomentary(uint8_t b) {
  for (uint8_t cmd = 0; cmd < CMDS; cmd++) if (cmdType(b * 2, cmd) == A_CC_MOMENTARY) return true;
  return false;
}
bool hasLong(uint8_t b) { return !isMomentary(b) && pressUsed(b * 2 + 1); }

// Pages: hold switches 1+2 for the next page, 3+4 for the previous one
#define CHORD_WAIT_MS 60        // a switch that acts on press waits this long for its neighbour
#define CHORD_HOLD_MS 400       // hold both this long to change the page
bool chordsOn() { return cfg[P_PROFILE] == PROFILE_GENERIC && pages() > 1; }
uint8_t partner(uint8_t b) { return b ^ 1; }

// Generic button behaviour:
//  - momentary: on press and on release
//  - no long press action: acts at once on press (after CHORD_WAIT_MS with pages)
//  - otherwise: short action on release, long action after the long press time
void genericDown(uint8_t b) {
  if (chordsOn() && partner(b) < switches()) {
    Button &o = btn[partner(b)];
    if (o.down && (o.pending || !o.longDone)) {       // both down before either acted: a page chord
      o.pending = false; o.longDone = true; o.chord = true;
      btn[b].longDone = true; btn[b].chord = true;
      return;
    }
  }
  if (isMomentary(b) || !hasLong(b)) {
    if (chordsOn() && partner(b) < switches()) { btn[b].pending = true; return; }
    btn[b].longDone = true;
    runAction(b * 2, false);
  }
}

// a pending switch: its neighbour didn't come, so it acts now
void runPending(uint8_t b) {
  btn[b].pending = false;
  btn[b].longDone = true;
  runAction(b * 2, false);
}

void genericUp(uint8_t b) {
  if (btn[b].chord) { btn[b].chord = false; return; }
  if (btn[b].pending) runPending(b);
  if (isMomentary(b)) runAction(b * 2, true);
  else if (hasLong(b) && !btn[b].longDone) {
    btn[b].longDone = true;
    runAction(b * 2, false);
  }
}

void genericLong(uint8_t b) {
  if (btn[b].chord) return;
  if (hasLong(b)) runAction(b * 2 + 1, false);
}

// Waiting presses and page chords; called from loop()
void serviceChords() {
  if (!chordsOn()) return;
  unsigned long now = millis();
  for (uint8_t b = 0; b < switches(); b++) {
    Button &k = btn[b];
    if (k.pending && now - k.downAt >= CHORD_WAIT_MS) runPending(b);
    if (k.chord && !k.chordDone && b < partner(b) && btn[partner(b)].chord && k.down && btn[partner(b)].down &&
        now - max(k.downAt, btn[partner(b)].downAt) >= CHORD_HOLD_MS) {
      k.chordDone = btn[partner(b)].chordDone = true;
      flashedThisPress = false;
      if (b == 0) setPage(page + 1); else setPage(page + pages() - 1);
    }
  }
}

// Generic profile, between flashes. With "light while held": green while a switch
// is held, red once its long press has started. Otherwise off, or a faint red glow.
void idleLeds() {
  bool down = false, longp = false;
  if (cfg[P_FLAGS] & FLAG_LED_HOLD) {
    for (uint8_t i = 0; i < switches(); i++) {
      if (!btn[i].down) continue;
      down = true;
      if (hasLong(i) && millis() - btn[i].downAt >= longMs()) longp = true;
    }
  }
  if (longp) leds(0, brightness());
  else if (down) leds(brightness(), 0);
  else if (clockRunning && (cfg[P_CLOCK] & CLOCK_LED) && millis() - beatAt < 60) leds(brightness(), 0);
  else leds(0, glowLevel());
}

// ---------------------------------------------------------------- HX Stomp profile
// Buttons 1 and 2 are UP and DN of the original MIDI Muppet HX.
#define BTN_UP 0
#define BTN_DN 1


bool withLooper() { return cfg[P_FLAGS] & FLAG_HX_LOOPER; }

void hxEnterMode(modes_t m) {
  MODE = m;
  EEPROM.update(HX_MODE_ADDR, MODE);
  cc(71, MODE == SNAPSHOT ? 3 : 0);    // snapshot or stomp footswitch mode on the HX
  MODE_BEFORE_SNAPSHOT = MODE;
  LPR_MODE = STOP;
  if (MODE == LOOPER) {
    for (uint8_t i = 0; i < 6; i++) { ledGreen(i & 1); ledRed(!(i & 1)); wait(75); }
  } else {
    flashBlocking(MODE == SCROLL ? LED_RED : LED_GRN, 5, 30);
  }
}

void hxToggleTuner() {
  cc(68, 0);
  flash(LED_RED, 2);
  if (MODE == TUNER) MODE = LAST_MODE;
  else { LAST_MODE = MODE; MODE = TUNER; }
}

void hxLooperDn() {
  switch (LPR_MODE) {
    case STOP:    LPR_MODE = RECORD;  cc(60, 127); break;  // record
    case RECORD:  LPR_MODE = PLAY;    cc(61, 127); break;  // play
    case PLAY:    LPR_MODE = OVERDUB; cc(60, 0);   break;  // overdub
    case OVERDUB: LPR_MODE = PLAY;    cc(61, 127); break;  // play
  }
}

void hxClick(uint8_t b) {
  bool up = (b == BTN_UP);
  switch (MODE) {
    case SCROLL:   cc(72, up ? 127 : 0); flash(LED_RED, 2); break;   // next / previous preset
    case SNAPSHOT: cc(69, up ? 8 : 9);   flash(LED_RED, 2); break;   // next / previous snapshot
    case FS:       cc(up ? 53 : 52, 0);  flash(LED_RED, 2); break;   // FS5 / FS4
    case TUNER:    hxToggleTuner(); break;
    case LOOPER:
      if (up) {
        if (LPR_MODE == STOP) { LPR_MODE = PLAY; cc(61, 127); }
        else                  { LPR_MODE = STOP; cc(61, 0); }
      }
      break;
  }
}

void hxLong(uint8_t b) {
  if (b == BTN_DN) {
    if (btn[BTN_UP].down) return;           // both held: handled by UP
    if (MODE == SCROLL || MODE == SNAPSHOT || MODE == FS) hxToggleTuner();
    return;
  }
  if (btn[BTN_DN].down) {
    // both held: next mode
    btn[BTN_DN].longDone = true;
    switch (MODE) {
      case SCROLL:   hxEnterMode(FS); break;
      case FS:
      case SNAPSHOT: hxEnterMode(withLooper() ? LOOPER : SCROLL); break;
      case LOOPER:   cc(61, 0); hxEnterMode(SCROLL); break;   // stop the looper first
      case TUNER:    break;
    }
    return;
  }
  switch (MODE) {
    case SCROLL:
    case FS:
      MODE_BEFORE_SNAPSHOT = MODE;
      cc(71, 3);
      flash(LED_RED, 5);
      MODE = SNAPSHOT;
      EEPROM.update(HX_MODE_ADDR, MODE);
      break;
    case SNAPSHOT:
      cc(71, 0);
      flash(LED_RED, 5);
      MODE = (MODE_BEFORE_SNAPSHOT == FS) ? FS : SCROLL;
      EEPROM.update(HX_MODE_ADDR, MODE);
      break;
    case LOOPER:
      if (LPR_MODE == PLAY || LPR_MODE == STOP) { cc(63, 127); flash(LED_RED, 3); }  // undo/redo
      break;
    case TUNER:
      break;
  }
}

void hxDown(uint8_t b) {
  if (b >= 2) {                                   // buttons 3 and 4
    if (MODE == TUNER && cmdType(b * 2, 0) != A_HX_TUNER) {
      btn[b].longDone = true;                     // any short press leaves the tuner
      hxToggleTuner();
      return;
    }
    genericDown(b);
    return;
  }
  if (b == BTN_DN && MODE == LOOPER && !btn[BTN_UP].down) {
    btn[b].longDone = true;                       // looper record reacts on press
    hxLooperDn();
  }
}

void hxUp(uint8_t b) {
  if (b >= 2) { genericUp(b); return; }
  if (!btn[b].longDone) {
    btn[b].longDone = true;
    hxClick(b);
  }
}

void hxLongPress(uint8_t b) {
  if (b >= 2) genericLong(b);
  else hxLong(b);
}

void hxLeds() {
  static unsigned long lastBlink = 0;
  switch (MODE) {
    case SCROLL:   ledGreen(false); ledRed(true); break;
    case SNAPSHOT:
    case FS:       ledRed(false); ledGreen(true); break;
    case TUNER:
      ledRed(false);
      if (millis() - lastBlink >= 500) { lastBlink = millis(); ledGreen(!greenOn); }
      break;
    case LOOPER:
      ledGreen(LPR_MODE == PLAY || LPR_MODE == OVERDUB);
      ledRed(LPR_MODE == RECORD || LPR_MODE == OVERDUB);
      break;
  }
}

// ---------------------------------------------------------------- setup mode (USB)
#if F_CPU == 8000000L
#define SETUP_BAUD    57600     // 115200 is too far off at 8 MHz
#else
#define SETUP_BAUD    115200
#endif
#define MIDI_BAUD     31250
#define LISTEN_MS     1500

#define CHUNK 32                  // bytes per W line
char line[2 * CHUNK + 16];
uint8_t lineLen = 0;

// Reads a line from USB; returns true when a whole line is in 'line'
bool readLine() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') { line[lineLen] = 0; lineLen = 0; return true; }
    if (lineLen < sizeof(line) - 1) line[lineLen++] = c;
    else lineLen = 0;            // too long: drop it
  }
  return false;
}

int8_t hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

void printHex(uint8_t v) {
  const char *d = "0123456789ABCDEF";
  Serial.write(d[v >> 4]);
  Serial.write(d[v & 15]);
}

void sayHello() {
  Serial.print(F("MM4 "));
  Serial.print(FW_VERSION);
#if defined(__AVR_ATmega168__)
  Serial.print(F(" 168 "));
#else
  Serial.print(F(" 328 "));
#endif
  Serial.print(CFG_SIZE);
  Serial.print(' ');
  Serial.print(F_CPU / 1000000L);
  Serial.print(' ');
  Serial.println(MAX_PAGES);
}

// Handles one setup command. Returns false when setup mode should end.
bool setupCommand(const char *l) {
  if (!strcmp(l, "MM?")) { sayHello(); return true; }
  if (!strcmp(l, "R")) {
    Serial.print(F("C "));
    for (uint8_t i = 0; i < CFG_SIZE; i++) printHex(cfg[i]);
    for (uint16_t a = CFG_SIZE; a < setupSize(cfg); a++) printHex(EEPROM.read(CFG_ADDR + a));
    Serial.println();
    return true;
  }
  if (l[0] == 'W' && l[1] == ' ') {           // W <addr> <hex>
    const char *h = l + 2;
    uint16_t addr = 0;
    for (uint8_t i = 0; i < 4; i++) {
      int8_t d = hexDigit(h[i]);
      if (d < 0) { Serial.println(F("ERR size")); return true; }
      addr = (addr << 4) | d;
    }
    h += 4;
    if (*h != ' ') { Serial.println(F("ERR size")); return true; }
    h++;
    uint8_t n = strlen(h) / 2;
    if (strlen(h) % 2 || n == 0 || n > CHUNK || addr + n > CFG_SIZE + MAX_PAGES * PAGE_SIZE) {
      Serial.println(F("ERR size")); return true;
    }
    for (uint8_t i = 0; i < n; i++)
      if (hexDigit(h[2 * i]) < 0 || hexDigit(h[2 * i + 1]) < 0) { Serial.println(F("ERR hex")); return true; }
    for (uint8_t i = 0; i < n; i++) EEPROM.update(CFG_ADDR + addr + i, (hexDigit(h[2 * i]) << 4) | hexDigit(h[2 * i + 1]));
    Serial.println(F("OK"));
    return true;
  }
  if (!strcmp(l, "S")) {                       // start using what was written
    uint8_t buf[CFG_SIZE];
    for (uint8_t i = 0; i < CFG_SIZE; i++) buf[i] = EEPROM.read(CFG_ADDR + i);
    if (!configValid(buf)) {
      defaultConfig();
      Serial.println(F("ERR invalid"));
      return true;
    }
    memcpy(cfg, buf, CFG_SIZE);
    page = 0;
    ledsKnown = false;              // the LED type may have changed: set the pins again
    Serial.println(F("OK"));
    flashBlocking(LED_GRN, 2, 80);
    return true;
  }
  if (!strcmp(l, "D")) { defaultConfig(); ledsKnown = false; Serial.println(F("OK")); return true; }
  if (l[0] == 'L' && l[1] == ' ') {
    flashBlocking(l[2] == '2' ? LED_RED : LED_GRN, 3, 120);
    Serial.println(F("OK"));
    return true;
  }
  if (!strcmp(l, "Q")) { Serial.println(F("BYE")); return false; }
  if (l[0]) Serial.println(F("ERR unknown"));
  return true;
}

void reportDown(uint8_t b) { Serial.print(F("P ")); Serial.print(b + 1); Serial.println(F(" 1")); }
void reportUp(uint8_t b)   { Serial.print(F("P ")); Serial.print(b + 1); Serial.println(F(" 0")); }
void reportLong(uint8_t b) { }

// Listens for the editor right after power-up. Returns true if it said hello.
bool editorPresent() {
  Serial.begin(SETUP_BAUD);
  unsigned long start = millis();
  while (millis() - start < LISTEN_MS) {
    if (readLine() && !strcmp(line, "MM?")) { sayHello(); return true; }
  }
  return false;
}

void setupMode() {
  onDown = reportDown; onUp = reportUp; onLong = reportLong;
  unsigned long lastBlink = 0;
  bool phase = false;
  for (;;) {
    if (readLine() && !setupCommand(line)) break;
    readButtons();
    if (millis() - lastBlink >= 400) {        // green/red blink: setup mode
      lastBlink = millis();
      phase = !phase;
      ledGreen(phase); ledRed(!phase);
    }
  }
  ledGreen(false); ledRed(false);
  Serial.flush();
}

// ---------------------------------------------------------------- main
void startFootSwitch() {
  Serial.end();
  Serial.begin(MIDI_BAUD);
  memset(toggled, 0, sizeof(toggled));
  memset(program, 0, sizeof(program));
  page = 0;
  initButtons();
  if (cfg[P_PROFILE] == PROFILE_HX) {
    onDown = hxDown; onUp = hxUp; onLong = hxLongPress;
    uint8_t m = EEPROM.read(HX_MODE_ADDR);
    if (m > LOOPER || (m == LOOPER && !withLooper())) m = SCROLL;
    hxEnterMode((modes_t)m);
  } else {
    onDown = genericDown; onUp = genericUp; onLong = genericLong;
    if (cfg[P_FLAGS] & FLAG_LED_FEEDBACK) flashBlocking(LED_GRN, 3, 60);   // "I'm alive"
  }
  setTempo(cfgBpm(cfg));
  clockRunning = false;
  if (cfg[P_CLOCK] & CLOCK_RUN) clockStart();
}

void setup() {
  loadConfig();
  ledGreen(false); ledRed(false);     // set the "off" level before the pins become outputs
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GRN, OUTPUT);
  initGreenPwm();
  initButtons();
  if (editorPresent()) setupMode();
  startFootSwitch();
}

void loop() {
  serviceClock();
  readButtons();
  serviceChords();
  if (flashing()) updateFlash();
  else if (cfg[P_PROFILE] == PROFILE_HX) hxLeds();
  else idleLeds();
}
