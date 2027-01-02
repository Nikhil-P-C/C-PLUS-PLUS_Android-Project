//
// Created by LENOVO on 02-01-2027.
//
#include "level/BrontosNeck.h"
#include <algorithm>
#include <cmath>

namespace BrontosNeck {
    namespace {
        constexpr float PI = 3.14159265358979f;
        constexpr int SEG = 50;
        struct V { float x, y; };

        // palettes of the source script
        constexpr uint32_t K0 = 0xFF100F16u;
        constexpr uint32_t BELLY[9] = {0xFF15121A,0xFF2D2426,0xFF4A3631,0xFF674F3C,0xFF906C4D,0xFFB69265,0xFFD9B882,0xFFEED7A7,0xFFFFF5D8};
        constexpr uint32_t HIDE[3][9] = {
                {0xFF0F1118,0xFF171B23,0xFF263035,0xFF3A4747,0xFF53615A,0xFF788067,0xFF9FA077,0xFFCDC08F,0xFFFFDDA5},
                {0xFF101018,0xFF221C23,0xFF35292B,0xFF543B33,0xFF785242,0xFF9E7052,0xFFC7905A,0xFFEBBE7D,0xFFFFF2BD},
                {0xFF0E1015,0xFF181A1C,0xFF282D29,0xFF3B4639,0xFF576148,0xFF81845F,0xFFA59D73,0xFFD5BD87,0xFFF9DDA8}};

        float sat(float v) { return std::max(0.0f, std::min(1.0f, v)); }
        float mix(float a, float b, float t) { return a + (b - a) * t; }
        float ease(float v) { v = sat(v); return v * v * (3.0f - 2.0f * v); }
        V between(V a, V b, float t) { return {mix(a.x, b.x, t), mix(a.y, b.y, t)}; }
        V bez(float v, V a, V b, V c, V e) {
            const float u = 1.0f - v, k0 = u*u*u, k1 = 3*u*u*v, k2 = 3*u*v*v, k3 = v*v*v;
            return {k0*a.x + k1*b.x + k2*c.x + k3*e.x, k0*a.y + k1*b.y + k2*c.y + k3*e.y};
        }

        void spine(int i, float x, float y, float t, float low, float slump, V (&out)[SEG]) {
            const float X = pitX(i), Y = FLOOR - 45 - 25 * (i % 2), d = i == 0 ? 1.0f : -1.0f;
            const float a = t * 0.0014f + i * 2.1f;
            const float length = (X - x) * d;
            const float turn = ease((length - 8) / 165);
            // two cubic arcs share a horizontal tangent above the rear neck anchor
            const float crest = std::max(35.0f, std::min(y - 37, Y - 50) - turn * 26 - low * 51 + 6 * std::cos(a));
            const float ridge = mix(x, X, 0.39f) - d * (42 * (1 - turn) + 9 * std::sin(a));
            const float span = 42 + std::max(0.0f, length) * 0.20f;
            const float edge = std::min(88.0f, std::max(10.0f, d == 1 ? x : 799 - x));
            const V root{X, FLOOR + 6}, tip{x, y};
            auto loc = [&](float z) {
                const V mid{ridge, crest};
                if (z <= 0.5f) return bez(z * 2, root, {X, Y - 62}, {ridge + d * span, crest}, mid);
                return bez(z * 2 - 1, mid, {ridge - d * span * 1.2f, crest}, {x - d * edge, y - 9}, tip);
            };
            for (int j = 0; j < SEG; ++j) {
                const float z = (float)j / (SEG - 1);
                V q = loc(z);
                // a head travelling across its own root uncurls and reaches along the floor
                const float close = ease((134 - length) / 142);
                V mid{X - d * 78 + std::min(0.0f, length) * d * 0.025f, mix(FLOOR - 77, y - 54, 0.47f)};
                const float outward = ease((-length - 150) / 196);
                mid = between(mid, {X - d * 42, FLOOR - 42}, outward);
                const V start  = bez(z * 2, root, {X + 16 * d, mid.y - 77}, {mid.x, mid.y - 71}, mid);
                const V finish = bez(z * 2 - 1, mid, {mid.x, mid.y + 48}, {x - d * 46, y - 6}, tip);
                q = between(q, z <= 0.5f ? start : finish, close);
                const float flat = ease((-length - 30) / 115);
                q = between(q, bez(z, root, {X + 2 * d, FLOOR - 81}, {x - 98 * d, y - 18}, tip), flat);
                if (i == 1) {
                    const V m{std::max(x + 60, X + 52), y + 29 - 85 * low};
                    q = z <= 0.5f ? bez(z * 2, root, {X, mix(FLOOR, m.y, 0.78f)}, {m.x, m.y + 48}, m)
                                  : bez(z * 2 - 1, m, {m.x, m.y - 55}, {x + 28, y - 18 - 44 * low}, tip);
                    if (low > 0.1f) q = between(q, bez(z, root, {X + 28, FLOOR - 174}, {x + 86, y - 98}, tip), ease((low - 0.1f) / 0.8f));
                }
                if (i != 1 && low > 0.4f) {          // in foreshortening the slack disappears behind the lip of the shaft
                    const float near = ease((135 - length) / 115) * ease((185 + length) / 95) * ease((low - 0.4f) / 0.6f);
                    q = between(q, bez(z, {X, FLOOR + 51}, {X - d * 14, FLOOR - 61}, {x - d * 83, y - 54}, tip), near);
                }
                out[j] = between(q, {mix(X, x, z), mix(FLOOR + 3, y, z) - 13 * std::sin(z * PI)}, slump);
            }
        }

        // the few drawing calls the script uses, on a pixel buffer
        struct P { int x, y; };
        struct Pen {
            Image& im;
            P at(V v) const { return {(int)std::nearbyint(v.x) - im.x, (int)std::nearbyint(v.y) - im.y}; }
            void put(int x, int y, uint32_t c) const { if (x >= 0 && y >= 0 && x < im.w && y < im.h) im.pixels[(size_t)y * im.w + x] = c; }
            void bres(P a, P b, uint32_t c) const {
                const int dx = std::abs(b.x - a.x), dy = -std::abs(b.y - a.y), sx = a.x < b.x ? 1 : -1, sy = a.y < b.y ? 1 : -1;
                for (int err = dx + dy;;) {
                    put(a.x, a.y, c);
                    if (a.x == b.x && a.y == b.y) break;
                    const int e2 = 2 * err;
                    if (e2 >= dy) { err += dy; a.x += sx; }
                    if (e2 <= dx) { err += dx; a.y += sy; }
                }
            }
            void line(uint32_t c, std::initializer_list<V> pts, int width = 1) const {
                const V* prev = nullptr;
                for (const V& v : pts) {
                    if (prev) {
                        const P a = at(*prev), b = at(v);
                        bres(a, b, c);
                        if (width > 1) {
                            const bool steep = std::abs(b.y - a.y) > std::abs(b.x - a.x);
                            bres({a.x + steep, a.y + !steep}, {b.x + steep, b.y + !steep}, c);
                        }
                    }
                    prev = &v;
                }
            }
            void poly(uint32_t c, const V* pts, int n) const {
                P q[2 * SEG];
                int y0 = im.h, y1 = 0;
                for (int i = 0; i < n; ++i) { q[i] = at(pts[i]); y0 = std::min(y0, q[i].y); y1 = std::max(y1, q[i].y); }
                float xs[2 * SEG];
                for (int y = std::max(y0, 0); y <= std::min(y1, im.h - 1); ++y) {
                    int m = 0;
                    for (int i = 0; i < n; ++i) {
                        const P a = q[i], b = q[(i + 1) % n];
                        if ((a.y <= y && b.y > y) || (b.y <= y && a.y > y))
                            xs[m++] = a.x + (float)(y - a.y) * (b.x - a.x) / (float)(b.y - a.y);
                    }
                    std::sort(xs, xs + m);
                    for (int i = 0; i + 1 < m; i += 2)
                        for (int x = (int)std::ceil(xs[i] - 0.01f); x <= (int)std::floor(xs[i + 1] + 0.01f); ++x) put(x, y, c);
                }
                for (int i = 0; i < n; ++i) bres(q[i], q[(i + 1) % n], c);
            }
            void poly(uint32_t c, std::initializer_list<V> pts) const { poly(c, pts.begin(), (int)pts.size()); }
            void disc(uint32_t c, V v, int r) const {
                const P o = at(v);
                for (int y = -r; y <= r; ++y)
                    for (int x = -r; x <= r; ++x)
                        if (x * x + y * y <= r * r + r) put(o.x + x, o.y + y, c);
            }
        };
    }

    void paint(int i, float px, float py, float ms, float low, float slump, Image& out) {
        const uint32_t* C = HIDE[i];
        const float d = i == 0 ? 1.0f : -1.0f;
        V v[SEG];
        spine(i, px, py, ms, low, slump, v);

        float minX = v[0].x, maxX = v[0].x, minY = v[0].y, maxY = v[0].y;
        for (const V& p : v) { minX = std::min(minX, p.x); maxX = std::max(maxX, p.x); minY = std::min(minY, p.y); maxY = std::max(maxY, p.y); }
        out.x = (int)std::floor(minX) - 34;
        out.y = (int)std::floor(minY) - 34;
        out.w = std::clamp((int)std::ceil(maxX) + 34 - out.x, 1, 1024);
        out.h = std::clamp(std::min((int)std::ceil(maxY) + 34, (int)FLOOR + 2) - out.y, 1, 512);   // nothing below the floor
        out.pixels.assign((size_t)out.w * out.h, 0u);

        V edge[SEG];                                             // per point: the half-width vector across the neck
        for (int j = 0; j < SEG; ++j) {
            const V a = v[std::max(0, j - 1)], e = v[std::min(SEG - 1, j + 1)];
            const float L = std::max(0.1f, std::hypot(e.x - a.x, e.y - a.y));
            const float r = (23 - 7 * std::pow((float)j / (SEG - 1), 1.4f) + std::sin(j * 0.57f) * 0.64f) * -d;
            edge[j] = {(a.y - e.y) * r / L, (e.x - a.x) * r / L};
        }
        auto point = [&](int j, float z) {
            j = std::clamp(j, 0, SEG - 1);
            return V{v[j].x + edge[j].x * z, v[j].y + edge[j].y * z};
        };
        const Pen p{out};
        for (int j = 1; j < SEG - 1; ++j)
            if (std::hypot(v[j + 1].x - v[j - 1].x, v[j + 1].y - v[j - 1].y) < 4) {
                const int r = (int)std::nearbyint(22 - 7 * std::pow((float)j / (SEG - 1), 1.4f));
                p.disc(K0, v[j], r + 1);
                p.disc(C[2], v[j], r);
            }
        const int sections[3][2] = {{0, 20}, {20, 35}, {35, SEG - 1}};
        for (const auto& s : sections) {
            const int start = s[0], end = s[1];
            auto stripe = [&](uint32_t col, float l, float h) {
                V q[2 * SEG];
                int n = 0;
                for (int j = start; j <= end; ++j) q[n++] = point(j, l);
                for (int j = end; j >= start; --j) q[n++] = point(j, h);
                p.poly(col, q, n);
            };
            stripe(K0, -1.08f, 1.08f);   stripe(C[1], -1, 1);          stripe(C[2], -0.91f, 0.84f);
            stripe(C[3], -0.77f, 0.34f); stripe(C[4], -0.72f, -0.29f); stripe(BELLY[3], 0.47f, 0.81f);
            stripe(BELLY[4], 0.51f, 0.61f);
            for (int j = std::max(start, 2); j < std::min(end, 48); ++j) {
                if (j % 3 != 2) p.line(C[5], {point(j, -0.8f), point(j + 1, -0.77f)});
                if (j % 4 == 0) {                                     // back spikes
                    p.poly(C[1], {point(j - 1, -0.88f), point(j - 1, -1.29f), point(j + 1, -0.88f)});
                    p.line(BELLY[4], {point(j - 1, -1.29f), point(j + 1, -1)});
                }
                if (j % 6 == 1) {                                     // large scales
                    p.poly(C[2], {point(j - 1, -0.85f), point(j + 1, -0.81f), point(j + 2, -0.48f), point(j + 1, 0.2f), point(j, 0.05f)});
                    p.line(C[4], {point(j - 1, -0.69f), point(j, -0.52f), point(j, 0.02f)});
                }
                if (j % 3) {                                          // belly plates
                    p.line(C[1], {point(j, 0.24f), point(j + 1, 0.51f), point(j, 0.85f)});
                    p.line(BELLY[5], {point(j, 0.61f), point(j, 0.78f)});
                }
                for (int k = 0; k < 2; ++k) {                         // speckles
                    const float z = 0.38f * std::sin((float)(j * 13 + k * 8));
                    p.line(C[k ? 4 : 2], {point(j, z), point(j, z + 0.1f)}, j % 4 == 1 ? 2 : 1);
                }
            }
        }
    }
}
