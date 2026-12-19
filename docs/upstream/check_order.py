#!/usr/bin/env python3
"""Compare the two actual GLSL sort bodies as C++17. Run from a clone of the fork."""
import os
from pathlib import Path
import subprocess as sp
import tempfile

candidate = "cd84951cc5a6f7301f0cc245e1ceca8b7d974d58"
shader = "core/rend/vulkan/oit/oit_shaders.cpp"


def function(ref):
    s = sp.check_output(["git", "show", ref + ":" + shader], text=True, encoding="utf-8")
    a = s.index("int fillAndSortFragmentArray(ivec2 coords)")
    return s[a:s.index("\n}", a) + 2]


header = r"""
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <numeric>
#include <random>
#include <vector>
using uint = std::uint32_t;
constexpr uint EOL = ~0u;
struct ivec2 { int x, y; };
struct { uint pointers[1]; } abufferPointer;
struct { int viewportWidth = 1; } uniformBuffer;
struct Pixel { float depth; uint index, next; };
struct { Pixel pixels[128]; } PixelBuffer;
int MAX_PIXELS_PER_FRAGMENT;
std::array<uint, 64> pixel_list;
uint getPolyIndex(const Pixel& p) { return p.index; }
"""
main = r"""
int main() {
    std::mt19937 rng(0x2678);
    std::vector<uint> ids(128);
    std::iota(ids.begin(), ids.end(), 0u);
    int cases = 0;
    for (int cap : {1, 2, 4, 8, 16, 32, 64}) {
        MAX_PIXELS_PER_FRAGMENT = cap;
        for (int test = 0; test < 30000; ++test) {
            std::shuffle(ids.begin(), ids.end(), rng);
            int n = int(rng() % 129);
            abufferPointer.pointers[0] = n ? ids[0] : EOL;
            for (int i = 0; i < n; ++i) {
                auto& p = PixelBuffer.pixels[ids[i]];
                p.next = i + 1 == n ? EOL : ids[i+1];
                p.index = uint(rng());
                switch (test % 7) {
                case 0: p.depth = float(i); break;
                case 1: p.depth = -float(i); break;
                case 2: p.depth = 1; break;
                case 3: p.depth = float(rng() % 5); p.index %= 3; break;
                case 4: p.depth = i % 2 ? -0.f : +0.f; p.index = 3; break;
                case 5: p.depth = (i % 2 ? 1.f : -1.f) * std::numeric_limits<float>::infinity(); break;
                default: p.depth = float(rng()) / float(rng.max()); break;
                }
            }
            auto expected = std::vector<uint>(ids.begin(), ids.begin() + std::min(n, cap));
            std::stable_sort(expected.begin(), expected.end(), [](uint a, uint b) {
                auto x = PixelBuffer.pixels[a], y = PixelBuffer.pixels[b];
                return x.depth < y.depth || (x.depth == y.depth && x.index < y.index);
            });
            for (auto run : {before, after}) {
                pixel_list.fill(EOL);
                int count = run({0, 0});
                if (count != int(expected.size()) ||
                    !std::equal(expected.begin(), expected.end(), pixel_list.begin()) ||
                    !std::all_of(pixel_list.begin() + count, pixel_list.end(), [](uint i){return i == EOL;})) {
                    std::printf("Mismatch cap=%d test=%d n=%d\n", cap, test, n);
                    return 1;
                }
            }
            ++cases;
        }
    }
    std::printf("%d cases passed (parent, candidate and stable reference)\n", cases);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    source = header
    for ref, name in [(candidate + "^", "before"), (candidate, "after")]:
        source += "\n" + function(ref).replace("fillAndSortFragmentArray", name) + "\n"
    (path / "order.cpp").write_text(source + main, encoding="utf-8")
    exe = path / ("order.exe" if os.name == "nt" else "order")
    if os.name == "nt" and "CXX" not in os.environ:
        cmd = ["cl", "/nologo", "/O2", "/EHsc", "/std:c++17", "/fp:strict", "order.cpp"]
    else:
        cmd = [os.getenv("CXX", "c++"), "-std=c++17", "-O2", "order.cpp", "-o", str(exe)]
    sp.run(cmd, check=True, cwd=path)
    sp.run([str(exe)], check=True, cwd=path)
