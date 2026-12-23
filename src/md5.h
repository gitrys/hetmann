// MD5 nach RFC 1321, nur zum Erkennen der richtigen Spielfassung
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

inline std::string md5(std::string d) {
    static const int dreh[4][4] = {{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    uint64_t bits = (uint64_t)d.size() * 8;
    d += (char)0x80;
    while (d.size() % 64 != 56) d += '\0';
    for (int i = 0; i < 8; ++i) d += (char)(bits >> (8 * i));
    uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476}, k[64];
    for (int i = 0; i < 64; ++i) k[i] = (uint32_t)(std::fabs(std::sin(i + 1.0)) * 4294967296.0);
    for (size_t o = 0; o < d.size(); o += 64) {
        uint32_t w[16], a = h[0], b = h[1], c = h[2], e = h[3];
        for (int i = 0; i < 16; ++i) {
            const unsigned char *p = (const unsigned char *)&d[o + i * 4];
            w[i] = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
        }
        for (int i = 0; i < 64; ++i) {
            uint32_t f; int g;
            if (i < 16) { f = (b & c) | (~b & e); g = i; }
            else if (i < 32) { f = (e & b) | (~e & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = b ^ c ^ e; g = (3 * i + 5) % 16; }
            else { f = c ^ (b | ~e); g = (7 * i) % 16; }
            uint32_t t = a + f + k[i] + w[g];
            int r = dreh[i / 16][i % 4];
            a = e; e = c; c = b;
            b += t << r | t >> (32 - r);
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += e;
    }
    std::string r;
    char z[3];
    for (uint32_t x : h) for (int i = 0; i < 4; ++i) { snprintf(z, sizeof z, "%02x", (x >> (8 * i)) & 255); r += z; }
    return r;
}
