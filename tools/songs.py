#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""NEW MONDAY's three demo songs, written as text and turned into src/songs.h.

  python3 tools/songs.py        (rewrites src/songs.h)

A part is a line of "NOTE:STEPS": D4:2 is a D4 two steps long, -:3 a rest, D3+A3+D4:4 a chord (four notes at most),
a ! after a note accents it. On a KIT track the names are the kit's sounds (KCK, CLP, ...). The songs are original,
written for NEW MONDAY in the manner of early-1980s synth dance records."""

from pathlib import Path

INST = "KIT BASS SUB STAB HIT STRINGS SYNC ZAP".split()
KIT = "BD SD RS CP CH OH LT MT HT CY CB MA LC MC HC CL".split()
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
    name="SUBWAY",
    tempo=126, swing=0, length=64, beat=4, root="A", mode="MINOR", chorus=64, gate=1, space=46, echo=30,
    tracks=[
      ("KIT", 64, 64, 104, 0, "BD!:1 CH:1 CH:1 BD:1 SD+CP:1 CH:1 BD:1 CH:1 CH:1 CH:1 BD:1 CH:1 SD+CP:1 CH:1 OH:1 CB:1 " * 3 + "BD!:1 CH:1 CH:1 BD:1 SD+CP:1 CH:1 BD:1 CH:1 HT:1 HT:1 MT:1 MT:1 LT:1 LT:1 SD+CP:1 CP:1"),
      ("BASS", 62, 60, 104, 0,
       "A1:2 -:1 A1:1 -:2 C2:2 A1:1 -:1 E2:1 -:1 D2:2 C2:1 -:1 " * 2
       + "F1:2 -:1 F1:1 -:2 A1:2 F1:1 -:1 C2:1 -:1 A1:2 G1:1 -:1 "
       + "G1:2 -:1 G1:1 -:2 B1:2 G1:1 -:1 D2:1 -:1 E2:2 G2:1 E2:1"),
      ("STAB", 66, 58, 86, 0,
       "-:2 A3+C4+E4:1 -:5 A3+C4+E4:1 -:1 A3+C4+E4:2 -:4 " * 2
       + "-:2 F3+A3+C4:1 -:5 F3+A3+C4:1 -:1 F3+A3+C4:2 -:4 -:2 G3+B3+D4:1 -:5 G3+B3+D4:1 -:1 G3+B3+D4:2 -:4"),
      ("SYNC", 64, 64, 70, 0,
       "-:16  E5:1 -:1 E5:1 G5:1 A5:2 -:2 G5:1 -:1 E5:2 -:4  -:16  D5:1 -:1 D5:1 E5:1 G5:2 -:2 B5:2 A5:2 G5:2 E5:2"),
    ],
  ),
  dict(
    name="BREAKER",
    tempo=116, swing=1, length=64, beat=4, root="E", mode="MINOR", chorus=80, gate=1, space=60, echo=44,
    tracks=[
      ("KIT", 64, 64, 104, 0,
       "BD!:2 CB:1 CH:1 CP:2 CB:1 BD:1 -:1 BD:1 CB:1 CH:1 CP:2 LC:1 HC:1 " * 3
       + "BD!:2 CB:1 CH:1 CP:2 CB:1 BD:1 -:1 BD:1 CL:1 CL:1 CP:1 HC:1 MC:1 LC:1"),
      ("SUB", 64, 64, 110, 0,
       "E2:6 -:2 E2:2 G2:4 -:2  E2:6 -:2 E2:2 D2:4 -:2  C2:6 -:2 C2:2 E2:4 -:2  D2:6 -:2 D2:2 B1:4 -:2"),
      ("STRINGS", 60, 70, 76, 0, "E4+G4+B4:15 -:1 E4+G4+B4:15 -:1 C4+E4+G4:15 -:1 D4+F#4+A4:15 -:1"),
      ("ZAP", 70, 60, 64, 0, "-:12 E5:1 -:3  -:16  -:12 E5:1 -:1 E5:1 -:1  -:14 B5:1 -:1"),
    ],
  ),
  dict(
    name="UPTOWN",
    tempo=130, swing=0, length=64, beat=4, root="D", mode="MINOR", chorus=60, gate=0, space=40, echo=36,
    tracks=[
      ("KIT", 64, 64, 104, 0,
       "BD!:2 CH:1 CH:1 SD:2 CH:1 BD:1 CH:1 BD:1 CH:1 CH:1 SD:2 OH:2 " * 3
       + "BD!:2 CH:1 CH:1 SD:2 CH:1 BD:1 CH:1 BD:1 SD:1 SD:1 SD:1 CP:1 CP:1 CY:1"),
      ("BASS", 70, 50, 104, 0,
       "D2:1 D3:1 D2:1 -:1 D2:1 D3:1 -:1 F2:1 -:1 D2:1 D3:1 -:1 C3:1 D3:1 -:2 " * 2
       + "A#1:1 A#2:1 A#1:1 -:1 A#1:1 A#2:1 -:1 D2:1 -:1 A#1:1 A#2:1 -:1 A2:1 A#2:1 -:2 "
       + "C2:1 C3:1 C2:1 -:1 C2:1 C3:1 -:1 E2:1 -:1 C2:1 C3:1 -:1 E3:1 G3:1 A3:2"),
      ("STAB", 70, 54, 84, 0,
       "-:4 D4+F4+A4:2 -:4 D4+F4+A4:1 -:1 D4+F4+A4:2 -:2 " * 2
       + "-:4 D4+F4+A#4:2 -:4 D4+F4+A#4:1 -:1 D4+F4+A#4:2 -:2 -:4 C4+E4+G4:2 -:4 C4+E4+G4:1 -:1 C4+E4+G4:2 -:2"),
      ("HIT", 64, 64, 80, 0, "D3:2 -:30 A#2:2 -:14 C3:2 -:10 C3:1 -:1 C3:2"),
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
