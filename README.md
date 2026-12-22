# SrcBuffer

A frame buffer for AviSynth+ that is placed directly after a source filter. With `Prefetch`, many threads ask for frames
in changing order. Many source filters then seek and decode the same frames again, and some even return wrong frames.
SrcBuffer reads the source strictly forward, one frame after the other, and serves all threads from memory.

```
LoadPlugin("srcbuffer.dll")
FFVideoSource("clip.mkv").SrcBuffer().Prefetch(1)
# ... filters ...
Prefetch(8)
```

Put no `Prefetch` between the source and SrcBuffer. It works with any source filter, passes audio through unchanged,
runs on the CPU only and needs AviSynth+ 3.7.3 or newer.

## Parameters

`SrcBuffer(clip, int frames=24, int max_mb=1024, bool seek=true)`

| Parameter | Default | Meaning |
|---|---|---|
| `frames` | 24 | Number of frames kept at the start. It grows by itself when filters reach further back. |
| `max_mb` | 1024 | Upper limit for the kept frames in MB. At least 8 and at most 1000 frames are kept, whatever this value is. |
| `seek` | true | `true`: a request far away from the read position is one seek in the source. `false`: never skip frames; the frames in between are read, going back starts at frame 0 again. Slow for jumps, for sources that return wrong frames after a seek. |

Normally no parameter is needed.

## Limits

- There is one read position. A script that uses the same source at two distant places works, but still seeks between them.
- The kept frames are part of AviSynth's frame memory (`SetMemoryMax`).

## Build

```
cmake -S . -B build -G Ninja -DAVISYNTH_INCLUDE_DIR=<folder with avisynth.h>
cmake --build build
```

## Licence

GNU General Public License, version 2 or (at your option) any later version; see [LICENSE](LICENSE).
