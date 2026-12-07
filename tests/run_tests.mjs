// SPDX-License-Identifier: GPL-3.0-only
// NEW MONDAY's tests, on the emulator's WebAssembly (the same code as on the FM-1, without its chip):
//   node tests/run_tests.mjs [out-dir]      (after ./fm1 build; tests/run_tests.sh does both)
// They press the panel, let time pass and look at the sound. With an out-dir they also keep WAVs and screens.
import fs from 'node:fs'
import { boot, ENC } from './emu.mjs'

const WASM = new URL('../build/web/firmware.wasm', import.meta.url).pathname
const OUT = process.argv[2]
let failed = 0
const ok = (cond, what, detail = '') => { console.log(`${cond ? 'ok  ' : 'FAIL'} ${what}${detail ? '  (' + detail + ')' : ''}`); if (!cond) failed++ }
const rms = (a, from = 0, to = a.length) => { let s = 0; for (let i = from; i < to; i++) s += a[i] * a[i]; return Math.sqrt(s / Math.max(1, to - from)) }
const peak = (a) => a.reduce((m, v) => Math.max(m, Math.abs(v)), 0)
const hf = (a) => { let s = 0; for (let i = 1; i < a.length; i++) s += (a[i] - a[i - 1]) ** 2; return Math.sqrt(s / a.length) }   // how bright
function pitch(a, lo = 60, hi = 2000) {   // Hz, by autocorrelation over the middle of a
  const n = 8192, o = Math.floor(a.length / 3); let best = 0, bl = 0
  const ac = (l) => { let s = 0; for (let i = 0; i < n; i++) s += a[o + i] * a[o + i + l]; return s }
  for (let l = Math.floor(44100 / hi); l <= Math.ceil(44100 / lo); l++) { const v = ac(l); if (v > best * 1.02) { best = v; bl = l } }
  const y0 = ac(bl - 1), y1 = ac(bl), y2 = ac(bl + 1)
  return 44100 / (bl + 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2))
}
const fast = (e, name, n) => { for (let i = 0; i < Math.abs(n); i++) { e.x.web_encoder(ENC[name], Math.sign(n)); e.run(10) } e.run(100) }
async function blank() {   // a fresh FM-1 with the blank song (track 1 the KIT, 122 BPM), scale FREE, no reverb
  const e = await boot(WASM)
  e.run(50); e.press('HOME'); e.turn('SELECT', 4); e.press('PLAY'); e.run(200)
  e.turn('ALGORITHM', -6); fast(e, 'KNOB4', -30); e.cut()
  return e
}
const PASS = 32 * 60000 / 122 / 4   // the blank song's pattern, ms

// 1. it starts with a song, PLAY plays it, nothing clips
{
  const e = await boot(WASM)
  e.run(100); ok(rms(e.cut().l) === 0, 'silent until something is pressed')
  if (OUT) e.screen(OUT + '/home.raw')
  e.press('PLAY'); e.run(12000)
  if (OUT) e.screen(OUT + '/playing.raw')
  const s = OUT ? e.wav(OUT + '/subway.wav') : e.cut()
  ok(rms(s.l) > 0.02, 'PLAY plays the first song', 'rms ' + rms(s.l).toFixed(3))
  ok(peak(s.l) < 0.499 && peak(s.r) < 0.499, 'it does not clip', 'peak ' + (2 * peak(s.l)).toFixed(2) + ' of full scale')
  e.press('PLAY'); e.run(7000); e.cut(); e.run(500)
  ok(rms(e.cut().l) < 0.002, 'PLAY again stops it, and it falls silent')
}

// 2. the other two songs, from the DISK
for (const [turns, name, ms] of [[2, 'breaker', 17000], [3, 'uptown', 15000]]) {
  const e = await boot(WASM)
  e.run(50); e.press('HOME'); e.turn('SELECT', turns); e.press('PLAY'); e.cut(); e.run(ms)
  if (OUT) e.screen(OUT + `/${name}.raw`)
  const s = OUT ? e.wav(OUT + `/${name}.wav`) : e.cut()
  ok(rms(s.l) > 0.02 && peak(s.l) < 0.499, `the DISK opens ${name} and plays it`, 'rms ' + rms(s.l).toFixed(3) + ', peak ' + (2 * peak(s.l)).toFixed(2))
}

// 3. every drum sounds; every instrument sounds, in tune (key 16 is A4 = 440 Hz), and stops
{
  const e = await blank()
  let quiet = 0
  for (let k = 0; k < 16; k++) { e.note(k, 60, 400); const s = e.cut().l; if (rms(s, 0, 6000) < 0.002) quiet++ }
  ok(quiet === 0, 'all sixteen KIT sounds sound')
  const names = ['BASS', 'SUB', 'STAB', 'HIT', 'STRINGS', 'SYNC', 'ZAP']
  for (let i = 0; i < names.length; i++) {
    e.turn('PRESETS', 1); e.run(3000); e.cut(); e.note(16, 700, 0); const s = e.cut().l
    const pitched = ['SUB', 'STAB', 'STRINGS', 'SYNC'].includes(names[i])   // (the others are too short, or too dark up here, to measure)
    const f = pitched ? pitch(s, 400, 480) : 440, cents = 1200 * Math.log2(f / 440)
    ok(rms(s) > 0.002 && Math.abs(cents) < 15, `${names[i]} sounds${pitched ? ' at A4' : ''}`, `rms ${rms(s).toFixed(3)}${pitched ? ', ' + cents.toFixed(1) + ' cents' : ''}`)
  }
  e.run(6000); e.cut(); e.run(500)
  ok(rms(e.cut().l) < 0.001, 'and they all fall silent')
}

// 4. REC writes what is played into the pattern, and it comes round again; SAVE keeps it over a power cycle
{
  const e = await blank()
  e.press('REC'); e.press('PLAY'); e.run(590); e.note(0, 100, 0)   // a kick (the click sounds while recording: it is in every pass)
  e.run(PASS - 590 - 100 - 40 - 300); e.press('REC'); e.cut()     // disarm before the second pass: no click in it
  e.run(300 + PASS); const pass = e.cut().l
  const at = (ms) => rms(pass, Math.round((300 + ms) * 44.1), Math.round((300 + ms + 150) * 44.1))
  ok(at(600) > 0.01 && at(2000) < 0.002, 'a recorded note plays on the next pass, on its step', `there ${at(600).toFixed(3)}, elsewhere ${at(2000).toFixed(4)}`)
  if (OUT) { e.press('SEQ'); e.run(100); e.screen(OUT + '/seq.raw'); e.press('SEQ') }
  const gen = e.x.web_store_gen()
  e.press('SAVE'); e.run(1500)
  ok(e.x.web_store_gen() !== gen && e.x.web_store_len() > 3000, 'SAVE writes the song', e.x.web_store_len() + ' bytes')
  const saved = Buffer.from(new Uint8Array(e.x.memory.buffer, e.x.web_store(), e.x.web_store_len()))
  const e2 = await boot(WASM); new Uint8Array(e2.x.memory.buffer, e2.x.web_store(), saved.length).set(saved); e2.x.web_store_set_len(saved.length)
  e2.press('HOME'); e2.press('PLAY'); e2.run(200); e2.press('PLAY'); e2.cut(); e2.run(1200)   // DISK: YOUR DISK, then play
  ok(rms(e2.cut().l, Math.round(580 * 44.1), Math.round(800 * 44.1)) > 0.01, 'after a power cycle the saved song is in YOUR DISK')
  e.press('PLAY'); e.hold('EDIT', 1); e.press('REC'); e.hold('EDIT', 0); e.run(200); e.cut(); e.run(PASS)
  ok(rms(e.cut().l) < 0.002, 'EDIT + REC erases the track')
}

// 5. the roll, the punch-ins, the scale, MIDI in
{
  const e = await blank()
  e.press('ARP'); e.run(800); e.cut(); e.key(0, 1); e.run(1500); const s = e.cut().l; e.key(0, 0)
  let onsets = 0, prev = 0
  for (let i = 0; i + 441 < s.length; i += 441) { const v = rms(s, i, i + 441); if (v > 0.02 && v > prev * 1.6) onsets++; prev = v }
  ok(onsets >= 10 && onsets <= 14, 'ARP on the KIT is a roll: a held kick hits on every step', onsets + ' hits in 1.5 s')
  for (let i = 0; i < 4; i++) e.press('ARP')
  e.turn('SELECT', 3); e.run(1500); e.cut()                    // track 4, the STRINGS
  e.key(16, 1); e.run(800); e.cut(); e.run(400); const open = hf(e.cut().l)
  e.hold('FX', 1); e.key(2, 1); e.run(300); e.cut(); e.run(400); const dark = hf(e.cut().l); e.key(2, 0); e.hold('FX', 0); e.key(16, 0)
  ok(dark < open * 0.7, 'FX + the second white key is LOWPASS: the highs go', `${open.toFixed(4)} -> ${dark.toFixed(4)}`)
  e.turn('ALGORITHM', 6); e.run(3000); e.cut()                 // A MINOR: the F# key (1) plays F
  e.note(1, 700, 0); const f = pitch(e.cut().l, 150, 200)
  ok(Math.abs(1200 * Math.log2(f / 174.61)) < 12, 'in a scale, a key outside it plays its lower neighbour', f.toFixed(1) + ' Hz')
  e.run(3000); e.cut(); e.midi(0x93, 69, 100); e.run(600); e.midi(0x83, 69, 0); const m = e.cut().l
  ok(Math.abs(1200 * Math.log2(pitch(m, 400, 480) / 440)) < 12, 'a MIDI note on channel 4 plays track 4')
}

// 6. chords: the CHORD page makes a key play a chord from the scale, and STRUM spreads it
{
  const power = (a, hz) => { let re = 0, im = 0; for (let i = 0; i < a.length; i++) { const p = 2 * Math.PI * hz * i / 44100; re += a[i] * Math.cos(p); im += a[i] * Math.sin(p) } return Math.hypot(re, im) / a.length }
  const e = await blank()
  e.turn('ALGORITHM', 6); e.turn('SELECT', 2)                         // A MINOR; track 3, the STAB
  e.run(1500); e.cut(); e.note(16, 600, 0); const one = e.cut().l     // the A4 key alone
  for (let i = 0; i < 4; i++) e.press('GLO')                          // TEMPO, KEY, MACHINE, CHORD
  e.turn('KNOB1', 2); if (OUT) e.screen(OUT + '/chord.raw'); e.press('HOME'); e.run(2500); e.cut()
  e.note(16, 600, 0); const tri = e.cut().l                           // A4 -> A C E
  const [a, c, cs, ee] = [440, 523.25, 554.37, 659.25].map((hz) => power(tri, hz))
  ok(power(one, 523.25) < power(one, 440) * 0.1 && c > a * 0.15 && ee > a * 0.15 && cs < c * 0.3, 'CHORD TRIAD: the A key plays A, C and E in A minor', `A ${a.toFixed(4)} C ${c.toFixed(4)} C# ${cs.toFixed(4)} E ${ee.toFixed(4)}`)
  for (let i = 0; i < 4; i++) e.press('GLO')
  e.turn('KNOB3', 8); e.press('HOME'); e.run(2500); e.cut()           // STRUM 8: 80 ms a note
  e.key(16, 1); e.run(60); const early = power(e.cut().l, 659.25); e.run(300); const late = power(e.cut().l, 659.25); e.key(16, 0)
  ok(late > early * 4, 'STRUM: the top of the chord comes later', `E at once ${early.toFixed(5)}, after ${late.toFixed(5)}`)
}

console.log(failed ? `\n${failed} FAILED` : '\nall passed')
process.exit(failed ? 1 : 0)
