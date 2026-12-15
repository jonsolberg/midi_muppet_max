# MIDI Muppet Max (web+Android)

An Arduino MIDI foot switch that you set up from your browser or Android phone, in two versions: **MIDI Muppet Max** (four
buttons) and **MIDI Muppet HX** (two buttons). Pick your pedal, pick a command for every switch and save it
over USB. Based on [MIDI Muppet HX](https://github.com/mattzzw/midi_muppet_hx_2btn) by Matthias Wientapper.

**[Open the web editor](https://jonsolberg.github.io/midi_muppet_max/)** ·
**[Download the Android app](https://github.com/jonsolberg/midi_muppet_max/releases/latest/download/MidiMuppetMax.apk)** ·
[all releases](https://github.com/jonsolberg/midi_muppet_max/releases) ·
**[Build and user manual (PDF)](docs/MIDI-Muppet-Max-manual.pdf)**

Install the firmware, choose what every switch does and save it to the pedal – in the browser, or in the Android
app with a USB OTG cable. No Arduino IDE needed. To install the APK, allow your browser or file manager to
*install unknown apps* when Android asks.

## Example


<img src="images/pedalboard.jpg" alt="Pedalboard with Midimuppet Max controlling eight presets on a Strymon Iridium" width="565">
   Midi Muppet Max controlling the presets on a Strymon Iridium amp and cab simulator
</p>

## Web editor

![The MIDI Muppet Max web editor](images/editor.png)

### Getting started

1. Connect the Arduino in the pedal to the computer with a USB cable.
2. The first time: choose your Arduino (*Nano / Pro Mini 5 V* or *Pro Mini 3.3 V*), click **Install firmware**
   and pick the Arduino's port. The editor finds the bootloader (Nano with the old or new bootloader, or
   Pro Mini), checks the chip and installs the right firmware. A Pro Mini is programmed through its
   USB–serial adapter, with DTR connected so the editor can restart it.
3. Click **Connect pedal**. The pedal restarts and blinks green/red while it is in setup mode.
   Press a switch on the pedal and it lights up in the editor.
4. Start from the ready-made setup for your pedal, or click a switch in the picture and choose its commands.
5. Click **Save to pedal**, disconnect and play. The settings are kept in the Arduino's EEPROM.

Setups can also be exported to a file and imported again. If the pedal has older firmware, the editor
suggests an update (firmware 5 adds bank + program, used by the Strymon pedals; firmware 6 counts the program
change flashes from the number you type in the editor).

### Browsers and the Android app

- **Computer:** Chrome, Edge or Opera. The editor uses Web Serial to talk to the Arduino.
- **Android app:** the same editor as an app, so no browser is needed. Connect the pedal with a USB OTG cable; the
  app talks to the Arduino's USB chip (CH340, FTDI, CP210x or CDC-ACM) through Android's own USB support, and
  plugging in the pedal can open the app directly. Setups are exported and imported as files, like in the browser.

  <img src="images/android-1.png" width="240" alt="The app: the pedal and its switches"> <img src="images/android-2.png" width="240" alt="The app: choosing a pedal and a command for a switch">

- **Android phone:** Chrome and a USB OTG cable. Web Serial on Android only lists Bluetooth devices, so the
  editor drives the USB chip itself through WebUSB (CH340, FTDI, CP210x and CDC-ACM boards).
- **Firefox** has Web Serial since version 151, but on Windows it can't yet receive data from boards with a
  CH340 USB chip (most Nano clones): the read stream ends at once, again and again
  ([Mozilla bug 2053974](https://bugzilla.mozilla.org/show_bug.cgi?id=2053974)). The editor tells you when that happens.

### Choosing a pedal and a command

Every switch has a short press and a long press. For each one you choose **the pedal** first, then **the
command**; the command list changes with the pedal:

| Pedal | Commands |
|---|---|
| **Any MIDI device** (default) | Program Change, Control Change, CC toggle, CC momentary, next/previous program in a range, bank + program |
| BOSS MD-200 | Memory, next/previous memory, Manual, effect on/off, ON/OFF, MEMORY/TAP, CTL 1 and CTL 2 footswitches, RATE, DEPTH, E.LEVEL, PARAM 1–3 and expression to a value |
| BOSS RC-500 | Memory 1–99, next/previous memory, and through ASSIGN: track 1/2 rec/play, play/stop and clear, current track rec/play and clear, track select, undo/redo, start all, tap tempo, rhythm play/stop, fill and variation, loop FX on/off, or any other ASSIGN target |
| Line 6 HX Stomp | Tap tempo, tuner, preset and snapshot up/down, snapshot 1–8, FS1–FS5, all bypass, looper, footswitch mode |
| Strymon Iridium | Preset 1–300, Favorite, Manual mode, next/previous preset, bypass, FAV and ON footswitches, amp (round, chime, punch), amp bypass, cab, room size, every knob to a value, volume pedal and its pre/post position, expression, MIDI expression on/off |
| Strymon TimeLine (not MX) | Preset 00A–99B, next/previous preset, bypass, tap tempo, A and B footswitches, infinite repeats, looper (record, play, stop, undo, redo, reverse, half speed) |
| Wampler Terraform | Preset, next/previous preset, bypass, tap tempo, effect, rotary fast/slow, routing |
| MIDI clock – all pedals | Tap tempo, MIDI clock on/off, set tempo (30–300 BPM) |
| Pages (MIDI Muppet Max) | Go to page 1–4, next page, previous page |

The commands follow each maker's official MIDI documentation:

- **Strymon Iridium** and **TimeLine**: the MIDI CC charts in Strymon's user manuals. On the Iridium, program 0 is the
  Favorite and bank 0 program 127 is Manual mode.
- **BOSS MD-200**: every function has its own CC number, set in the pedal's menu (RTC, DPC, ELC, P1C–P3C, SWC, MEC,
  C1C, C2C, EPC, EFC), and *CC IN* must be on. The editor shows the number each command uses – set the same number on
  the pedal, or pick *Any MIDI device* to send another. Program 1 is MANUAL, programs 2–128 are memories 1–127.
- **BOSS RC-500**: apart from Program Change (memories), the RC-500 is controlled through ASSIGN. Each command shows a
  CC number and an ASSIGN target: in the RC-500 memory set ASSIGN ON, SOURCE = that CC (1–31 or 64–95),
  SRC MODE = MOMENT and TARGET = the function. ASSIGN settings are saved per memory.

BOSS 200-series pedals and the RC-500 need both 0 and 127 for a switch, which is what the held commands send.

Good editors for creating and organising the presets on each pedal:

| Pedal | Editor |
|---|---|
| Strymon Iridium | [Iridium Control](https://github.com/jonsolberg/strymoniridiumcontrol) – Android app and web editor with a preset library |
| Wampler Terraform | [Terraform Control](https://github.com/jonsolberg/wamplerterraformcontrol) – Android app and web editor with a preset library |
| Line 6 HX Stomp | [HX Stomp Control](https://github.com/jonsolberg/hxstompcontrol) – Android app and web editor (early test version) |
| BOSS RC-500 | [RC-500 Editor](https://github.com/jonsolberg/rc500editor) – web editor and Android app, also the easiest way to set up the ASSIGNs above |
| Strymon TimeLine | [Strymon Nixie](https://www.strymon.net/support/nixie-2/) – Strymon's own preset editor and librarian |
| BOSS MD-200 | Set up on the pedal itself, in its own menu |
| Musicom Lab EFX-LE | [EFX-LE Editor](https://github.com/jonsolberg/efx-le-loop-swither-editor) – not in the pedal list, but recalls its presets with Program Change as *Any MIDI device* |

A switch without a long press reacts as soon as you step on it. With a long press, the short press is sent
when you lift your foot. The long press time and the MIDI channel are settings too, and each command can use
its own channel.

### MIDI clock and tap tempo

From firmware 7 the MIDI Muppet Max can send MIDI clock (24 ticks per beat), so every pedal on the MIDI cable
follows one tempo – delays, modulation, loopers and drum machines alike. Clock is not tied to a MIDI channel.

- **Tempo** (30–300 BPM) under *Pedal setup* is the tempo the clock starts at, and **Send MIDI clock from
  power-up** decides whether it runs from the start.
- **Tap tempo** (pedal *MIDI clock – all pedals*) sets the tempo from the time between your taps: the
  average of the last three gaps, starting over after a two-second pause. Each tap also starts the beat, so
  the downbeat lands where you tap, and the first tap starts the clock if it is off.
- **Set tempo** jumps straight to a tempo, for example on the long press of a song's preset switch.
- **MIDI clock on/off** stops and starts the clock. With *Send Start and Stop* on, the pedal also sends MIDI
  Start and Stop – leave that off unless you want a looper or drum machine to start and stop with it.
- **Tempo LED** blinks the LED green on every beat while the clock runs (Generic profile).

On the receiving pedals: the Strymon TimeLine follows MIDI clock by itself (use its global tempo setting if
you want the clock to override the preset tempos). On BOSS 200-series pedals such as the MD-200, and on the
RC-500, set the MIDI sync/clock setting to *AUTO* or *MIDI*. The RC-500 stretches loops that are already
recorded when the tempo changes, so set its sync to *INTERNAL* if you don't want that.

A setup saved by an older firmware is kept when you install firmware 7 or newer: the pedal converts it and
adds the clock settings (120 BPM, clock off).

### Pages and several commands per press

From firmware 8 a press can send **up to four commands**, in order – for example a song change that selects a
memory on one pedal, a preset on another and sets the tempo, all with one stomp. Click *+ Add a command* under
a press and give each command its own pedal and MIDI channel.

And the switches can have **pages**: up to four on an ATmega328P and three on an ATmega168 (its EEPROM is half
the size), each with its own eight presses. Add pages with the tabs above the pedal picture. On the pedal:

- **hold switches 1 and 2** together for the next page, **3 and 4** for the previous one (both wrap around);
- the LED flashes **yellow once per page number** – once for page 1, twice for page 2 …;
- *Go to page*, *Next page* and *Previous page* commands change page from any press;
- the pedal always starts on page 1, and CC toggles remember their state on each page.

So that stepping on two switches together doesn't send the first one's command, a switch that acts on press
waits 60 ms for its neighbour when the setup has more than one page. Switches with a long press already wait
until you lift your foot, and a short touch of both switches (under 0.4 s) does nothing. The HX Stomp profile
keeps its own modes and has no pages.

### Ready-made setups

One setup per pedal, for the four button MIDI Muppet Max:

| Setup | Switches 1–4 (long press in brackets) |
|---|---|
| BOSS MD-200 | next memory 1–4 · previous memory 1–4 (Manual) · CTL 1 while held · effect on/off |
| BOSS RC-500 | next memory · previous memory · memory 2 (4) · memory 1 (3) |
| Line 6 HX Stomp | MIDI Muppet HX modes on 1–2 · tap (tuner) · CC 6 toggle (all bypass) |
| Strymon Iridium | next preset · previous preset (Favorite) · FAV while held · bypass (amp bypass) |
| Strymon TimeLine | next preset (looper stop) · previous preset (looper play) · tap (record) · bypass (infinite repeats) |
| Wampler Terraform | next preset · previous preset (preset 1) · tap (rotary speed) · bypass |

There is also *MIDI Muppet HX (two buttons) – as it came*, and an empty setup for any other MIDI device.

**MD-200 + TimeLine + RC-500** uses three pedals on one MIDI cable – the MD-200 on channel 1, the TimeLine on
channel 2 and the RC-500 on channel 3 – with the MIDI clock running at 120 BPM and the LED blinking the beat:

| Page | Switch 1 | Switch 2 | Switch 3 | Switch 4 |
|---|---|---|---|---|
| 1 Songs | song 1 (song 5) | song 2 (song 6) | song 3 (song 7) | song 4 (song 8) |
| 2 Effects | tap tempo (clock on/off) | MD-200 on/off (Manual) | TimeLine bypass (infinite repeats) | MD-200 and TimeLine on/off together |
| 3 Looper | RC-500 rec/play current track | track select | undo/redo | start all tracks |

A song sets the MD-200 to memory *n*, the TimeLine to a preset (song 1 = 00A, song 2 = 00B …), the RC-500 to
memory *n* and the tempo – change them to your own in the editor. On the pedals: set their MIDI channels, turn
on CC IN on the MD-200 and set its sync to MIDI clock, and in each RC-500 memory you use set ASSIGN 1–4 to
SOURCE CC 5, 6, 7 and 9 (SRC MODE MOMENT) with TARGET CUR REC/PLY, TRK SELECT, UNDO/REDO and ALL START.

### LED

The pedal picture in the editor has a working LED that does what the real one does: it blinks green/red in
setup mode, flashes three times green when the pedal starts, goes dark while firmware is installed and
flashes when you press a switch (on the pedal or in the picture). A program change flashes 1–4 times (program 1 once, 2 twice, 3 three, 4 four, 5 once again …), a toggle
flashes green for on and red for off.

On the pedal, the LED can flash when a switch sends, light only while a switch is held (green, then red once
a long press starts) or stay off, optionally with a faint red glow when idle to show the pedal is on. The
brightness is adjustable for both colours (green uses software PWM on Timer2). Common cathode and common
anode bicolor LEDs both work: if the LED is lit when it should be off, choose common anode.

### MIDI Muppet HX (two buttons)

![The editor with the two button MIDI Muppet HX](images/editor-original.png)

Choose *MIDI Muppet HX (two buttons)* as the pedal, or the ready-made setup with the same name. UP (D2) and
DN (D3) work as in the original, and the MIDI channel and looper settings are set in the editor instead of
by holding a switch at power-up. The firmware is built for 16 MHz (Nano, Pro Mini 5 V) and 8 MHz (Pro Mini
3.3 V) boards.

## Hardware
<table><tr>
<td align="center"><img src="images/pedal_top.jpg" alt="MIDI Muppet Max, top" width="280"><br>Top view</td>
<td align="center"><img src="images/pedal_front.jpg" alt="MIDI Muppet Max, MIDI and power sockets" width="280"><br>MIDI and power sockets</td>
</tr></table>

Same build as the original MIDI Muppet HX, with two extra foot switches:

| Arduino pin | Connected to |
|---|---|
| D2, D3 | Foot switches 1 and 2 (HX: UP / DN), other leg to ground |
| D6, D8 | Foot switches 3 and 4 (HX: TAP / FOUR), other leg to ground |
| D4, D5 | Bicolor LED green / red via 220R, common pin to ground (common cathode) or 5V (common anode) |
| TX (D1) | MIDI pin 5 via 220R |
| 5V | MIDI pin 4 via 220R |
| VIN / RAW, GND | 9V power socket |

The switches use the Arduino's internal pull-ups, so they need no resistors. For a 3.3V Arduino, see the
resistor values in the [original build guide](https://github.com/mattzzw/midi_muppet_hx_2btn#building-midi-muppet-hx).

### Build guide

The [build and user manual (PDF)](docs/MIDI-Muppet-Max-manual.pdf) has all of this on A4, with an actual-size drilling
template and a chapter on connecting the pedal to each supported pedal.

#### Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | Arduino Nano or Pro Mini | ATmega168 or ATmega328P, 5 V or 3.3 V. A Nano has USB on board; a Pro Mini also needs a USB–serial adapter with DTR |
| 1 | Enclosure | Hammond 1590B (about 112 × 60 × 31 mm) or similar |
| 4 | Momentary foot switches | Normally open (soft touch), not latching |
| 1 | Bicolor LED, red/green, 3 legs | Common cathode or common anode, with a bezel |
| 1 | 5-pin DIN socket, female, panel mount | MIDI OUT |
| 1 | 2.1 mm DC socket, panel mount | For a centre-negative 9 V pedal supply |
| 4 | 220 Ω resistors | On a 3.3 V board use 10 Ω (MIDI pin 5) and 33 Ω (MIDI pin 4) for MIDI |

#### Schematic

<img src="images/schematic.png" alt="Schematic: four foot switches from D2, D3, D6 and D8 to ground, bicolor LED on D4 and D5 through 220 ohm, MIDI socket pin 4 from 5V and pin 5 from TX through 220 ohm, 9 V jack sleeve to VIN and centre pin to GND, sockets drawn from the solder side" width="760">

The MIDI socket and the DC jack are drawn as you see them from the solder side. On the MIDI socket (notch to the
right) the pins go 3, 5, 2, 4, 1 round from the notch, and most sockets have the numbers moulded beside the lugs. Pin 2
(shield) is optional; the original leaves it open. Pedal power supplies are centre negative: the centre-pin lug goes to
GND, the sleeve lug to VIN (RAW on a Pro Mini). Jacks differ, so find the lugs on yours with a multimeter.

#### Drilling

<img src="images/drilling.png" alt="Drilling template: four 12 mm switch holes 13 and 47 mm from the left edge, 20 and 95 mm from the jack end, an 8 mm LED hole in the middle; power and MIDI sockets on the jack end" width="520">

The layout of the pedal in the photos, for a 1590B box. Print page 6 of the manual for an actual-size template, and check
the hole sizes against your own parts. The editor's picture assumes switch 4 and 3 at the jack end and 2 and 1 nearest
you, but you can move any switch in the editor (*Place on the pedal*).

#### Step by step

1. **Drill.** Tape on the template, centre-punch, drill pilot holes, open them up with a step bit and deburr.
2. **Mount** the foot switches, the LED bezel, the MIDI socket and the power socket.
3. **Prepare the Arduino.** On a Pro Mini, solder the programming header (GND, VCC, RX, TX, DTR). Solder wires to the
   Arduino before it goes in the box.
4. **Ground bus.** One wire from switch to switch, on to the LED's common leg, the power socket's centre pin and GND.
5. **Switches.** The other leg of each switch to its pin: 1 → D2, 2 → D3, 3 → D6, 4 → D8.
6. **LED.** Green leg via 220 Ω to D4, red leg via 220 Ω to D5. For a common anode LED, take the common leg to 5V instead
   of ground.
7. **MIDI.** TX (D1) via 220 Ω to pin 5, 5V via 220 Ω to pin 4 (10 Ω and 33 Ω on a 3.3 V board).
8. **Power.** The power socket's sleeve to VIN / RAW, the centre pin to GND.
9. **Insulate** the back of the switches and the inside of the box under the Arduino with tape, and fix the Arduino with a
   little hot glue or foam tape. Keep the USB port reachable – through a hole, a panel-mount USB extension, or by
   opening the bottom plate – for the setup.

#### Before you power it up

- Check with a multimeter that there is no short between VIN and GND, or between 5V and GND.
- Press each switch: its pin should beep to GND only while pressed.
- Connect the 9 V supply on its own first and check that the Arduino's power LED lights.

Then [install the firmware and set it up](#getting-started) in the web editor or the Android app.

## Sketches

The web editor installs the universal firmware for you. The other sketches are fixed setups for one pedal each,
for those who prefer to change the code and upload it with the Arduino IDE.

| Sketch | Pedal | What it does |
|---|---|---|
| [`midi_muppet_max_config`](midi_muppet_max_config/midi_muppet_max_config.ino) | Any MIDI device | **Universal firmware for the web editor**, for MIDI Muppet Max and MIDI Muppet HX |
| [`midi_muppet_max_hx`](midi_muppet_max_hx/midi_muppet_max_hx.ino) | Line 6 HX Stomp | Preset/snapshot scrolling, FS4/FS5, looper, tuner, tap tempo, all bypass |
| [`midi_muppet_max_rc500`](midi_muppet_max_rc500/midi_muppet_max_rc500.ino) | BOSS RC-500 Loop Station | Recalls 8 memories (short and long press) with Program Change |
| [`midi_muppet_max_terraform`](midi_muppet_max_terraform/midi_muppet_max_terraform.ino) | Wampler Terraform | Recalls 8 presets (short and long press) with Program Change |

### Building a sketch yourself

1. Install the libraries with the Arduino IDE library manager (the universal firmware needs none):
   [OneButton](https://github.com/mathertel/OneButton) (all other sketches) and
   [JC_Button](https://github.com/JChristensen/JC_Button) (HX Stomp sketch).
2. Open the sketch for your pedal.
3. Select your board, for example **Arduino Nano** with processor **ATmega168** (or ATmega328P).
4. Disconnect the MIDI cable while uploading, since MIDI uses the same TX pin as the USB upload.

All sketches build for both the ATmega168 and the ATmega328P.

### HX Stomp sketch

The UP/DN switches work like the original MIDI Muppet HX. TAP and FOUR are new:

| Switch | Click | Long press |
|---|---|---|
| UP | Next preset / snapshot, FS5, looper play/stop | Snapshot mode on/off, looper undo/redo |
| DN | Previous preset / snapshot, FS4, looper record/overdub | Tuner |
| TAP | Tap tempo | Tuner |
| FOUR | Toggles MIDI CC 6 (assign it to a block on the HX Stomp) | All bypass on/off |
| UP + DN | Cycle Scroll → FS → Looper mode | |

| Mode | LED |
|---|---|
| Scroll | red |
| FS / Snapshot | green |
| Tuner | blinking green |
| Looper | play: green, record: red, overdub: yellow |

Power-up settings, as in the original:

- **Hold DN while powering up** to set the MIDI channel (UP/DN changes it, hold both to exit).
- **Hold UP while powering up** to turn looper mode on (UP) or off (DN), hold both to exit.

### BOSS RC-500 and Wampler Terraform sketches

Each switch sends one Program Change on a short press and another on a long press. Change the `PROGRAMS`
table and `MIDI_CHANNEL` at the top of the sketch to pick your own presets. The LED flashes green for a short
press and red for a long press, and the number of flashes shows the preset's position in its bank of four.

Default mapping (PC 0 = preset 1):

| Switch | Short press | Long press |
|---|---|---|
| ONE (D2) | preset 2 | preset 6 |
| TWO (D3) | preset 1 | preset 5 |
| THREE (D6) | preset 4 | preset 8 |
| FOUR (D8) | preset 3 | preset 7 |

## For developers

### The Android app

`android/` is a small app around the same editor page (`editor/index.html`, copied in at build time). A WebView
has neither Web Serial nor WebUSB, so the app gives the editor a `navigator.usb` of its own
(`assets/android-usb.js`), backed by Android's USB host API (`UsbBridge.java`). The editor's USB serial drivers
run unchanged. The release workflow builds the APK and adds it to the release.

### How the editor talks to the pedal

After power-up the universal firmware listens on USB at 115200 baud (57600 on 8 MHz boards) for 1.5 seconds.
If the editor says hello, it stays in setup mode. Otherwise it switches the serial port to MIDI speed (31250)
and works as a foot switch, so nothing is sent to your other pedals while it listens. The setup protocol is
plain text and is described at the top of the sketch.

### Tests

`tests/` runs the real compiled firmware in the [simavr](https://github.com/buserror/simavr) AVR simulator:

- `test_firmware.py` checks the setup protocol, every action type, short/long press timing, all
  HX Stomp modes, the two switch mode, the LED options, MIDI clock and tap tempo timing, pages and page
  chords, several commands per press, and that setups from older firmware survive the update, on ATmega168 and
  ATmega328P, at 16 and 8 MHz.
- `e2e.js` opens the editor in headless Chrome with a simulated serial port (or, with `USB_CH340=1`, a
  simulated CH340 over WebUSB, as on Android) wired to the simulated pedal. With `ANDROID_APP=1` the same CH340 sits behind a
  simulated Android app bridge (`window.AndroidUsb`), so the app's USB layer
  (`android/app/src/main/assets/android-usb.js`) is tested with the real editor. It installs the firmware through
  the real ATmega168 Nano bootloader and the 3.3 V Pro Mini bootloader, then connects, edits, saves and checks
  the pedal's EEPROM and MIDI output.

```
tools/build_editor.py          # builds firmware/*.hex and editor/index.html
gcc -O2 -o tests/harness tests/harness.c -lsimavr -lelf
python3 tests/test_firmware.py
node tests/e2e.js <firmware.elf> atmega168 <ATmegaBOOT_168_diecimila.hex> nano168 16
SIM_MHZ=8 node tests/e2e.js <firmware.elf> atmega328p <ATmegaBOOT_168_atmega328_pro_8MHz.hex> promini 8
```

### Changes from the first version

The first version of this project was three separate sketches. Since then:


- Credit and the original BSD licence are in every sketch, not just the HX one.
- HX Stomp: long press on FOUR toggles all bypass (before, it could only bypass, never turn back on).
- HX Stomp: long press on TAP enters tuner mode properly, so the LED and the UP/DN switches
  know the tuner is on.
- HX Stomp: leaving the MIDI channel or looper settings returns to the mode you were in.
  Before, it fell back to scroll mode, and leaving the looper settings didn't save properly.
- HX Stomp: the tuner LED blinks steadily instead of flickering when the tuner is first opened.
- HX Stomp: MIDI CC numbers have names, and unused switches and libraries (`Wire.h`, extra
  JC_Button objects) are removed.
- RC-500 / Terraform: the two identical sketches are rewritten with a single settings table
  and shared click handlers instead of eight near-identical functions.
- Uses `setClickMs()` instead of the deprecated `setClickTicks()` in current OneButton.

## Credits

This project is built on **[MIDI Muppet HX](https://github.com/mattzzw/midi_muppet_hx_2btn)**
by **Matthias Wientapper**, a two button MIDI foot switch for the HX Stomp. The HX Stomp
sketch here is his code extended to four switches, and the other sketches reuse his MIDI
and LED code. Thank you, Matthias. His build guide, schematic and photos are well worth a
look if you want to build one yourself.

## Support

The MIDI Muppet Max editor and firmware are free, open source and have no ads. If you find them useful, you can
[support me on Ko-fi](https://ko-fi.com/jonsolberg) ❤️

[![Support me on Ko-fi](https://img.shields.io/badge/Ko--fi-support%20me-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/jonsolberg)

## License

Copyright © 2026 Jon Solberg

This program is free software: you can redistribute it and/or modify it under the terms of the
GNU General Public License as published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
[GNU General Public License](LICENSE) for more details.

Code from MIDI Muppet HX is Copyright © 2020 Matthias Wientapper, used under the
[BSD 3-Clause License](LICENSE-midi_muppet.txt). Its copyright notice is kept in every sketch.
