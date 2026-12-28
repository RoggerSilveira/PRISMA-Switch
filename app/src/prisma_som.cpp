// PRISMA! - musica de fundo e efeitos, misturados aqui mesmo (GPL-3.0).
#include "prisma_teste.hpp"
#include "prisma_som.hpp"

#include <borealis/core/logger.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>

#if defined(__SWITCH__)
#include <malloc.h>
#include <switch.h>
#elif defined(__SDL3__)
#include <SDL3/SDL.h>
#define PRISMA_SDL
#elif defined(__SDL2__)
#include <SDL.h>
#define PRISMA_SDL
#endif

namespace prisma {

static const int HZ = 48000;
static const double PI2 = 6.283185307179586;
static const float VOLUME = .35f; // o mesmo do PC
static long long agora() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static std::vector<float> onda(double dur, const std::function<double(double)>& f) {
    std::vector<float> v((size_t)(dur * HZ));
    for (size_t i = 0; i < v.size(); i++) v[i] = (float)f((double)i / HZ);
    return v;
}

static std::vector<float> bipe(double a, double b, double dur) {
    return onda(dur * 2, [=](double t) { return std::sin(PI2 * (t < dur ? a : b) * t) * 1800 * std::min(1.0, std::min(t, 2 * dur - t) * 110) * (1 - .3 * t / dur); });
}

void Som::ler(const std::string& arq) {
    std::ifstream f(arq, std::ios::binary);
    char c[44];
    if (!f.read(c, 44) || std::memcmp(c, "RIFF", 4) || std::memcmp(c + 36, "data", 4)) { brls::Logger::warning("PRISMA: sem musica"); return; }
    auto n16 = [&c](int p) { return (unsigned char)c[p] | (unsigned char)c[p + 1] << 8; };
    unsigned hz = n16(24) | n16(26) << 16, bytes = n16(40) | (unsigned)n16(42) << 16;
    if (n16(20) != 1 || n16(22) != 2 || n16(34) != 16 || hz < 8000 || hz > 96000 || bytes < 1000 || bytes > 64u << 20) { brls::Logger::warning("PRISMA: formato de musica nao aceito"); return; }
    faixa.resize(bytes / 4 * 2);
    f.read((char*)faixa.data(), faixa.size() * 2);
    faixa.resize((size_t)f.gcount() / 4 * 2);
    if (faixa.size() < 1000) return;
    passo = (double)hz / HZ;
    pronta = true;
}

void Som::iniciar(const std::string& musica) {
    const double grave[] = { 110, 164.81, 220 }, sino[] = { 554.37, 659.25, 880, 1108.73 };
    efeitos[Abertura] = onda(2.9, [&](double t) {
        double v = 0, env = std::min(1.0, t / .6) * std::min(1.0, (2.9 - t) / 1.4);
        for (double x : grave) v += (std::sin(PI2 * x * t) + .5 * std::sin(PI2 * x * 1.004 * t)) * env * .9;
        for (int i = 0; i < 4; i++) { double u = t - .5 - i * .13; if (u > 0) v += (std::sin(PI2 * sino[i] * u) + .3 * std::sin(2 * PI2 * sino[i] * u)) * std::exp(-u * 2.6) * std::min(1.0, u * 200) * std::min(1.0, (2.9 - t) / .4); }
        return v * 1300;
    });
    efeitos[Passo] = bipe(1319, 1760, .03);
    efeitos[Confirma] = bipe(784, 1568, .12);
    carga = std::thread([this, musica] { ler(musica); });

#if defined(__SWITCH__)
    if (R_FAILED(audoutInitialize())) { brls::Logger::warning("PRISMA: sem saida de som"); return; }
    if (R_FAILED(audoutStartAudioOut())) { audoutExit(); return; }
    ligado = true;
    saida = std::thread([this] {
        const int Q = 2048, N = 3;
        const size_t tam = (Q * 4 + 0xfff) & ~(size_t)0xfff;
        AudioOutBuffer b[N] = {};
        for (int i = 0; i < N; i++) {
            b[i].buffer = memalign(0x1000, tam);
            if (!b[i].buffer) { fim = true; break; }
            b[i].buffer_size = tam;
            b[i].data_size = Q * 4;
            misturar((short*)b[i].buffer, Q);
            audoutAppendAudioOutBuffer(&b[i]);
        }
        while (!fim) {
            AudioOutBuffer* solto = nullptr;
            u32 n = 0;
            if (R_FAILED(audoutWaitPlayFinish(&solto, &n, 100000000ULL)) || !n || !solto) continue;
            misturar((short*)solto->buffer, Q);
            audoutAppendAudioOutBuffer(solto);
        }
        audoutStopAudioOut();
        for (AudioOutBuffer& i : b) free(i.buffer);
    });
#elif defined(__SDL3__)
    SDL_AudioSpec q {};
    q.freq = HZ; q.format = SDL_AUDIO_S16; q.channels = 2;
    auto pede = [](void* eu, SDL_AudioStream* s, int falta, int) {
        Som* o = (Som*)eu;
        if (falta <= 0) return;
        int n = (falta + 3) / 4;
        o->bloco.resize((size_t)n * 2);
        o->misturar(o->bloco.data(), n);
        SDL_PutAudioStreamData(s, o->bloco.data(), n * 4);
    };
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO) || !(fluxo = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &q, pede, this))) { brls::Logger::warning("PRISMA: sem saida de som ({})", SDL_GetError()); return; }
    ligado = true;
    SDL_ResumeAudioStreamDevice((SDL_AudioStream*)fluxo);
#elif defined(PRISMA_SDL)
    SDL_AudioSpec q {}, r {};
    q.freq = HZ; q.format = AUDIO_S16SYS; q.channels = 2; q.samples = 1024; q.userdata = this;
    q.callback = [](void* eu, Uint8* s, int n) { ((Som*)eu)->misturar((short*)s, n / 4); };
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0 || !(aparelho = SDL_OpenAudioDevice(nullptr, 0, &q, &r, 0))) { brls::Logger::warning("PRISMA: sem saida de som ({})", SDL_GetError()); return; }
    ligado = true;
    SDL_PauseAudioDevice(aparelho, 0);
#endif
    brls::Logger::info("PRISMA: som {}", ligado ? "ligado" : "indisponivel");
}

Som::~Som() {
    fim = true;
    if (carga.joinable()) carga.join();
    if (saida.joinable()) saida.join();
#if defined(__SWITCH__)
    if (ligado) audoutExit();
#elif defined(__SDL3__)
    if (fluxo) SDL_DestroyAudioStream((SDL_AudioStream*)fluxo);
#elif defined(PRISMA_SDL)
    if (aparelho) SDL_CloseAudioDevice(aparelho);
#endif
}

void Som::tocar(Efeito e) {
    if (!ligado) return;
    std::lock_guard<std::mutex> l(trava);
    if (vozes.size() < 8) vozes.push_back({ e, 0 });
}

void Som::quadro(bool comMusica) {
#ifdef PRISMA_SDL
    static const bool sempre = prisma::teste("PRISMA_SOM_SEMPRE"); // para testes
    comMusica = comMusica && (sempre || SDL_GetKeyboardFocus()); // so com a janela na frente
#endif
    quer = comMusica;
    visto = agora();
}

void Som::misturar(short* s, int n) {
    std::lock_guard<std::mutex> l(trava);
    const bool toca = pronta && quer && agora() - visto < 400;
    const size_t total = faixa.size() / 2;
    for (int i = 0; i < n; i++) {
        float e = 0, d = 0;
        nivel = toca ? std::min(1.f, nivel + 1.f / (HZ * 2.5f)) : std::max(0.f, nivel - 1.f / (HZ * .5f));
        if (nivel > 0) { // a faixa ja foi composta para emendar o fim no comeco
            size_t a = (size_t)pos, b = a + 1 < total ? a + 1 : 0;
            float f = (float)(pos - a), g = nivel * VOLUME;
            e = (faixa[a * 2] + (faixa[b * 2] - faixa[a * 2]) * f) * g;
            d = (faixa[a * 2 + 1] + (faixa[b * 2 + 1] - faixa[a * 2 + 1]) * f) * g;
            pos += passo;
            if (pos >= total) pos -= total;
        }
        for (Voz& v : vozes) if (v.pos < efeitos[v.efeito].size()) { float x = efeitos[v.efeito][v.pos++]; e += x; d += x; }
        s[i * 2] = (short)std::max(-32000.f, std::min(32000.f, e));
        s[i * 2 + 1] = (short)std::max(-32000.f, std::min(32000.f, d));
    }
    vozes.erase(std::remove_if(vozes.begin(), vozes.end(), [this](const Voz& v) { return v.pos >= efeitos[v.efeito].size(); }), vozes.end());
}

} // namespace prisma
