#!/usr/bin/env python3
"""Haelt die Programme der beiden Display-Ordner gleich.

Geaendert wird immer im Ordner fuer 2,1". Danach:
  python code_abgleichen.py           kopiert die Aenderungen in den Ordner fuer 1,28"
  python code_abgleichen.py --pruefen meldet nur, ob die Ordner gleich sind

display_groesse.h bleibt unberuehrt: Dort steht, welches Display zum Ordner gehoert.
"""
import sys
from pathlib import Path

BASIS = Path(__file__).resolve().parent.parent
GROSS = BASIS / "Display_2-1_Zoll" / "DeskRadar_2-1"
KLEIN = BASIS / "Display_1-28_Zoll" / "DeskRadar_1-28"
DATEIEN = {
    "DeskRadar_2-1.ino": "DeskRadar_1-28.ino",
    "display.h": "display.h",
    "setup_page.h": "setup_page.h",
}

nur_pruefen = "--pruefen" in sys.argv[1:]
verschieden = [(GROSS / a, KLEIN / b) for a, b in DATEIEN.items()
               if not (KLEIN / b).exists() or (GROSS / a).read_bytes() != (KLEIN / b).read_bytes()]

for quelle, ziel in verschieden:
    if nur_pruefen:
        print(f"Verschieden: {ziel.relative_to(BASIS)}")
    else:
        ziel.write_bytes(quelle.read_bytes())
        print(f"Aktualisiert: {ziel.relative_to(BASIS)}")
if not verschieden:
    print("Beide Ordner sind gleich.")
sys.exit(1 if verschieden and nur_pruefen else 0)
