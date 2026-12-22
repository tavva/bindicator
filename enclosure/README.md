# Bindicator wall-mounted enclosure

A 76 × 42 × 28 mm landscape wall-mounted enclosure. The 8×8 LED matrix sits on the left behind an open front bezel window and black pixel grid, the 12 mm push button sits on the right on the front face (pressing straight into the wall), and a straight USB-C cable plugs cleanly into the bottom edge under the display. Because the display window is open, the body can be printed in any filament colour (and you can drop in a thin white/frosted diffuser square later if you want).

Four printed parts assemble with no screws and no supports. A recessed slide-on wall plate mounts flat to the wall with either 3M Command strips or two countersunk screws, letting you lift the unit straight off the wall without removing the mount.

![hero](out/renders/hero.png)

| Part | File | Colour | Print orientation |
|---|---|---|---|
| Body | `out/body.stl` | Any | Front face down, no supports |
| Wall plate | `out/wall_plate.stl` | Any | Wall face down, no supports |
| Light guide | `out/light_guide.stl` | Black (keeps pixels crisp) | Front face down, no supports |
| PCB clip | `out/pcb_clip.stl` | Any | Flat on the bed, no supports |
| Fit tests (optional) | `out/fit_test_display.stl`, `out/fit_test_button.stl` | Any | As exported (both print flat) |

The two `fit_test_*.stl` files are optional quick-print slices (~5 min) if you want to test LED alignment and the button hole before printing the full body.

## Assembly

1. **Button:** take the nut off, feed the wires and body of the 12 mm button through the right-hand front hole, then put the nut back on from behind and tighten it (a 14 mm socket fits inside the case). Bend the wires sideways at the pins: there is about 7 mm between the pins and the wall plate.
2. **Light guide:** drop the black light guide into the left-hand pocket behind the front skin, cells facing the front.
3. **Board:** solder the button's two wires strictly to the **back** of the board's edge pads (nothing protruding onto the LED face, no pin headers fitted). Tilt the bottom edge of the Waveshare board (USB-C facing **down**) into the two rigid bottom corner pockets, swing the top flat against the light guide, and snap `pcb_clip` over the two upper catch posts. The clip goes in from the back: shift it about 2 mm towards the button to pass the wall-plate ribs.
4. **Wall mount:** fix `wall_plate` level to the wall using a horizontal 3M Medium Command strip on its flat back, or two 3.5 mm (#6) countersunk screws spaced 36 mm apart.
5. **Mount & power:** hold the body ~6.5 mm above the wall plate, press flush against the wall, and slide down 6.5 mm until it seats on the stops. Plug a standard straight USB-C cable into the bottom cutout under the display. Lift up 6.5 mm to remove.

## Things to check before printing

- **Light guide slicing (0.4 mm nozzle):** `GRID_WALL = 0.6` prints cleanest with PrusaSlicer's **Arachne** perimeter generator. Check the sliced preview; bump `GRID_WALL` to `0.8` if you prefer two full perimeters.
- **Button nut:** there is room for a nut up to about 20 mm across its corners. The similar DAIER button's is 16.2 mm.
- **Heat & brightness:** the Waveshare ESP32-S3-Matrix runs warm; three discreet rear vent slots at the top-back edge pair with the bottom USB-C cutout for passive convection. Keep LED brightness modest in firmware (see below) and check warmth with the unit running on the wall, or print in PETG if running bright.

## Where the sizes come from

- **Display board:** Waveshare's [3D model of the ESP32-S3-Matrix](https://files.waveshare.com/wiki/ESP32-S3-Matrix/esp32-s3-matrix-3d.zip). The LEDs are 2.649 mm apart across and 2.757 mm down, centred on the board, and stand 0.8 mm off it.
- **Button:** [RUNCCI-YUN 12 mm high-head momentary button](https://www.amazon.co.uk/dp/B0B3QJGNG7). The listing gives a 12 mm hole and 14 mm head; its depth behind the head was measured as about 15 mm, or 18 mm with the pins. The head height and nut size are from [DAIER's drawing](https://www.chinadaier.com/wp-content/uploads/2022/09/GQ12H-10M.pdf) of the same type of button.
- **USB-C plug:** the bottom slot takes a plug body up to 12.85 × 7.0 mm, the largest the USB-C specification allows according to [this guide](https://yksi.ai/learn/usb-c-dimensions/).

## Wiring & firmware notes

`bindicator.ino` is configured for the Waveshare ESP32-S3-Matrix:
- `LED_PIN` is **14** (hardwired to the onboard 8×8 RGB LED matrix).
- `BUTTON_PIN` is **2** — solder the push button's wires to edge pad **2** and **GND**, either way round (or change `BUTTON_PIN` if you use another free edge pad).
- `BRIGHTNESS` is **20** to keep the matrix cool; tune it using `fit_test_display` in your chosen white filament if needed.

## Regenerating

The same design is in the Bindicator project in nurb, a 3D design app. The two aren't linked, so a change in one has to be copied to the other.

```bash
uv run python enclosure.py                                           # STL + STEP into out/
/Applications/Blender.app/Contents/MacOS/Blender -b -P render.py     # previews into out/renders/
```

All dimensions are constants at the top of `enclosure.py`.
