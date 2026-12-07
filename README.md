# NEW MONDAY

**A 1983 dance-floor kit for the M-VAVE FM-1.** A drum machine, a snapping bass synth, a picked bass guitar, a
synced lead, a poly synth, a string machine, a choir and a bell, on four tracks, with a sequencer you play into,
drum rolls, one-key chords, a chorus, an echo in time and a reverb the drums can gate. Every sound is made in code:
there are no samples in it.

It is an homage to the sound of early-1980s synth dance records, the ones made with a new drum machine, a mono
synth for the bass, a poly for the blips, a choir from a machine and a bass guitar played like a lead. It contains
none of those records: no samples of them, none of their instruments' factory sounds, none of their songs.

Try it in the browser, and install it on the FM-1 from Chrome or Edge: <https://chuckblake.com/newmonday/>

> **Status: 0.1, a beta.** It is built and tested in the emulator (`tests/`). **It has not run on an FM-1 yet**: how
> it sounds through the FM-1's own output, and how much of the chip's time it takes, are still to be found out
> there. Installing firmware is at your own risk; hold **OCT-** while switching on for the USB rescue.

## Play it

Switch on, press **PLAY**: the first of three songs. Play along on the keys.

| | |
| --- | --- |
| **Keys** | play the selected track's instrument. With a scale set, a key outside it plays its lower neighbour. |
| **SELECT**, **SEL** | the track, 1 to 4 |
| **PRESETS** | the track's instrument |
| **KNOB 1..4** | what the bottom of the screen says. At home: TONE, LENGTH, VOLUME, and SPACE (the reverb) |
| **OCT-**, **OCT+** | the track's octave |
| **ALGORITHM** | the scale: free, major, Dorian, Phrygian, Lydian, Mixolydian, minor |
| **PLAY** | starts and stops the sequencer |
| **REC** | armed, what you play is written into the track's pattern, on the step (with a click) |
| **ARP** | the arpeggiator over held keys: off, up, down, up-down, at random. **On the KIT it is a roll:** a held drum hits on every step. |
| **LFO** | gates the reverb with the drums: big while a drum sounds, cut dead a moment after |
| **ENV** | mutes the track |
| **FX** held | the first seven white keys are punch-in effects: STUTTER, LOWPASS, HIPASS, CRUSH, CHOP, WASH, THROW |
| **EDIT + REC** | erases the track's pattern. **EDIT + PLAY**: all four. |
| **SEQ** | all four patterns at once |
| **GLO** | four pages of settings: TEMPO, KEY, MACHINE, CHORD |
| **HOME** | back home. Pressed there: the DISK, with your saved song, the three songs, and a blank one. PLAY opens what is selected. |
| **SAVE** | writes the song to the FM-1's flash. It stops the sequencer first. |

### The instruments

| | | TONE | LENGTH |
| --- | --- | --- | --- |
| **KIT** | twelve drums on the first twelve keys (the rest repeat): KICK, SNARE, RIM, CLAP, HAT, OPEN HAT, three TOMS, CRASH, COWBELL, TAMBOURINE. The closed hat cuts the open one. | | |
| **MONO** | the bass synth: two saws and a square below, into a four-pole ladder filter. One note at a time; overlapping notes slide. | the filter | how fast it snaps shut |
| **PICK** | a bass guitar as a string model, picked near the bridge. Play it high, with the chorus up. | dull to bright | how long it rings |
| **SYNC** | a hard-synced oscillator swept by an envelope: the bright blip | where the sweep sits | how long the sweep |
| **POLY** | two saws and a pulse through a filter that opens with the note: brass, stabs, pads | the filter | the release |
| **STRINGS** | three saws drifting apart, slow to start | the filter | the release |
| **CHOIR** | a machine's choir: two voices a note through three vowel formants | the vowel, OO to EE | the release |
| **BELL** | FM, short and glassy | how hard it is struck | how long it rings |

### The settings (GLO)

| | |
| --- | --- |
| **TEMPO** | TEMPO, SWING, STEPS (the pattern's length, 4 to 128), PULSE (3 or 4 steps a beat) |
| **KEY** | ROOT, SCALE, CHORUS (on everything but the drums), ECHO (a dotted eighth, if the tempo lets it fit) |
| **MACHINE** | SYNC (its OWN clock, sent over USB MIDI, or a MIDI clock coming in), CLICK, LAMPS |
| **CHORD** | for the selected track: CHORD (SINGLE, a FIFTH and octave, a TRIAD from the scale, FULL), VOICE (CLOSE or OPEN), STRUM. Not on MONO, which plays one note. |

### MIDI

Notes in over USB or the TRS jack: channels 1 to 4 play tracks 1 to 4, any other channel the selected track. The
keys send their notes over USB on the track's channel.

### The songs

FLOOR, COLD and PULSE were written for NEW MONDAY; they are text in [tools/songs.py](tools/songs.py). To play a
record you love, program it yourself: REC, and play it in.

## Build it

Only Docker is needed:

```sh
./fm1 dev              # http://localhost:8000: the emulator, the installer, the rescue; rebuilds when you save
./fm1 build            # build/web (the site) and build/new-monday-VERSION.fwsc (the FM-1 package)
tests/run_tests.sh     # the tests, on the emulator (needs node)
```

`src/engine.c` is the sound, `src/main.c` the sequencer, the panel and the screen, `src/songs.h` the songs (made
by `python3 tools/songs.py`). The chip has no FPU: integers only, no 64-bit division.

## Thanks

NEW MONDAY is [TROBAR](https://github.com/chuckblake/trobar)'s sequencer and platform with a different band. It
stands on [foma](https://github.com/konsumer/foma) (konsumer), which is [Dinghy](https://github.com/zvenson/dinghy)
(zvenson) made smaller, on the platform of [Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, Hügelton
Instruments) as [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it. Methods: Karplus and Strong's
plucked string, a Moog-style four-pole ladder, hard sync, the differentiated-parabola saw (Välimäki), Chamberlin's
state-variable filter, Perry Cook's PhISEM, a Schroeder reverb with Freeverb's delay lengths (public domain).

By Chuck Blake, written with Claude (Anthropic). Not connected with any band, record label or instrument maker.

## License

GPL-3.0-only. Credits and third-party parts: [LICENSING.md](LICENSING.md). "M-VAVE" and "FM-1" belong to their
owners; NEW MONDAY is not made or endorsed by them.
