# Bindicator wall-mounted enclosure

A 76 × 42 × 35 mm landscape wall-mounted enclosure. The 8×8 LED matrix sits on the left behind an open front bezel window and black pixel grid, the 16 mm black push-fit button sits on the right on the front face (pressing straight into the wall), and a straight USB-C cable plugs cleanly into the bottom edge under the display. Because the display window is open, the body can be printed in any filament colour (and you can drop in a thin white/frosted diffuser square later if you want).

Four printed parts assemble with no screws and no supports. A recessed slide-on wall plate mounts flat to the wall with either a 3M Command strip or two countersunk screws; four 45° flared dovetail wings hook in front of the case’s rear ribs so it cannot pull forward off the wall, and a built-in snap detent clicks it home against upward knocks.

![hero](out/renders/hero.png)

| Part | File | Colour | Print orientation |
|---|---|---|---|
| Case | `out/bindicator_case.stl` | Any | Front face down, no supports |
| Wall plate | `out/wall_plate.stl` | Any | Wall face down, no supports |
| Light guide | `out/light_guide.stl` | Black (keeps pixels crisp) | Front face down, no supports |
| Board clip | `out/board_clip.stl` | Any | Flat on the bed, no supports |
| Fit test (optional) | `out/bindicator_case_fit_test.stl` | Any | Front face down, no supports |

The fit test is a piece cut from the front of the case, for testing LED alignment and the button hole before printing the full case.

## Assembly

1. **Button:** feed the soldered wires through the right-hand front hole, then push the 16 mm black button straight in from the front until its spring clips catch behind the front wall. Bend the wires sideways at the solder lugs: there is 12 mm between the 20 mm button/lugs and the wall plate.
2. **Light guide:** drop the black light guide into the left-hand pocket behind the front skin, cells facing the front.
3. **Board:** solder the button's two wires strictly to the **back** of the board's edge pads (nothing protruding onto the LED face, no pin headers fitted). Tilt the bottom edge of the Waveshare board (USB-C facing **down**) into the two rigid bottom corner pockets, swing the top flat against the light guide, and snap `board_clip` over the two upper catch posts. The clip goes in from the back: shift it about 2 mm towards the button to pass the wall-plate ribs.
4. **Wall mount:** fix `wall_plate` level to the wall with the snap arm pointing **up** (towards the top of the case), using a centred horizontal 3M Medium Command strip on its flat back (keep the strip clear of the snap arm) or two 3.5 mm (#6) countersunk screws spaced 36 mm apart.
5. **Mount & power:** hold the body ~6.5 mm above the wall plate, press flush against the wall so the plate's flared wings pass through the gaps between the case ribs, and slide down 6.5 mm until it clicks past the snap detent onto the stops. Plug a standard straight USB-C cable into the bottom cutout under the display. Push firmly straight up 6.5 mm to unclick and remove.

## Things to check before printing

- **Light guide slicing (0.4 mm nozzle):** the 0.6 mm grid walls print cleanest with PrusaSlicer's **Arachne** perimeter generator. Check the sliced preview; set the light guide's `grid_wall` slider in nurb to 0.8 if you prefer two full perimeters.
- **Button fit:** the hole is modelled at 16.2 mm (16 mm cut-out + 0.2 mm print allowance) in the full 2.4 mm front wall. Print the fit test first to confirm the snap-in clips catch cleanly; if they need a thinner wall, lower `button_panel_thickness` (for example to `1.6`) in nurb to cut a support-free inner recess around the hole.
- **Heat & brightness:** the Waveshare ESP32-S3-Matrix runs warm; three discreet rear vent slots at the top-back edge pair with the bottom USB-C cutout for passive convection. Keep LED brightness modest in firmware (see below) and check warmth with the unit running on the wall, or print in PETG if running bright.

## Where the sizes come from

- **Display board:** Waveshare's [3D model of the ESP32-S3-Matrix](https://files.waveshare.com/wiki/ESP32-S3-Matrix/esp32-s3-matrix-3d.zip). The LEDs are 2.649 mm apart across and 2.757 mm down, centred on the board, and stand 0.8 mm off it.
- **Button:** Switch Electronics [Black Push-Fit 16 mm Momentary Off-(On) Push Button Switch (SKU 482790)](https://www.switchelectronics.co.uk/products/black-push-fit-16mm-momentary-off-on-push-button-switch-3a-spst). The listing gives a 16 mm panel cut-out and 26.5 × 19 mm overall dimensions; the actual switch was measured as 15 mm cylinder diameter and 20 mm depth behind the bezel including the solder lugs.
- **USB-C plug:** the bottom slot takes a plug body up to 12.85 × 7.0 mm, the largest the USB-C specification allows according to [this guide](https://yksi.ai/learn/usb-c-dimensions/).

## Wiring & firmware notes

`bindicator.ino` is configured for the Waveshare ESP32-S3-Matrix:
- `LED_PIN` is **14** (hardwired to the onboard 8×8 RGB LED matrix).
- `BUTTON_PIN` is **2** — solder the push button's wires to edge pad **2** and **GND**, either way round (or change `BUTTON_PIN` if you use another free edge pad).
- `BRIGHTNESS` is **20** to keep the matrix cool; tune it using the fit test in your chosen white filament if needed.

## Changing the design

The design lives in the Bindicator project in nurb, a 3D design app. Change it there, then, with nurb still open, run this from the top of the repo:

```bash
make enclosure
```

It copies the design into `design/`, rebuilds the print files in `out/`, and renders the pictures in `out/renders/`. Check the result with `git diff` and commit it.

- The copy only goes from nurb to the repo. Anything edited in `design/` is overwritten the next time.
- It needs nurb and Blender installed on a Mac. Printing needs neither: the finished files are in `out/`.
- It uses a feature meant for nurb's own app (written against version 1.42.0), so a nurb update could break it.
