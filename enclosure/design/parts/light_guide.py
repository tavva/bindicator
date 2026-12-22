# ABOUTME: Black 8x8 grid that keeps each LED's light in its own square, and seats the display board.
# ABOUTME: Prints front face down with no supports; drops into the pocket behind the case's front rim.
from nurb import *
from system import BOARD, BOARD_CX, BOARD_CY, BOARD_FIT, BOARD_FRONT, GRID_BACK, GRID_FRONT, GUIDE_FIT, span_box

SEAT_OPEN_X, SEAT_OPEN_Y = 22.0, 22.4   # opening in the seat that clears the LEDs
USB_SEAT_W = 10.0                       # notch in the seat for the USB-C socket's legs


@part
def light_guide(grid_wall=0.6):
    """The pixel grid. The LEDs are centred on the board in Waveshare's 3D model.

    grid_wall: thickness of the walls between LEDs
    """
    half = BOARD / 2 + BOARD_FIT - GUIDE_FIT
    x0, x1 = BOARD_CX - half, BOARD_CX + half
    y0, y1 = BOARD_CY - half, BOARD_CY + half

    # A small bevel on the first layer lets the guide drop straight into its pocket.
    block = span_box(x0, x1, y0, y1, GRID_FRONT, GRID_BACK)
    block = chamfer(block.edges().group_by(Axis.Z)[0], 0.3)

    pitch_x, pitch_y = measured("led_pitch_x"), measured("led_pitch_y")
    cell_x, cell_y = pitch_x - grid_wall, pitch_y - grid_wall
    for i in range(8):
        for j in range(8):
            cx = BOARD_CX + (i - 3.5) * pitch_x
            cy = BOARD_CY + (j - 3.5) * pitch_y
            block -= span_box(cx - cell_x / 2, cx + cell_x / 2, cy - cell_y / 2, cy + cell_y / 2,
                              GRID_FRONT - 0.1, GRID_BACK + 0.1)

    seat = span_box(x0, x1, y0, y1, GRID_BACK, BOARD_FRONT)
    seat -= span_box(BOARD_CX - SEAT_OPEN_X / 2, BOARD_CX + SEAT_OPEN_X / 2,
                     BOARD_CY - SEAT_OPEN_Y / 2, BOARD_CY + SEAT_OPEN_Y / 2, GRID_BACK - 0.1, BOARD_FRONT + 0.1)
    seat -= span_box(BOARD_CX - USB_SEAT_W / 2, BOARD_CX + USB_SEAT_W / 2,
                     y0 - 1.0, y0 + 1.5, GRID_BACK - 0.1, BOARD_FRONT + 0.1)
    return Pos(-BOARD_CX, -BOARD_CY, -GRID_FRONT) * (block + seat)
