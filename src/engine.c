/* SPDX-License-Identifier: GPL-3.0-only */
/* NEW MONDAY's sound. Two engines by other hands do the hard part, and this file plays them:
 *
 *   KIT    the TR-808 as circuit models: X0X's drum808 (Charles Vestal), a port of 8W8 (athousanddetails and
 *          Gustavo Lima), after the service notes and Werner, Abel and Smith's papers. src/dsp/drum808.c,
 *          unchanged. It is floating point: the FM-1's chip has a single-precision FPU.
 *   the synths: six voices of two oscillators (saw, pulse, hard sync), a 24 dB ladder or a 12 dB state-variable
 *          filter, two envelopes with analog curves and a slow drift, built from OberVave's parts (zvenson):
 *          src/dsp/obv_dsp.h and its tables, unchanged; the voice below follows OberVave's voice_block and
 *          voice_render, cut down to what seven fixed sounds need.
 *
 * After them: punch-in effects, a chorus (not on the drums), an echo in time, a reverb the drums can gate.
 * Everything here runs in audio(). */
#include "newmonday.h"
#include "dsp/obv_dsp.h"
#include "dsp/drum808.h"

#define NV 6
#define FULL (1 << 30)
#define CHUNK 128u

volatile uint8_t eng_fx;
volatile uint32_t eng_step_len = 6615;

static uint32_t rng = 0x2545F491u;
static inline int32_t noise(void) { return (int32_t)(xorshift(&rng) & 0xFFFFu) - 32768; }

/* e towards t; r: the time constant is 2^(r/2) frames (20: 23 ms, 24: 93 ms, 28: 0.37 s) */
static inline int32_t slew(int32_t e, int32_t t, int r) {
  int32_t d = t - e;
  int k = r >> 1;
  return e + ((r & 1) ? (d >> k) - (d >> (k + 2)) : (d >> k));
}

static inline int32_t fsin(uint32_t phase) { /* a full cycle over 2^32 -> +-32767 (a refined parabola) */
  int32_t x = (int32_t)phase >> 16, ax = x < 0 ? -x : x, y, ay;
  y = (x * (32768 - ax)) >> 13;
  ay = y < 0 ? -y : y;
  y += ((((y * ay) >> 15) - y) * 7373) >> 15;
  return y > 32767 ? 32767 : y < -32767 ? -32767
                                        : y;
}

static inline int32_t sat16(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767
                                                                               : v; }

static inline uint32_t hz_inc(uint32_t hz) { return hz * 97391u; } /* 2^32 / 44100 */

/* ---- the sounds: what a 1983 poly's panel would be set to. Times are 0..127 on OberVave's scale
 * (0: 0.5 ms, 32: 6 ms, 64: 73 ms, 96: 0.9 s, 127: 10 s); cut is in semitones (60: 262 Hz, 84: 1 kHz, 108: 4 kHz) */
typedef struct {
  uint8_t w1, w2;         /* OSC_SAW, OSC_PLS, or both */
  uint8_t l1, l2, nz;     /* levels 0..127: oscillator 1, 2, noise */
  int8_t semi2, fine2;    /* oscillator 2 against 1: semitones, and 1/128ths of one */
  uint8_t sync;           /* 2 is reset by 1 */
  int8_t env_o2, env_p;   /* the filter envelope to oscillator 2's pitch, and to both (semitones at full) */
  uint8_t pw, pwm;        /* pulse width 0..127 (64 square); the LFO on it */
  uint8_t lad;            /* 1: the 24 dB ladder; 0: 12 dB */
  uint8_t cut, reso;      /* cutoff (semitones), resonance 0..127 */
  int8_t fenv;            /* the filter envelope's reach, semitones */
  uint8_t keytrk;         /* 0..127: how far the cutoff follows the key */
  uint8_t fa, fd, fs, fr; /* filter envelope */
  uint8_t aa, ad, as, ar; /* amp envelope */
  uint8_t lfo, vib;       /* LFO rate (LFO_INC's scale), vibrato depth */
  uint8_t drive;          /* into the filter, 0..127 */
  uint8_t mono, glide;    /* one voice that slides between overlapping notes */
  uint8_t dual;           /* a second voice a note, this many 1/256ths of a semitone apart */
  uint8_t vol;
} patch_t;

static const patch_t PATCH[I_COUNT] = {
  [I_BASS] = {OSC_SAW, OSC_PLS, 110, 90, 0, -12, 3, 0, 0, 0, 64, 0, 1, 46, 30, 34, 40, 0, 60, 16, 52, 2, 66, 104, 48, 0, 0, 50, 1, 40, 0, 118},
  [I_SUB] = {OSC_SAW, OSC_PLS, 118, 0, 0, 0, 0, 0, 0, 0, 64, 0, 1, 70, 8, 10, 120, 0, 54, 0, 56, 3, 98, 70, 74, 0, 0, 56, 1, 30, 0, 127},
  [I_STAB] = {OSC_SAW, OSC_SAW, 100, 100, 0, 0, 9, 0, 0, 0, 64, 0, 0, 62, 34, 36, 40, 10, 76, 28, 70, 5, 84, 92, 72, 60, 0, 30, 0, 0, 0, 104},
  [I_HIT] = {OSC_SAW, OSC_SAW | OSC_PLS, 105, 95, 44, 7, 6, 0, 0, 1, 50, 0, 0, 82, 20, 20, 30, 0, 70, 0, 64, 0, 80, 0, 66, 0, 0, 46, 0, 0, 12, 84},
  [I_STRINGS] = {OSC_SAW, OSC_PLS, 96, 92, 0, 0, 7, 0, 0, 0, 52, 70, 0, 74, 8, 8, 30, 70, 90, 100, 90, 84, 92, 112, 94, 66, 6, 0, 0, 0, 0, 100},
  [I_SYNC] = {OSC_SAW, OSC_SAW, 0, 118, 0, 12, 0, 1, 34, 0, 64, 0, 0, 100, 10, 0, 40, 0, 84, 16, 76, 2, 88, 84, 60, 76, 3, 20, 0, 0, 0, 122},
  [I_ZAP] = {OSC_SAW, OSC_PLS, 110, 60, 0, 0, 4, 0, 0, 40, 64, 0, 1, 88, 92, 14, 30, 0, 58, 0, 50, 0, 66, 0, 50, 0, 0, 30, 0, 0, 0, 124},
};

/* ---- envelopes: OberVave's env_tick, analog RC curves per control block, level Q24 */
#define ENV_ONE (1 << 24)
#define LEVEL_FLOOR 2048
enum { E_IDLE,
       E_ATT,
       E_DEC,
       E_SUS,
       E_REL };
typedef struct {
  uint32_t stage;
  int32_t level;
} env_t;

static inline void env_tick(env_t *e, uint32_t a, uint32_t d, int32_t sus, uint32_t r, int32_t gate) {
  int32_t k, target;
  if (gate && e->stage >= E_REL) {
    e->stage = E_ATT;
  }
  if (!gate && e->stage && e->stage < E_REL) {
    e->stage = E_REL;
  }
  switch (e->stage) {
    case E_ATT:
      k = (int32_t)ENV_K_ATT[a];
      target = ENV_ONE + (ENV_ONE * 3 >> 3); /* aims at 1.3, stops at 1.0 */
      e->level += (int32_t)(((int64_t)(target - e->level) * k) >> 24);
      if (e->level >= ENV_ONE) {
        e->level = ENV_ONE;
        e->stage = E_DEC;
      }
      break;
    case E_DEC:
      k = (int32_t)ENV_K_DEC[d];
      e->level += (int32_t)(((int64_t)(sus - e->level) * k) >> 24) - 16;
      if (e->level <= sus + 64) {
        e->level = sus;
        e->stage = E_SUS;
      }
      break;
    case E_SUS:
      e->level = sus;
      break;
    case E_REL:
      k = (int32_t)ENV_K_DEC[r];
      e->level += (int32_t)(((int64_t)(0 - e->level) * k) >> 24) - 32;
      if (e->level < LEVEL_FLOOR) {
        e->level = 0;
        e->stage = E_IDLE;
      }
      break;
    default:
      e->level = 0;
  }
}

/* ---- voices */
typedef struct {
  osc_t o1, o2;
  uint32_t noise, age, lfo_ph, blocks;
  env_t fe, ae;
  svf_state_t f1;
  svf_coef_t c1;
  lad_state_t lad;
  lad_coef_t lc;
  uint32_t inc1, inc2, pw1, pw2;
  int32_t amp0, amp1;         /* Q15 at the control block's start and end */
  int32_t pitch16, target16;  /* Q16 semitones: the glide */
  int32_t det8, drift;        /* the second voice's offset; the slow random walk */
  uint8_t on, gate, fresh, note, vel, track, inst;
} voice_t;

static voice_t vc[NV];
static uint32_t age_ctr, ctl_pos; /* ctl_pos: where in the 16-frame control block the next frame falls */
static const int16_t CARD_TUNE8[NV] = {-5, 4, 2, -4, 5, -2}; /* each voice card a few cents out, as they were */
static const int16_t CARD_CUT8[NV] = {-200, 170, 80, -250, 40, 220};

static int clamp7(int v) { return v < 0 ? 0 : v > 127 ? 127 : v; }

static void voice_block(voice_t *v, int card) {
  const patch_t *P = &PATCH[v->inst];
  const track_t *T = &song.trk[v->track];
  int len = ((int)T->length - 64) / 2;
  int32_t fenv, lfo, p8, p2, cut, a, d;
  if (v->pitch16 != v->target16) { /* glide */
    int32_t diff = v->target16 - v->pitch16;
    v->pitch16 += (int32_t)(((int64_t)diff * GLIDE_K[P->glide]) >> 16);
    if (!P->glide || (diff > -64 && diff < 64)) {
      v->pitch16 = v->target16;
    }
  }
  env_tick(&v->fe, P->fa, (uint32_t)clamp7(P->fd + len), P->fs * (ENV_ONE / 127), (uint32_t)clamp7(P->fr + len), v->gate);
  env_tick(&v->ae, P->aa, (uint32_t)clamp7(P->ad + len), P->as * (ENV_ONE / 127), (uint32_t)clamp7(P->ar + len), v->gate);
  fenv = v->fe.level >> 9; /* Q15 */
  v->lfo_ph += LFO_INC[P->lfo];
  lfo = (int32_t)((v->lfo_ph + 0x40000000u) >> 15);
  lfo = lfo < 65536 ? lfo - 32768 : 98303 - lfo; /* a triangle */
  if (v->blocks < 700u) { /* the vibrato comes in after a quarter of a second */
    lfo = v->blocks < 350u ? 0 : (lfo * (int32_t)(v->blocks - 350u)) / 350;
    v->blocks++;
  }
  v->drift += (int32_t)(xorshift(&v->noise) & 31u) - 16; /* a slow random walk on the pitch */
  v->drift -= v->drift >> 11;
  p8 = (v->pitch16 >> 8) + v->det8 + CARD_TUNE8[card] + (v->drift >> 4) + ((lfo * P->vib) >> 13) + ((fenv * P->env_p * 256) >> 15);
  p2 = p8 + P->semi2 * 256 + P->fine2 * 2 + ((fenv * P->env_o2 * 256) >> 15);
  v->inc1 = pitch_inc(p8);
  v->inc2 = pitch_inc(p2);
  d = (lfo * P->pwm) >> 7;
  v->pw1 = v->pw2 = (uint32_t)(((int32_t)P->pw << 25) + (1 << 24) + d * 20000);
  cut = ((int32_t)P->cut << 8) + ((int)T->tone - 64) * 96 + ((fenv * P->fenv * 256) >> 15) + ((((int32_t)v->note - 60) * P->keytrk * 256) >> 7) + (((int32_t)v->vel - 100) * 12) + CARD_CUT8[card] + (v->drift >> 1);
  if (P->lad) {
    lad_coef(&v->lc, cut, (P->reso * 4200) >> 7);
  } else {
    svf_coef(&v->c1, cut, 8192 - (P->reso * 8400) / 127);
  }
  v->amp0 = v->amp1;
  a = (int32_t)(((int64_t)(v->ae.level >> 9) * (16000 + v->vel * 132)) >> 15); /* velocity: half to full */
  v->amp1 = (a * (((int32_t)P->vol * P->vol) >> 2) >> 12) * ((int32_t)T->volume + 1) >> 7;
  if (v->ae.stage == E_IDLE && !v->gate) {
    v->on = 0;
  }
}

/* frames [pos, pos + n) of the control block: oscillators -> mix -> drive -> filter -> amp (OberVave's voice_render) */
static void voice_render(voice_t *v, int32_t *out, uint32_t pos, uint32_t n) {
  const patch_t *P = &PATCH[v->inst];
  uint32_t inc1 = v->inc1, inc2 = v->inc2, d1 = inc1 >> 15, d2 = inc2 >> 15, ww1 = P->w1, ww2 = P->w2;
  int32_t amp0 = v->amp0, da = v->amp1 - v->amp0;
  int32_t l1 = (P->l1 * P->l1) >> 7, l2 = (P->l2 * P->l2) >> 7, ln = (P->nz * P->nz) >> 7;
  int32_t drv = 4096 + (P->drive * P->drive * 15 * 4096 / 16129);
  int32_t hw1 = (ww1 & OSC_SAW ? -65536 : 0) + (ww1 & OSC_PLS ? -65536 : 0);
  int32_t hw2 = (ww2 & OSC_SAW ? -65536 : 0) + (ww2 & OSC_PLS ? -65536 : 0);
  for (uint32_t i = 0; i < n; i++) {
    int32_t s1, s2, mix, lp, bp, hp, y, rt = -1;
    s1 = osc_step(&v->o1, inc1, d1, v->pw1, ww1, hw1, -1);
    if (P->sync && v->o1.ph < inc1 && d1) {
      rt = (int32_t)(v->o1.ph / d1);
    }
    s2 = osc_step(&v->o2, inc2, d2, v->pw2, ww2, hw2, rt);
    mix = s1 * l1 + s2 * l2;
    if (ln) {
      mix += ((int32_t)(xorshift(&v->noise) >> 16) - 32768) * ln;
    }
    mix >>= 7;
    mix = sat_in(((mix >> 3) * drv) >> 9);
    if (P->lad) {
      y = lad_step(&v->lc, &v->lad, mix);
    } else {
      svf_step(&v->c1, &v->f1, mix, &lp, &bp, &hp);
      y = lp;
    }
    y = sat_knee(y);
    y = (y * (amp0 + ((da * (int32_t)(pos + i)) >> 4))) >> 16;
    out[i] += y;
  }
}

static voice_t *alloc(void) { /* a silent card, else the longest released, else the oldest */
  voice_t *best = &vc[0];
  uint32_t bs = 0;
  for (int i = 0; i < NV; i++) {
    voice_t *v = &vc[i];
    uint32_t sc = !v->on ? 0xFFFFFFFFu : ((age_ctr - v->age) >> 2) + (v->gate ? 0u : 0x80000000u);
    if (sc > bs) {
      bs = sc, best = v;
    }
  }
  return best;
}

static void voice_start(voice_t *v, int tr, int inst, int note, int vel, int det8) {
  int was = v->on && v->inst == inst && v->track == tr;
  if (!was) { /* another sound's card: its filter and oscillators start from rest */
    uint8_t *p = (uint8_t *)v;
    for (uint32_t i = 0; i < sizeof *v; i++) {
      p[i] = 0;
    }
    v->noise = 0x9E3779B9u + (uint32_t)(v - vc) * 7919u;
    v->o2.ph = v->noise; /* the two oscillators never start together */
    v->pitch16 = note << 16;
  }
  if (!(was && PATCH[inst].mono && v->gate)) { /* (a mono sound slides from a note still held; otherwise it jumps) */
    v->pitch16 = note << 16;
    v->fe.stage = v->ae.stage = E_ATT;
    v->blocks = 0;
  }
  v->target16 = note << 16;
  v->on = v->gate = v->fresh = 1;
  v->inst = (uint8_t)inst, v->track = (uint8_t)tr, v->note = (uint8_t)note, v->vel = (uint8_t)vel;
  v->det8 = det8;
  v->age = ++age_ctr;
}

/* ---- the kit: sixteen 808 sounds on eleven tracks, as the machine has them (three toms that switch to congas,
 * the rim shot to claves, the clap to maracas). A key picks the track and sets its switch */
static drum808_t d8;
static uint8_t d8_ready;
static int32_t d8_gain = 52000;
static const struct {
  uint8_t track, sw, swpar;
} KITMAP[KIT_SOUNDS] = {
  {D8_BD, 0, 255}, {D8_SD, 0, 255}, {D8_RS, 0, 3}, {D8_CP, 0, 4}, {D8_CH, 0, 255}, {D8_OH, 0, 255}, {D8_LT, 0, 3}, {D8_MT, 0, 3},
  {D8_HT, 0, 3}, {D8_CY, 0, 255}, {D8_CB, 0, 255}, {D8_CP, 1, 4}, {D8_LT, 1, 3}, {D8_MT, 1, 3}, {D8_HT, 1, 3}, {D8_RS, 1, 3},
};

void eng_note_on(int tr, int note, int vel) {
  const track_t *T = &song.trk[tr & 3];
  int inst = T->inst < I_COUNT ? T->inst : 0;
  const patch_t *P = &PATCH[inst];
  voice_t *v = 0;
  tr &= 3;
  if (inst == I_KIT) {
    int idx = ((note - KEY_FIRST_NOTE) % KIT_SOUNDS + KIT_SOUNDS) % KIT_SOUNDS;
    if (!d8_ready) {
      drum808_init(&d8);
      d8_ready = 1;
    }
    if (KITMAP[idx].swpar != 255) {
      drum808_set(&d8, KITMAP[idx].track, KITMAP[idx].swpar, KITMAP[idx].sw);
    }
    drum808_trigger(&d8, KITMAP[idx].track, vel > 110 ? 1.0f : D8_VEL_NORMAL + (float)(vel - 92) * 0.004f);
    d8_gain = 520 * (T->volume + 1);
    return;
  }
  note = note < 12 ? 12 : note > 120 ? 120
                                     : note;
  if (P->mono) {
    for (int i = 0; i < NV; i++) {
      if (vc[i].on && vc[i].track == tr && vc[i].inst == inst) {
        v = &vc[i];
      }
    }
  } else {
    for (int i = 0; i < NV; i++) { /* the same key again plays its own card (and its second, if it has one) */
      if (vc[i].on && vc[i].track == tr && vc[i].inst == inst && vc[i].note == note) {
        voice_start(&vc[i], tr, inst, note, vel, vc[i].det8);
        v = &vc[i];
      }
    }
    if (v) {
      return;
    }
  }
  if (!v) {
    v = alloc();
  }
  voice_start(v, tr, inst, note, vel, P->dual ? -(int)P->dual : 0);
  if (P->dual) {
    v = alloc();
    voice_start(v, tr, inst, note, vel, P->dual);
  }
}

void eng_note_off(int tr, int note) {
  note = note < 12 ? 12 : note > 120 ? 120
                                     : note;
  for (int i = 0; i < NV; i++) {
    voice_t *v = &vc[i];
    if (v->on && v->gate && v->track == (tr & 3) && v->note == note) {
      v->gate = 0;
    }
  }
}

void eng_all_off(void) {
  for (int i = 0; i < NV; i++) {
    vc[i].gate = 0;
  }
}

/* ---- the click */
static struct {
  uint32_t ph, inc;
  int32_t env;
} ck;

void eng_click(int strong) {
  ck.inc = hz_inc(strong ? 1760u : 1175u);
  ck.env = FULL >> 2;
  ck.ph = 0;
}

/* ---- the effects */
#define ECHO_N 32768u
#define LOOP_N 8192u
#define CHO_N 2048u
static const uint16_t CL[4] = {1116, 1188, 1277, 1356};
static const uint16_t AL[4] = {556, 441, 579, 464};
static int16_t echo_buf[ECHO_N] POOL, loop_buf[LOOP_N] POOL, cho_buf[CHO_N] POOL, comb[4][1400] POOL, apb[4][600] POOL;
static struct {
  uint32_t ew, lw, cw, lstart, llen, lpos, gc, rc, quiet, la, lb, hold;
  int32_t lp1, lp2, hp, rh, elp, cf[4], gate;
  uint16_t ci[4], ai[4];
  uint8_t st_on;
} fx;

void eng_step_mark(void) { fx.gc = 0; }

static inline int32_t allpass(int j, int32_t in) {
  int16_t *b = apb[j];
  int32_t bo = b[fx.ai[j]], o = bo - in;
  b[fx.ai[j]] = (int16_t)sat16(in + (bo >> 1));
  if (++fx.ai[j] >= AL[j]) {
    fx.ai[j] = 0;
  }
  return o;
}

static inline int32_t soft(int32_t v) { /* the loud bends before it breaks: 2:1 above two thirds, 8:1 near the top */
  int32_t a = v < 0 ? -v : v;
  if (a > 20000) {
    a = 20000 + ((a - 20000) >> 1);
  }
  if (a > 29000) {
    a = 29000 + ((a - 29000) >> 3);
  }
  a = a > 32700 ? 32700 : a;
  return v < 0 ? -a : a;
}

static inline int32_t cho_tap(uint32_t d) { /* the chorus line, d frames (Q8) back */
  uint32_t i0 = (fx.cw - (d >> 8)) % CHO_N, i1 = (i0 + CHO_N - 1u) % CHO_N;
  int32_t y0 = cho_buf[i0], y1 = cho_buf[i1];
  return y0 + (((y1 - y0) * (int32_t)(d & 255u)) >> 8);
}

/* syn: everything but the drums; drm: the drums */
static void effects(const int32_t *syn, const int32_t *drm, int32_t *out, uint32_t n) {
  uint32_t on = eng_fx, sl = eng_step_len, ed;
  int32_t send = (on & FX_THROW) ? 127 : song.echo, efb = (on & FX_THROW) ? 24000 : 15000;
  int32_t rs = (on & FX_WASH) ? 127 : song.space, rfb = (on & FX_WASH) ? 31000 : song.gate ? 29500 : 27600;
  int32_t cho = song.chorus;
  int reverb;
  sl = sl < 600u ? 600u : sl;
  ed = 3u * sl < ECHO_N ? 3u * sl : 2u * sl < ECHO_N ? 2u * sl /* a dotted eighth, if the tempo lets it fit */
                                                     : ECHO_N - 1u;
  fx.quiet = rs ? 0 : fx.quiet + n;
  reverb = fx.quiet < 300000u; /* its tail is gone a few seconds after SPACE reaches 0: skip the work */
  for (uint32_t i = 0; i < n; i++) {
    int32_t s = (syn[i] * 5) >> 4, dr = (drm[i] * 5) >> 4, x, d, l = 0, r = 0, cl = 0, cr = 0, ad;
    s = s > 65000 ? 65000 : s < -65000 ? -65000
                                       : s;
    dr = dr > 65000 ? 65000 : dr < -65000 ? -65000
                                          : dr;
    if (cho) { /* two taps that slide against each other, one a side */
      cho_buf[fx.cw % CHO_N] = (int16_t)sat16(s);
      fx.la += 58000u, fx.lb += 81000u;
      cl = (cho_tap((uint32_t)(140000 + (fsin(fx.la) >> 1))) * cho) >> 7;
      cr = (cho_tap((uint32_t)(165000 + (fsin(fx.lb) >> 1))) * cho) >> 7;
      fx.cw++;
    }
    x = s + dr;
    if (on & FX_STUTTER) { /* the last step, again and again */
      if (!fx.st_on) {
        fx.st_on = 1;
        fx.llen = sl < LOOP_N - 1u ? sl : LOOP_N - 1u;
        fx.lstart = fx.lw - fx.llen;
        fx.lpos = 0;
      }
      x = loop_buf[(fx.lstart + fx.lpos) % LOOP_N];
      if (++fx.lpos >= fx.llen) {
        fx.lpos = 0;
      }
      cl = cr = 0;
    } else {
      fx.st_on = 0;
      loop_buf[fx.lw++ % LOOP_N] = (int16_t)sat16(x);
    }
    if (on & FX_LOWPASS) {
      fx.lp1 += (x - fx.lp1) >> 4;
      fx.lp2 += (fx.lp1 - fx.lp2) >> 4;
      x = fx.lp2 + (fx.lp2 >> 1);
      cl >>= 3, cr >>= 3;
    }
    if (on & FX_HIPASS) {
      fx.hp += (x - fx.hp) >> 3;
      x -= fx.hp;
    }
    if (on & FX_CRUSH) { /* coarse and few */
      if (++fx.rc >= 7u) {
        fx.rc = 0;
        fx.rh = x & ~0x7FF;
      }
      x = fx.rh;
    }
    if ((on & FX_CHOP) && fx.gc > sl / 2u) { /* half of every step cut out */
      x >>= 5, cl >>= 5, cr >>= 5;
    }
    fx.gc++;
    d = echo_buf[(fx.ew - ed) % ECHO_N];
    fx.elp += (d - fx.elp) >> 1;
    echo_buf[fx.ew++ % ECHO_N] = (int16_t)sat16(((x * send) >> 7) + ((fx.elp * efb) >> 15));
    ad = dr < 0 ? -dr : dr; /* the gate: open while a drum is loud and for a moment after, then slammed */
    if (ad > 2500) {
      fx.hold = 5200u;
    }
    fx.gate = slew(fx.gate, fx.hold ? 32767 : 0, fx.hold ? 10 : 14);
    fx.hold -= fx.hold ? 1u : 0u;
    if (reverb) {
      int32_t in = (((x + d) * rs) >> 9) + (song.gate ? (dr * rs) >> 9 : 0), a[4];
      for (int c = 0; c < 4; c++) {
        int32_t y = comb[c][fx.ci[c]];
        fx.cf[c] += ((y - fx.cf[c]) * 20000) >> 15;
        comb[c][fx.ci[c]] = (int16_t)sat16(in + ((fx.cf[c] * rfb) >> 15));
        if (++fx.ci[c] >= CL[c]) {
          fx.ci[c] = 0;
        }
        a[c] = y;
      }
      l = allpass(1, allpass(0, a[0] + a[1] + a[2] + a[3]));
      r = allpass(3, allpass(2, a[0] - a[1] + a[2] - a[3]));
      if (song.gate && !(on & FX_WASH)) {
        l = (l * fx.gate) >> 15, r = (r * fx.gate) >> 15;
      }
    }
    out[2u * i] += soft(x + d + l + cl);
    out[2u * i + 1u] += soft(x + d + r + cr);
  }
}


void eng_render(int32_t *out, uint32_t frames) {
  static int32_t syn[CHUNK], drm[CHUNK];
  static float dry[CHUNK], rev[CHUNK], dly[CHUNK];
  while (frames) {
    uint32_t n = frames > CHUNK ? CHUNK : frames, done = 0;
    for (uint32_t i = 0; i < n; i++) {
      syn[i] = drm[i] = 0;
    }
    while (done < n) { /* the voices, a control block (16 frames) or what is left of one at a time */
      uint32_t m = CTL - ctl_pos < n - done ? CTL - ctl_pos : n - done;
      for (int j = 0; j < NV; j++) {
        voice_t *v = &vc[j];
        if (!v->on) {
          continue;
        }
        if (!ctl_pos || v->fresh) {
          v->fresh = 0;
          voice_block(v, j);
        }
        if (v->on) {
          voice_render(v, syn + done, ctl_pos, m);
        }
      }
      ctl_pos = (ctl_pos + m) % CTL;
      done += m;
    }
    if (d8_ready && drum808_active(&d8)) {
      for (uint32_t i = 0; i < n; i++) {
        dry[i] = rev[i] = dly[i] = 0.0f;
      }
      drum808_render(&d8, dry, rev, dly, (int)n);
      for (uint32_t i = 0; i < n; i++) {
        float y = dry[i] * (float)d8_gain;
        drm[i] = (int32_t)(y > 60000.0f ? 60000.0f : y < -60000.0f ? -60000.0f : y);
      }
    }
    if (ck.env > (1 << 14)) {
      for (uint32_t i = 0; i < n; i++) {
        ck.env = slew(ck.env, 0, 18);
        ck.ph += ck.inc;
        syn[i] += (fsin(ck.ph) * (ck.env >> 15)) >> 15;
      }
    }
    effects(syn, drm, out, n);
    out += 2u * n;
    frames -= n;
  }
}

void eng_init(void) {
  for (int i = 0; i < NV; i++) {
    vc[i].on = 0;
  }
}
