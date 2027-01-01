# Third party

## anvil and the launcher fonts

https://github.com/maluramichael/anvil (Apache-2.0), fetched by the build at the tag in `CMakeLists.txt`. The launcher
links its `anvil::launcher` and `anvil::launcher_ui`, which embed the Archivo fonts, SIL Open Font License 1.1. The
license text ships beside the launcher as `OFL-Archivo.txt` (from anvil, `third_party/archivo/OFL.txt`).

## RoboRumbleAP

https://github.com/Crownmuri/RoboRumbleAP, read at commit 145fcb1.

`tools/oracle/ddraw.cpp` follows the approach of `patch/src/ddwin.c`: DirectDraw is replaced by objects in
plain memory, and a flip swaps the buffers. The knowledge of which calls the original makes comes from there.

```
MIT License

Copyright (c) 2026 Crownmuri

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## FFmpeg

https://ffmpeg.org, version 7.1.1. Copyright (c) 2009 Maxim Poliakovski (`libavcodec/indeo5.c`, `indeo5data.h`,
`ivi.c`, `ivi.h`), Copyright (c) 2009-2011 Maxim Poliakovski (`ivi_dsp.c`). License: GNU Lesser General Public
License 2.1 or later (https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html).

`engine/assets/indeo5.cpp` is our own Indeo 5 decoder, written after the description of the bitstream that these
files give. `engine/assets/indeo5_tables.h` holds constants of the format (run/value maps, quantization tables)
with the values taken from them. No FFmpeg file is in the repository and nothing of FFmpeg is linked.

The `ffmpeg` program is also the reference of the video tests: `tools/video_ref.py` runs it on your own copy of the
game, and only its checksums are committed (`tests/video_ref.h`).

## stb_vorbis

https://github.com/nothings/stb, `stb_vorbis.c`, part of anvil (`third_party/stb/stb_vorbis.c` there) and built as
`anvil::vorbis`. It decodes the music (`engine/platform/music.cpp`). Public domain or, at your choice, the MIT License,
which is taken here:

```
Copyright (c) 2017 Sean Barrett

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
