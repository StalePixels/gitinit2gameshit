#!/usr/bin/env python3
"""The voice of the speech folder: its sounds as numbers, and the tables made from them.

usage: sp_say.py tables [--out DIR]

It writes sp_say_tables.h, sp_say_waves.bin (16384 bytes) and sp_say_noises.bin (14336
bytes) to DIR, the framework's src/speech without --out. Run it after a change to the voice,
then build the program again.

A sound is one to three segments. A segment has the frequencies of three formants and their
widths, how strong the voice, the breath and a noise are, and how far the segments beside it
glide to it. The vowels are from Klatt, "Software for a cascade/parallel formant
synthesizer" (1980), Table II, with British values for four of them, and the consonants from
its Table III. The lengths, levels and glides are this voice's own.
"""
import argparse
import cmath
import math
import os
import random
from collections import namedtuple

RATE = 15625                    # samples in a second
STEP = 39                       # samples in a step of the voice, 2.5 ms
WAVES, WAVE = 64, 256           # short waves, and the samples of each
LOW, HIGH = 200, 3400           # Hz of the first and the last
NOISE = 2048                    # samples of a noise
UNIT = 12                       # Hz in one unit of a frequency in the tables
PACE = 1.18                     # all lengths below, longer by this

Seg = namedtuple('Seg', 'ms f1 f2 f3 b1 b2 b3 voice breath kind noise nasal reach',
                 defaults=(0, 0, None, 0, 0, 40))


def vowel(ms, a, b=None):
    """One place of the mouth, or a way from one to another."""
    if b is None:
        return [Seg(ms, *a, 70, 90, 150, 1)]
    return [Seg(ms * .4, *a, 70, 90, 150, 1), Seg(ms * .6, *b, 70, 90, 150, .9, reach=ms * .5)]


def hum(ms, f, b, voice, kind=None, noise=0, reach=45):
    return [Seg(ms, *f, *b, voice, 0, kind, noise, 0, reach)]


def nasal(ms, f2, f3):
    return [Seg(ms, 480, f2, f3, 40, 200, 300, .75, 0, None, 0, 1, 40)]


def stop(f, closed, kind, burst, level, breath, voice=0):
    """The mouth is closed, then the burst, then breath."""
    out = [Seg(closed, 200, f[1], f[2], 60, 110, 170, voice, 0, None, 0, 0, 40),
           Seg(burst, *f, 100 if voice else 250, 120, 220, voice, .15, kind, level, 0, 40)]
    if breath:
        out.append(Seg(breath, f[0] + 60, f[1], f[2], 250, 120, 220, 0, .6, None, 0, 0, 30))
    return out


P, T, K = (400, 1100, 2150), (400, 1600, 2600), (300, 1700, 2500)

SOUNDS = {
    'a': vowel(100, (700, 1600, 2450)), 'e': vowel(85, (530, 1750, 2500)), 'i': vowel(75, (400, 1950, 2600)),
    'o': vowel(95, (599, 891, 2605)), 'u': vowel(75, (600, 1250, 2500)), 'uh': vowel(90, (400, 1000, 2350)),
    'ay': vowel(190, (480, 1850, 2520), (330, 2150, 2650)), 'ee': vowel(160, (300, 2100, 2960)),
    'ii': vowel(230, (680, 1200, 2550), (380, 2000, 2550)), 'oo': vowel(200, (500, 1080, 2350), (380, 850, 2300)),
    'ou': vowel(150, (330, 1050, 2250)), 'ouu': vowel(190, (320, 980, 2250)),
    'ow': vowel(240, (680, 1300, 2550), (420, 950, 2350)), 'oy': vowel(260, (500, 800, 2450), (380, 1950, 2500)),
    'ar': vowel(230, (677, 1083, 2540)), 'or': vowel(220, (449, 737, 2635)), 'err': vowel(190, (520, 1377, 2436)),
    'er': vowel(110, (500, 1377, 2436)), 'aer': vowel(230, (560, 1780, 2500), (520, 1450, 2450)),
    'ear': vowel(230, (330, 2050, 2700), (500, 1450, 2450)), 'eh': vowel(100, (530, 1750, 2500)),
    'w': hum(80, (290, 610, 2150), (50, 80, 60), .75, reach=60), 'y': hum(70, (260, 2070, 3020), (40, 200, 300), .75, reach=60),
    'r': hum(75, (310, 1060, 1500), (70, 100, 120), .75, reach=60), 'l': hum(80, (330, 1050, 2880), (50, 100, 280), .75),
    'm': nasal(95, 1270, 2130), 'n': nasal(90, 1340, 2470), 'ng': nasal(130, 1990, 2850),
    'f': [Seg(110, 340, 1100, 2080, 200, 120, 150, 0, 0, 'f', .22)], 'v': hum(75, (220, 1100, 2080), (60, 90, 120), .4, 'f', .09),
    'th': [Seg(115, 320, 1290, 2540, 200, 90, 200, 0, 0, 'th', .11)], 'dth': hum(65, (270, 1290, 2540), (60, 80, 170), .4, 'th', .07),
    's': [Seg(110, 320, 1390, 2530, 200, 80, 200, 0, 0, 's', .5)], 'z': hum(90, (240, 1390, 2530), (70, 60, 180), .35, 's', .22),
    'sh': [Seg(135, 300, 1840, 2750, 200, 100, 300, 0, 0, 'sh', .6)], 'zh': hum(90, (240, 1840, 2750), (70, 100, 300), .35, 'sh', .25),
    'h': [Seg(75, 450, 1400, 2500, 300, 150, 200, 0, .55, None, 0, 0, 70)],
    'p': stop(P, 75, 'p', 10, .55, 48), 't': stop(T, 65, 't', 14, .6, 38), 'k': stop(K, 70, 'k', 20, .6, 38),
    'b': stop((200,) + P[1:], 60, 'p', 8, .25, 0, .22), 'd': stop((200,) + T[1:], 50, 't', 10, .4, 0, .22),
    'g': stop((200,) + K[1:], 55, 'k', 16, .4, 0, .22),
}
SOUNDS['j'] = SOUNDS['d'][:1] + [Seg(60, 260, 1800, 2820, 60, 80, 270, .35, 0, 'sh', .4)]
SOUNDS['ch'] = SOUNDS['t'][:1] + [Seg(85, 350, 1800, 2820, 200, 90, 300, 0, 0, 'sh', .65)]

# Other names of a sound, and the pauses in ms
SAME = {'c': 'k', 'ck': 'k', 'wh': 'w', 'ggg': 'g', 'aa': 'ay', 'eau': 'oo'}
SAME.update({c * 2: c for c in 'bdghlnrty'})
PAUSES = {"'": 15, ' ': 45, ',': 200, '.': 400}

# The second formant of these follows the sound after them. h takes all three.
FOLLOW = ('k', 'g', 'h')

# A noise: its formants (Hz, width, level), and the part that goes round them
NOISES = {
    'p': ([(900, 700, .9)], .25), 't': ([(3500, 700, .5), (4700, 900, .9)], .1), 'k': ([(1700, 260, 1.), (3600, 800, .3)], .05),
    'f': ([(1500, 1500, .15), (6500, 3000, .3)], .5), 'th': ([(1500, 1500, .1), (5600, 1800, .5)], .4),
    's': ([(4900, 700, .5), (6100, 1200, .8)], .02), 'sh': ([(2650, 300, .9), (3400, 350, .7), (4500, 700, .5)], .03)}
KINDS = [None] + list(NOISES)


def resonator(f, b):
    r = math.exp(-math.pi * b / RATE)
    c1, c2 = 2 * r * math.cos(2 * math.pi * f / RATE), -r * r
    return 1 - c1 - c2, c1, c2


def response(f, b, z):
    a, c1, c2 = resonator(f, b)
    return a / (1 - c1 * z - c2 * z * z)


def strengths(g):
    """How strong each formant comes out of Klatt's cascade at its own frequency."""
    if not g.voice and not g.breath:
        return [0, 0, 0]
    out = []
    for k, f in enumerate((270 if g.nasal else g.f1, g.f2, g.f3)):
        z = cmath.exp(-2j * math.pi * f / RATE)
        h = (1 - z) / (1 - .978 * z) ** 2 * .0005
        if g.nasal:
            h *= response(270, 100, z) / response(450, 100, z)
        for f_, b in zip((g.f1, g.f2, g.f3, 3300, 3850, 4900), (g.b1, g.b2, g.b3, 260, 250, 900)):
            h *= response(f_, b, z)
        out.append(min(255, round(abs(h) * 48 * (100 if g.nasal and not k else (g.b1, g.b2, g.b3)[k]))))
    return out


def level(v):
    return min(255, round(v * 255))


def steps(ms):
    return max(1, round(ms * RATE / 1000 / STEP))


def reach(ms):
    """In quarters of a step. A glide is a little shorter than the segment asks."""
    return min(255, round(.7 * ms * RATE / 1000 / STEP * 4))


def unit(hz):
    return round(hz / UNIT)


def record(g):
    f1 = 270 if g.nasal else g.f1
    return [steps(g.ms * PACE), unit(f1), unit(g.f2), unit(g.f3), *strengths(g), level(g.voice), level(g.breath),
            KINDS.index(g.kind), round(g.noise * 90), reach(g.reach)]


def follows(name, after):
    """The segments of k, g or h before another sound."""
    v = SOUNDS[after][0]
    out = []
    for g in SOUNDS[name]:
        g = g._replace(f2=v.f2, f3=v.f3, f1=v.f1) if name == 'h' else g._replace(f2=min(2300, v.f2 + 150), f3=v.f3)
        out.append(g)
    return out


def waves():
    """A ring of a formant after one pulse, for each frequency. 127 is silence."""
    out = bytearray()
    for n in range(WAVES):
        f = LOW * (HIGH / LOW) ** (n / (WAVES - 1))
        for t in range(WAVE):
            out.append(127 + round(127 * math.exp(-math.pi * (55 + f * .045) * t / RATE) * math.sin(2 * math.pi * f * t / RATE)))
    return bytes(out)


def wave_of(f):
    return min(WAVES - 1, max(0, round((WAVES - 1) * math.log(max(f, 1) / LOW) / math.log(HIGH / LOW))))


def noises():
    some = random.Random(1983)
    out = bytearray()
    for poles, round_ in NOISES.values():
        x = [some.uniform(-1, 1) for _ in range(NOISE + 201)]
        y = [round_ * v for v in x]
        for n, (f, b, g) in enumerate(poles):
            _, c1, c2 = resonator(f, b)
            k = 1 - math.exp(-2 * math.pi * b / RATE)
            o, y1, y2 = [], 0., 0.
            for v in x:
                y1, y2 = k * v + c1 * y1 + c2 * y2, y1
                o.append(y1)
            mean = sum(o) / len(o)
            power = math.sqrt(sum((v - mean) ** 2 for v in o) / len(o))
            y = [a + (-g if n & 1 else g) * v / power for a, v in zip(y, o)]
        y = [b - a for a, b in zip(y, y[1:])][-NOISE:]
        mean = sum(y) / NOISE
        power = math.sqrt(sum((v - mean) ** 2 for v in y) / NOISE)
        out += bytes(127 + max(-127, min(127, round(v / power * 36))) for v in y)
    return bytes(out)


def rows(f, values, width=20):
    for k in range(0, len(values), width):
        f.write('    ' + ', '.join(map(str, values[k:k + width])) + ',\n')


def tables(folder):
    names = list(SOUNDS)
    number = {n: k for k, n in enumerate(names)}
    number.update({a: number[b] for a, b in SAME.items()})
    segments, first = [], []
    for n in names:
        first.append(len(segments))
        segments += [record(g) for g in SOUNDS[n]]
    first.append(len(segments))
    follow = []
    for n in FOLLOW:
        for after in names:
            for g in follows(n, after):
                follow += [unit(g.f1), unit(g.f2), unit(g.f3), *strengths(g)]
    long_names = sorted((n for n in number if len(n) > 1), key=lambda n: (len(n), n))
    with open(os.path.join(folder, 'sp_say_tables.h'), 'w') as f:
        w = f.write
        w('/* Written by tools/sp_say.py. The voice is in that file. */\n')
        w(f'#define SOUNDS {len(names)}\n#define NO_SOUND 255\n')
        w('\n/* The sound of each letter from a to z. */\nstatic const uint8_t sp_say_letters[26] = {\n')
        rows(f, [number.get(chr(97 + k), 255) for k in range(26)])
        w('};\n\n/* The names of more than one letter: the letters, then 128 and the sound. 0 ends the table. */\n')
        w('static const uint8_t sp_say_names[] = {\n')
        for n in long_names:
            w('    ' + ', '.join(f"'{c}'" for c in n) + f', {128 + number[n]},\n')
        w('    0\n};\n\n/* The first segment of each sound, and one more for the end. */\nstatic const uint8_t sp_say_first[SOUNDS + 1] = {\n')
        rows(f, first)
        w('};\n\n/* steps, f1, f2, f3, a1, a2, a3, voice, breath, noise, noise level, reach */\n')
        w(f'#define SEGMENT {len(segments[0])}\nstatic const uint8_t sp_say_segments_of[] = {{\n')
        for s in segments:
            w('    ' + ', '.join(map(str, s)) + ',\n')
        w('};\n\n/* f1 to a3 of the segments of k, g and h before each sound. */\n')
        at = 0
        for n in FOLLOW:
            w(f'#define FOLLOW_{n.upper()} {at}\n#define SOUND_{n.upper()} {number[n]}\n#define SEGMENTS_{n.upper()} {len(SOUNDS[n])}\n')
            at += len(names) * len(SOUNDS[n]) * 6
        w('static const uint8_t sp_say_follow[] = {\n')
        rows(f, follow)
        w('};\n\n/* The first formant of a nasal is its hum. A pause after it glides from this. */\n')
        w(f'#define NASAL_HUM {unit(270)}\n#define NASAL_F1 {unit(480)}\n')
        w('\n/* Steps of the pauses. */\n')
        for name, sign in (('SHORT', "'"), ('SPACE', ' '), ('COMMA', ','), ('STOP', '.')):
            w(f'#define PAUSE_{name} {steps(PAUSES[sign])}\n')
        w(f'\n/* The wave of a frequency, for each half unit of {UNIT} Hz. */\n#define WAVE_OF_LAST 511\nstatic const uint8_t sp_say_wave_of[512] = {{\n')
        rows(f, [wave_of((k + .5) * UNIT / 2) for k in range(512)])
        w(f'}};\n#define WAVE_TOP {wave_of(3350)}\n')
    for name, data in (('waves', waves()), ('noises', noises())):
        with open(os.path.join(folder, f'sp_say_{name}.bin'), 'wb') as f:
            f.write(data)
    print(f'{len(names)} sounds, {len(segments)} segments: sp_say_tables.h, sp_say_waves.bin, sp_say_noises.bin in {folder}')


def main():
    p = argparse.ArgumentParser(description='Makes the tables of the speech folder from its voice.')
    p.add_argument('command', choices=['tables'])
    p.add_argument('--out', default=os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src', 'speech'))
    tables(p.parse_args().out)


if __name__ == '__main__':
    main()
