/* SPDX-License-Identifier: GPL-3.0-only */
/* NEW MONDAY's sound: ten voices shared by four tracks, everything made in code (no samples), in integers.
 *
 *   KIT      a 1980s drum machine's twelve sounds, drawn rather than sampled: a sweep and filtered noise each
 *            (the tambourine: many small things colliding, after Perry Cook's PhISEM)
 *   MONO     the bass synth: two saws and a square below them into a four-pole ladder filter that snaps
 *            shut; one note at a time, sliding when notes overlap
 *   PICK     a bass guitar as a string model (Karplus-Strong): plucked with a pick near the bridge
 *   SYNC     a hard-synced oscillator swept by an envelope: the bright blip
 *   POLY     two saws and a pulse through a filter with its own envelope: brass, pads
 *   STRINGS  three saws that drift apart, slow to start
 *   CHOIR    two saws through three vowel formants: the "aah" of a tape choir, without the tape
 *   BELL     two-operator FM with a falling index
 *
 * After the voices: punch-in effects, a chorus (not on the drums), an echo in time, a reverb the drums can gate. */
#include "newmonday.h"

#define NV 10
#define KSN 1024u
#define KSM (KSN - 1u)
#define FULL (1 << 30)
#define CHUNK 128u

typedef struct {
  uint8_t state; /* 0 free, 1 held, 2 released */
  uint8_t inst, note, track, kit, flam;
  uint16_t w;
  uint32_t age, t, quiet, gapc;
  int32_t gain;            /* Q15 */
  int32_t env, e1, e2, e3; /* Q30 */
  uint32_t ph, ph2, ph3, inc, inc_t;
  int32_t per; /* the period in frames, Q16 */
  int32_t k;   /* the saw's scale */
  int32_t s[8];
  int32_t nf, nf_t;
} voice_t;

static voice_t vc[NV];
static int16_t ks[NV][KSN];
static uint32_t age_ctr;
static uint32_t rng = 0x2545F491u;

volatile uint8_t eng_fx;
volatile uint32_t eng_step_len = 6615;

static inline int32_t noise(void) { /* -32768..32767 */
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return (int32_t)(rng & 0xFFFFu) - 32768;
}

/* e towards t; r: the time constant is 2^(r/2) frames (20: 23 ms, 24: 93 ms, 28: 0.37 s, 32: 1.5 s) */
static inline int32_t slew(int32_t e, int32_t t, int r) {
  int32_t d = t - e;
  int k = r >> 1;
  return e + ((r & 1) ? (d >> k) - (d >> (k + 2)) : (d >> k));
}

static inline int32_t fsin(uint32_t phase) { /* fm1.h's sine(), here so that the voices' loops call nothing */
  int32_t x = (int32_t)phase >> 16, ax = x < 0 ? -x : x, y, ay;
  y = (x * (32768 - ax)) >> 13;
  ay = y < 0 ? -y : y;
  y += ((((y * ay) >> 15) - y) * 7373) >> 15;
  return y > 32767 ? 32767 : y < -32767 ? -32767
                                        : y;
}

static inline int32_t sat16(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767
                                                                               : v; }

static int32_t period_q16(uint32_t inc) { /* 2^32 / inc, without a 64-bit division */
  uint32_t q, r, d, f;
  if (inc < 65536u) {
    inc = 65536u;
  }
  q = 0xFFFFFFFFu / inc;
  r = 0xFFFFFFFFu % inc;
  d = inc >> 16;
  f = r / d;
  return (int32_t)((q << 16) | (f > 65535u ? 65535u : f));
}

static inline uint32_t hz_inc(uint32_t hz) { return hz * 97391u; } /* 2^32 / 44100 */

static inline int32_t fcoef(int32_t hz) { /* a state-variable filter's f, Q15; it stays stable below ~3.4 kHz */
  int32_t f = (hz * 299) >> 6;
  return f > 16000 ? 16000 : f < 60 ? 60
                                    : f;
}

static inline int32_t knob_hz(int tone, int low) { /* a knob as a cutoff: low Hz at 0, an octave every 16 */
  return ((low << (tone >> 4)) * (16 + (tone & 15))) >> 4;
}

/* a saw with little aliasing: the difference of a parabola (DPW). k = the period in frames, Q6 */
static inline int32_t dpw(uint32_t ph, int32_t *prev, int32_t k) {
  int32_t x = (int32_t)ph >> 16, p = x * x, d = p - *prev;
  *prev = p;
  return ((d >> 10) * k) >> 13;
}

#define SVF(low, band, in, f, q) \
  do { \
    int32_t hi_; \
    (low) += ((f) * (band)) >> 15; \
    hi_ = (in) - (low) - (((q) * (band)) >> 15); \
    (band) += ((f) * hi_) >> 15; \
    (band) = (band) > 60000 ? 60000 : (band) < -60000 ? -60000 \
                                                      : (band); \
  } while (0)

/* ---- the kit: tone (a sweep, sine / square / FM) + filtered noise, each with its own decay */
typedef struct {
  uint16_t f0, f1;    /* tone, Hz: from, to */
  uint8_t ps, wave;   /* the sweep's speed (slew code); 0 sine, 1 square, 2 FM */
  uint8_t tl, td;     /* tone: level, decay (slew code) */
  uint8_t fm, fi, fd; /* FM: ratio x 4, index, its decay */
  uint8_t nl, nd, nm; /* noise: level, decay; 0 low-pass, 1 band-pass, 2 high-pass */
  uint16_t n0, n1;    /* its filter, Hz: from, to */
  uint8_t ns, nq;     /* that sweep's speed; damping (255 flat .. 30 whistling) */
  uint8_t flam, gap;  /* hits after the first, and the ms between them */
} kit_t;

enum { K_KICK,
       K_SNARE,
       K_RIM,
       K_CLAP,
       K_HATC,
       K_HATO,
       K_TOML,
       K_TOMM,
       K_TOMH,
       K_CRASH,
       K_BELL,
       K_TAMB };

static const kit_t KIT[KIT_SOUNDS] = {
  /* f0    f1  ps wv   tl  td  fm   fi  fd   nl  nd nm    n0    n1  ns   nq fl gap */
  {190, 48, 15, 0, 225, 25, 0, 0, 0, 90, 15, 0, 3000, 400, 16, 255, 0, 0},         /* KICK: a fast drop, a click on top */
  {230, 175, 15, 0, 150, 22, 0, 0, 0, 235, 23, 1, 3200, 2400, 22, 210, 0, 0},      /* SNARE */
  {1750, 1650, 16, 1, 150, 15, 0, 0, 0, 120, 14, 1, 3000, 3000, 20, 150, 0, 0},    /* RIM */
  {0, 0, 16, 0, 0, 16, 0, 0, 0, 250, 23, 1, 1250, 1100, 22, 95, 3, 9},             /* CLAP: four hands, not quite together */
  {5200, 5200, 16, 2, 60, 17, 7, 255, 20, 215, 18, 2, 8200, 8200, 20, 255, 0, 0},  /* HAT, closed */
  {5200, 5200, 16, 2, 60, 26, 7, 255, 27, 200, 27, 2, 8200, 8200, 20, 255, 0, 0},  /* HAT, open */
  {125, 82, 20, 0, 165, 27, 0, 0, 0, 50, 17, 0, 1200, 600, 20, 255, 0, 0},         /* TOM, low */
  {180, 120, 20, 0, 165, 26, 0, 0, 0, 50, 17, 0, 1500, 800, 20, 255, 0, 0},        /* TOM, mid */
  {255, 175, 20, 0, 165, 25, 0, 0, 0, 50, 17, 0, 1800, 1000, 20, 255, 0, 0},       /* TOM, high */
  {3400, 3300, 26, 2, 90, 31, 7, 255, 31, 170, 31, 2, 6500, 6500, 20, 255, 0, 0},  /* CRASH */
  {560, 560, 16, 2, 105, 23, 6, 150, 24, 0, 16, 0, 0, 0, 20, 255, 0, 0},           /* COWBELL */
  {0, 0, 16, 0, 0, 16, 0, 0, 0, 0, 16, 0, 0, 0, 20, 255, 0, 0},                    /* TAMBOURINE (r_shake) */
};

static void kit_trig(voice_t *v, const kit_t *K) {
  v->e1 = v->e2 = v->e3 = FULL;
  v->inc = hz_inc(K->f0);
  v->inc_t = hz_inc(K->f1);
  v->nf = (int32_t)K->n0 << 8;
  v->nf_t = (int32_t)K->n1 << 8;
  v->ph = 0;
}

/* ---- voices */
static void voice_clear(voice_t *v) {
  uint8_t *p = (uint8_t *)v;
  for (uint32_t i = 0; i < sizeof *v; i++) {
    p[i] = 0;
  }
}

static voice_t *alloc(int track, int note, int inst) {
  voice_t *best = &vc[0];
  uint32_t bs = 0;
  for (int i = 0; i < NV; i++) {
    voice_t *v = &vc[i];
    if (v->state && v->track == track && v->inst == inst && (v->note == note || inst == I_MONO)) {
      return v; /* the same note again; or the bass synth, which has one voice */
    }
  }
  for (int i = 0; i < NV; i++) {
    voice_t *v = &vc[i];
    uint32_t sc = !v->state ? 0xFFFFFFFFu : ((age_ctr - v->age) >> 2) + (v->state == 2 ? 0x80000000u : 0u);
    if (sc > bs) {
      bs = sc;
      best = v;
    }
  }
  return best;
}

static void pick_start(voice_t *v, int tone, int vel) { /* the string as the pick leaves it */
  int16_t *b = ks[v - vc];
  uint32_t P = (uint32_t)v->per >> 16, at, i;
  int32_t lp = 0, c = 4000 + tone * 120 + vel * 50, mx = 1, mean = 0;
  if (P > KSN - 2u) {
    P = KSN - 2u;
  }
  at = P / 6u; /* picked a sixth of the way along: every sixth harmonic is missing, which is the twang */
  for (i = 0; i < KSN; i++) {
    b[i] = 0;
  }
  for (i = 0; i < P; i++) {
    lp += ((noise() - lp) * c) >> 15;
    b[i] = (int16_t)(lp >> 1);
  }
  for (i = P; i-- > at;) {
    b[i] = (int16_t)(b[i] - b[i - at]);
  }
  for (i = 0; i < P; i++) {
    mean += b[i];
  }
  mean /= (int32_t)P;
  for (i = 0; i < P; i++) {
    int32_t a;
    b[i] = (int16_t)(b[i] - mean);
    a = b[i] < 0 ? -b[i] : b[i];
    mx = a > mx ? a : mx;
  }
  mx = (13000 << 8) / mx;
  for (i = 0; i < P; i++) {
    b[i] = (int16_t)sat16((b[i] * mx) >> 8);
  }
  v->w = (uint16_t)P;
  v->s[0] = v->s[1] = 0;
  v->quiet = 0;
}

void eng_note_on(int tr, int note, int vel) {
  const track_t *T = &song.trk[tr & 3];
  int inst = T->inst < I_COUNT ? T->inst : 0, same;
  voice_t *v;
  tr &= 3;
  if (inst == I_KIT) {
    int idx = ((note - KEY_FIRST_NOTE) % KIT_SOUNDS + KIT_SOUNDS) % KIT_SOUNDS;
    if (idx == K_HATC) { /* the closed hat shuts the open one */
      for (int i = 0; i < NV; i++) {
        if (vc[i].state && vc[i].inst == I_KIT && vc[i].track == tr && vc[i].kit == K_HATO) {
          vc[i].state = 0;
        }
      }
    }
    v = alloc(tr, idx, I_KIT);
    voice_clear(v);
    v->state = 1;
    v->inst = I_KIT;
    v->track = (uint8_t)tr;
    v->note = v->kit = (uint8_t)idx;
    v->age = ++age_ctr;
    v->gain = vel * (T->volume + 1) * 2;
    v->flam = KIT[idx].flam;
    v->gapc = v->flam ? KIT[idx].gap * 44u : 0;
    kit_trig(v, &KIT[idx]);
    if (idx == K_TAMB) {
      v->e2 = 0;
    }
    return;
  }
  while (note < 29) {
    note += 12;
  }
  while (note > 103) {
    note -= 12;
  }
  v = alloc(tr, note, inst);
  same = v->state && v->track == tr && v->inst == inst && (v->note == note || inst == I_MONO) && inst != I_PICK && inst != I_BELL;
  if (!same) {
    voice_clear(v);
  }
  v->inc_t = note_inc(note);
  if (!(same && inst == I_MONO && v->state == 1)) { /* (the bass synth slides from a note still held) */
    v->inc = v->inc_t;
    if (same && inst == I_MONO) { /* a jump in pitch: the saws' memories must match where they stand, not how they moved */
      int32_t a0 = (int32_t)(v->ph - v->inc) >> 16, a1 = (int32_t)(v->ph2 - v->inc - (v->inc >> 8)) >> 16;
      v->s[0] = a0 * a0, v->s[1] = a1 * a1;
    }
  }
  v->state = 1;
  v->inst = (uint8_t)inst;
  v->track = (uint8_t)tr;
  v->note = (uint8_t)note;
  v->age = ++age_ctr;
  v->t = 0;
  v->gain = vel * (T->volume + 1) * 2;
  v->per = period_q16(v->inc_t);
  v->k = v->per >> 10;
  v->e1 = FULL;
  if (inst == I_PICK) {
    pick_start(v, T->tone, vel);
  } else if (inst == I_BELL) {
    v->env = FULL;
  }
}

void eng_note_off(int tr, int note) {
  while (note < 29) {
    note += 12;
  }
  while (note > 103) {
    note -= 12;
  }
  for (int i = 0; i < NV; i++) {
    voice_t *v = &vc[i];
    if (v->state == 1 && v->track == (tr & 3) && v->note == note && v->inst != I_KIT) {
      v->state = 2;
    }
  }
}

void eng_all_off(void) {
  for (int i = 0; i < NV; i++) {
    if (vc[i].state == 1 && vc[i].inst != I_KIT) {
      vc[i].state = 2;
    }
  }
}

/* ---- the instruments: each adds n frames to a mono bus */
#define OUT(y) \
  do { \
    int32_t y_ = (y); \
    y_ = y_ > 60000 ? 60000 : y_ < -60000 ? -60000 \
                                          : y_; \
    bus[i] += (((y_ * (env >> 15)) >> 15) * g) >> 15; \
  } while (0)

static void r_mono(voice_t *v, int32_t *bus, uint32_t n) {
  const track_t *T = &song.trk[v->track];
  int32_t env = v->env, e1 = v->e1, tgt = v->state == 1 ? FULL : 0, g = v->gain;
  int32_t base = knob_hz(T->tone, 40), y1 = v->s[2], y2 = v->s[3], y3 = v->s[4], y4 = v->s[5], p0 = v->s[0], p1 = v->s[1];
  uint32_t inc = v->inc, ph = v->ph, ph2 = v->ph2, ph3 = v->ph3;
  int rd = 22 + (T->length >> 4);
  for (uint32_t i = 0; i < n; i++) {
    int32_t x, in, hz, gq, k;
    env = slew(env, tgt, tgt ? 14 : 19);
    e1 = slew(e1, 0, rd); /* the filter's envelope: open at the start of the note, then shut */
    inc = (uint32_t)((int32_t)inc + (((int32_t)v->inc_t - (int32_t)inc) >> 9)); /* the slide */
    if (!(i & 31u)) {
      v->k = period_q16(inc) >> 10;
    }
    k = v->k;
    x = dpw(ph, &p0, k) + dpw(ph2, &p1, k);
    x += (int32_t)ph3 < 0 ? -14000 : 14000; /* the square an octave below */
    ph += inc, ph2 += inc + (inc >> 8), ph3 += inc >> 1;
    x >>= 2;
    hz = base + (((e1 >> 15) * (base * 5 + 600)) >> 15);
    gq = (hz * 299) >> 7; /* a one-pole's step, Q14 */
    gq = gq > 15000 ? 15000 : gq;
    in = x - ((y4 * 9500) >> 12); /* resonance: the fourth pole fed back */
    in = in > 50000 ? 50000 : in < -50000 ? -50000
                                          : in;
    y1 += (gq * (in - y1)) >> 14;
    y2 += (gq * (y1 - y2)) >> 14;
    y3 += (gq * (y2 - y3)) >> 14;
    y4 += (gq * (y3 - y4)) >> 14;
    OUT(y4 * 2);
  }
  v->env = env, v->e1 = e1, v->inc = inc, v->ph = ph, v->ph2 = ph2, v->ph3 = ph3;
  v->s[0] = p0, v->s[1] = p1, v->s[2] = y1, v->s[3] = y2, v->s[4] = y3, v->s[5] = y4;
  if (!tgt && env < (1 << 16)) {
    v->state = 0;
  }
}

static void r_pick(voice_t *v, int32_t *bus, uint32_t n) {
  int16_t *b = ks[v - vc];
  const track_t *T = &song.trk[v->track];
  int32_t kb = 16000 - T->tone * 95, g = v->gain, z1 = v->s[0], body = v->s[1], pk = 0;
  int32_t fb = v->state == 1 ? 32480 + ((T->length * 270) >> 7) : 31700;
  uint32_t D = (uint32_t)v->per - ((uint32_t)kb << 1), di = D >> 16, w = v->w;
  int32_t df = (int32_t)((D & 0xFFFFu) >> 1);
  di = di < 2u ? 2u : di;
  for (uint32_t i = 0; i < n; i++) {
    uint32_t i0 = (w - di) & KSM;
    int32_t y0 = b[i0], y1 = b[(i0 - 1u) & KSM];
    int32_t y = y0 + (((y1 - y0) * df + 16384) >> 15);
    int32_t z = y + (((z1 - y) * kb + 16384) >> 15);
    z1 = y;
    b[w] = (int16_t)((z * fb + 16384) >> 15);
    w = (w + 1u) & KSM;
    body += (y - body) >> 1; /* the pickup and the amp take the edge off */
    bus[i] += ((body + (body >> 1)) * g) >> 15;
    pk |= y < 0 ? -y : y;
  }
  v->w = (uint16_t)w;
  v->s[0] = z1, v->s[1] = body;
  v->quiet = pk < 48 ? v->quiet + n : 0;
  if (v->quiet > 1500u) {
    v->state = 0;
  }
}

static void r_sync(voice_t *v, int32_t *bus, uint32_t n) {
  const track_t *T = &song.trk[v->track];
  int32_t env = v->env, e1 = v->e1, tgt = v->state == 1 ? FULL : 0, g = v->gain, low = v->s[0], band = v->s[1];
  uint32_t inc = v->inc_t, mph = v->ph, sph = v->ph2;
  int rd = 22 + (T->length >> 4);
  for (uint32_t i = 0; i < n; i++) {
    uint32_t ratio, was = mph;
    int32_t x;
    env = slew(env, tgt ? (FULL >> 1) + (e1 >> 1) : 0, tgt ? 14 : 21); /* a blip, then half of it held */
    e1 = slew(e1, 0, rd);
    ratio = 300u + (uint32_t)T->tone * 5u + (uint32_t)(((e1 >> 15) * 700) >> 15); /* the slave's pitch over the master's, Q8 */
    mph += inc;
    sph += (inc >> 8) * ratio;
    if (mph < was) { /* the master starts again, and drags the slave back with it */
      sph = (uint32_t)(((uint64_t)mph * ratio) >> 8);
    }
    x = ((int32_t)sph >> 16) >> 2;
    SVF(low, band, x, 15000, 20000);
    OUT(low);
  }
  v->env = env, v->e1 = e1, v->ph = mph, v->ph2 = sph, v->s[0] = low, v->s[1] = band;
  if (!tgt && env < (1 << 16)) {
    v->state = 0;
  }
}

static void r_poly(voice_t *v, int32_t *bus, uint32_t n, int strings) {
  const track_t *T = &song.trk[v->track];
  int32_t env = v->env, e1 = v->e1, tgt = v->state == 1 ? FULL : 0, g = v->gain, k = v->k;
  int32_t base = knob_hz(T->tone, strings ? 90 : 50), low = v->s[3], band = v->s[4], p0 = v->s[0], p1 = v->s[1], p2 = v->s[2];
  uint32_t inc = v->inc_t, ph = v->ph, ph2 = v->ph2, ph3 = v->ph3, t = v->t;
  int ra = strings ? 26 : 18, rr = (strings ? 25 : 22) + (T->length >> 5);
  for (uint32_t i = 0; i < n; i++) {
    int32_t x, hz;
    env = slew(env, tgt, tgt ? ra : rr);
    e1 = slew(e1, tgt ? FULL >> 2 : 0, 26);
    x = dpw(ph, &p0, k) + dpw(ph2, &p1, k);
    ph += inc, ph2 += inc + (inc >> 7);
    if (strings) { /* a third saw, and all three wander */
      x += dpw(ph3, &p2, k);
      ph3 += inc - (inc >> 7) + (uint32_t)(((int32_t)(inc >> 15) * (fsin(t * 52000u) >> 5)) >> 4);
      x = (x * 3) >> 4;
      hz = base;
    } else { /* a pulse too, and the filter opens with the note */
      x += (int32_t)(ph3 += inc) < 0x30000000 ? 9000 : -9000;
      x = (x * 3) >> 4;
      hz = base + (((e1 >> 15) * (base * 3)) >> 15);
    }
    hz = hz > 3300 ? 3300 : hz;
    SVF(low, band, x, fcoef(hz), strings ? 26000 : 15000);
    t++;
    OUT(low);
  }
  v->env = env, v->e1 = e1, v->ph = ph, v->ph2 = ph2, v->ph3 = ph3, v->t = t;
  v->s[0] = p0, v->s[1] = p1, v->s[2] = p2, v->s[3] = low, v->s[4] = band;
  if (!tgt && env < (1 << 16)) {
    v->state = 0;
  }
}

static void r_choir(voice_t *v, int32_t *bus, uint32_t n) {
  static const int16_t VOW[5][3] = {{300, 870, 2240}, {570, 840, 2410}, {730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}}; /* OO OH AH EH EE */
  const track_t *T = &song.trk[v->track];
  int vi = T->tone >> 5, vf = T->tone & 31;
  int32_t f[3], env = v->env, tgt = v->state == 1 ? FULL : 0, g = v->gain, k = v->k, p0 = v->s[0], p1 = v->s[1];
  uint32_t inc = v->inc_t, ph = v->ph, ph2 = v->ph2, ph3 = v->ph3, t = v->t;
  for (int j = 0; j < 3; j++) {
    f[j] = fcoef(VOW[vi][j] + (((VOW[vi + 1][j] - VOW[vi][j]) * vf) >> 5));
  }
  for (uint32_t i = 0; i < n; i++) {
    int32_t x, y, depth = t < 6000u ? 0 : (int32_t)((t - 6000u) >> 6), dv;
    env = slew(env, tgt, tgt ? 23 : 25 + (T->length >> 5));
    ph3 += 500000u;
    dv = ((((int32_t)(inc >> 15) * (fsin(ph3) >> 4)) >> 4) * (depth > 256 ? 256 : depth)) >> 8;
    x = (dpw(ph, &p0, k) + dpw(ph2, &p1, k)) >> 4;
    x += noise() >> 8;
    ph += inc + (uint32_t)dv;
    ph2 += inc + (uint32_t)dv + (inc >> 8);
    SVF(v->s[2], v->s[3], x, f[0], 4000);
    SVF(v->s[4], v->s[5], x, f[1], 4000);
    SVF(v->s[6], v->s[7], x, f[2], 5000);
    y = ((v->s[3] + ((v->s[5] * 3) >> 2) + (v->s[7] >> 1)) * 3) >> 1;
    t++;
    OUT(y);
  }
  v->env = env, v->ph = ph, v->ph2 = ph2, v->ph3 = ph3, v->t = t, v->s[0] = p0, v->s[1] = p1;
  if (!tgt && env < (1 << 16)) {
    v->state = 0;
  }
}

static void r_bell(voice_t *v, int32_t *bus, uint32_t n) {
  const track_t *T = &song.trk[v->track];
  int32_t env = v->env, e1 = v->e1, g = v->gain, depth = 14 + (T->tone >> 2);
  int rd = 25 + (T->length >> 4);
  uint32_t inc = v->inc_t, ph = v->ph, ph2 = v->ph2;
  for (uint32_t i = 0; i < n; i++) {
    int32_t m, y, mult;
    env = slew(env, 0, v->state == 1 ? rd : rd - 3);
    e1 = slew(e1, 0, 23);
    mult = (((e1 >> 15) + 5000) * depth) >> 5;
    m = fsin(ph2);
    ph2 += inc * 3u + (inc >> 1);
    y = (fsin(ph + (uint32_t)(m * mult)) * 5) >> 4;
    ph += inc;
    OUT(y);
  }
  v->env = env, v->e1 = e1, v->ph = ph, v->ph2 = ph2;
  if (env < (1 << 16)) {
    v->state = 0;
  }
}

/* the tambourine: energy put in by the shake leaks away; while it lasts, a few of its jingles collide each
 * moment, and every collision rings three resonances (PhISEM) */
static void r_shake(voice_t *v, int32_t *bus, uint32_t n) {
  static const uint16_t F[3] = {2300, 5600, 8100}, R[3] = {31457, 32440, 32440};
  int32_t a1[3], a2[3], g = v->gain >> 1, shake = v->e1, lvl = v->e2;
  for (int j = 0; j < 3; j++) { /* y = x + 2 r cos(w) y1 - r^2 y2, the coefficients in Q13 */
    int32_t c = fsin(hz_inc(F[j]) + 0x40000000u);
    a1[j] = ((R[j] * c) >> 15) >> 1;
    a2[j] = ((R[j] * R[j]) >> 15) >> 2;
  }
  for (uint32_t i = 0; i < n; i++) {
    int32_t x, out = 0;
    shake = slew(shake, 0, 23);
    if ((uint32_t)(noise() & 1023) < 32u) {
      lvl += shake >> 4;
      lvl = lvl > FULL ? FULL : lvl;
    }
    lvl -= lvl >> 4;
    x = (noise() * (lvl >> 16)) >> 15;
    for (int j = 0; j < 3; j++) {
      int32_t y = x + ((a1[j] * v->s[2 * j]) >> 13) - ((a2[j] * v->s[2 * j + 1]) >> 13);
      y = y > 120000 ? 120000 : y < -120000 ? -120000
                                            : y;
      v->s[2 * j + 1] = v->s[2 * j];
      v->s[2 * j] = y;
      out += y;
    }
    out = out > 60000 ? 60000 : out < -60000 ? -60000
                                             : out;
    bus[i] += (out * g) >> 14;
  }
  v->e1 = shake, v->e2 = lvl;
  if (shake < (1 << 15) && lvl < (1 << 15)) {
    v->state = 0;
  }
}

static void r_kit(voice_t *v, int32_t *bus, uint32_t n) {
  const kit_t *K = &KIT[v->kit];
  int32_t g = v->gain, e1 = v->e1, e2 = v->e2, e3 = v->e3, low = v->s[0], band = v->s[1];
  int psh = K->ps >> 1, nsh = K->ns >> 1;
  if (v->kit == K_TAMB) {
    r_shake(v, bus, n);
    return;
  }
  for (uint32_t i = 0; i < n; i++) {
    int32_t y = 0;
    if (v->gapc && --v->gapc == 0) {
      kit_trig(v, K);
      e1 = e2 = e3 = FULL;
      if (--v->flam) {
        v->gapc = K->gap * 44u;
      }
    }
    if (K->tl) {
      int32_t t;
      e1 = slew(e1, 0, K->td);
      v->inc = (uint32_t)((int32_t)v->inc + (((int32_t)v->inc_t - (int32_t)v->inc) >> psh));
      if (K->wave == 0) {
        t = fsin(v->ph);
      } else if (K->wave == 1) {
        t = (int32_t)v->ph < 0 ? -20000 : 20000;
      } else {
        int32_t m = fsin(v->ph2);
        e3 = slew(e3, 0, K->fd);
        v->ph2 += (v->inc >> 2) * K->fm;
        t = fsin(v->ph + (uint32_t)(m * (((e3 >> 15) * K->fi) >> 7)));
      }
      v->ph += v->inc;
      y = (t * (((e1 >> 15) * K->tl) >> 8)) >> 15;
    }
    if (K->nl) {
      int32_t nz = noise(), nn;
      e2 = slew(e2, 0, K->nd);
      v->nf += (v->nf_t - v->nf) >> nsh;
      if (K->nm == 2) {
        int32_t a = (v->nf >> 8) * 4;
        low += ((nz - low) * (a > 26000 ? 26000 : a)) >> 15;
        nn = nz - low;
      } else {
        int32_t f = fcoef(v->nf >> 8), x = nz >> 2;
        SVF(low, band, x, f, (int32_t)K->nq << 7);
        nn = K->nm ? band : low;
      }
      y += (nn * (((e2 >> 15) * K->nl) >> 8)) >> (K->nm == 2 ? 15 : 14);
    }
    y = y > 60000 ? 60000 : y < -60000 ? -60000
                                       : y;
    bus[i] += (y * (g >> 1)) >> 14;
  }
  v->e1 = e1, v->e2 = e2, v->e3 = e3, v->s[0] = low, v->s[1] = band;
  if (!v->flam && !v->gapc && (!K->tl || e1 < (1 << 17)) && (!K->nl || e2 < (1 << 17))) {
    v->state = 0;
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
    int32_t s = (syn[i] * 7) >> 4, dr = (drm[i] * 7) >> 4, x, d, l = 0, r = 0, cl = 0, cr = 0, ad;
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
  while (frames) {
    uint32_t n = frames > CHUNK ? CHUNK : frames;
    for (uint32_t i = 0; i < n; i++) {
      syn[i] = drm[i] = 0;
    }
    for (int j = 0; j < NV; j++) {
      voice_t *v = &vc[j];
      if (!v->state) {
        continue;
      }
      switch (v->inst) {
        case I_MONO:
          r_mono(v, syn, n);
          break;
        case I_PICK:
          r_pick(v, syn, n);
          break;
        case I_SYNC:
          r_sync(v, syn, n);
          break;
        case I_POLY:
        case I_STRINGS:
          r_poly(v, syn, n, v->inst == I_STRINGS);
          break;
        case I_CHOIR:
          r_choir(v, syn, n);
          break;
        case I_BELL:
          r_bell(v, syn, n);
          break;
        default:
          r_kit(v, drm, n);
          break;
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
    voice_clear(&vc[i]);
  }
}
