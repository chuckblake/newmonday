#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""NEW MONDAY's three demo songs, written as text and turned into src/songs.h.

  python3 tools/songs.py        (rewrites src/songs.h)

A part is a line of "NOTE:STEPS": D4:2 is a D4 two steps long, -:3 a rest, D3+A3+D4:4 a chord (four notes at most),
a ! after a note accents it. On a KIT track the names are the kit's sounds (KCK, CLP, ...). The songs are original,
written for NEW MONDAY in the manner of early-1980s synth dance records."""

from pathlib import Path

INST = "KIT MONO PICK SYNC POLY STRINGS CHOIR BELL".split()
KIT = "KCK SNR RIM CLP HTC HTO TML TMM TMH CRS COW TMB".split()
NOTES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
MODES = "FREE MAJOR DORIAN PHRYGIAN LYDIAN MIXOLYDIAN MINOR".split()


def pitch(name):
  if name in KIT:
    return 53 + KIT.index(name)
  n = NOTES[name[0]]
  rest = name[1:]
  if rest[0] in "#b":
    n += 1 if rest[0] == "#" else -1
    rest = rest[1:]
  return 12 * (int(rest) + 1) + n


def part(text, length):
  out, step = [], 0
  for tok in text.split():
    names, steps = tok.split(":")
    steps = int(steps)
    if names != "-":
      names = names.split("+")
      assert len(names) <= 4, tok
      for nm in names:
        acc = nm.endswith("!")
        out.append((step, pitch(nm.rstrip("!")), min(steps, 63) | (64 if acc else 0)))
    step += steps
  assert step == length, f"part is {step} steps, the song {length}: {text[:40]}..."
  return out


SONGS = [
  dict(
    name="FLOOR",
    tempo=126, swing=0, length=64, beat=4, root="A", mode="MINOR", chorus=72, gate=1, space=58, echo=34,
    tracks=[
      ("KIT", 64, 64, 104, 0,
       "KCK!:2 HTC:2 KCK+CLP:2 HTC:2 KCK:2 HTC:2 KCK+CLP:2 HTO:2 " * 3
       + "KCK!:2 HTC:2 KCK+CLP:2 HTC:2 KCK:2 HTC:2 KCK+SNR:1 KCK:1 KCK+SNR:1 KCK+TMH:1"),
      ("MONO", 58, 44, 100, 0,
       "A2:1 A2:1 A3:1 A2:1 " * 4 + "F2:1 F2:1 F3:1 F2:1 " * 4 + "G2:1 G2:1 G3:1 G2:1 " * 4 + "E2:1 E2:1 E3:1 E2:1 " * 3 + "E2:1 E3:1 G3:1 B3:1"),
      ("SYNC", 64, 56, 70, 0,
       "-:2 E5:1 -:1 A5:1 -:3 E5:1 -:1 C5:1 -:1 E5:1 -:3 "
       "-:2 F5:1 -:1 A5:1 -:3 F5:1 -:1 C5:1 -:1 F5:1 -:3 "
       "-:2 G5:1 -:1 B5:1 -:3 G5:1 -:1 D5:1 -:1 G5:1 -:3 "
       "-:2 E5:1 -:1 G5:1 -:3 B5:2 A5:2 G5:2 E5:2"),
      ("CHOIR", 72, 70, 78, 0,
       "A3+C4+E4:14 -:2 F3+A3+C4:14 -:2 G3+B3+D4:14 -:2 E3+G3+B3:14 -:2"),
    ],
  ),
  dict(
    name="COLD",
    tempo=98, swing=0, length=64, beat=4, root="D", mode="MINOR", chorus=96, gate=1, space=88, echo=46,
    tracks=[
      ("KIT", 64, 64, 100, 0,
       "KCK!:4 SNR:2 HTC:2 HTC:2 KCK:2 SNR:2 HTC:2 " * 3 + "KCK!:4 SNR:2 HTC:2 TMH:1 TMH:1 TMM:1 TMM:1 SNR+TML:2 TML:2"),
      ("PICK", 84, 70, 92, 0,
       "D3:2 -:1 D3:1 F3:2 A3:2 D4:3 C4:1 A3:2 F3:2 "
       "A#2:2 -:1 A#2:1 D3:2 F3:2 A#3:3 A3:1 F3:2 D3:2 "
       "F3:2 -:1 F3:1 A3:2 C4:2 F4:3 E4:1 C4:2 A3:2 "
       "C3:2 -:1 C3:1 E3:2 G3:2 C4:2 E4:2 D4:2 C4:2"),
      ("STRINGS", 78, 80, 60, 0,
       "D4+F4+A4:15 -:1 D4+F4+A#4:15 -:1 C4+F4+A4:15 -:1 C4+E4+G4:15 -:1"),
      ("BELL", 70, 64, 60, 0,
       "-:6 A5:2 -:2 D6:2 -:4  -:6 A#5:2 -:2 F6:2 -:4  -:6 A5:2 -:2 C6:2 -:4  -:6 G5:2 -:2 E6:2 C6:2 -:2"),
    ],
  ),
  dict(
    name="PULSE",
    tempo=132, swing=0, length=64, beat=4, root="E", mode="MINOR", chorus=60, gate=0, space=42, echo=52,
    tracks=[
      ("KIT", 64, 64, 104, 0,
       "KCK!:2 HTO:2 KCK+CLP:2 HTO:1 COW:1 KCK:2 HTO:2 KCK+CLP:2 HTO:2 " * 3
       + "KCK!:2 HTO:2 KCK+CLP:2 HTO:1 COW:1 KCK:2 HTO:1 CLP:1 KCK+CLP:1 CLP:1 CLP:1 CRS:1"),
      ("MONO", 70, 36, 98, 0,
       "E2:1 E3:1 B2:1 E3:1 E2:1 E3:1 D3:1 E3:1 " * 4 + "C2:1 C3:1 G2:1 C3:1 C2:1 C3:1 B2:1 C3:1 " * 2 + "D2:1 D3:1 A2:1 D3:1 D2:1 D3:1 C3:1 D3:1 " * 2),
      ("POLY", 74, 50, 74, 0,
       "-:2 E4+G4+B4:1 -:3 E4+G4+B4:2 -:6 E4+G4+B4:1 -:1 " * 2 + "-:2 C4+E4+G4:1 -:3 C4+E4+G4:2 -:6 C4+E4+G4:1 -:1 -:2 D4+F#4+A4:1 -:3 D4+F#4+A4:2 -:4 D4+F#4+A4:4"),
      ("SYNC", 80, 70, 66, 0,
       "B4:4 E5:4 G5:6 F#5:2  E5:4 B4:4 D5:8  E5:4 G5:4 C6:6 B5:2  A5:4 F#5:4 D5:4 F#5:4"),
    ],
  ),
]


def main():
  o = ["/* SPDX-License-Identifier: GPL-3.0-only */", "/* Made by tools/songs.py: change the songs there. */", ""]
  for i, s in enumerate(SONGS):
    notes = []
    for t, (_, _, _, _, _, text) in enumerate(s["tracks"]):
      notes += [(t, *n) for n in part(text, s["length"])]
    o.append(f"static const dnote_t DEMO{i}_NOTES[] = {{")
    for k in range(0, len(notes), 8):
      o.append("  " + " ".join(f"{{{t}, {st}, {n}, {ln}}}," for t, st, n, ln in notes[k : k + 8]))
    o.append("};")
    s["count"] = len(notes)
  o.append("")
  o.append("static const demo_t DEMOS[] = {")
  for i, s in enumerate(SONGS):
    trk = ", ".join(f"{{{INST.index(n)}, {tone}, {ln}, {vol}, {octv}, 0, 0, 0}}" for n, tone, ln, vol, octv, _ in s["tracks"])
    o.append(
      f'  {{"{s["name"]}", {s["tempo"]}, {s["swing"]}, {s["length"]}, {s["beat"]}, {NOTES[s["root"]]}, '
      f'{MODES.index(s["mode"])}, {s["chorus"]}, {s["gate"]}, {s["space"]}, {s["echo"]}, {{{trk}}}, DEMO{i}_NOTES, {s["count"]}}},'
    )
  o.append("};")
  o.append(f"#define DEMO_COUNT {len(SONGS)}")
  Path(__file__).resolve().parents[1].joinpath("src/songs.h").write_text("\n".join(o) + "\n")
  print("src/songs.h:", ", ".join(f'{s["name"]} {s["count"]} notes' for s in SONGS))


main()
