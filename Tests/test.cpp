#include "../Source/Backverb.h"
#include <cassert>
#include <cstdio>
int main() {
    const double sr = 48000;
    for (bool inside : {false, true}) {
        vp::Stereo a { std::vector<float>(size_t(sr * 6), 0), std::vector<float>(size_t(sr * 6), 0) };
        const size_t start = size_t(sr * 3), len = size_t(sr * 0.5);
        for (size_t i = start; i < start + len; ++i) a.l[i] = a.r[i] = 0.5f * std::sin(i * 0.03f);
        const auto dry = a;
        vp::Backverb p; p.inside = inside;
        vp::apply(a, start, len, sr, 120, p);
        for (float s : a.l) assert(std::isfinite(s) && std::abs(s) <= 1.0f);
        const size_t tail = size_t(sr * 2);
        if (!inside) {   // crescendo antes, palabra intacta, nada despues
            assert(vp::peak(&a.l[start - tail / 4], tail / 4) > vp::peak(&a.l[start - tail], tail / 4));
            for (size_t i = start; i < a.l.size(); ++i) assert(a.l[i] == dry.l[i]);
            for (size_t i = 0; i < start - tail; ++i) assert(a.l[i] == 0);
        } else {         // solo cambia el bloque
            for (size_t i = 0; i < a.l.size(); ++i)
                if (i < start || i >= start + len) assert(a.l[i] == dry.l[i]);
            assert(a.l != dry.l);
        }
        std::printf("modo %s: OK\n", inside ? "dentro" : "antes");
    }
    // evento al principio de la captura (la cola no cabe) y silencio
    vp::Stereo b { std::vector<float>(4800, 0.1f), std::vector<float>(4800, 0.1f) };
    vp::apply(b, 100, 1000, sr, 120, {});
    vp::Stereo c { std::vector<float>(4800, 0), std::vector<float>(4800, 0) };
    vp::apply(c, 2000, 1000, sr, 120, {});
    assert(vp::peak(c.l.data(), c.l.size()) == 0);
    std::printf("casos limite: OK\n");
}
