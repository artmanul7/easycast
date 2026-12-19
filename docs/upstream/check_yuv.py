#!/usr/bin/env python3
"""Compare EasyCast YUV422 and row selection with the generic conversion using C++17. Run from a clone of the fork."""
import os
from pathlib import Path
import subprocess as sp
import tempfile

release = "b6ae933549ea1b6d91a37a828fe60f971552a838"


def code(file):
    return sp.check_output(["git", "show", release + ":core/rend/" + file],
                           text=True, encoding="utf-8")


generic = code("texconv.cpp")
upload = code("vulkan/texture.cpp")
a = generic.rindex("template<typename Packer>", 0, generic.index("inline static u32 YUV422("))
b = generic.index("\n}", a) + 2
c = upload.index("static void convertYuvRows(")
d = upload.index("\n}", c) + 2
e = upload.index("while (first < end && !memcmp", d)
f = upload.index("if (first == end)", e)

header = r"""
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <vector>
using u8 = std::uint8_t;
using u32 = std::uint32_t;
using s32 = std::int32_t;
struct RGBA {
    static u32 pack(u32 r, u32 g, u32 b, u32 a) {
        return r | (g << 8) | (b << 16) | (a << 24);
    }
};
"""
main = r"""
int main() {
    for (int u = 0; u < 256; ++u)
    for (int v = 0; v < 256; ++v)
    for (int y = 0; y < 256; ++y) {
        u8 input[] = {u8(u), u8(y), u8(v), u8(255-y)};
        u8 rgba[8] = {};
        convertYuvRows(input, rgba, 2);
        for (int i = 0; i < 2; ++i) {
            u8 *p = rgba + i * 4;
            if (RGBA::pack(p[0], p[1], p[2], p[3]) != YUV422<RGBA>(input[1 + 2*i], u, v)) {
                std::printf("Mismatch y=%d u=%d v=%d lane=%d\n", y, u, v, i);
                return 1;
            }
        }
    }
    int checks = 0;
    for (u32 pitch : {32u, 640u, 1024u})
    for (u32 rows : {1u, 2u, 13u, 240u, 256u}) {
        std::vector<u8> original(rows * pitch, 0x55);
        std::vector<u8> next = original;
        const u8 *prev = original.data(), *src = next.data();
        for (u32 start = 0; start <= rows; ++start) {
            for (u32 last = start; last <= rows; ++last) {
                if (start != last) {
                    next[start * pitch] ^= 1;
                    next[last * pitch - 1] ^= 2;
                }
                u32 first = 0, end = rows;
                // Scans from Texture::updatePlanarYuv
                @SCAN@
                if (start == last ? first != end : (first != start || end != last)) {
                    std::printf("Wrong bounds %u..%u at pitch %u\n", start, last, pitch);
                    return 1;
                }
                if (start != last) {
                    next[start * pitch] ^= 1;
                    next[last * pitch - 1] ^= 2;
                }
                ++checks;
            }
        }
    }
    std::printf("16777216 YUV triples per lane and %d row ranges passed\n", checks);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    source = "\n".join([header, generic[a:b], upload[c:d], main.replace("@SCAN@", upload[e:f])])
    (path / "yuv.cpp").write_text(source, encoding="utf-8")
    exe = path / ("yuv.exe" if os.name == "nt" else "yuv")
    if os.name == "nt" and "CXX" not in os.environ:
        cmd = ["cl", "/nologo", "/O2", "/EHsc", "/std:c++17", "/fp:strict", "yuv.cpp"]
    else:
        cmd = [os.getenv("CXX", "c++"), "-std=c++17", "-O2", "yuv.cpp", "-o", str(exe)]
    sp.run(cmd, check=True, cwd=path)
    sp.run([str(exe)], check=True, cwd=path)
