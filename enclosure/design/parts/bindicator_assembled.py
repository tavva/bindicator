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

BUTTON_THREAD = (12.0, 15.0)    # diameter from the listing, length measured by Ben
# Head diameter from the listing; head height and nut from DAIER's drawings of the same type of button
BUTTON_HEAD = (14.0, 4.4)
BUTTON_NUT_T = 2.5          # scaled off the drawing, which gives no figure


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

    button = disc(BUTTON_HEAD[0], -BUTTON_HEAD[1], 0.0) + disc(BUTTON_THREAD[0], -0.1, BUTTON_THREAD[1])
    button += disc(measured("button_nut_corners"), 2.4, 2.4 + BUTTON_NUT_T)
    return button + disc(8.0, BUTTON_THREAD[1] - 0.1, measured("button_depth_behind_panel"))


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
