#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
// Motor puro (sin JUCE). Se ejecuta fuera del hilo de audio.
namespace vp {
struct Stereo { std::vector<float> l, r; };
struct Backverb {
    bool inside = false;            // false: crescendo previo; true: dentro del bloque
    float lengthBeats = 4.0f, size = 0.6f, tone = 0.5f, level = 0.8f;
    float tremoloBeats = 0.0f;      // 0 = apagado
};

// Reverb: 8 peines amortiguados + 2 pasa-todo
inline std::vector<float> reverb(const std::vector<float>& in, double sr, double rt60,
                                 float tone, double spread) {
    static const double comb[] = {29.7, 37.1, 41.1, 43.7, 31.3, 34.9, 39.3, 46.1};
    std::vector<float> out(in.size(), 0.0f);
    const float damp = 0.8f * (1.0f - tone);
    for (double ms : comb) {
        std::vector<float> d(std::max<size_t>(1, size_t((ms + spread) * sr / 1000)), 0.0f);
        const float g = float(std::pow(10.0, -3.0 * (d.size() / sr) / rt60));
        float lp = 0; size_t p = 0;
        for (size_t i = 0; i < in.size(); ++i) {
            const float y = d[p];
            lp = y + damp * (lp - y);
            d[p] = in[i] + g * lp;
            out[i] += y * 0.125f;
            p = (p + 1) % d.size();
        }
    }
    for (double ms : {5.0, 1.7}) {
        std::vector<float> d(size_t((ms + spread * 0.1) * sr / 1000), 0.0f);
        size_t p = 0;
        for (float& s : out) {
            const float z = d[p], v = s + 0.5f * z;
            d[p] = v; s = z - 0.5f * v;
            p = (p + 1) % d.size();
        }
    }
    return out;
}

inline float peak(const float* x, size_t n) {
    float m = 0; for (size_t i = 0; i < n; ++i) m = std::max(m, std::abs(x[i])); return m;
}

// Modifica "audio" (captura completa) aplicando un evento [start, start+len)
inline void apply(Stereo& audio, size_t start, size_t len, double sr, double bpm,
                  const Backverb& p) {
    const size_t total = audio.l.size();
    if (start >= total) return;
    len = std::min(len, total - start);
    if (len < 16 || bpm <= 0) return;
    const double beat = 60.0 / bpm * sr;
    const size_t tail = p.inside ? 0 : size_t(p.lengthBeats * beat);
    if (!p.inside && tail < 16) return;

    std::vector<float> rev(len + tail, 0.0f);
    for (size_t i = 0; i < len; ++i)
        rev[i] = 0.5f * (audio.l[start + len - 1 - i] + audio.r[start + len - 1 - i]);
    const float ref = peak(rev.data(), len);
    const double rt60 = (p.inside ? len : tail) / sr * (0.4 + 1.6 * p.size);
    Stereo wet { reverb(rev, sr, rt60, p.tone, 0.0), reverb(rev, sr, rt60, p.tone, 1.1) };

    const size_t outLen = p.inside ? len : tail;
    const size_t from = p.inside ? 0 : len;          // cola posterior en tiempo invertido
    const float norm = std::max(peak(wet.l.data() + from, outLen), peak(wet.r.data() + from, outLen));
    if (norm < 1.0e-9f) return;                      // silencio
    const float gain = ref / norm * p.level;
    const size_t fade = std::min<size_t>(size_t(0.005 * sr), outLen / 2);
    const size_t dest = p.inside ? start : (start >= tail ? start - tail : 0);
    const size_t skip = p.inside || start >= tail ? 0 : tail - start;   // no cabe antes

    for (size_t i = skip; i < outLen; ++i) {
        const size_t o = dest + i - skip, src = from + outLen - 1 - i;
        const float edge = std::min(1.0f, float(std::min(i - skip, outLen - 1 - i)) / float(std::max<size_t>(fade, 1)));
        float g = gain * edge;
        if (p.tremoloBeats > 0)
            g *= float(0.5 + 0.5 * std::cos(6.283185307 * i / (p.tremoloBeats * beat)));
        const float dry = p.inside ? 1.0f - edge : 1.0f;
        audio.l[o] = audio.l[o] * dry + wet.l[src] * g;
        audio.r[o] = audio.r[o] * dry + wet.r[src] * g;
    }
}
}
