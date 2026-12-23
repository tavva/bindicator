# ABOUTME: The Bindicator put together as it hangs on the wall, with stand-ins for the board, button and USB plug.
# ABOUTME: The pull_apart slider separates the pieces towards the wall to show the inside.
from nurb import *
from system import (
    BOARD, BOARD_BACK, BOARD_CX, BOARD_CY, BOARD_FRONT, CLIP_Y0, CLIP_POST_Z, D, GRID_FRONT, H, span_box,
)

BUTTON_X = 18.0             # matches the case's button_x

# From Waveshare's 3D model of the ESP32-S3-Matrix
LED_HEIGHT = 0.8            # LEDs stand this far off the front of the board
LED_FIELD = (20.34, 20.80)  # outer size of the 8x8 block of LEDs
USB_SOCKET = (11.5, 7.6, 3.3)
USB_OVERHANG = 0.76         # the socket sticks out past the board's edge

USB_PLUG = (12.85, 7.0)     # largest plug body the USB-C specification allows

# Switch Electronics SKU 482790 (16 mm black push-fit momentary, 26.5 x 19 mm overall):
# Ben measured 20 mm behind the bezel (including solder lugs) and 15 mm cylinder diameter.
BUTTON_BEZEL_H = 2.0        # front bezel ring protruding ahead of the front face
BUTTON_CAP = (13.0, 4.5)    # plunger cap diameter and height past the bezel (6.5 mm total ahead of panel)
BUTTON_BODY_DEPTH = 15.5    # cylindrical body behind the panel; solder lugs extend to 20 mm


def display_board():
    half = BOARD / 2
    board = span_box(BOARD_CX - half, BOARD_CX + half, BOARD_CY - half, BOARD_CY + half, BOARD_FRONT, BOARD_BACK)
    led_x, led_y = LED_FIELD[0] / 2, LED_FIELD[1] / 2
    board += span_box(BOARD_CX - led_x, BOARD_CX + led_x, BOARD_CY - led_y, BOARD_CY + led_y,
                      BOARD_FRONT - LED_HEIGHT, BOARD_FRONT)
    usb_w, usb_l, usb_h = USB_SOCKET
    usb_y0 = BOARD_CY - half - USB_OVERHANG
    board += span_box(BOARD_CX - usb_w / 2, BOARD_CX + usb_w / 2, usb_y0, usb_y0 + usb_l,
                      BOARD_BACK, BOARD_BACK + usb_h)
    return board


def usb_plug():
    plug_w, plug_h = USB_PLUG
    centre_z = BOARD_BACK + USB_SOCKET[2] / 2
    top_y = BOARD_CY - BOARD / 2 - USB_OVERHANG
    return span_box(BOARD_CX - plug_w / 2, BOARD_CX + plug_w / 2, top_y - 20.0, top_y,
                    centre_z - plug_h / 2, centre_z + plug_h / 2)


def push_button():
    def disc(diameter, z0, z1):
        return Pos(-BUTTON_X, H / 2, (z0 + z1) / 2) * Cylinder(diameter / 2, z1 - z0)

    bezel_d = measured("button_bezel_diameter")
    body_d = measured("button_body_diameter")
    total_behind = measured("button_depth_behind_panel")
    cap_d, cap_h = BUTTON_CAP

    button = disc(bezel_d, -BUTTON_BEZEL_H, 0.0)
    button += disc(cap_d, -(BUTTON_BEZEL_H + cap_h), -BUTTON_BEZEL_H + 0.1)
    button += disc(body_d, -0.1, BUTTON_BODY_DEPTH)
    for sx in (-1, 1):
        lx = -BUTTON_X + sx * 3.5
        button += span_box(lx - 0.4, lx + 0.4, H / 2 - 2.0, H / 2 + 2.0,
                           BUTTON_BODY_DEPTH - 0.1, total_behind)
    return button


@assembly
def bindicator_assembled(pull_apart=0.0):
    """The whole Bindicator, standing the way it hangs.

    pull_apart: how far the pieces are separated
    """
    # Turns case coordinates (front face down) upright, with the front facing the viewer.
    upright = Rot(0, 0, 180) * Rot(90, 0, 0)

    case = use("bindicator_case")
    guide = Pos(BOARD_CX, BOARD_CY, GRID_FRONT + pull_apart) * use("light_guide")

    # Fitted, the clip bends until its feet rest on the board, so it is drawn without its squeeze.
    clip = use("board_clip", board_squeeze=0.0)
    clip_back = CLIP_POST_Z + 0.4 + 1.4     # wall-side face of the clip once it is snapped on
    clip_shift = clip_back - clip.bounding_box().size.Y / 2
    clip = Pos(BOARD_CX, CLIP_Y0, clip_shift + 2 * pull_apart) * Rot(-90, 0, 0) * clip

    plate = Pos(0, H, D + 3 * pull_apart) * Rot(180, 0, 0) * use("wall_plate")

    board_shift = Pos(0, 0, 1.5 * pull_apart)
    return [
        upright * case,
        upright * guide,
        upright * clip,
        upright * plate,
        obstacle(upright * board_shift * display_board(), name="the display board"),
        obstacle(upright * board_shift * usb_plug(), name="the USB-C plug"),
        obstacle(upright * push_button(), name="the push button"),
    ]
