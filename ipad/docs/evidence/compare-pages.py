#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare black marks at a fixed physical scale. No rescaling or alignment."""
from pathlib import Path
import sys

import fitz
import numpy as np
from scipy.ndimage import maximum_filter


def read_page(source):
    with fitz.open(source) as document:
        if len(document) != 1:
            raise ValueError(f"{source} should have one page")
        page = document[0]
        if abs(page.rect.width - 595) > 1 or abs(page.rect.height - 842) > 1:
            raise ValueError(f"{source} should be A4")
        image = page.get_pixmap(dpi=288, colorspace=fitz.csGRAY, alpha=False)
        ink = np.frombuffer(image.samples, np.uint8).reshape(image.height, image.width) < 128
        if not ink.any():
            raise ValueError(f"Blank page in {source}")
        # These four-bar fixtures have no other horizontal strokes over 25 pt.
        lines = [p["rect"] for p in page.get_drawings()
                 if p["rect"].width > 25 and p["rect"].height < 1]
        coords = sorted((round(r.y0, 2), r.x0, r.x1, r.y0) for r in lines)
        return ink, np.array(coords)[:, 1:]


def compare(reference, output):
    # Qt rounds paper dimensions to points. Add white space at right and bottom.
    (a, desktop), (b, port) = read_page(reference), read_page(output)
    if len(desktop) not in (520, 600) or desktop.shape != port.shape:
        raise ValueError("Staff line counts differ, or input is not a reference example")
    size = np.maximum(a.shape, b.shape)
    a, b = [np.pad(x, [(0, h) for h in size - x.shape]) for x in (a, b)]
    print(f"{reference.name} versus {output.name} at 288 dpi")
    delta = np.max(np.abs(desktop - port), axis=0)
    print(f"  {len(desktop)} staff segments, maximum endpoint offset:"
          f" {max(delta[:2]):.5f} pt horizontal, {delta[2]:.5f} pt vertical")
    if max(delta) > 0.1:
        raise ValueError("Staff line drift exceeds 0.1 pt")
    print(f"  Dark pixels: desktop {a.sum()}, port {b.sum()}")
    for radius in (0, 1, 2):
        def coverage(source, target):
            hits = source & maximum_filter(target, size=1 + radius * 2)
            return hits.sum() / source.sum()
        forward, reverse = coverage(a, b), coverage(b, a)
        print(f"  Within {radius}px each axis: desktop to port {forward:.4%}, port to desktop {reverse:.4%}")
    if min(forward, reverse) < 0.999:
        raise ValueError("Check for missing marks or changed layout")


if __name__ == "__main__":
    folder = Path(__file__).resolve().parent
    if len(sys.argv) == 3:
        compare(Path(sys.argv[1]), Path(sys.argv[2]))
    elif len(sys.argv) == 2:
        for name in ("field.pdf", "orchestra.pdf"):
            compare(folder.parent / "examples" / name, Path(sys.argv[1]) / name)
    else:
        sys.exit("Use compare-pages.py BUILD_DIR or compare-pages.py DESKTOP_PDF PORT_PDF")
