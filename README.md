# NEW MONDAY

**An electro box for the M-VAVE FM-1: New York, 1983.** A circuit-modelled 808, a snapping synth bass, a deep
sub, brass stabs, a big hit, a string pad, a sync lead and a laser zap, on four tracks, with a sequencer you play
into, drum rolls, one-key chords, a chorus, an echo in time and a reverb the drums can gate.

It is an homage to the records that came out of the city's clubs then, where a drum machine, a couple of
synthesizers and a mixing desk met hip-hop. It contains none of those records and no samples at all. The drums
and the synth voice are the work of others, used under the GPL: the 808 is [X0X](https://github.com/charlesvestal/fm1-x0x)'s
circuit model, and the synths are built from [OberVave](https://github.com/zvenson/obervave)'s oscillators,
filters and envelopes.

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
| **KIT** | the 808, sixteen sounds on the first sixteen keys: BASS DRUM, SNARE, RIM SHOT, CLAP, CLOSED and OPEN HAT, three TOMS, CYMBAL, COWBELL, MARACAS, three CONGAS, CLAVES. As on the machine, a tom and its conga share a voice, and so do the rim shot and the claves, the clap and the maracas. | | |
| **BASS** | the synth bass: a saw and a square an octave down into a 24 dB ladder filter that snaps shut. One note at a time; overlapping notes slide. | the filter | decay and release |
| **SUB** | a deep, round bass that follows the key: the boom under the kick | the filter | decay and release |
| **STAB** | two detuned saws, a filter that opens and closes fast: brass chords | the filter | decay and release |
| **HIT** | the big hit: saws stacked in fifths, two voices a note, a burst of noise | the filter | how short |
| **STRINGS** | a saw and a pulse whose width moves, slow to start | the filter | attack's tail and release |
| **SYNC** | a hard-synced oscillator swept by the envelope: the cutting lead | the filter | the sweep |
| **ZAP** | the laser: a resonant filter and a pitch that falls fast | the filter | how long it falls |

### The settings (GLO)

| | |
| --- | --- |
| **TEMPO** | TEMPO, SWING, STEPS (the pattern's length, 4 to 128), PULSE (3 or 4 steps a beat) |
| **KEY** | ROOT, SCALE, CHORUS (on everything but the drums), ECHO (a dotted eighth, if the tempo lets it fit) |
| **MACHINE** | SYNC (its OWN clock, sent over USB MIDI, or a MIDI clock coming in), CLICK, LAMPS |
| **CHORD** | for the selected track: CHORD (SINGLE, a FIFTH and octave, a TRIAD from the scale, FULL), VOICE (CLOSE or OPEN), STRUM. Not on BASS and SUB, which play one note. Six synth voices in all. |

### MIDI

Notes in over USB or the TRS jack: channels 1 to 4 play tracks 1 to 4, any other channel the selected track. The
keys send their notes over USB on the track's channel.

### The songs

SUBWAY, BREAKER and UPTOWN were written for NEW MONDAY; they are text in [tools/songs.py](tools/songs.py). To play a
record you love, program it yourself: REC, and play it in.

## Build it

Only Docker is needed:

```sh
./fm1 dev              # http://localhost:8000: the emulator, the installer, the rescue; rebuilds when you save
./fm1 build            # build/web (the site) and build/new-monday-VERSION.fwsc (the FM-1 package)
tests/run_tests.sh     # the tests, on the emulator (needs node)
```

`src/engine.c` plays the two borrowed engines in `src/dsp/`; `src/main.c` is the sequencer, the panel and the
screen; `src/songs.h` the songs (made by `python3 tools/songs.py`). The chip has a single-precision FPU: `float`
is fine in the sound code, `double` is not, and there is no libm (see `src/dsp/fastmath.h`).

## Thanks

- **The 808** is `drum808` from [X0X](https://github.com/charlesvestal/fm1-x0x) by Charles Vestal (GPL-3.0), a port of
  [8W8](https://github.com/athousanddetails/schwung-8W8) by athousanddetails and Gustavo Lima, with the rim shot of
  Yoshinosuke Horiuchi's sc808 (MIT); circuit models after the TR-808 service notes and Werner, Abel and Smith.
- **The synth voice** is built from [OberVave](https://github.com/zvenson/obervave) by zvenson (GPL-3.0): its
  oscillators, ladder and state-variable filters, saturators, envelope and tables, and the shape of its voice.
- **The platform** is [foma](https://github.com/konsumer/foma) (konsumer), which is
  [Dinghy](https://github.com/zvenson/dinghy) (zvenson) made smaller, on [Felucca](https://github.com/hugelton/Felucca)
  (Leo Kuroshita, Hügelton Instruments) as [SLOOP](https://github.com/isod89/sloop-fm1) (isod89) carries it.
- The sequencer and the screen come from [TROBAR](https://github.com/chuckblake/trobar).

"TR-808" is a trademark of Roland; NEW MONDAY is not connected with Roland, or with any band or record label.

By Chuck Blake, written with Claude (Anthropic). Not connected with any band, record label or instrument maker.

## License

GPL-3.0-only. Credits and third-party parts: [LICENSING.md](LICENSING.md). "M-VAVE" and "FM-1" belong to their
owners; NEW MONDAY is not made or endorsed by them.
