# SPDX-License-Identifier: AGPL-3.0-only
"""Cross-check the app's WAV and JSON exports with libsndfile 1.2 and RIFF."""
import ctypes as c
from ctypes.util import find_library
import json
from pathlib import Path
import struct
import sys

sf = c.CDLL(find_library("sndfile") or "libsndfile.so.1")
P, I, U, L = c.c_void_p, c.c_int, c.c_uint32, c.c_int64

class Info(c.Structure):
    _fields_ = [("frames", L), ("rate", I), ("channels", I), ("format", I), ("sections", I), ("seekable", I)]

class Cue(c.Structure):
    _fields_ = [("id", U), ("pos", U), ("fcc", U), ("chunk", U), ("block", U), ("frame", U), ("name", c.c_char * 256)]

class Cues(c.Structure):
    _fields_ = [("count", U), ("cues", Cue * 100)]

sf.sf_open.argtypes = [c.c_char_p, I, c.POINTER(Info)]
sf.sf_open.restype = P
sf.sf_command.argtypes = [P, I, P, I]
sf.sf_readf_float.argtypes = [P, P, L]
sf.sf_readf_float.restype = L
sf.sf_close.argtypes = [P]

def chunks(b):
    pos = 0
    while pos < len(b):
        tag, n = struct.unpack_from("<4sI", b, pos)
        pos += 8
        yield tag, b[pos:pos+n]
        pos += n + (n & 1)
    assert pos == len(b)

def read(filename, sidecar, code):
    info, count, cues = Info(), U(), Cues()
    ptr = sf.sf_open(bytes(filename), 0x10, c.byref(info))
    assert ptr, filename
    try:
        assert (info.frames, info.rate, info.channels) == (sidecar["frames"], 48000, 1)
        assert info.format & 65535 == code
        assert sf.sf_command(ptr, 0x10CD, c.byref(count), c.sizeof(count))
        assert count.value == len(sidecar["regions"]) <= 100
        assert sf.sf_command(ptr, 0x10CE, c.byref(cues), c.sizeof(cues))
        assert cues.count == count.value
        samples = (c.c_float * info.frames)()
        assert sf.sf_readf_float(ptr, samples, info.frames) == info.frames
    finally:
        sf.sf_close(ptr)
    data = filename.read_bytes()
    assert data[:4] == b"RIFF" and data[8:12] == b"WAVE"
    assert struct.unpack_from("<I", data, 4)[0] + 8 == len(data)
    blocks = dict(chunks(data[12:]))
    assert blocks[b"LIST"][:4] == b"adtl"
    labels, lengths = {}, {}
    for typ, value in chunks(blocks[b"LIST"][4:]):
        idx, = struct.unpack_from("<I", value)
        if typ == b"labl":
            labels[idx] = value[4:-1].decode("utf-8")
        elif typ == b"ltxt":
            lengths[idx], = struct.unpack_from("<I", value, 4)
    for i, entry in enumerate(sidecar["regions"]):
        cue = cues.cues[i]
        assert cue.id == i+1 and cue.frame == entry["start"] and cue.pos == cue.frame
        assert labels[cue.id] == entry["name"]
        assert lengths[cue.id] == entry["endExclusive"]-cue.frame
    print(f"{filename.name}: {count.value} independent cues, {info.frames} decoded frames, all labels and lengths match")
    return samples

def main(folder):
    for name in ("A", "B"):
        sidecar = json.loads((folder / f"{name}.json").read_text(encoding="utf-8"))
        pcm = read(folder / f"{name}.wav", sidecar, 3)
        f32 = read(folder / f"{name}-float.wav", sidecar, 6)
        assert max(abs(x-y) for x,y in zip(pcm,f32)) <= 2**-23

if __name__ == "__main__":
    main(Path(sys.argv[1]))
