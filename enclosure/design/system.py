# ABOUTME: Sizes and helpers shared by the Bindicator case, wall plate, light guide and board clip.
# ABOUTME: Case coordinates: front face Z=0, wall at Z=D, Y up in use, +X is left seen from the front.
from nurb import *

# Overall shape
W = 76.0  # case width
H = 42.0  # case height
D = 35.0  # case depth, wall to front face
CORNER_R = 6.0  # corner radius of the case seen from the front
WALL = 2.4  # case wall thickness

# Display board (Waveshare ESP32-S3-Matrix)
BOARD = 25.0  # board width and height
BOARD_T = 1.6  # board thickness
BOARD_FIT = 0.25  # gap around each edge of the board
BOARD_CX = 17.0  # display centre, distance left of the case centre
BOARD_CY = H / 2
BEZEL_T = 1.0  # thickness of the front rim that holds the light guide in
GRID_DEPTH = 3.6  # depth of the light guide's cells
LED_GAP = 1.0  # gap between the light guide's cells and the board
GUIDE_FIT = 0.15  # gap around each edge of the light guide in its pocket

GRID_FRONT = BEZEL_T
GRID_BACK = GRID_FRONT + GRID_DEPTH
BOARD_FRONT = GRID_BACK + LED_GAP
BOARD_BACK = BOARD_FRONT + BOARD_T

# Clip that holds the top of the board
CLIP_W = 2.1  # width of the board clip
CLIP_POST_T = 2.0  # thickness of the two posts the clip snaps over
CLIP_BARB_OUT = 0.9  # how far the catches stick out from the posts
CLIP_Y0 = BOARD_CY + BOARD / 2 - 2.0
CLIP_POST_Z = BOARD_BACK + 4.0
CLIP_BARB_Z = BOARD_BACK + 2.4

# Slide-on wall plate (bayonet double-dovetail + snap detent)
WP_T = 3.0  # wall plate base thickness against the wall
WP_TAB_DEPTH = 3.0  # how far the dovetail wings flare outward and the case ribs reach inward
WP_WING_TIP_T = 1.8  # thickness at the outer tip of each flared wing
WP_LOCK_GAP = 0.5  # Z clearance between the mating 45-degree lock faces (~0.35 mm perpendicular)
TAB_H = 5.5  # height of each side wing
TAB_LOW_Y0 = 13.0  # height of the lower wings above the case bottom
TAB_HIGH_Y0 = 26.0  # height of the upper wings above the case bottom
WP_Z0 = D - WP_T
WP_WING_Z0 = WP_Z0 - WP_TAB_DEPTH - WP_WING_TIP_T

# Snap detent that clicks the case home at the bottom of its slide
SNAP_X = -26.2  # outer back face of the snap arm
SNAP_Y0 = 25.0  # root height of the snap arm
SNAP_LEN = 12.5  # length of the snap arm
SNAP_T = 1.2  # root thickness of the snap arm
SNAP_W = 5.0  # depth of the snap arm from the wall


def rounded_prism(w, h, r, z0, z1, cx=0.0, cy=H / 2):
    """Rounded rectangle centred on (cx, cy) in XY, extruded from z0 to z1."""
    return Pos(cx, cy, z0) * extrude(RectangleRounded(w, h, r), z1 - z0)


def span_box(x0, x1, y0, y1, z0, z1):
    """Box between two corners, given in any order."""
    return Pos((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2) * Box(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0))


def xz_prism(points, y0, y1):
    """Side profile drawn in (x, z), extruded from y0 to y1."""
    face = Plane.XZ * Polygon(*points, align=None)
    return Pos(0, (y0 + y1) / 2, 0) * extrude(face, (y1 - y0) / 2, both=True)
