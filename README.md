# CycloHex Touch Demo

Demo Arduino firmware for CycloHex hexagonally-nested rings with 228 LEDs and six touch pads, running on an Adafruit QT Py (SAMD21).

Available for purchase here: [https://www.evilgeniuslabs.org/cyclohex](https://www.evilgeniuslabs.org/cyclohex)

![CycloHex](cyclohex.png)

### What it does

* Shows an animated pattern, blending through a set of color palettes.
* Touching a pad sends a wave of color out across the board from that pad.
* In the snakes pattern (the first one), each pad shows or hides its own snake instead, running around the rings and jumping between them. One pixel on the outside of each pad's ring lights up in its snake's color to show where to touch.
* The button on A8 steps through the patterns, the one on A9 through brightness levels (15, 31, 63, 127, 255). The pattern and brightness you pick are saved a few seconds after the last press and restored at power-up.

Patterns: snakes, color waves, pride, outward palettes, rotating palettes, outward rainbow, rotating rainbow.

### Building

**PlatformIO** (recommended): libraries are installed automatically.

```sh
pio run -t upload   # build and upload
```

**UF2 file**: to install by dragging a file onto the QT Py's boot drive (double-tap reset to get it), convert a PlatformIO build:

```sh
python3 uf2conv.py .pio/build/cyclohex/firmware.bin -c -b 0x2000 -f SAMD21 -o cyclohex.uf2
```

**Arduino IDE**: install the board support and libraries listed below, then open `cyclohex/cyclohex-touch-demo.ino`.

### Touch calibration

The `touchPads` table near the top of the sketch lists every touch pad's pin, its untouched (`min`) and touched (`max`) readings, and where its waves start on the board. If a pad triggers by itself or doesn't respond, uncomment the `Serial.print` lines in `handleTouch()` and watch the readings in the serial monitor or plotter while touching the pad, then adjust its `min` and `max`.

### Dependencies

I developed and tested this sketch with the following board and library versions. The sketch may work with other versions, but these are known to work.

Board: Adafruit QT Py (SAMD21)
* Adafruit SAMD Boards version 1.7.16
* https://adafruit.github.io/arduino-board-index/package_adafruit_index.json

Libraries:
* FastLED v3.10.3: https://github.com/FastLED/FastLED
* Adafruit FreeTouch Library v1.1.3: https://github.com/adafruit/Adafruit_FreeTouch
* FlashStorage_SAMD v1.3.2: https://github.com/khoih-prog/FlashStorage_SAMD
