# ABOUTME: Copies the enclosure design out of the nurb app into design/ and rebuilds the print files in out/.
# ABOUTME: Run with `make enclosure` while the nurb app is open; it needs the Python that nurb installs.
import json
import runpy
import shutil
import sys
import tempfile
import tomllib
import urllib.error
import urllib.request
from datetime import datetime
from pathlib import Path

from build123d import Compound, export_step
from nurb import builder

NURB_URL = "http://127.0.0.1:7373"
PROJECT_ID = "650d4ff8b30f4938aa324ae89961c56a"
ASSEMBLY = "bindicator_assembled"

HERE = Path(__file__).resolve().parent
DESIGN = HERE / "design"
OUT = HERE / "out"
ASSEMBLED = OUT / "assembled"
STEP_TIMESTAMP = datetime(2000, 1, 1)  # fixed, so an unchanged part gives an unchanged file


def active_part_names():
    """Return the set of non-archived part names in the nurb project."""
    try:
        with urllib.request.urlopen(f"{NURB_URL}/api/projects/{PROJECT_ID}", timeout=30) as response:
            project = json.load(response)
    except urllib.error.HTTPError as error:
        sys.exit(f"nurb refused to list the project: {error.read().decode()}")
    except urllib.error.URLError as error:
        sys.exit(f"Can't reach nurb at {NURB_URL} ({error.reason}). Open the nurb app and try again.")
    return {part["name"] for part in project.get("parts", []) if not part.get("archived")}


def copy_design(target):
    """Have nurb write the project's part files, shared sizes and measurements into an empty folder."""
    request = urllib.request.Request(
        f"{NURB_URL}/api/projects/{PROJECT_ID}/checkout",
        data=json.dumps({"directory": str(target)}).encode(),
        headers={"Content-Type": "application/json"},
    )
    try:
        urllib.request.urlopen(request, timeout=30).close()
    except urllib.error.HTTPError as error:
        sys.exit(f"nurb refused to export the design: {error.read().decode()}")
    except urllib.error.URLError as error:
        sys.exit(f"Can't reach nurb at {NURB_URL} ({error.reason}). Open the nurb app and try again.")


def export(shape, name):
    builder.write_stl(shape, OUT / f"{name}.stl")
    export_step(shape, OUT / f"{name}.step", timestamp=STEP_TIMESTAMP)


def render_sizes(design, case_params):
    """Sizes render.py needs to draw the board, LEDs and button in the right places."""
    system = runpy.run_path(str(design / "system.py"))
    measurements = tomllib.loads((design / "measurements.toml").read_text())
    names = ("W", "H", "D", "WALL", "BOARD_CX", "BOARD_CY", "BOARD_FRONT", "BOARD_BACK")
    return {name: system[name] for name in names} | {
        "PITCH_X": measurements["led_pitch_x"]["value"],
        "PITCH_Y": measurements["led_pitch_y"]["value"],
        "BUTTON_CX": -next(p["value"] for p in case_params if p["name"] == "button_x"),
    }


def main():
    active_parts = active_part_names()
    with tempfile.TemporaryDirectory() as scratch:
        design = Path(scratch) / "design"
        copy_design(design)

        # Drop archived parts before building or copying into design/.
        for path in list((design / "parts").glob("*.py")):
            if path.stem not in active_parts:
                path.unlink()

        # Everything is built before design/ or out/ is touched, so a failed build changes neither.
        built = {path.stem: builder.build(path)[:2] for path in sorted((design / "parts").glob("*.py"))}
        sizes = render_sizes(design, built["bindicator_case"][1])

        shutil.rmtree(DESIGN, ignore_errors=True)
        shutil.copytree(design, DESIGN, ignore=shutil.ignore_patterns("__pycache__"))

    shutil.rmtree(ASSEMBLED, ignore_errors=True)
    ASSEMBLED.mkdir(parents=True, exist_ok=True)
    assembly, _ = built.pop(ASSEMBLY)
    placed = assembly._nurb_scene.statics
    for part in placed:
        builder.write_stl(part, ASSEMBLED / f"{part.label}.stl")
    export_step(Compound(children=placed), OUT / "assembly.step", timestamp=STEP_TIMESTAMP)
    (ASSEMBLED / "sizes.json").write_text(json.dumps(sizes, indent=2) + "\n")

    for name, (shape, _) in built.items():
        export(shape, name)
        size = shape.bounding_box().size
        print(f"{name:26s} {size.X:5.1f} x {size.Y:5.1f} x {size.Z:5.1f} mm  {shape.volume:9.1f} mm3")

    # Remove stale STL/STEP exports for archived or deleted parts.
    keep_stems = set(built) | {"assembly"}
    for stale in list(OUT.glob("*.stl")) + list(OUT.glob("*.step")):
        if stale.stem not in keep_stems:
            stale.unlink()


if __name__ == "__main__":
    main()
