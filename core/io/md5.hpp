// =============================================================================
// md5.hpp — MD5 (RFC 1321) de um arquivo ou de um texto, só para PROVENIÊNCIA
// -----------------------------------------------------------------------------
// Usado pelo genese-evolve para gravar no config.txt o md5 do PRÓPRIO executável
// (/proc/self/exe): assim cada rodada diz com que binário foi feita (docs/AUDITORIA_FASE3,
// G4). NÃO é criptografia nem entra na simulação: não há nenhuma relação com o resultado
// da evolução. Implementação direta do RFC, em inteiros de 32 bits (determinística).
// =============================================================================
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

namespace genese {

class Md5 {
public:
    Md5() { reset(); }

    /// Acrescenta `n` bytes.
    void update(const unsigned char* data, size_t n) {
        for (size_t i = 0; i < n; ++i) {
            buf_[fill_++] = data[i];
            if (fill_ == 64) { block(buf_); fill_ = 0; }
        }
        bytes_ += n;
    }
    void update(const std::string& s) { update(reinterpret_cast<const unsigned char*>(s.data()), s.size()); }

    /// Termina e devolve os 32 caracteres hexadecimais (minúsculos).
    std::string hex() {
        const uint64_t bits = bytes_ * 8;
        const unsigned char one = 0x80, zero = 0;
        update(&one, 1);
        while (fill_ != 56) update(&zero, 1);
        unsigned char len[8];
        for (int i = 0; i < 8; ++i) len[i] = static_cast<unsigned char>(bits >> (8 * i));
        update(len, 8);
        char out[33];
        const uint32_t w[4] = {a_, b_, c_, d_};
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 4; ++k) std::snprintf(out + 8 * i + 2 * k, 3, "%02x", (w[i] >> (8 * k)) & 0xff);
        return std::string(out, 32);
    }

    /// md5 de um arquivo ("" se não conseguir abrir).
    static std::string ofFile(const std::string& path) {
        std::FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return "";
        Md5 m;
        unsigned char chunk[65536];
        size_t n;
        while ((n = std::fread(chunk, 1, sizeof chunk, f)) > 0) m.update(chunk, n);
        std::fclose(f);
        return m.hex();
    }
    static std::string ofText(const std::string& s) { Md5 m; m.update(s); return m.hex(); }

private:
    void reset() { a_ = 0x67452301u; b_ = 0xefcdab89u; c_ = 0x98badcfeu; d_ = 0x10325476u; fill_ = 0; bytes_ = 0; }
    static uint32_t rotl(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }

    /// Um bloco de 64 bytes: 64 passos em 4 rodadas (F, G, H, I do RFC 1321 §3.4).
    void block(const unsigned char* p) {
        static const uint32_t K[64] = {
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
            0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
            0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
            0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
            0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
            0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
            0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
        static const int S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
                                  5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
                                  4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
                                  6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
        uint32_t M[16];
        for (int i = 0; i < 16; ++i)
            M[i] = static_cast<uint32_t>(p[4 * i]) | (static_cast<uint32_t>(p[4 * i + 1]) << 8) |
                   (static_cast<uint32_t>(p[4 * i + 2]) << 16) | (static_cast<uint32_t>(p[4 * i + 3]) << 24);
        uint32_t a = a_, b = b_, c = c_, d = d_;
        for (int i = 0; i < 64; ++i) {
            uint32_t f;
            int g;
            if (i < 16) { f = (b & c) | (~b & d); g = i; }
            else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) % 16; }
            else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) % 16; }
            else { f = c ^ (b | ~d); g = (7 * i) % 16; }
            const uint32_t tmp = d;
            d = c;
            c = b;
            b = b + rotl(a + f + K[i] + M[g], S[i]);
            a = tmp;
        }
        a_ += a; b_ += b; c_ += c; d_ += d;
    }

    uint32_t a_, b_, c_, d_;
    unsigned char buf_[64];
    size_t fill_;
    uint64_t bytes_;
};

}  // namespace genese
