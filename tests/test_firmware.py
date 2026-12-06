#!/usr/bin/env python3
# Part of MIDI Muppet Max – Copyright (C) 2026 Jon Solberg – GPL v3 or later, see LICENSE.
"""Tests the MIDI Muppet Max config firmware in simavr through harness."""
import subprocess, sys

import os
HERE = os.path.dirname(os.path.abspath(__file__))
HARNESS = os.path.join(HERE, 'harness')
BUILD = os.path.join(HERE, '..', 'build')


class Sim:
    def __init__(self, elf, mcu, mhz=16):
        self.p = subprocess.Popen([HARNESS, elf, mcu], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1,
                                  env={**os.environ, 'SIM_MHZ': str(mhz)})
        self.cmd('baud 0')   # read USB and MIDI output alike (the speed check is tested in the browser test)
        self.tx = b''

    def cmd(self, c):
        self.p.stdin.write(c + '\n'); self.p.stdin.flush()

    def run(self, ms):
        self.cmd(f'run {ms}')
        out = b''
        while True:
            l = self.p.stdout.readline()
            if not l: raise RuntimeError('harness died')
            l = l.strip()
            if l.startswith('TX '): out += bytes.fromhex(l[3:])
            elif l == 'DONE': break
            elif l.startswith('CRASH'): raise RuntimeError(l)
        self.tx += out
        return out

    def take(self):
        t, self.tx = self.tx, b''
        return t

    def send(self, text): self.cmd('send ' + text)
    def pin(self, b, v): self.cmd(f'pin {b} {v}')

    def eeprom(self, n):
        self.cmd(f'eeprom {n}')
        while True:
            l = self.p.stdout.readline().strip()
            if l.startswith('EE '): return bytes.fromhex(l[3:])

    def reset(self): self.cmd('reset'); self.tx = b''

    def duty(self, ms):
        self.cmd(f'duty {ms}')
        while True:
            l = self.p.stdout.readline().strip()
            if l.startswith('DUTY '): return float(l[5:])

    def green(self):
        self.cmd('led')
        while True:
            l = self.p.stdout.readline().strip()
            if l.startswith('LED g='): return int(l[6:])

    def close(self): self.cmd('quit'); self.p.wait()


# ---- config blob (must match the firmware and the editor)
NONE, PC, CC, TOGGLE, MOMENTARY, NEXT, PREV, HXTUNER, PCBANK, TAP, CLOCK, TEMPO, PAGE, PAGENEXT, PAGEPREV = range(15)


DEFAULT_ACTS = [(PC, 0, 1, 0, 0), (PC, 0, 5, 0, 0), (PC, 0, 0, 0, 0), (PC, 0, 4, 0, 0),
                (PC, 0, 3, 0, 0), (PC, 0, 7, 0, 0), (PC, 0, 2, 0, 0), (PC, 0, 6, 0, 0)]


def blob(profile=0, channel=0, flags=3, red=64, long10=80, pos=(3, 2, 1, 0), actions=None, bpm=120, clock=0, pages=None):
    """A version 3 setup: 20 byte header and 160 bytes per page (8 presses x 4 commands).
    'actions' is one command per press on page 1; 'pages' is [[[cmd, ...] x 8] per page]."""
    if pages is None: pages = [[[a] for a in (actions or DEFAULT_ACTS)]]
    h = bytearray(b'M4') + bytes([3, profile, channel, flags, red, long10]) + bytes(pos) + bytes([bpm & 255, bpm >> 8, clock, len(pages), 0, 0, 0, 0])
    body = bytearray()
    for pg in pages:
        assert len(pg) == 8
        for press in pg:
            cmds = list(press) + [(NONE, 0, 0, 0, 0)] * (4 - len(press))
            for c in cmds: body += bytes(c)
    sm = (0x5A5A + sum(h) + sum(body)) & 0xFFFF
    h[16] = sm & 255; h[17] = sm >> 8
    return bytes(h + body)


def old_blob(version, channel=0, actions=None, bpm=120, clock=0):
    """A setup as saved by firmware 1-6 (version 1) or 7 (version 2)."""
    b = bytearray(b'M4') + bytes([version, 0, channel, 3, 64, 80, 3, 2, 1, 0])
    for a in (actions or DEFAULT_ACTS): b += bytes(a)
    if version == 2: b += bytes([bpm & 255, bpm >> 8, clock])
    b.append((0x5A + sum(b)) & 0xFF)
    return bytes(b)


def wr(s, data, chunk=32):
    """Write a setup like the editor: W <addr> <hex> in chunks, then S."""
    for i in range(0, len(data), chunk):
        s.send('W %04X %s' % (i, data[i:i + chunk].hex().upper())); s.run(140)
    s.send('S'); s.run(450)


failures = 0


def check(name, got, want):
    global failures
    ok = got == want
    if not ok: failures += 1
    print(('PASS ' if ok else 'FAIL ') + name + ('' if ok else f'\n     got  {got!r}\n     want {want!r}'))


def setup(s):
    """Say hello like the editor does right after opening the port."""
    s.reset()
    for _ in range(10):
        s.send('MM?'); s.run(100)
    t = s.take()
    return t


def press(s, b, ms):
    s.pin(b, 0); s.run(ms); s.pin(b, 1); s.run(60)


def flashes(s, b, ms=100):
    """Press and release a switch, then count how many times the green LED lights."""
    s.pin(b, 0); s.run(ms); s.pin(b, 1)
    n, was = 0, 0
    for _ in range(90):
        g = s.duty(10) > 0.05    # the LED is dimmed with PWM, so look at a 10 ms window
        if g and not was: n += 1
        was = g
    return n


def suite(elf, mcu, mhz):
    print(f'===== {mcu} {mhz} MHz')
    s = Sim(elf, mcu, mhz)

    # --- foot switch mode without the editor, default config
    s.run(2100); s.take()
    press(s, 1, 100)
    check('default: short press button 1 sends PC 1', s.take(), b'\xC0\x01')
    press(s, 1, 900)
    check('default: long press button 1 sends PC 5', s.take(), b'\xC0\x05')
    press(s, 4, 100)
    check('default: short press button 4 sends PC 2', s.take(), b'\xC0\x02')
    s.run(1000); s.take()
    check('nothing sent while idle', s.run(500), b'')
    # program change flashes follow the number shown in the editor: 1 once … 4 four times, 0 four times
    s.run(500); s.take()
    for btn, prog, want in ((1, 1, 1), (4, 2, 2), (3, 3, 3), (2, 0, 4)):
        check(f'PC {prog} flashes {want} time(s)', flashes(s, btn), want)
    s.run(200); s.take()

    # --- setup mode
    hello = setup(s)
    check('hello reply', hello.split(b'\r\n')[0], b'MM4 8 %s 20 %d %d' % (b'168' if '168' in mcu else b'328', mhz, 3 if '168' in mcu else 4))
    s.send('R'); s.run(150)
    check('read default config', s.take().strip(), b'C ' + blob().hex().upper().encode())
    press(s, 3, 100)
    check('button events reported in setup mode', s.take(), b'P 3 1\r\nP 3 0\r\n')

    bad = bytearray(blob()); bad[30] ^= 1
    wr(s, bad)
    check('bad checksum refused', s.take().split(b'\r\n')[-2], b'ERR invalid')
    s.send('R'); s.run(150)
    check('refused setup: back to the defaults', s.take().strip(), b'C ' + blob().hex().upper().encode())
    s.send('W 1234'); s.run(50)
    check('malformed write refused', s.take(), b'ERR size\r\n')
    s.send('W 0FF0 00'); s.run(50)
    check('write beyond the setup area refused', s.take(), b'ERR size\r\n')

    cfg = blob(channel=2, long10=50, actions=[
        (MOMENTARY, 0, 52, 127, 0), (CC, 0, 99, 1, 0),          # 1: momentary FS4, long ignored
        (TOGGLE, 5, 6, 127, 0), (NONE, 0, 0, 0, 0),             # 2: toggle CC6 on channel 5, no long -> acts on press
        (NEXT, 0, 0, 3, 0), (PREV, 0, 0, 3, 0),                 # 3: next / prev program in 0..3
        (CC, 0, 64, 127, 0), (HXTUNER, 0, 0, 0, 0)])            # 4: tap, tuner
    wr(s, cfg)
    check('valid config saved', s.take(), b'OK\r\n' * 7)
    check('EEPROM holds the config', s.eeprom(len(cfg)), cfg)
    s.send('R'); s.run(150)
    check('read back saved config', s.take().strip(), b'C ' + cfg.hex().upper().encode())
    s.send('Q'); s.run(700)
    check('leave setup mode', s.take().startswith(b'BYE'), True)

    # --- new config in action (channel 3 = 0x02)
    s.pin(1, 0); s.run(60)
    check('momentary: press sends on value at once', s.take(), b'\xB2\x34\x7F')
    s.run(1000)
    check('momentary: no long press action', s.take(), b'')
    s.pin(1, 1); s.run(60)
    check('momentary: release sends off value', s.take(), b'\xB2\x34\x00')
    s.pin(2, 0); s.run(40)
    check('toggle without long action acts on press, own channel 5', s.take(), b'\xB4\x06\x7F')
    s.pin(2, 1); s.run(60); press(s, 2, 50)
    check('toggle second press', s.take(), b'\xB4\x06\x00')
    out = b''
    for _ in range(5): press(s, 3, 80); out += s.take()
    check('next program wraps 0..3 (starts from program 0)', out, b'\xC2\x01\xC2\x02\xC2\x03\xC2\x00\xC2\x01')
    press(s, 3, 600)
    check('long press (500 ms) runs previous program', s.take(), b'\xC2\x00')
    press(s, 4, 100)
    check('short press with long action acts on release', s.take(), b'\xB2\x40\x7F')
    press(s, 4, 600)
    check('HX tuner action in generic profile sends CC 68', s.take(), b'\xB2\x44\x00')

    # --- config survives a restart
    s.reset(); s.run(2100); s.take()
    s.pin(1, 0); s.run(60)
    check('config kept after power cycle', s.take(), b'\xB2\x34\x7F')
    s.pin(1, 1); s.run(100); s.take()

    # --- bank + program (Strymon Iridium / TimeLine presets above 128)
    setup(s)
    cfg = blob(channel=2, actions=[(PCBANK, 0, 5, 1, 0), (NONE, 0, 0, 0, 0)] + [(NONE, 0, 0, 0, 0)] * 6)
    wr(s, cfg); s.take()
    s.send('Q'); s.run(700); s.take()
    press(s, 1, 80)
    check('bank + program: CC 0 = bank, then PC', s.take(), b'\xB2\x00\x01\xC2\x05')

    # --- HX Stomp profile
    setup(s)
    hx = blob(profile=1, channel=0, actions=[
        (NONE, 0, 0, 0, 0), (NONE, 0, 0, 0, 0), (NONE, 0, 0, 0, 0), (NONE, 0, 0, 0, 0),
        (CC, 0, 64, 127, 0), (HXTUNER, 0, 0, 0, 0), (TOGGLE, 0, 6, 127, 0), (TOGGLE, 0, 70, 0, 127)])
    wr(s, hx); s.send('Q'); s.run(1000)
    check('HX: start in scroll mode sets stomp footswitch mode', s.take().split(b'BYE\r\n')[-1], b'\xB0\x47\x00')
    press(s, 1, 100)
    check('HX scroll: UP = next preset', s.take(), b'\xB0\x48\x7F')
    press(s, 2, 100)
    check('HX scroll: DN = previous preset', s.take(), b'\xB0\x48\x00')
    press(s, 2, 900)
    check('HX: long DN opens tuner', s.take(), b'\xB0\x44\x00')
    press(s, 4, 100)
    check('HX tuner: any short press closes tuner', s.take(), b'\xB0\x44\x00')
    press(s, 3, 900)
    check('HX: long TAP (tuner action) opens tuner', s.take(), b'\xB0\x44\x00')
    press(s, 1, 100)
    check('HX tuner: UP closes tuner', s.take(), b'\xB0\x44\x00')
    press(s, 3, 100)
    check('HX: TAP short = tap tempo', s.take(), b'\xB0\x40\x7F')
    press(s, 4, 900)
    check('HX: FOUR long = all bypass (bypass first)', s.take(), b'\xB0\x46\x00')
    press(s, 4, 900)
    check('HX: FOUR long again = all bypass on', s.take(), b'\xB0\x46\x7F')
    press(s, 1, 900); s.run(300)
    check('HX: long UP = snapshot mode', s.take(), b'\xB0\x47\x03')
    press(s, 1, 100)
    check('HX snapshot: UP = next snapshot', s.take(), b'\xB0\x45\x08')
    press(s, 1, 900); s.run(300)
    check('HX: long UP again = back to scroll', s.take(), b'\xB0\x47\x00')
    # both held -> FS mode
    s.pin(2, 0); s.run(50); s.pin(1, 0); s.run(1000); s.pin(1, 1); s.pin(2, 1); s.run(500)
    check('HX: hold UP+DN = FS mode', s.take(), b'\xB0\x47\x00')
    press(s, 1, 100)
    check('HX FS: UP = FS5', s.take(), b'\xB0\x35\x00')
    s.pin(2, 0); s.run(50); s.pin(1, 0); s.run(1000); s.pin(1, 1); s.pin(2, 1); s.run(800)
    check('HX: hold UP+DN again = looper mode', s.take(), b'\xB0\x47\x00')
    s.pin(2, 0); s.run(40)
    check('HX looper: DN records on press', s.take(), b'\xB0\x3C\x7F')
    s.pin(2, 1); s.run(60); press(s, 2, 60)
    check('HX looper: DN again = play', s.take(), b'\xB0\x3D\x7F')
    press(s, 1, 100)
    check('HX looper: UP = stop', s.take(), b'\xB0\x3D\x00')
    s.reset(); s.run(1450)
    check('power-up: nothing sent to MIDI while listening for the editor', s.take(), b'')
    s.run(850)
    check('HX: mode remembered after power cycle (looper)', s.take(), b'\xB0\x47\x00')
    s.pin(2, 0); s.run(40)
    check('HX: still in looper after restart', s.take(), b'\xB0\x3C\x7F')
    s.pin(2, 1); s.run(100)

    # --- original two button MIDI Muppet HX: switches 3 and 4 are not read
    setup(s)
    two = blob(profile=1, flags=3 | 4, actions=[(NONE, 0, 0, 0, 0)] * 4 + [(CC, 0, 64, 127, 0)] * 4)
    wr(s, two); s.send('Q'); s.run(1000); s.take()
    press(s, 3, 100); press(s, 4, 900)
    check('two switches: switches 3 and 4 are ignored', s.take(), b'')
    press(s, 2, 100)
    check('two switches: DN still works (looper record or previous preset)', s.take() in (b'\xB0\x3C\x7F', b'\xB0\x48\x00'), True)
    # --- LED: light while held, common anode LED (lit when the pin is LOW)
    # --- a setup saved by firmware 6 (version 1, 53 bytes) is kept by firmware 7
    acts = [(PC, 0, 9, 0, 0)] + [(NONE, 0, 0, 0, 0)] * 7
    s.cmd('eepromwrite ' + old_blob(1, channel=3, actions=acts).hex()); s.reset(); s.run(2100); s.take()
    press(s, 1, 100)
    check('firmware 1-6 setup kept after the update: switch 1 sends PC 9 on channel 4', s.take(), b'\xC3\x09')
    check('firmware 1-6 setup converted and saved', s.eeprom(180), blob(channel=3, actions=acts))
    s.cmd('eepromwrite ' + old_blob(2, channel=3, actions=acts, bpm=97, clock=4).hex()); s.reset(); s.run(2100); s.take()
    check('firmware 7 setup converted with its tempo and clock settings', s.eeprom(180), blob(channel=3, actions=acts, bpm=97, clock=4))

    # --- MIDI clock and tap tempo
    def ticks(ms):
        s.take(); s.run(ms); return s.take().count(0xF8)
    def tap(b, gap):
        s.pin(b, 0); s.run(50); s.pin(b, 1); s.run(gap - 50)
    setup(s)
    wr(s, blob(bpm=120, clock=1)); s.send('Q'); s.run(900); s.take()
    n = ticks(1000)
    check(f'clock from power-up at 120 BPM: 48 ticks a second (got {n})', 47 <= n <= 49, True)
    press(s, 1, 100)
    t = s.take()
    check('a program change while the clock runs', bytes(x for x in t if x != 0xF8), b'\xC0\x01')
    clk = blob(clock=2, bpm=100, actions=[(TAP, 0, 0, 0, 0), (NONE, 0, 0, 0, 0), (TEMPO, 0, 90, 0, 0), (NONE, 0, 0, 0, 0),
                                          (CLOCK, 0, 0, 0, 0), (NONE, 0, 0, 0, 0), (TEMPO, 0, 200 & 127, 200 >> 7, 0), (NONE, 0, 0, 0, 0)])
    setup(s)
    wr(s, clk); s.send('Q'); s.run(900); s.take()
    check('clock off from power-up: nothing sent', s.run(500), b'')
    s.take()
    for _ in range(4): tap(1, 500)
    t = s.take()
    check('first tap sends Start', t[:1], b'\xFA')
    n = ticks(1000)
    check(f'four taps 500 ms apart: 120 BPM, 48 ticks a second (got {n})', 47 <= n <= 49, True)
    for _ in range(4): tap(1, 400)
    n = ticks(1000)
    check(f'taps 400 ms apart: 150 BPM, 60 ticks a second (got {n})', 59 <= n <= 61, True)
    s.run(2500)
    tap(1, 1000)
    n = ticks(1000)
    check(f'one tap after a pause keeps the tempo (got {n})', 59 <= n <= 61, True)
    press(s, 3, 50)
    t = s.take()
    check('clock on/off stops the clock and sends Stop', t[-1:], b'\xFC')
    check('no ticks after Stop', s.run(500), b'')
    press(s, 2, 50)
    t = s.take()
    check('set tempo starts the clock with Start', t[:1], b'\xFA')
    n = ticks(1000)
    check(f'set tempo 90 BPM: 36 ticks a second (got {n})', 35 <= n <= 37, True)
    press(s, 4, 50)
    n = ticks(1000)
    check(f'set tempo 200 BPM (over 127): 80 ticks a second (got {n})', 79 <= n <= 81, True)
    bad = bytearray(blob(bpm=20)); 
    setup(s)
    wr(s, bad)
    check('tempo below 30 BPM is refused', s.take().strip().split(b'\r\n')[-1], b'ERR invalid')
    s.send('Q'); s.run(900); s.take()

    # --- pages and several commands per press
    N = (NONE, 0, 0, 0, 0)
    pg1 = [[(PC, 0, 1, 0, 0), (PC, 2, 2, 0, 0), (TEMPO, 0, 100, 0, 0)], [N],   # switch 1: three pedals at once
           [(CC, 0, 7, 127, 0)], [N],                                          # switch 2
           [(TOGGLE, 0, 30, 127, 0)], [N], [N], [N]]                           # switch 3: toggle on page 1
    pg2 = [[(CC, 0, 20, 127, 0)], [N],
           [(PAGE, 0, 0, 0, 0)], [N],                                          # switch 2: back to page 1
           [(TOGGLE, 0, 30, 127, 0)], [N], [N], [N]]
    setup(s)
    wr(s, blob(pages=[pg1, pg2])); s.send('Q'); s.run(900); s.take()
    noclock = lambda t: bytes(x for x in t if x not in (0xF8, 0xFA, 0xFC))
    s.pin(1, 0); s.run(30)
    check('with pages, a switch that acts on press waits for its neighbour', noclock(s.take()), b'')
    s.run(70); s.pin(1, 1); s.run(60)
    check('one press sends three commands: PC 1, PC 2 on channel 2, tempo', noclock(s.take()), b'\xC0\x01\xC1\x02')
    n = ticks(1000)
    check(f'... and the tempo command started the clock at 100 BPM (got {n})', 39 <= n <= 41, True)
    s.pin(2, 0); s.run(35); s.pin(2, 1); s.run(80)
    check('a quick tap shorter than the wait still sends', noclock(s.take()), b'\xB0\x07\x7F')
    press(s, 3, 50)
    check('toggle on page 1: first value', noclock(s.take()), b'\xB0\x1E\x7F')
    s.pin(1, 0); s.run(20); s.pin(2, 0); s.run(600); s.pin(1, 1); s.pin(2, 1); s.run(100)
    check('holding switches 1+2 sends nothing', noclock(s.take()), b'')
    press(s, 1, 100)
    check('... and goes to page 2', noclock(s.take()), b'\xB0\x14\x7F')
    press(s, 3, 50)
    check('toggles are kept per page (page 2 starts fresh)', noclock(s.take()), b'\xB0\x1E\x7F')
    press(s, 2, 100)
    press(s, 1, 100)
    check('a Go to page command goes back to page 1', noclock(s.take()), b'\xC0\x01\xC1\x02')
    press(s, 3, 50)
    check('page 1 toggle remembered its state', noclock(s.take()), b'\xB0\x1E\x00')
    s.pin(4, 0); s.run(20); s.pin(3, 0); s.run(600); s.pin(3, 1); s.pin(4, 1); s.run(100)
    check('holding switches 3+4 sends nothing', noclock(s.take()), b'')
    press(s, 1, 100)
    check('... and goes to the previous page (wraps to page 2)', noclock(s.take()), b'\xB0\x14\x7F')
    s.pin(1, 0); s.run(20); s.pin(2, 0); s.run(200); s.pin(1, 1); s.pin(2, 1); s.run(100)
    press(s, 1, 100)
    check('a short touch of both switches does not change the page', noclock(s.take()), b'\xB0\x14\x7F')
    s.reset(); s.run(2100); s.take()
    press(s, 1, 100)
    check('the pedal starts on page 1', noclock(s.take()), b'\xC0\x01\xC1\x02')
    setup(s)
    wr(s, blob(pages=[pg1, pg2, pg1, pg2]))
    r = s.take().split(b'\r\n')[-2]
    check('four pages: ' + ('refused on the ATmega168 (512 byte EEPROM)' if '168' in mcu else 'accepted'), r, b'ERR invalid' if '168' in mcu else b'OK')
    s.send('Q'); s.run(900); s.take()

    def led_setup(flags, red=255):
        setup(s)
        wr(s, blob(flags=flags, red=red)); s.send('Q'); s.run(900); s.take()
    led_setup(0x10)                       # hold mode, common cathode
    check('hold LED: off when idle (no start-up blinks)', s.green(), 0)
    s.pin(1, 0); s.run(100)
    check('hold LED: green while switch 1 is held', s.green(), 1)
    s.run(900)
    check('hold LED: green goes off once the long press starts (turns red)', s.green(), 0)
    s.pin(1, 1); s.run(100)
    check('hold LED: off after release', s.green(), 0)
    led_setup(0x10 | 0x08)                # hold mode, common anode
    check('common anode: green pin high (= off) when idle', s.green(), 1)
    s.pin(2, 0); s.run(100)
    check('common anode: green pin low (= lit) while held', s.green(), 0)
    s.pin(2, 1); s.run(100)
    check('common anode: off again after release', s.green(), 1)
    s.reset(); s.run(2100)
    check('common anode: off right after power-up', s.green(), 1)
    # green dimming: brightness 64 of 255 = 25 %
    led_setup(0x10, red=64)
    s.pin(1, 0); s.run(60)
    d = s.duty(100)
    check(f'green dimmed to 25 % while held (measured {d:.2f})', 0.20 < d < 0.30, True)
    s.pin(1, 1); s.run(60)
    check('dimmed green off after release', s.duty(50), 0.0)
    led_setup(0x10 | 0x08 | 0x20, red=64)    # common anode + idle glow
    s.pin(1, 0); s.run(60)
    d = s.duty(100)
    check(f'common anode: green pin low 25 % of the time while held (high {d:.2f})', 0.70 < d < 0.80, True)
    s.pin(1, 1); s.run(60)
    check('idle glow: green stays off (pin high on common anode)', s.duty(50), 1.0)
    s.take(); s.close()


if __name__ == '__main__':
    for mcu in ('atmega168', 'atmega328p'):
        for mhz in (16, 8):
            suite(os.path.join(BUILD, f'mmmaxconfig-{mcu}-{mhz}mhz.elf'), mcu, mhz)
    print('\nFAILURES:', failures)
    sys.exit(1 if failures else 0)
