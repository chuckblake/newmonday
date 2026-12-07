/* SPDX-License-Identifier: GPL-3.0-only */
/* NEW MONDAY: a 1983 dance-floor kit for the M-VAVE FM-1. What main.c (the panel, the screen, the sequencer)
 * and engine.c (the sound) share. Integers only: the chip has no FPU. */
#ifndef NEWMONDAY_H
#define NEWMONDAY_H
#include "fm1.h"

#define TRACKS 4
#define STEPS_MAX 128
#define POLY 4 /* notes a step, a track */

enum { I_KIT,
       I_MONO,
       I_PICK,
       I_SYNC,
       I_POLY,
       I_STRINGS,
       I_CHOIR,
       I_BELL,
       I_COUNT };

#define KIT_SOUNDS 12
enum { FX_STUTTER = 1,
       FX_LOWPASS = 2,
       FX_HIPASS = 4,
       FX_CRUSH = 8,
       FX_CHOP = 16,
       FX_WASH = 32,
       FX_THROW = 64 };

/* a note in a step: note 0 = empty; len: bits 0..5 steps, bit 6 accent, bit 7 "just recorded ahead, don't play once" */
typedef struct {
  uint8_t note, len;
} cell_t;

typedef struct {
  uint8_t inst, tone, length, volume; /* 0..127 */
  int8_t octave;
  uint8_t chord;   /* a key plays: 0 itself, 1 a FIFTH (and octave), 2 a TRIAD from the scale, 3 a FULL chord (and the octave) */
  uint8_t voicing; /* 0 close, 1 open: the middle note an octave up */
  uint8_t strum;   /* 0..12: x 10 ms between a chord's notes, low to high */
} track_t;

typedef struct {
  uint8_t magic, version;
  uint8_t tempo;  /* BPM, a beat = 4 steps */
  uint8_t swing;  /* 0..3 ticks the off steps come late */
  uint8_t length; /* steps, 4..STEPS_MAX */
  uint8_t beat;   /* steps a pulse: 3 or 4 (the click, the bar lines) */
  uint8_t root;   /* 0..11, C = 0 */
  uint8_t mode;   /* 0 chromatic, 1.. the scales */
  uint8_t chorus; /* 0..127, on everything but the drums */
  uint8_t gate;   /* 1: the reverb is gated by the drums */
  uint8_t space, echo; /* reverb, echo 0..127 */
  uint8_t sync;        /* 0 its own clock, 1 follows MIDI clock */
  uint8_t click;       /* 0 off, 1 while recording, 2 always */
  uint8_t track;       /* the selected one */
  uint8_t arp;         /* 0 off, 1 up, 2 down, 3 up-down, 4 random; on the KIT: a roll */
  uint8_t mute;        /* bit t */
  uint8_t pad[3];
  track_t trk[TRACKS];
  cell_t pat[TRACKS][STEPS_MAX][POLY];
} song_t;

#define SONG_MAGIC 0x4Du
#define SONG_VERSION 1u

extern song_t song;

/* ---- engine.c: everything here runs in audio() */
void eng_init(void);
void eng_note_on(int track, int note, int vel); /* note: the sounding MIDI note (kit: 53 + the sound) */
void eng_note_off(int track, int note);
void eng_all_off(void);
void eng_click(int strong);
void eng_step_mark(void);                       /* a step starts now (the CHOP punch-in keeps time by it) */
void eng_render(int32_t *out, uint32_t frames); /* adds to out, L R L R */
extern volatile uint8_t eng_fx;                 /* FX_* held (written by loop) */
extern volatile uint32_t eng_step_len;          /* frames a step, for the echo and the stutter */

#endif
