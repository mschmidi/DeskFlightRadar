#!/usr/bin/env python3
"""Keeps the programs in the two display folders identical.

Always edit the program in the 2.1" folder. Then run:
  python sync_code.py          copies the changes to the 1.28" folder
  python sync_code.py --check  only reports whether the folders match

display_size.h is never touched: it defines which display the folder is for.
"""
import sys
from pathlib import Path

BASE = Path(__file__).resolve().parent.parent
LARGE = BASE / "Display_2-1_inch" / "DeskRadar_2-1"
SMALL = BASE / "Display_1-28_inch" / "DeskRadar_1-28"
FILES = {
    "DeskRadar_2-1.ino": "DeskRadar_1-28.ino",
    "display.h": "display.h",
    "setup_page.h": "setup_page.h",
}

check_only = "--check" in sys.argv[1:]
different = [(LARGE / a, SMALL / b) for a, b in FILES.items()
             if not (SMALL / b).exists() or (LARGE / a).read_bytes() != (SMALL / b).read_bytes()]

for source, target in different:
    if check_only:
        print(f"Different: {target.relative_to(BASE)}")
    else:
        target.write_bytes(source.read_bytes())
        print(f"Updated: {target.relative_to(BASE)}")
if not different:
    print("Both folders match.")
sys.exit(1 if different and check_only else 0)
