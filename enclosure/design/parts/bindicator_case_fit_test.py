# ABOUTME: Test piece cut from the front of the Bindicator case, to check the display and button fit first.
# ABOUTME: Holds the display window, board corners, clip posts and button hole; prints front face down.
from nurb import *
from system import BOARD, BOARD_CX, BOARD_CY, CLIP_POST_Z, H, WALL, span_box

BUTTON_X = 18.0         # matches the case's button_x


@part
def bindicator_case_fit_test(display_margin=5.0, button_margin=8.0):
    """The front of the case around the display and the button.

    display_margin: how much of the case to keep around the display board
    button_margin: how much of the front to keep around the button hole
    """
    display_half = BOARD / 2 + display_margin
    button_half = measured("button_mounting_hole") / 2 + button_margin
    display = span_box(BOARD_CX - display_half, BOARD_CX + display_half,
                       BOARD_CY - display_half, BOARD_CY + display_half, -1.0, CLIP_POST_Z)
    button = span_box(-BUTTON_X - button_half, BOARD_CX - display_half + 1.0,
                      H / 2 - button_half, H / 2 + button_half, -1.0, WALL)
    return cut_from("bindicator_case", display + button)
