// PRISMA! - lista e artes que vem do PC (GPL-3.0). Tudo aqui trata os bytes como nao confiaveis.
#include "prisma_rede.hpp"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>

namespace prisma {

static const char* const LETRAS = "abcdefghijklmnopqrstuvwxyz0123456789-";

bool idValido(const std::string& id) { return !id.empty() && id.size() <= 100 && id.find_first_not_of(LETRAS) == std::string::npos; }

uint32_t numeroDoJogo(const std::string& id) {
    uint32_t h = 2166136261u;
    for (unsigned char c : id) h = (h ^ c) * 16777619u;
    h &= 0x7fffffffu;
    return h ? h : 1;
}

bool abrirCapa(const Data& png, const unsigned char*& dados, size_t& tamanho) {
    const size_t n = png.size();
    if (n < 24 || std::memcmp(png.bytes() + n - 8, "PRISMA01", 8) != 0) return false;
    uint64_t t = 0;
    for (int i = 7; i >= 0; i--) t = t << 8 | png.bytes()[n - 16 + i];
    if (t > n - 16) return false;
    tamanho = (size_t)t;
    dados = png.bytes() + n - 16 - tamanho;
    return true;
}

static bool nomeValido(const std::string& s) {
    for (const char* f : { "-capa.jpg", "-fundo.jpg", "-faixa.jpg", "-logo.png" }) {
        const size_t k = std::strlen(f);
        if (s.size() > k && s.compare(s.size() - k, k, f) == 0) return idValido(s.substr(0, s.size() - k));
    }
    return false;
}

static bool igual(const std::string& arq, const unsigned char* b, size_t n) {
    std::ifstream f(arq, std::ios::binary | std::ios::ate);
    if (!f || (size_t)f.tellg() != n) return false;
    f.seekg(0);
    std::vector<char> v(n);
    return f.read(v.data(), (std::streamsize)n) && std::memcmp(v.data(), b, n) == 0;
}

bool gravarArquivo(const std::string& arq, const unsigned char* b, size_t n) {
    const std::string t = arq + ".novo";
    {
        std::ofstream f(t, std::ios::binary | std::ios::trunc);
        if (!f.write((const char*)b, (std::streamsize)n) || !f.flush()) { f.close(); std::remove(t.c_str()); return false; }
    }
    std::remove(arq.c_str()); // no cartao do Switch o rename nao substitui
    return std::rename(t.c_str(), arq.c_str()) == 0;
}

bool gravarPacote(const Data& png, const std::string& marca, const std::string& pasta, std::vector<std::string>& mudaram) {
    const unsigned char* p = nullptr;
    size_t n = 0;
    if (!abrirCapa(png, p, n) || marca.size() != 24 || n < 24 || std::memcmp(p, marca.data(), 24) != 0) return false;
    const unsigned char* const fim = p + n;
    p += 24;
    auto ler = [&](uint32_t limite, uint32_t& v) { // tamanho seguido dos bytes
        if (fim - p < 4) return false;
        v = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
        p += 4;
        return v <= limite && (size_t)(fim - p) >= v;
    };
    while (p < fim) {
        uint32_t a = 0, b = 0;
        if (!ler(120, a)) return false;
        const std::string nome((const char*)p, a);
        p += a;
        if (!nomeValido(nome) || !ler(16u << 20, b)) return false;
        if (!igual(pasta + nome, p, b)) {
            if (!gravarArquivo(pasta + nome, p, b)) return false;
            mudaram.push_back(nome);
        }
        p += b;
    }
    return true;
}

}
