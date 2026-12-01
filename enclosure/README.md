# Bindicator enclosure

A 44 × 52 × 42 mm rounded block. The LED matrix shines through a thin white front skin, so the display can't be seen until it lights up. The 16 mm push button sits on top. Four printed parts clip together with no screws.

![hero](out/renders/hero.png)

| Part | File | Colour | Print orientation |
|---|---|---|---|
| Body | `out/body.stl` | White or natural PLA (light must pass through the 0.6 mm front skin) | Front face down, no supports |
| Back cover | `out/back_cover.stl` | Same as body | Outer face down, no supports |
| Light guide | `out/light_guide.stl` | Black (keeps each pixel crisp) | As exported, no supports |
| Fit tests | `out/fit_test_display.stl`, `out/fit_test_button.stl` | Any | As exported |

Print the two fit tests first. They take a few minutes and check the two dimensions that came from a drawing, not from a real part.

## Assembly

1. Push the button into the top hole from outside until its spring clips catch.
2. Drop the black light guide into the pocket behind the front skin, cells towards the front.
3. Press the board in, LEDs facing the guide and USB-C at the **bottom**. That matches the 180° rotation in `Esp32Display`. The three clips snap over its back edge.
4. Wire the button (see below), plug in the cable, lay it in the slot in the back cover and press the cover in until it clicks. To open it, lever it out at the cable slot.

## Things to check before printing

- **USB cable**: the height is sized for a **right-angle USB-C cable** whose cable leaves towards the back ("up/down angle"). A straight plug with its strain relief is 30–35 mm long and won't fit. To use one, set `H = 78` in `enclosure.py`.
- **LED pitch**: `PITCH_X = 2.65`, `PITCH_Y = 2.75` were measured off Waveshare's drawing. Measure the centre-to-centre distance across all 8 LEDs on the real board, divide by 7 and update the values. If the grid doesn't line up, the fit test will show it.
- **Button**: I couldn't get a datasheet for the Switch Electronics part (their site rate-limited every request). The design assumes a 16 mm hole (printed at 16.2 mm), a bezel of about 19 mm, a body up to Ø20 × 25 mm, and push-fit clips that grip a 1.6 mm panel. The top wall is thinned to 1.6 mm around the hole. Adjust `BUTTON_HOLE` and `BUTTON_PANEL` if the fit test is loose or tight.

## Wiring

The firmware reads the button on GPIO 0 (`BUTTON_PIN` in `bindicator.ino`), which is the on-board BOOT button. GPIO 0 isn't on the edge pads. Either:

- wire the switch to GND and a free pad (e.g. 1–7) and change `BUTTON_PIN` to match (recommended), or
- solder across the BOOT button. This works with the current firmware, but holding the button while the board resets puts it into download mode.

## Regenerating

```bash
uv run python enclosure.py                                   # STL + STEP into out/
/Applications/Blender.app/Contents/MacOS/Blender -b -P render.py   # previews into out/renders/
```

All dimensions are constants at the top of `enclosure.py`.
