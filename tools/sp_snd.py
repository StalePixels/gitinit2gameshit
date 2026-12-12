#!/usr/bin/env python3
"""sp_snd.py: converts WAV files into samples for the sound folder's player.

The output is headerless: one byte per sample, 8-bit unsigned (128 is
silence), mono, at the rate given with --rate. Read docs/tools.md
("sp.py snd") for the command and docs/sound.md for the player.

Python 3.9 or later, standard library only. The WAV reader is here.

Use it as "sp.py snd COMMAND ..." or run it on its own:
"python3 sp_snd.py COMMAND ...". main(argv) returns the exit status.
"""

import argparse
import math
import os
import struct
import sys

# The zxnDMA prescaler clock: a prescaler p plays CLOCK / p samples a second.
CLOCK = 875000
RATE_MIN = (2 * CLOCK + 510) // 511      # the lowest rate whose nearest prescaler is 255
RATE_MAX = CLOCK                         # prescaler 1
PLAY_MAX = 65535                         # the most samples sp_snd_play takes

FMT_PCM = 1
FMT_FLOAT = 3
FMT_EXTENSIBLE = 0xFFFE


class SndError(Exception):
    """An error with a message for the user. main() prints it, without a traceback."""


# ---------------------------------------------------------------------------
# WAV
# ---------------------------------------------------------------------------

class Wav:
    """A WAV file read into mono samples, each a float from -1.0 to 1.0."""

    def __init__(self, rate, channels, bits, kind, samples):
        self.rate = rate
        self.channels = channels
        self.bits = bits
        self.kind = kind            # "PCM" or "float"
        self.samples = samples


def read_wav(path):
    try:
        with open(path, "rb") as f:
            data = f.read()
    except OSError as e:
        raise SndError("cannot read %s: %s" % (path, e.strerror or e))
    if len(data) < 12 or data[0:4] != b"RIFF" or data[8:12] != b"WAVE":
        raise SndError("%s is not a WAV file (no RIFF WAVE header)" % path)
    fmt = None
    body = None
    pos = 12
    while pos + 8 <= len(data):
        cid = data[pos:pos + 4]
        size = struct.unpack_from("<I", data, pos + 4)[0]
        chunk = data[pos + 8:pos + 8 + size]
        if cid == b"fmt ":
            fmt = chunk
        elif cid == b"data":
            body = chunk
        pos += 8 + size + (size & 1)
    if fmt is None or len(fmt) < 16:
        raise SndError("%s has no fmt chunk" % path)
    if body is None:
        raise SndError("%s has no data chunk" % path)
    tag, channels, rate, _, align, bits = struct.unpack_from("<HHIIHH", fmt, 0)
    if tag == FMT_EXTENSIBLE:
        if len(fmt) < 26:
            raise SndError("%s: the extensible fmt chunk is too short" % path)
        tag = struct.unpack_from("<H", fmt, 24)[0]
    if channels < 1 or rate < 1:
        raise SndError("%s: %d channels at %d Hz" % (path, channels, rate))
    if tag == FMT_PCM and bits in (8, 16, 24, 32):
        kind = "PCM"
    elif tag == FMT_FLOAT and bits in (32, 64):
        kind = "float"
    else:
        raise SndError("%s: format %d with %d bits a sample. Read: PCM with 8, 16, 24 or 32 bits, "
                       "float with 32 or 64 bits" % (path, tag, bits))
    width = bits // 8
    if align != width * channels:
        raise SndError("%s: block align %d, expected %d for %d channels of %d bits"
                       % (path, align, width * channels, channels, bits))
    frames = len(body) // align
    values = decode(body[:frames * align], kind, bits)
    if channels == 1:
        mono = values
    else:
        mono = [sum(values[i:i + channels]) / channels for i in range(0, len(values), channels)]
    return Wav(rate, channels, bits, kind, mono)


def decode(raw, kind, bits):
    """The samples of raw, interleaved, as floats from -1.0 to 1.0."""
    if kind == "float":
        code = "f" if bits == 32 else "d"
        return list(struct.unpack("<%d%s" % (len(raw) // (bits // 8), code), raw))
    if bits == 8:
        return [(b - 128) / 128.0 for b in raw]
    if bits == 16:
        return [v / 32768.0 for v in struct.unpack("<%dh" % (len(raw) // 2), raw)]
    if bits == 32:
        return [v / 2147483648.0 for v in struct.unpack("<%di" % (len(raw) // 4), raw)]
    out = []
    for i in range(0, len(raw), 3):
        v = raw[i] | (raw[i + 1] << 8) | (raw[i + 2] << 16)
        if v & 0x800000:
            v -= 0x1000000
        out.append(v / 8388608.0)
    return out


# ---------------------------------------------------------------------------
# Conversion
# ---------------------------------------------------------------------------

def resample(samples, rate_in, rate_out):
    """samples at rate_in as samples at rate_out.

    Output sample i stands for input position t = i * rate_in / rate_out.
    To a lower rate, it is the mean of the input samples from t up to the
    next output sample's position. To a higher rate, it is the straight
    line between the two input samples around t."""
    n = len(samples)
    if rate_in == rate_out or n == 0:
        return list(samples)
    count = n * rate_out // rate_in
    out = []
    if rate_out < rate_in:
        for i in range(count):
            a = i * rate_in // rate_out
            b = max(a + 1, min(n, (i + 1) * rate_in // rate_out))
            out.append(sum(samples[a:b]) / (b - a))
    else:
        for i in range(count):
            a, rem = divmod(i * rate_in, rate_out)
            f = rem / rate_out
            s0 = samples[a]
            s1 = samples[a + 1] if a + 1 < n else s0
            out.append(s0 + (s1 - s0) * f)
    return out


def to_u8(samples):
    """Floats from -1.0 to 1.0 as 8-bit unsigned bytes: v * 128 + 128, rounded, clamped to 0-255."""
    return bytes(max(0, min(255, int(math.floor(v * 128.0 + 128.5)))) for v in samples)


def prescaler(rate):
    """The prescaler of the rate nearest to rate: SP_SND_PRESCALER in sound.h."""
    return (CLOCK + rate // 2) // rate


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

def _rate(text):
    try:
        v = int(text, 0)
    except ValueError:
        raise argparse.ArgumentTypeError("%r is not a whole number of samples a second" % text)
    if not RATE_MIN <= v <= RATE_MAX:
        raise argparse.ArgumentTypeError("%d: the rate is %d to %d samples a second (prescaler 255 to 1)"
                                         % (v, RATE_MIN, RATE_MAX))
    return v


def cmd_convert(args, out):
    wav = read_wav(args.wav)
    path = args.out or os.path.splitext(args.wav)[0] + ".raw"
    if os.path.realpath(path) == os.path.realpath(args.wav):
        raise SndError("the output %s is the input file; give another --out" % path)
    out.append("read %s: %s, %d bits, %d channel%s at %d Hz, %d samples"
               % (args.wav, wav.kind, wav.bits, wav.channels, "" if wav.channels == 1 else "s",
                  wav.rate, len(wav.samples)))
    data = to_u8(resample(wav.samples, wav.rate, args.rate))
    if not data:
        raise SndError("%s is too short to give one sample at %d Hz" % (args.wav, args.rate))
    try:
        with open(path, "wb") as f:
            f.write(data)
    except OSError as e:
        raise SndError("cannot write %s: %s" % (path, e.strerror or e))
    p = prescaler(args.rate)
    out.append("wrote %s: %d samples, 8-bit unsigned mono at %d Hz" % (path, len(data), args.rate))
    out.append("prescaler %d (SP_SND_PRESCALER(%d)) plays them at %.0f Hz" % (p, args.rate, CLOCK / p))
    if len(data) > PLAY_MAX:
        out.append("note: %d samples; one sp_snd_play call plays at most %d" % (len(data), PLAY_MAX))


def build_parser(prog):
    parser = argparse.ArgumentParser(prog=prog, description="Converts WAV files into samples for the "
                                     "sound folder's player (docs/sound.md).")
    sub = parser.add_subparsers(metavar="COMMAND")
    p = sub.add_parser("convert", help="write 8-bit unsigned mono samples at a chosen rate from a WAV file",
                       description="Writes the samples of a WAV file as 8-bit unsigned mono bytes at --rate, "
                       "with no header.")
    p.add_argument("wav", metavar="WAV", help="WAV file: PCM with 8, 16, 24 or 32 bits, or float with 32 or 64 bits")
    p.add_argument("--rate", type=_rate, required=True, metavar="HZ",
                   help="samples a second of the output, %d to %d" % (RATE_MIN, RATE_MAX))
    p.add_argument("--out", metavar="FILE", help="output file (default: WAV with .raw)")
    p.set_defaults(handler=cmd_convert)
    return parser


def main(argv=None, prog="sp.py snd"):
    """Run one command. Returns 0 on success, 1 on an error, 2 on a usage error."""
    parser = build_parser(prog)
    try:
        args = parser.parse_args(argv)
    except SystemExit as e:              # --help, or a usage error
        return e.code if isinstance(e.code, int) else 0
    if not getattr(args, "handler", None):
        parser.print_help()
        return 2
    out = []
    try:
        args.handler(args, out)
    except (SndError, OSError) as e:
        for line in out:
            print(line)
        print("%s: error: %s" % (prog, e), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("%s: stopped" % prog, file=sys.stderr)
        return 130
    for line in out:
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], prog=os.path.basename(sys.argv[0])))
