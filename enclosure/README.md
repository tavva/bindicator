# Bindicator wall-mounted enclosure

A 76 × 42 × 36 mm landscape wall-mounted enclosure. The 8×8 LED matrix sits on the left behind an open front bezel window and black pixel grid, the 16 mm push button sits on the right on the front face (pressing straight into the wall), and a straight USB-C cable plugs cleanly into the bottom edge under the display. Because the display window is open, the body can be printed in any filament colour (and you can drop in a thin white/frosted diffuser square later if you want).

Four printed parts assemble with no screws and no supports. A recessed slide-on wall plate mounts flat to the wall with either 3M Command strips or two countersunk screws, letting you lift the unit straight off the wall without removing the mount.

![hero](out/renders/hero.png)

| Part | File | Colour | Print orientation |
|---|---|---|---|
| Body | `out/body.stl` | Any | Front face down, no supports |
| Wall plate | `out/wall_plate.stl` | Any | Wall face down, no supports |
| Light guide | `out/light_guide.stl` | Black (keeps pixels crisp) | Front face down, no supports |
| PCB clip | `out/pcb_clip.stl` | Any | Flat on the bed, no supports |
| Fit tests (optional) | `out/fit_test_display.stl`, `out/fit_test_button.stl` | Any | As exported (both print flat) |

The two `fit_test_*.stl` files are optional quick-print slices (~5 min) if you want to test LED alignment and the button snap-in hole before printing the full body.

## Assembly

1. **Button:** push the 16 mm button into the right-hand front hole until its spring clips catch on the 1.6 mm thinned panel.
2. **Light guide:** drop the black light guide into the left-hand pocket behind the front skin, cells facing the front.
3. **Board:** solder two button wires strictly to the **back** of the board's edge pads (nothing protruding onto the LED face, no pin headers fitted). Tilt the bottom edge of the Waveshare board (USB-C facing **down**) into the two rigid bottom corner pockets, swing the top flat against the light guide, and snap `pcb_clip` over the two upper catch posts.
4. **Wall mount:** fix `wall_plate` level to the wall using a horizontal 3M Medium Command strip on its flat back, or two 3.5 mm (#6) countersunk screws spaced 36 mm apart.
5. **Mount & power:** hold the body ~6.5 mm above the wall plate, press flush against the wall, and slide down 6.5 mm until it seats on the stops. Plug a standard straight USB-C cable into the bottom cutout under the display. Lift up 6.5 mm to remove.

## Things to check before printing

- **LED pitch & offset:** `PITCH_X = 2.65`, `PITCH_Y = 2.75`, `LED_OFFSET_X/Y = 0` were estimated from Waveshare's drawing. Measure centre-to-centre across all 8 LEDs (divide by 7) and check distance from all four board edges to the outer LEDs; update `enclosure.py` if needed.
- **Light guide slicing (0.4 mm nozzle):** `GRID_WALL = 0.6` prints cleanest with PrusaSlicer's **Arachne** perimeter generator. Check the sliced preview; bump `GRID_WALL` to `0.8` if you prefer two full perimeters.
- **Button:** assumes a 16 mm push-fit switch (`BUTTON_HOLE = 16.2`, `BUTTON_PANEL = 1.6`, body + lugs up to Ø20 × 31 mm). Verify with `fit_test_button.stl` and check total behind-panel depth including solder lugs/wires. If your switch is shallower, you can reduce `D` in `enclosure.py`.
- **Heat & brightness:** the Waveshare ESP32-S3-Matrix runs warm; three discreet rear vent slots at the top-back edge pair with the bottom USB-C cutout for passive convection. Keep LED brightness modest in firmware (see below) and check warmth with the unit running on the wall, or print in PETG if running bright.

## Wiring & firmware notes

`bindicator.ino` is configured for the Waveshare ESP32-S3-Matrix:
- `LED_PIN` is **14** (hardwired to the onboard 8×8 RGB LED matrix).
- `BUTTON_PIN` is **2** — wire the push button between edge pad **2** and **GND** (or change `BUTTON_PIN` if you use another free edge pad).
- `BRIGHTNESS` is **20** to keep the matrix cool; tune it using `fit_test_display` in your chosen white filament if needed.

## Regenerating

```bash
uv run python enclosure.py                                           # STL + STEP into out/
/Applications/Blender.app/Contents/MacOS/Blender -b -P render.py     # previews into out/renders/
```

All dimensions are constants at the top of `enclosure.py`.
