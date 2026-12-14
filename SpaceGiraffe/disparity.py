"""Measure lateral motion in Level 1 without saving any picture data."""
from pathlib import Path
import argparse
import numpy as np
from PIL import Image


def displacement(a, b, top, bottom):
    """Find the integer horizontal shift with the least squared error."""
    target = b[top:bottom, 32:-32]
    if not np.any(target > 75):
        return None
    return min(range(-31, 32), key=lambda i: np.square(
        a[top:bottom, 32+i:-32+i]-target).mean())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("folder", type=Path)
    parser.add_argument("--frame", type=int, default=1680)
    args = parser.parse_args()
    images = []
    for label in ("left", "right", "centre", "lean"):
        with Image.open(args.folder / f"{label}-{args.frame}.ppm") as picture:
            if picture.size != (512, 512):
                raise ValueError("This probe expects the 512 x 512 level target")
            images.append(np.asarray(picture, dtype=np.float32))
    left, right, centre, lean = images
    print("Rows      Lit pixels   Left vs right   Centre vs lean")
    for start, end in [(250,280), (280,314), (325,357), (375,416), (420,463)]:
        lit = int((left[start:end].max(2) > 75).sum())
        pair = displacement(left, right, start, end)
        shift = displacement(centre, lean, start, end)
        print(f"{start}-{end-1} {lit:12d} {str(pair):>15} {str(shift):>16}")


if __name__ == "__main__":
    main()
