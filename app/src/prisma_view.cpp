// PRISMA! - tela inicial propria, sobre a base do Moonlight-Switch (GPL-3.0).
#include "prisma_teste.hpp"
#include "prisma_view.hpp"
#include "main_activity.hpp"
#include "CryptoManager.hpp"
#include "prisma_aviso.hpp"
#include "prisma_conexao.hpp"
#include "http.h"
#include "prisma_pausa.hpp"
#include "prisma_rede.hpp"
#include "ingame_overlay_view.hpp"
#include "streaming_input_overlay.hpp"
#include "streaming_view.hpp"

#include <borealis/extern/nanovg/stb_image.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <jansson.h>

using namespace brls;

namespace prisma {

static const float PI2 = 6.2831853f;
static const float ALTURA_ARTE = 456; // quanto a arte ocupa enquanto se escolhe o jogo
static float lim(float v, float a, float b) { return std::max(a, std::min(b, v)); }
static float suave(float t) { t = lim(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }
static NVGcolor rgba(float r, float g, float b, float a) { return nvgRGBAf(lim(r, 0, 255) / 255, lim(g, 0, 255) / 255, lim(b, 0, 255) / 255, lim(a, 0, 1)); }
static NVGcolor escuro(const Cor& c, float f, float a = 1) { return rgba(c.r * f, c.g * f, c.b * f, a); }

// ---------- cristais ----------
static Vec unit(Vec p) { float r = std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); return { p.x / r, p.y / r, p.z / r }; }

static std::vector<Vec> solido(int div) {
    const float f = 1.618034f;
    const Vec v[] = { { -1, f, 0 }, { 1, f, 0 }, { -1, -f, 0 }, { 1, -f, 0 }, { 0, -1, f }, { 0, 1, f }, { 0, -1, -f }, { 0, 1, -f }, { f, 0, -1 }, { f, 0, 1 }, { -f, 0, -1 }, { -f, 0, 1 } };
    const int t[] = { 0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8, 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1 };
    std::vector<Vec> l;
    for (int i : t) l.push_back(unit(v[i]));
    auto meio = [](Vec a, Vec b) { return unit({ a.x + b.x, a.y + b.y, a.z + b.z }); };
    for (; div > 0; div--) {
        std::vector<Vec> n;
        for (size_t i = 0; i < l.size(); i += 3) {
            Vec a = l[i], b = l[i + 1], c = l[i + 2], ab = meio(a, b), bc = meio(b, c), ca = meio(c, a);
            for (Vec q : { a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca }) n.push_back(q);
        }
        l = n;
    }
    return l;
}

static std::vector<Vec> cristal(int n) {
    std::vector<Vec> l;
    auto f = [n](int i, float r, float y) { return Vec { r * std::cos(PI2 * i / n), y, -r * std::sin(PI2 * i / n) }; };
    for (int i = 0; i < n; i++) {
        Vec a = f(i, .62f, .7f), b = f(i + 1, .62f, .7f), c = f(i, .5f, -.8f), d = f(i + 1, .5f, -.8f);
        for (Vec q : { Vec { 0, 1.5f, 0 }, a, b, a, c, d, a, d, b, Vec { 0, -1.6f, 0 }, d, c }) l.push_back(q);
    }
    return l;
}

void Cristais::add(std::vector<Vec> tri, float op, Vec pos, float esc, float vel, bool liquida) {
    int n = (int)pecas.size();
    Vec eixo = unit({ std::sin(n * 2.3f) * .5f, 1, std::cos(n * 1.7f) * .5f });
    pecas.push_back({ std::move(tri), pos, eixo, esc, n % 2 ? vel : -vel, n * 1.9f, esc > 1 ? .05f : .1f, op, liquida });
}

Cristais::Cristais(Cena cena) {
    if (cena == Roda) {
        for (int i = 0; i < 18; i++) {
            float a = PI2 * i / 18 + .2f, r = 1 + .2f * std::fabs(std::sin(i * 2.7f));
            bool gota = i % 3 == 2;
            add(gota ? solido(0) : cristal(5 + i % 2), i % 4 == 1 ? .45f : .95f, { std::cos(a) * 3.3f * r, std::sin(a) * 1.95f * r, -.9f + .8f * std::sin(i * 1.9f) }, gota ? .13f : .17f + .07f * (i % 3), 24, gota);
        }
        return;
    }
    // Do fundo para a frente: as pecas distantes sao translucidas.
    add(solido(1), .16f, { 1.9f, -4.05f, -2 }, 2.5f, 4, true);
    add(solido(0), .34f, { 5.6f, .9f, -2.5f }, .4f, 9, false);
    add(solido(0), .34f, { .9f, -1.75f, -1.5f }, .34f, 9, false);
    add(cristal(5), .92f, { 4.1f, 1.75f, -1 }, .16f, 16, false);
    add(cristal(6), .92f, { 4.35f, .55f, -.6f }, .2f, 16, false);
    add(cristal(5), .92f, { .35f, -1.0f, -.4f }, .2f, 16, false);
    add(cristal(6), .92f, { 3.55f, -.75f, 0 }, .27f, 16, false);
    add(cristal(5), .92f, { 2.35f, -1.15f, .1f }, .15f, 16, false);
    add(solido(0), 1, { 3.7f, 1.2f, -.2f }, .07f, 14, true);
    add(solido(0), 1, { 2.95f, -.5f, .1f }, .08f, 14, true);
    add(solido(0), 1, { .1f, -1.5f, .1f }, .08f, 14, true);
    add(solido(0), 1, { 1.3f, -.82f, .2f }, .11f, 14, true);
    add(solido(0), 1, { 3.95f, -.12f, .2f }, .13f, 14, true);
}

void Cristais::quadro(float dt) { tempo += dt; empurrao *= std::exp(-dt * 5); }

// Faixa de reflexo cromado, pintada com a cor do jogo.
static NVGcolor reflexo(float v, const Cor& c, float a) {
    static const float pos[] = { 0, .2f, .4f, .49f, .58f, .74f, .86f, 1 }, lum[] = { 1, .87f, .47f, .07f, .13f, .63f, .96f, .62f };
    int k = 0;
    v = lim(v, 0, .999f);
    while (v >= pos[k + 1]) k++;
    float l = lum[k] + (lum[k + 1] - lum[k]) * (v - pos[k]) / (pos[k + 1] - pos[k]);
    auto tom = [l](float q) { return l < .55f ? q * l / .55f : q + (255 - q) * (l - .55f) / .45f; };
    return rgba(tom(c.r), tom(c.g), tom(c.b), a);
}

void Cristais::desenhar(NVGcontext* vg, float w, float h, const Cor& cor, float sobe, float alfa) {
    const float foco = (w / 2) / std::tan(31 * PI2 / 360), camX = std::sin(tempo * .22f) * .12f + empurrao, camY = .1f + std::sin(tempo * .3f) * .04f - sobe, camZ = 7.3f + recuo;
    nvgShapeAntiAlias(vg, 0);
    std::vector<Vec> p;
    for (const Peca& q : pecas) {
        float ang = tempo * q.vel * PI2 / 360 + q.fase, co = std::cos(ang), se = std::sin(ang), dy = std::sin(tempo * .5f + q.fase) * q.flutua;
        p.resize(q.tri.size());
        for (size_t i = 0; i < p.size(); i++) {
            Vec b = q.tri[i];
            if (q.liquida) {
                float r = 1 + .16f * std::sin(2.6f * b.x + tempo * .7f) + .13f * std::sin(3.1f * b.y - tempo * .55f + 1) + .1f * std::sin(3.7f * b.z + tempo * .9f + b.x * 2);
                b = { b.x * r, b.y * r, b.z * r };
            }
            // rotacao em torno do eixo (Rodrigues)
            const Vec& e = q.eixo;
            float d = (e.x * b.x + e.y * b.y + e.z * b.z) * (1 - co);
            p[i] = { (b.x * co + (e.y * b.z - e.z * b.y) * se + e.x * d) * q.esc, (b.y * co + (e.z * b.x - e.x * b.z) * se + e.y * d) * q.esc, (b.z * co + (e.x * b.y - e.y * b.x) * se + e.z * d) * q.esc };
        }
        for (size_t i = 0; i + 2 < p.size(); i += 3) {
            const Vec &a = p[i], &b = p[i + 1], &c = p[i + 2];
            Vec u { b.x - a.x, b.y - a.y, b.z - a.z }, v { c.x - a.x, c.y - a.y, c.z - a.z };
            Vec n = unit({ u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x });
            Vec olho { camX - q.pos.x - a.x, camY - q.pos.y - dy - a.y, camZ - q.pos.z - a.z };
            if (n.x * olho.x + n.y * olho.y + n.z * olho.z <= 0) continue;
            float meio = (a.y + b.y + c.y) / 3;
            nvgBeginPath(vg);
            for (int k = 0; k < 3; k++) {
                const Vec& r = p[i + k];
                float z = camZ - (r.z + q.pos.z), sx = w / 2 + (r.x + q.pos.x - camX) / z * foco, sy = h / 2 - (r.y + q.pos.y + dy - camY) / z * foco;
                k ? nvgLineTo(vg, sx, sy) : nvgMoveTo(vg, sx, sy);
            }
            nvgClosePath(vg);
            nvgFillColor(vg, reflexo(.5f - n.y * .42f - meio * .035f + .05f * std::sin(n.x * 4), cor, q.op * alfa));
            nvgFill(vg);
        }
    }
    nvgShapeAntiAlias(vg, 1);
}

// ---------- imagens ----------
Imagens::Imagens() {
    leitor = std::thread([this] {
        while (true) {
            std::string arq;
            {
                std::unique_lock<std::mutex> l(trava);
                aviso.wait(l, [this] { return fim || !fila.empty(); });
                if (fim) return;
                arq = fila.back(); // o pedido mais novo primeiro
                fila.pop_back();
            }
            int w = 0, h = 0, n = 0;
            unsigned char* px = stbi_load(arq.c_str(), &w, &h, &n, 4);
            std::lock_guard<std::mutex> l(trava);
            prontas.push_back({ arq, px, w, h });
        }
    });
}

Imagens::~Imagens() {
    { std::lock_guard<std::mutex> l(trava); fim = true; }
    aviso.notify_all();
    leitor.join();
    for (Pronta& p : prontas) if (p.px) stbi_image_free(p.px);
    if (NVGcontext* vg = Application::getNVGContext()) for (auto& i : itens) if (i.second.img) nvgDeleteImage(vg, i.second.img);
}

void Imagens::receber(NVGcontext* vg) {
    relogio++;
    std::vector<Pronta> l;
    { std::lock_guard<std::mutex> g(trava); if (!prontas.empty()) { l.push_back(prontas.front()); prontas.erase(prontas.begin()); } } // uma por quadro
    for (Pronta& p : l) {
        Item& i = itens[p.arq];
        i.pedido = false;
        if (!p.px) { i.falhou = true; Logger::warning("PRISMA: nao abriu {}", p.arq); continue; }
        i.img = nvgCreateImageRGBA(vg, p.w, p.h, 0, p.px);
        i.uso = relogio;
        stbi_image_free(p.px);
    }
}

int Imagens::pegar(NVGcontext* vg, const std::string& arq) {
    Item& i = itens[arq];
    i.uso = relogio;
    if (!i.img && !i.pedido && !i.falhou) {
        i.pedido = true;
        { std::lock_guard<std::mutex> l(trava); fila.push_back(arq); }
        aviso.notify_one();
    }
    return i.img;
}

void Imagens::limitar(NVGcontext* vg, const std::string& sufixo, size_t maximo) {
    std::vector<std::map<std::string, Item>::iterator> l;
    for (auto i = itens.begin(); i != itens.end(); ++i) if (i->second.img && i->first.size() > sufixo.size() && i->first.compare(i->first.size() - sufixo.size(), sufixo.size(), sufixo) == 0) l.push_back(i);
    if (l.size() <= maximo) return;
    auto velho = *std::min_element(l.begin(), l.end(), [](auto a, auto b) { return a->second.uso < b->second.uso; });
    if (velho->second.uso + 30 < relogio) { nvgDeleteImage(vg, velho->second.img); itens.erase(velho); }
}

void Imagens::esquecer(NVGcontext* vg, const std::string& arq) {
    auto i = itens.find(arq);
    if (i == itens.end()) return;
    if (i->second.img) nvgDeleteImage(vg, i->second.img);
    itens.erase(i);
}

// ---------- pecas de desenho ----------
// A tela do console tem 6 polegadas: as letras pequenas sobem um pouco, os titulos ficam como estao.
static float legivel(float tam) { return tam < 19 ? tam + 3 : tam < 21 ? tam + 2 : tam; }

static float texto(NVGcontext* vg, float x, float y, float tam, NVGcolor c, const std::string& t, int lado = NVG_ALIGN_LEFT, bool forte = false) {
    nvgFontFaceId(vg, Application::getDefaultFont());
    tam = legivel(tam);
    nvgFontSize(vg, tam);
    nvgTextAlign(vg, lado | NVG_ALIGN_MIDDLE);
    nvgFillColor(vg, c);
    if (forte) { nvgText(vg, x + tam * .016f, y, t.c_str(), nullptr); nvgText(vg, x - tam * .016f, y, t.c_str(), nullptr); }
    nvgText(vg, x, y, t.c_str(), nullptr);
    float b[4];
    nvgTextBounds(vg, x, y, t.c_str(), nullptr, b);
    return b[2] - b[0];
}

static void caixa(NVGcontext* vg, float x, float y, float w, float h, float r, NVGpaint p) { nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, r); nvgFillPaint(vg, p); nvgFill(vg); }
static void caixa(NVGcontext* vg, float x, float y, float w, float h, float r, NVGcolor c) { nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, r); nvgFillColor(vg, c); nvgFill(vg); }
static void degrade(NVGcontext* vg, float x, float y, float w, float h, NVGcolor a, NVGcolor b, bool deitado = false) { caixa(vg, x, y, w, h, 0, deitado ? nvgLinearGradient(vg, x, 0, x + w, 0, a, b) : nvgLinearGradient(vg, 0, y, 0, y + h, a, b)); }
static void contorno(NVGcontext* vg, float x, float y, float w, float h, float r, float esp, NVGpaint p) { nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, r); nvgStrokeWidth(vg, esp); nvgStrokePaint(vg, p); nvgStroke(vg); }
static void contorno(NVGcontext* vg, float x, float y, float w, float h, float r, float esp, NVGcolor c) { nvgBeginPath(vg); nvgRoundedRect(vg, x, y, w, h, r); nvgStrokeWidth(vg, esp); nvgStrokeColor(vg, c); nvgStroke(vg); }

static float tecla(NVGcontext* vg, float x, float y, const std::string& t, NVGcolor f, NVGcolor c) {
    nvgBeginPath(vg); nvgCircle(vg, x + 13, y, 13); nvgFillColor(vg, f); nvgFill(vg);
    texto(vg, x + 13, y + 1, 14, c, t, NVG_ALIGN_CENTER, true);
    return 26;
}

// O mesmo cristal do icone, em vetor.
static void gema(NVGcontext* vg, float x, float y, float alt) {
    static const float p[10][2] = { { 128, 8 }, { 46, 86 }, { 98, 102 }, { 160, 102 }, { 210, 86 }, { 52, 164 }, { 100, 160 }, { 158, 160 }, { 204, 164 }, { 128, 248 } };
    static const int f[9][4] = { { 0, 1, 2, -1 }, { 0, 2, 3, -1 }, { 0, 3, 4, -1 }, { 1, 2, 6, 5 }, { 2, 3, 7, 6 }, { 3, 4, 8, 7 }, { 5, 6, 9, -1 }, { 6, 7, 9, -1 }, { 7, 8, 9, -1 } };
    static const unsigned c[9] = { 0xFF4462, 0xFFB954, 0xF4D727, 0xEC37A7, 0xEEF5FF, 0x30D17A, 0x8543F0, 0x3972F2, 0x20C0E2 };
    float k = alt / 256;
    for (int i = 0; i < 9; i++) {
        nvgBeginPath(vg);
        for (int j = 0; j < 4 && f[i][j] >= 0; j++) { float a = x + (p[f[i][j]][0] - 46) * k, b = y + p[f[i][j]][1] * k; j ? nvgLineTo(vg, a, b) : nvgMoveTo(vg, a, b); }
        nvgClosePath(vg);
        nvgFillColor(vg, nvgRGB(c[i] >> 16, c[i] >> 8 & 255, c[i] & 255)); nvgFill(vg);
        nvgStrokeWidth(vg, .7f); nvgStrokeColor(vg, nvgRGBA(255, 255, 255, 130)); nvgStroke(vg);
    }
}

static void estrela(NVGcontext* vg, float x, float y, float r, NVGcolor c, bool cheia) {
    nvgBeginPath(vg);
    for (int i = 0; i < 10; i++) { float a = -PI2 / 4 + i * PI2 / 10, q = i % 2 ? r * .42f : r; i ? nvgLineTo(vg, x + std::cos(a) * q, y + std::sin(a) * q) : nvgMoveTo(vg, x + std::cos(a) * q, y + std::sin(a) * q); }
    nvgClosePath(vg);
    if (cheia) { nvgFillColor(vg, c); nvgFill(vg); } else { nvgStrokeWidth(vg, 1.8f); nvgStrokeColor(vg, c); nvgStroke(vg); }
}

// Encurta com reticencias, sem cortar uma letra acentuada no meio.
static std::string caber(NVGcontext* vg, std::string t, float tam, float larg) {
    nvgFontFaceId(vg, Application::getDefaultFont());
    nvgFontSize(vg, legivel(tam));
    if (nvgTextBounds(vg, 0, 0, t.c_str(), nullptr, nullptr) <= larg) return t;
    while (!t.empty()) {
        while (!t.empty() && ((unsigned char)t.back() & 0xC0) == 0x80) t.pop_back();
        if (!t.empty()) t.pop_back();
        while (!t.empty() && t.back() == ' ') t.pop_back();
        if (nvgTextBounds(vg, 0, 0, (t + "…").c_str(), nullptr, nullptr) <= larg) break;
    }
    return t + "…";
}

// ---------- tela ----------
Tela::Tela() {
#ifdef __SWITCH__
    pasta = "sdmc:/switch/PRISMA/";
#else
    pasta = "./prisma/";
#endif
    Application::setAutomaticDeactivation(false); // os cristais nunca param
    setFocusable(true);
    setHideHighlight(true);
    fora = Conexao::fora(pasta);
    carregar();
    botoes();
    if (!jogos.empty()) cor = jogos[0].cor;
    if (const char* t = prisma::teste("PRISMA_ROTEIRO")) {
        ensaio = true;
        std::string r = t;
        for (size_t i = 0; i < r.size();) {
            size_t f = std::min(r.find(',', i), r.size()), p = r.find(':', i);
            if (p < f) roteiro.push_back({ (float)std::atof(r.c_str() + i), r.substr(p + 1, f - p - 1) });
            i = f + 1;
        }
    }
    semMusica = std::ifstream(pasta + "sem-musica.txt").good();
    som.iniciar(pasta + "musica.wav");
    som.tocar(Som::Abertura);
}

void Tela::musica() {
    semMusica = !semMusica;
    if (semMusica) std::ofstream(pasta + "sem-musica.txt") << "1"; else std::remove((pasta + "sem-musica.txt").c_str());
    recado(semMusica ? "Música desligada" : "Música ligada");
}

void Tela::carregar() {
    json_error_t erro;
    json_t* raiz = json_load_file((pasta + "catalogo.json").c_str(), 0, &erro);
    if (!raiz) { Logger::warning("PRISMA: sem catalogo ({})", erro.text); return; }
    if (const char* e = json_string_value(json_object_get(raiz, "pacote"))) pacote = e;
    jogos.clear();
    size_t i;
    json_t* j;
    json_array_foreach(json_object_get(raiz, "jogos"), i, j) {
        auto str = [j](const char* k) { const char* v = json_string_value(json_object_get(j, k)); return std::string(v ? v : ""); };
        Jogo g;
        g.id = str("id"); g.nome = str("nome"); g.info = str("info");
        if (!idValido(g.id) || g.nome.empty()) continue; // o id vira nome de arquivo
        g.favorito = json_is_true(json_object_get(j, "favorito")); g.steam = json_is_true(json_object_get(j, "steam")); g.recente = json_is_true(json_object_get(j, "recente")); g.fundo = json_is_true(json_object_get(j, "fundo")); g.logo = json_is_true(json_object_get(j, "logo"));
        if (json_t* f = json_object_get(j, "foco")) g.foco = lim((float)json_number_value(f), 0, 1);
        json_t* c = json_object_get(j, "cor");
        if (json_array_size(c) == 3) g.cor = { (float)json_number_value(json_array_get(c, 0)), (float)json_number_value(json_array_get(c, 1)), (float)json_number_value(json_array_get(c, 2)) };
        jogos.push_back(g);
    }
    json_decref(raiz);
    std::ifstream f(pasta + "favoritos.txt");
    if (f) { for (Jogo& g : jogos) g.favorito = false; std::string l; while (std::getline(f, l)) for (Jogo& g : jogos) if (g.id == l) g.favorito = true; }
    Logger::info("PRISMA: {} jogos", jogos.size());
    filtrar();
}

void Tela::botoes() {
    auto liga = [this](ControllerButton b, std::function<void()> f, bool repete = false) { registerAction("", b, [this, f, b](View*) { if (ensaio) return true; if (!pin.empty()) { if (b == BUTTON_B) cancelarPin(); } else if (tIntro < 2.3f) tIntro = 2.3f; else f(); return true; }, true, repete); }; // qualquer botao pula a abertura
    liga(BUTTON_NAV_DOWN, [this] { andar(0, 1); }, true);
    liga(BUTTON_NAV_UP, [this] { andar(0, -1); }, true);
    liga(BUTTON_NAV_LEFT, [this] { andar(-1, 0); }, true);
    liga(BUTTON_NAV_RIGHT, [this] { andar(1, 0); }, true);
    liga(BUTTON_A, [this] { confirmar(); });
    liga(BUTTON_B, [this] { voltar(); });
    liga(BUTTON_X, [this] { favoritar(); });
    liga(BUTTON_BACK, [this] { conexao(); });
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_C), [this](View*) { if (pin.empty()) conexao(); return true; });
    liga(BUTTON_Y, [this] { if (aba == 1) buscar(); else musica(); });
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_Q), [this](View*) { if (pin.empty()) mudarAba(aba - 1); return true; });
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_E), [this](View*) { if (pin.empty()) mudarAba(aba + 1); return true; });
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_F), [this](View*) { if (pin.empty() && aba == 1) buscar(); return true; });
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_M), [this](View*) { musica(); return true; });
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_X), [this](View*) { favoritar(); return true; }); // teclado, para testar no PC
    registerAction(BrlsKeyCombination(BRLS_KBD_KEY_TAB), [](View*) { Application::pushActivity(new MainActivity()); return true; });
    liga(BUTTON_LB, [this] { mudarAba(aba - 1); });
    liga(BUTTON_RB, [this] { mudarAba(aba + 1); });
    liga(BUTTON_START, [] { Application::pushActivity(new MainActivity()); }); // conexao e ajustes originais, por enquanto
    addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus s, Sound*) {
        if (s.state != GestureState::END) return;
        if (ensaio) return;
        if (pin.empty() && tIntro < 2.3f) { tIntro = 2.3f; return; }
        for (auto a = areas.rbegin(); a != areas.rend(); ++a) if (s.position.x >= a->x && s.position.x <= a->x + a->w && s.position.y >= a->y && s.position.y <= a->y + a->h) { auto f = a->fazer; f(); return; }
    }));
}

static const char* const FILTROS[] = { "Todos", "Favoritos", "Recentes", "Steam", "No PC" };
static const int COLUNAS = 6;

// Para a busca: minusculas, sem acento e sem pontuacao ("pokemon" acha "Pokémon").
static std::string semAcento(const std::string& t) {
    static const char* const base = "aaaaaaaceeeeiiiidnooooo ouuuuypsaaaaaaaceeeeiiiidnooooo ouuuuypy"; // U+00C0 a U+00FF
    std::string r;
    for (size_t i = 0; i < t.size(); i++) {
        const unsigned char c = t[i];
        if (c == 0xC3 && i + 1 < t.size()) { const char b = base[(unsigned char)t[++i] & 63]; if (b != ' ') r += b; }
        else if (c > 127) r += (char)c;
        else if (std::isalnum(c)) r += (char)std::tolower(c);
    }
    return r;
}

void Tela::escolher(int n) {
    if (jogos.empty()) return;
    n = std::max(0, std::min((int)jogos.size() - 1, n));
    if (n == sel) return;
    cristais.empurrao = n > sel ? -.35f : .35f;
    anterior = sel; sel = n; troca = 0;
    som.tocar(Som::Passo);
}

void Tela::andar(int dx, int dy) {
    if (aba == 1) {
        if (!naGrade) {
            if (dx > 0) { if (!visiveis.empty()) { naGrade = true; som.tocar(Som::Passo); } }
            else if (dy) {
                const int n = std::max(0, std::min((int)(sizeof FILTROS / sizeof *FILTROS), item_ + dy));
                if (n == item_) return;
                item_ = n;
                som.tocar(Som::Passo);
                if (n) filtrarPor(n - 1);
            }
            return;
        }
        const int p = (int)(std::find(visiveis.begin(), visiveis.end(), sel) - visiveis.begin()), n = (int)visiveis.size();
        if (dx < 0 && p % COLUNAS == 0) { naGrade = false; item_ = filtro + 1; som.tocar(Som::Passo); return; }
        int q = p + dx + dy * COLUNAS;
        if (dx > 0 && p % COLUNAS == COLUNAS - 1) return;
        if (dy > 0 && q >= n && p / COLUNAS < (n - 1) / COLUNAS) q = n - 1; // a ultima linha pode ser mais curta
        if (q >= 0 && q < n) escolher(visiveis[q]);
        return;
    }
    if (dy) descer(dy > 0);
    else if (embaixo) escolher(sel + dx);
    else if (botao != (dx > 0)) { botao = dx > 0; som.tocar(Som::Passo); }
}

void Tela::confirmar() {
    if (aba == 1) {
        if (naGrade) { if (!visiveis.empty()) jogar(); }
        else if (!item_) buscar();
        else andar(1, 0);
    }
    else if (embaixo) { descer(false); botao = 0; }
    else if (botao == 0) jogar();
    else favoritar();
}

void Tela::voltar() {
    if (aba != 1) { descer(false); return; }
    if (busca.empty()) { mudarAba(0); return; }
    busca.clear();
    naGrade = true;
    filtrar();
    som.tocar(Som::Confirma);
}

void Tela::mudarAba(int n) {
    if (tIntro < 2.3f || n < 0 || n == aba) return;
    if (n > 1) return;
    vemDe = n > aba ? 1.f : -1.f;
    entrada = 0;
    cristais.empurrao = -.6f * vemDe;
    aba = n;
    embaixo = false; painel = 0; botao = 0; troca = 1; anterior = -1;
    if (n == 1) { naGrade = true; item_ = filtro + 1; filtrar(); naGrade = !visiveis.empty(); }
    som.tocar(Som::Confirma);
}

// ---------- biblioteca ----------
bool Tela::passa(const Jogo& g, int f) const { return f == 0 || (f == 1 && g.favorito) || (f == 2 && g.recente) || (f == 3 && g.steam) || (f == 4 && !g.steam); }

void Tela::filtrar() {
    const std::string q = semAcento(busca);
    visiveis.clear();
    for (size_t i = 0; i < jogos.size(); i++) if (passa(jogos[i], filtro) && (q.empty() || semAcento(jogos[i].nome).find(q) != std::string::npos)) visiveis.push_back((int)i);
    if (aba != 1) return;
    if (visiveis.empty()) { if (naGrade) { naGrade = false; item_ = filtro + 1; } return; }
    if (std::find(visiveis.begin(), visiveis.end(), sel) == visiveis.end()) { sel = visiveis[0]; anterior = -1; troca = 1; }
}

void Tela::filtrarPor(int f) { filtro = f; item_ = f + 1; filtrar(); }

void Tela::buscar() {
    Application::getPlatform()->getImeManager()->openForText([this](std::string t) {
        while (!t.empty() && t.back() == ' ') t.pop_back();
        busca = t;
        filtrar();
        naGrade = !visiveis.empty();
        if (!naGrade) item_ = 0;
    }, "Buscar jogo", "Digite o nome do jogo", 40, busca);
}

void Tela::descer(bool sim) { if (jogos.empty() || sim == embaixo) return; embaixo = sim; if (!sim) botao = 0; som.tocar(sim ? Som::Passo : Som::Confirma); }

// ---------- conexao com o PC ----------
static std::string simples(const std::string& t) { std::string r; for (unsigned char c : t) if (std::isalnum(c) || c > 127) r += (char)std::tolower(c); return r; }

void Tela::ligar() {
    if (ocupado || !pin.empty()) return;
    Host salvo;
    host = Conexao::pcSalvo(salvo) ? Conexao::destino(salvo, fora) : Host();
    if (host.connection_addresses().empty()) { pc = Pc::Fora; proxima = tempo + 30; return; }
    Settings::instance().set_away(fora);
    http_set_slow_network(fora);
    ocupado = true;
    const int pedido = ++pedidoLigar;
    ASYNC_RETAIN
    GameStreamClient::instance().connect(host, [ASYNC_TOKEN, pedido](const GSResult<SERVER_DATA>& r) {
        ASYNC_RELEASE
        if (pedido != pedidoLigar) return; // a conexao mudou no meio
        ocupado = false;
        proxima = tempo + (r.isSuccess() ? 30 : 12);
        if (!r.isSuccess()) { pc = Pc::Fora; Logger::info("PRISMA: PC nao respondeu ({})", r.error()); if (r.code() == GS_CERT_MISMATCH) outroPc(); return; }
        host.hostname = r.value().hostname;
        host.mac = r.value().mac;
        abertoNoPc = r.value().currentGame;
        if (!r.value().paired) { pc = Pc::Parear; return; }
        ocupado = true;
        ASYNC_RETAIN
        GameStreamClient::instance().applist(host, [ASYNC_TOKEN, pedido](const GSResult<AppInfoList>& l) {
            ASYNC_RELEASE
            if (pedido != pedidoLigar) return;
            ocupado = false;
            if (!l.isSuccess()) { pc = Pc::Fora; return; }
            pc = Pc::Ligado;
            lista = l.value();
            Logger::info("PRISMA: ligado ao PC, {} itens", lista.size());
            sincronizar();
        });
    });
}

void Tela::conexao() {
    if (tIntro < 2.3f || Conexao::atual) return;
    som.tocar(Som::Confirma);
    Application::pushActivity(new Activity(new Conexao(pasta, cor, [this](const std::string& t) {
        if (t.empty()) return; // nada mudou
        fora = Conexao::fora(pasta);
        pedidoLigar++; ocupado = false; avisouTroca = false;
        pc = Pc::Procurando; lista.clear(); abertoNoPc = 0; proxima = 0;
        recado(t);
    })));
}

// Quem respondeu nao e o PC autorizado: nunca troca sozinho.
void Tela::outroPc() {
    if (avisouTroca) return;
    avisouTroca = true;
    auto* d = new Aviso("Este não é o PC de antes", "O PC neste endereço tem outra identidade. Se você reinstalou o Sunshine, autorize de novo. Se não, confira o endereço antes.", { 255, 170, 60 });
    d->botao("Conferir a conexão", [this] { conexao(); })->botao("Autorizar de novo", [this] { Host s; if (Conexao::pcSalvo(s)) { s.serverCert.clear(); Settings::instance().set_main_host(s); proxima = 0; } })->botao("Agora não", [] {}, true)->abrir();
}

const AppInfo* Tela::item(const char* nome) const {
    for (const AppInfo& a : lista) if (a.name == nome) return &a;
    return nullptr;
}

void Tela::capa(const char* nome, std::function<void(std::shared_ptr<Data>)> f) {
    if (const char* t = prisma::teste("PRISMA_CAPAS")) { // para testes: le os arquivos em vez de pedir ao PC
        Data d = Data::read_from_file(std::string(t) + (std::strcmp(nome, "PRISMA!") ? "/dados.png" : "/indice.png"));
        f(d.is_empty() ? nullptr : std::make_shared<Data>(d));
        return;
    }
    const AppInfo* a = item(nome);
    if (!a) { f(nullptr); return; }
    ASYNC_RETAIN
    GameStreamClient::instance().app_boxart(host, a->app_id, [ASYNC_TOKEN, f](const GSResult<Data>& r) {
        ASYNC_RELEASE
        f(r.isSuccess() ? std::make_shared<Data>(r.value()) : nullptr);
    });
}

// Le a lista pequena; so busca as artes quando a marca do pacote muda.
void Tela::sincronizar() {
    if (baixando) return;
    baixando = true;
    capa("PRISMA!", [this](std::shared_ptr<Data> d) {
        baixando = false;
        const unsigned char* p = nullptr;
        size_t n = 0;
        if (!d || !abrirCapa(*d, p, n) || n > (1u << 20)) return;
        const std::string indice((const char*)p, n);
        json_error_t erro;
        json_t* raiz = json_loads(indice.c_str(), 0, &erro);
        if (!raiz) { Logger::warning("PRISMA: lista do PC com defeito ({})", erro.text); return; }
        const char *m = json_string_value(json_object_get(raiz, "pacote")), *a = json_string_value(json_object_get(raiz, "aberto")), *v = json_string_value(json_object_get(raiz, "aviso"));
        const std::string marca = m ? m : "";
        abertoId = a ? a : "";
        avisar(v ? v : "");
        const bool inteira = json_is_array(json_object_get(raiz, "jogos")) && json_is_integer(json_object_get(raiz, "versao")); // zero jogos vale
        json_decref(raiz);
        if (marca.size() != 24 || !inteira) return;
        if (marca == pacote) { receberJogos(indice, marca, {}); return; }
        baixando = true;
        Logger::info("PRISMA: buscando artes no PC ({})", marca);
        if (jogos.empty()) recado("Buscando os jogos no PC…");
        capa("PRISMA! dados", [this, indice, marca](std::shared_ptr<Data> d) {
            if (!d) { baixando = false; Logger::warning("PRISMA: as artes nao vieram"); return; }
            const std::string onde = pasta;
            ASYNC_RETAIN
            brls::async([ASYNC_TOKEN, d, indice, marca, onde] {
                auto mudaram = std::make_shared<std::vector<std::string>>();
                const bool ok = gravarPacote(*d, marca, onde, *mudaram);
                brls::sync([ASYNC_TOKEN, ok, indice, marca, mudaram] {
                    ASYNC_RELEASE
                    baixando = false;
                    if (!ok) { Logger::warning("PRISMA: pacote incompleto, tento de novo depois"); return; }
                    receberJogos(indice, marca, *mudaram);
                });
            });
        });
    });
}

// "momento|id": o PC diz que o jogo pedido nao abriu. So aparece se foi pedido aqui, e uma vez.
void Tela::avisar(const std::string& aviso) {
    if (aviso == avisoVisto) return;
    avisoVisto = aviso;
    const size_t i = aviso.find('|');
    if (i == std::string::npos || pediu.empty() || aviso.substr(i + 1) != pediu) return;
    std::string nome;
    for (const Jogo& g : jogos) if (g.id == pediu) nome = g.nome;
    pediu.clear();
    if (nome.empty()) return;
    Logger::info("PRISMA: {} nao abriu no PC", nome);
    (new Aviso(nome + " não abriu", "Pode ser uma atualização ou alguma pergunta na tela do PC. Espere um pouco e tente de novo.", cor))->botao("Entendi", [] {}, true)->abrir();
}

void Tela::receberJogos(const std::string& indice, const std::string& marca, const std::vector<std::string>& mudaram) {
    std::ifstream f(pasta + "catalogo.json", std::ios::binary);
    if (std::string((std::istreambuf_iterator<char>(f)), {}) == indice) return;
    f.close();
    if (!gravarArquivo(pasta + "catalogo.json", (const unsigned char*)indice.data(), indice.size())) { Logger::warning("PRISMA: nao gravei a lista"); return; }
    std::map<std::string, std::string> antes;
    for (Jogo& g : jogos) antes[g.id] = g.nome;
    const std::string atual = jogos.empty() ? "" : jogos[sel].id;
    carregar();
    NVGcontext* vg = Application::getNVGContext();
    for (const std::string& a : mudaram) imagens.esquecer(vg, pasta + a);
    sel = 0; anterior = -1;
    if (jogos.empty()) embaixo = false;
    for (size_t i = 0; i < jogos.size(); i++) if (jogos[i].id == atual) sel = (int)i;
    filtrar();
    std::string novo;
    int novos = 0;
    for (Jogo& g : jogos) if (!antes.erase(g.id)) { novos++; novo = g.nome; }
    for (auto& v : antes) for (const char* s : { "-capa.jpg", "-fundo.jpg", "-faixa.jpg", "-logo.png" }) { imagens.esquecer(vg, pasta + v.first + s); std::remove((pasta + v.first + s).c_str()); } // jogos que sairam do PC
    Logger::info("PRISMA: lista do PC aplicada, {} novos, {} sairam, {} artes", novos, antes.size(), mudaram.size());
    if (novos == 1) recado("Jogo novo: " + novo);
    else if (novos > 1) recado(fmt::format("{} jogos novos", novos));
}

void Tela::parear() {
    const uint32_t limite = UINT32_MAX - UINT32_MAX % 10000;
    uint32_t v = 0;
    do {
        Data b = CryptoManager::random_bytes(sizeof v);
        if (b.size() != sizeof v) { recado("Não consegui gerar o código"); return; }
        std::memcpy(&v, b.bytes(), sizeof v);
    } while (v >= limite);
    pin = fmt::format("{:04}", v % 10000);
    const int pedido = ++pedidoPin;
    ASYNC_RETAIN
    GameStreamClient::instance().pair(host, pin, [ASYNC_TOKEN, pedido](const GSResult<bool>& r) {
        ASYNC_RELEASE
        if (pedido != pedidoPin || pin.empty()) return; // cancelado
        pin.clear();
        proxima = 0;
        if (!r.isSuccess()) { recado("O PC não autorizou. Tente de novo."); Logger::warning("PRISMA: pareamento falhou ({})", r.error()); return; }
        host.serverCert = GameStreamClient::instance().server_data(host).serverCert;
        Host s; // guarda a autorizacao sem perder o outro endereco
        if (!Conexao::pcSalvo(s)) (fora ? s.remoteAddress : s.address) = host.address;
        s.serverCert = host.serverCert; s.hostname = host.hostname;
        if (s.mac.empty()) s.mac = host.mac;
        Settings::instance().set_main_host(s);
        som.tocar(Som::Confirma);
        recado("Pronto! PC autorizado.");
    });
}

void Tela::ensaiar() {
    while (!roteiro.empty() && tempo >= roteiro.front().first) {
        const std::string a = roteiro.front().second;
        roteiro.pop_front();
        Logger::info("PRISMA: ensaio {} ({})", a, pin.empty() ? "sem codigo" : "com codigo");
        if (a == "jogar") jogar(); else if (a == "cancelar") cancelarPin(); else if (a == "baixo") andar(0, 1); else if (a == "cima") andar(0, -1); else if (a == "dir") andar(1, 0); else if (a == "esq") andar(-1, 0); else if (a == "fav") favoritar();
        else if (a == "sair") Application::quit();
        else if (a == "conexao") conexao();
        else if (a.rfind("c=", 0) == 0) { if (Conexao::atual) Conexao::atual->ensaiar(a.substr(2)); else Logger::info("PRISMA: conexao fechada, fora {} pc {} {}", fora, (int)pc, host.address); }
        else if (a.rfind("aviso=", 0) == 0) { if (Aviso::atual) Aviso::atual->usar(std::atoi(a.c_str() + 6)); else Logger::info("PRISMA: sem aviso na tela"); }
        else if (a.rfind("recado=", 0) == 0) recado(a.substr(7));
        else if (a == "R") mudarAba(aba + 1); else if (a == "L") mudarAba(aba - 1); else if (a == "B") voltar(); else if (a == "teclado") buscar();
        else if (a.rfind("busca=", 0) == 0) { busca = a.substr(6); filtrar(); }
        else if (a == "estado") Logger::info("PRISMA: aba {} filtro {} busca [{}] grade {} item {} jogo {} visiveis {}", aba, filtro, busca, naGrade, item_, jogos.empty() ? "-" : jogos[sel].id, visiveis.size());
        else if (a.rfind("abrir=", 0) == 0) { if (const AppInfo* i = item("PRISMA!")) transmitir(*i, a.substr(6)); }
        else if (a == "numero") { if (const AppInfo* i = item("PRISMA!")) transmitir(*i, "teste-sem-jogo"); } // numero que nao existe: prova o caminho sem abrir jogo
        else if (a == "fechar") GameStreamClient::instance().quit(host, [](const GSResult<bool>& r) { Logger::info("PRISMA: sessao fechada {}", r.isSuccess()); });
    }
}

void Tela::cancelarPin() { pin.clear(); pedidoPin++; GameStreamClient::instance().cancel_pair(); proxima = tempo + 2; }

void Tela::transmitir(const AppInfo& app, const std::string& jogo) {
    if (prisma::teste("PRISMA_ROTEIRO") && !prisma::teste("PRISMA_VALE")) { Logger::info("PRISMA: ensaio, nada foi aberto no PC"); return; }
    gs_set_launch_tag(jogo.empty() ? 0 : (int)numeroDoJogo(jogo)); // diz ao PC qual jogo abrir
    if (!jogo.empty()) abertoId = jogo;
    pediu = jogo;
    auto* tela = new StreamingView(host, app);
    tela->openedName = nomeDe(jogo);
    auto* quadro = new AppletFrame(tela);
    quadro->setBackground(ViewBackground::NONE);
    quadro->setHeaderVisibility(Visibility::GONE);
    quadro->setFooterVisibility(Visibility::GONE);
    Application::pushActivity(new Activity(quadro));
}

std::string Tela::nomeDe(const std::string& id) const {
    for (const Jogo& g : jogos) if (g.id == id) return g.nome;
    return "";
}

bool Tela::pcPronto() {
    if (pc == Pc::Parear && abertoNoPc) { proxima = 0; recado("Feche antes a transmissão que ficou aberta no PC"); return false; }
    if (pc == Pc::Parear) { if (pin.empty()) parear(); return false; }
    if (pc == Pc::Fora) {
        if (host.address.empty()) { conexao(); return false; }
        (new Aviso("Não achei o PC", fora ? "Você está usando Fora de casa. Confira se o PC está ligado e se a rede privada está ativa nos dois lados." : "Você está usando Em casa. Confira se o PC está ligado e no mesmo Wi-Fi que este aparelho.", cor))
            ->botao("Tentar de novo", [this] { pc = Pc::Procurando; proxima = 0; })->botao("Mudar a conexão", [this] { conexao(); })->botao("Fechar", [] {}, true)->abrir();
        return false;
    }
    if (pc != Pc::Ligado) { proxima = 0; recado("Ainda procurando o PC"); return false; }
    return true;
}

// Encerra o que esta aberto no PC e, em seguida, abre o novo.
void Tela::trocarPara(const AppInfo& novo, const std::string& id) {
    ASYNC_RETAIN
    GameStreamClient::instance().quit(host, [ASYNC_TOKEN, novo, id](const GSResult<bool>& r) {
        ASYNC_RELEASE
        if (!r.isSuccess()) { recado("Não consegui fechar o que estava aberto no PC"); return; }
        abertoNoPc = 0;
        transmitir(novo, id);
    });
}

void Tela::fecharNoPc() {
    ASYNC_RETAIN
    GameStreamClient::instance().quit(host, [ASYNC_TOKEN](const GSResult<bool>& r) { ASYNC_RELEASE if (r.isSuccess()) abertoNoPc = 0; proxima = 0; recado(r.isSuccess() ? "Fechado no PC" : "Não consegui fechar no PC"); });
}

void Tela::desenharRecado(NVGcontext* vg, float w, float h, float dt) {
    if (recadoTempo <= 0) return;
    recadoTempo -= dt;
    const float s = suave(std::min(1.f, std::min((3.6f - recadoTempo) / .25f, recadoTempo / .3f)));
    const std::string t = caber(vg, recadoTexto, 17, w - 240);
    nvgFontSize(vg, 17);
    const float l = nvgTextBounds(vg, 0, 0, t.c_str(), nullptr, nullptr) + 76, x = (w - l) / 2, y = h - 104 + 18 * (1 - s);
    nvgSave(vg);
    nvgGlobalAlpha(vg, lim(s, 0, 1));
    caixa(vg, x - 24, y - 20, l + 48, 88, 0, nvgBoxGradient(vg, x, y + 4, l, 46, 23, 22, nvgRGBAf(0, 0, 0, .6f), nvgRGBAf(0, 0, 0, 0)));
    caixa(vg, x, y, l, 46, 23, nvgLinearGradient(vg, 0, y, 0, y + 46, nvgRGB(32, 39, 55), nvgRGB(17, 21, 32)));
    contorno(vg, x + .75f, y + .75f, l - 1.5f, 44.5f, 22, 1.5f, rgba(cor.r, cor.g, cor.b, .75f));
    gema(vg, x + 22, y + 12, 22);
    texto(vg, x + 50, y + 24, 17, nvgRGB(255, 255, 255), t);
    nvgRestore(vg);
}

void Tela::jogar() {
    if (jogos.empty()) return;
    const Jogo escolhido = jogos[sel];
    som.tocar(Som::Confirma);
    if (!pcPronto()) return;
    const std::string alvo = simples(escolhido.nome), nome = escolhido.nome;
    // O item PRISMA! abre qualquer jogo da lista; sem ele, vale o item com o nome do jogo.
    const AppInfo* geral = pacote.empty() ? nullptr : item("PRISMA!");
    const std::string id = geral ? escolhido.id : "";
    auto app = std::find_if(lista.begin(), lista.end(), [&](const AppInfo& a) { return geral ? a.app_id == geral->app_id : simples(a.name) == alvo; });
    if (app == lista.end()) { recado("Este jogo ainda não está no Sunshine do PC"); return; }
    if (!abertoNoPc) { transmitir(*app, id); return; }
    const bool peloPrisma = geral && abertoNoPc == geral->app_id;
    const bool mesmo = peloPrisma ? abertoId == id : !geral && abertoNoPc == app->app_id;
    auto outro = std::find_if(lista.begin(), lista.end(), [&](const AppInfo& a) { return a.app_id == abertoNoPc; });
    const AppInfo novo = *app;
    std::string nomeOutro = outro == lista.end() ? "Outro jogo" : outro->name;
    if (peloPrisma) { nomeOutro = nomeDe(abertoId); if (nomeOutro.empty()) nomeOutro = "Outro jogo"; }
    auto* d = new Aviso(mesmo ? nome + " ficou aberto" : nomeOutro + " está aberto", mesmo ? "Ele continua no PC desde a última vez. Se você já fechou o jogo por lá, escolha abrir de novo." : "Se você trocar, " + nomeOutro + " fecha, e o que não foi salvo nele pode se perder.", escolhido.cor);
    if (mesmo) d->botao("Continuar", [this, novo, id] { transmitir(novo, id); });
    d->botao(mesmo ? "Abrir de novo" : "Trocar de jogo", [this, novo, id] { trocarPara(novo, id); });
    if (mesmo) d->botao("Fechar o jogo", [this] { fecharNoPc(); });
    d->botao("Cancelar", [] {}, true);
    if (!mesmo) d->marcar(1); // trocar pode perder o jogo: comeca no Cancelar
    d->abrir();
}

void Tela::telaPin(NVGcontext* vg, float w, float h) {
    caixa(vg, 0, 0, w, h, 0, nvgRGBAf(.01f, .015f, .03f, .82f));
    const float lw = 620, lh = 350, x = (w - lw) / 2, y = (h - lh) / 2;
    caixa(vg, x, y, lw, lh, 14, nvgLinearGradient(vg, 0, y, 0, y + lh, escuro(cor, .3f), nvgRGB(10, 12, 20)));
    contorno(vg, x, y, lw, lh, 14, 1.5f, rgba(cor.r, cor.g, cor.b, .8f));
    texto(vg, w / 2, y + 42, 25, nvgRGB(255, 255, 255), "Autorizar no PC", NVG_ALIGN_CENTER, true);
    texto(vg, w / 2, y + 82, 18, nvgRGB(205, 212, 220), "No PC, abra o Sunshine, entre em PIN e digite:", NVG_ALIGN_CENTER);
    for (int i = 0; i < 4 && i < (int)pin.size(); i++) {
        float cx = w / 2 - 190 + i * 98;
        caixa(vg, cx, y + 112, 86, 112, 10, nvgRGBA(255, 255, 255, 22));
        texto(vg, cx + 43, y + 170, 72, nvgRGB(255, 255, 255), pin.substr(i, 1), NVG_ALIGN_CENTER, true);
    }
    texto(vg, w / 2, y + 258, 18, nvgRGB(205, 212, 220), "Endereço no PC:  https://localhost:47990", NVG_ALIGN_CENTER);
    const float bx = w / 2 - 70, by = y + 284;
    caixa(vg, bx, by, 140, 42, 12, nvgRGBAf(1, 1, 1, .1f));
    contorno(vg, bx + .5f, by + .5f, 139, 41, 12, 1, nvgRGBAf(1, 1, 1, .3f));
    tecla(vg, bx + 18, by + 21, "B", nvgRGB(255, 255, 255), nvgRGB(21, 24, 30));
    texto(vg, bx + 50, by + 22, 17, nvgRGB(255, 255, 255), "Cancelar");
    areas.clear(); // com o codigo aberto, so o Cancelar responde ao toque
    areas.push_back({ bx, by, 140, 42, [this] { cancelarPin(); } });
}
void Tela::favoritar() {
    if (jogos.empty() || (aba == 1 && (!naGrade || visiveis.empty()))) return;
    som.tocar(Som::Confirma);
    jogos[sel].favorito = !jogos[sel].favorito;
    salvarFavoritos();
    if (aba != 1) return;
    const size_t p = std::find(visiveis.begin(), visiveis.end(), sel) - visiveis.begin(); // saiu do filtro: fica no vizinho
    filtrar();
    if (!visiveis.empty() && std::find(visiveis.begin(), visiveis.end(), sel) == visiveis.end()) sel = visiveis[0];
    if (!visiveis.empty() && filtro == 1) sel = visiveis[std::min(p, visiveis.size() - 1)];
}
void Tela::salvarFavoritos() { std::ofstream f(pasta + "favoritos.txt", std::ios::trunc); for (Jogo& g : jogos) if (g.favorito) f << g.id << "\n"; }

// Parada: a arte cobre a tela. Escolhendo: ela se afasta e aparece inteira acima das capas.
void Tela::fundo(NVGcontext* vg, int n, float w, float h, float alfa) {
    if (n < 0 || !jogos[n].fundo || alfa <= 0) return;
    int larga = imagens.pegar(vg, pasta + jogos[n].id + "-faixa.jpg"), cheia = painel < 1 || troca >= 1 ? imagens.pegar(vg, pasta + jogos[n].id + "-fundo.jpg") : 0;
    if (!larga && !(cheia && painel <= 0)) { if (n == sel) troca = 0; return; } // segura a troca ate a arte chegar
    float ah = h * 1.02f + (ALTURA_ARTE - h * 1.02f) * painel, y = -(h * .01f) * (1 - painel);
    // a cheia e um recorte da larga: as duas seguem o mesmo ponto de foco e se encaixam em qualquer momento
    const float foco = jogos[n].foco, total = ah * 1920 / 620;
    auto por = [&](int img, float a) {
        int iw, ih;
        nvgImageSize(vg, img, &iw, &ih);
        float lw = ah * iw / ih, x = (w - total) * foco + (total - lw) * foco;
        caixa(vg, std::max(0.f, x), 0, std::min(w, x + lw) - std::max(0.f, x), std::min(h, ah + y), 0, nvgImagePattern(vg, x, y, lw, ah, 0, img, a));
    };
    if (larga && (painel > 0 || !cheia)) por(larga, alfa);
    if (cheia && painel < 1) por(cheia, larga ? alfa * (1 - painel) : alfa);
}

void Tela::topo(NVGcontext* vg, float w) {
    degrade(vg, 0, 0, w, 72, nvgRGBA(7, 9, 16, 200), nvgRGBA(7, 9, 16, 0));
    const float y = 30;
    gema(vg, 44, y - 15, 30);
    float x = 74;
    x += texto(vg, x, y, 20, nvgRGB(255, 255, 255), "PRISMA!", NVG_ALIGN_LEFT, true) + 26;
    x += tecla(vg, x, y, "L", nvgRGBA(255, 255, 255, 60), nvgRGB(255, 255, 255)) + 16;
    const char* abas[] = { "Início", "Biblioteca" };
    for (int i = 0; i < 2; i++) {
        float l = texto(vg, x, y, 17, i != aba ? nvgRGB(176, 184, 192) : nvgRGB(255, 255, 255), abas[i], NVG_ALIGN_LEFT, i == aba);
        if (i == aba) { // o risco escorrega ate a aba nova
            if (!marcaL) { marcaX = x; marcaL = l; }
            marcaX += (x - marcaX) * .22f; marcaL += (l - marcaL) * .22f;
            caixa(vg, marcaX, y + 15, marcaL, 3, 1.5f, rgba(cor.r, cor.g, cor.b, 1));
        }
        areas.push_back({ x - 10, 0, l + 20, 58, [this, i] { mudarAba(i); } });
        x += l + 22;
    }
    tecla(vg, x - 4, y, "R", nvgRGBA(255, 255, 255, 60), nvgRGB(255, 255, 255));
    std::time_t t = std::time(nullptr);
    char hora[8];
    std::strftime(hora, sizeof hora, "%H:%M", std::localtime(&t));
    float d = w - 44;
    const NVGcolor c = nvgRGB(221, 226, 230);
    if (Application::getPlatform()->canShowBatteryLevel()) d -= texto(vg, d, y, 16, c, std::to_string(Application::getPlatform()->getBatteryLevel()) + "%", NVG_ALIGN_RIGHT) + 20;
    d -= texto(vg, d, y, 16, c, hora, NVG_ALIGN_RIGHT) + 22;
    const char* nomes[] = { "Procurando o PC", "PC não encontrado", "Falta autorizar no PC", "PC ligado" };
    const NVGcolor luz[] = { nvgRGB(140, 148, 156), nvgRGB(225, 84, 84), nvgRGB(255, 200, 61), nvgRGB(66, 222, 128) };
    std::string estado = nomes[(int)pc];
    if (pc == Pc::Fora && host.address.empty()) estado = "Escolher o PC";
    else if (pc == Pc::Ligado || pc == Pc::Fora) estado += fora ? " · Fora" : " · Em casa";
    if (pc == Pc::Ligado && abertoNoPc) { // o que ficou aberto no PC
        const AppInfo* geral = item("PRISMA!");
        if (geral && geral->app_id == abertoNoPc) { const std::string n = nomeDe(abertoId); if (!n.empty()) estado = "Aberto: " + caber(vg, n, 16, 190); }
    }
    d -= texto(vg, d, y, 16, c, estado, NVG_ALIGN_RIGHT) + 12;
    areas.push_back({ d - 12, 0, 290, 58, [this] { if (pc == Pc::Parear) pcPronto(); else conexao(); } });
    nvgBeginPath(vg); nvgCircle(vg, d, y + 1, 4.5f); nvgFillColor(vg, luz[(int)pc]); nvgFill(vg);
}

void Tela::destaque(NVGcontext* vg, float h) {
    const Jogo& j = jogos[sel];
    float y = h - 184 - painel * 140, a = lim(troca * 2, 0, 1);
    nvgSave(vg);
    int img = j.logo ? imagens.pegar(vg, pasta + j.id + "-logo.png") : 0;
    if (img) {
        int iw, ih;
        nvgImageSize(vg, img, &iw, &ih);
        float k = std::min((380.f - painel * 110) / iw, (170.f - painel * 60) / ih), lw = iw * k, lh = ih * k;
        caixa(vg, 46, y - 20 - lh, lw, lh, 0, nvgImagePattern(vg, 46, y - 20 - lh, lw, lh, 0, img, a));
    } else if (!j.logo) texto(vg, 46, y - 44, 44 - painel * 10, rgba(255, 255, 255, a), j.nome, NVG_ALIGN_LEFT, true);
    texto(vg, 46, y, 16, nvgRGBAf(.9f, .92f, .94f, 1), j.info);
    float b = 1 - lim(painel * 2, 0, 1);
    if (b > 0) {
        nvgGlobalAlpha(vg, b * entrada);
        const float yb = y + 22, xb = 46, ab = 56, lj = pc == Pc::Parear ? 236 : 172, xf = xb + lj + 14, lf = ab + 112 * fFav, r = 13;
        // marcado: branco com brilho na cor do jogo. Solto: vidro escuro com um fio de luz.
        auto botaoVidro = [&](float x, float larg, float f) {
            if (f > .01f) caixa(vg, x - 34, yb - 30, larg + 68, ab + 68, 0, nvgBoxGradient(vg, x, yb + 3, larg, ab, r, 30, rgba(cor.r, cor.g, cor.b, .7f * f), rgba(cor.r, cor.g, cor.b, 0)));
            caixa(vg, x, yb, larg, ab, r, nvgRGBAf(.06f, .08f, .12f, .72f));
            contorno(vg, x + .5f, yb + .5f, larg - 1, ab - 1, r, 1, nvgRGBAf(1, 1, 1, .26f * (1 - f)));
            if (f > .01f) caixa(vg, x, yb, larg, ab, r, nvgLinearGradient(vg, 0, yb, 0, yb + ab, nvgRGBAf(1, 1, 1, f), rgba(222 + cor.r * .1f, 222 + cor.g * .1f, 222 + cor.b * .1f, f)));
        };
        auto tinta = [](float f) { return nvgRGBAf(1 - .94f * f, 1 - .93f * f, 1 - .9f * f, 1); }; // branca no vidro, quase preta no branco
        botaoVidro(xb, lj, fJogar);
        const NVGcolor tj = tinta(fJogar);
        nvgBeginPath(vg); nvgMoveTo(vg, xb + 34, yb + 19); nvgLineTo(vg, xb + 50, yb + 28); nvgLineTo(vg, xb + 34, yb + 37); nvgClosePath(vg);
        nvgLineJoin(vg, NVG_ROUND); nvgStrokeWidth(vg, 2.5f); nvgStrokeColor(vg, tj); nvgStroke(vg); nvgFillColor(vg, tj); nvgFill(vg);
        texto(vg, xb + 64, yb + 29, 21, tj, pc == Pc::Parear ? "Autorizar PC" : "Jogar", NVG_ALIGN_LEFT, true);
        botaoVidro(xf, lf, fFav);
        estrela(vg, xf + ab / 2, yb + ab / 2, 12, j.favorito ? nvgRGB(245, 176, 20) : tinta(fFav), j.favorito);
        if (fFav > .5f) { NVGcolor t = tinta(fFav); t.a = (fFav - .5f) * 2; texto(vg, xf + ab - 2, yb + 29, 17, t, j.favorito ? "Remover" : "Favoritar"); }
        if (!embaixo) { areas.push_back({ xb, yb, lj, ab, [this] { botao = 0; jogar(); } }); areas.push_back({ xf, yb, lf, ab, [this] { botao = 1; favoritar(); } }); }
    }
    nvgRestore(vg);
}

void Tela::faixa(NVGcontext* vg, float w, float h) {
    const float lc = 140, ac = 210, passo = lc + 18;
    float y = h + 12 - 290 * painel, total = jogos.size() * passo - 20, max = std::max(0.f, total - (w - 92));
    float alvo = lim(sel * passo - (w - 92) / 2 + lc / 2, 0, max);
    rola += (alvo - rola) * .18f;
    for (int volta = 0; volta < 2; volta++) for (int i = 0; i < (int)jogos.size(); i++) {
        if ((i == sel) != (volta == 1)) continue; // a escolhida por cima
        float x = 46 + i * passo - rola, z = i == sel ? 1 + .1f * painel : 1, lw = lc * z, lh = ac * z, cx = x - (lw - lc) / 2, cy = y - (lh - ac) * .75f;
        if (cx > w || cx + lw < 0) continue;
        int img = imagens.pegar(vg, pasta + jogos[i].id + "-capa.jpg");
        float a = lim(painel * 1.6f, 0, 1);
        if (i == sel && painel > .01f) {
            NVGpaint b = nvgBoxGradient(vg, cx - 3, cy - 3, lw + 6, lh + 6, 12, 34, rgba(cor.r, cor.g, cor.b, .95f * painel), rgba(cor.r, cor.g, cor.b, 0));
            caixa(vg, cx - 40, cy - 40, lw + 80, lh + 80, 0, b);
        }
        if (img) caixa(vg, cx, cy, lw, lh, 7, nvgImagePattern(vg, cx, cy, lw, lh, 0, img, a)); else caixa(vg, cx, cy, lw, lh, 7, escuro(jogos[i].cor, .3f, a));
        if (jogos[i].favorito) estrela(vg, cx + lw - 17, cy + 17, 10, nvgRGBAf(1, .78f, .24f, a), true);
        if (i == sel && painel > .01f) contorno(vg, cx - 5, cy - 5, lw + 10, lh + 10, 11, 3.5f, nvgRGBAf(1, 1, 1, painel));
        areas.push_back({ cx, cy, lw, lh, [this, i] { if (!embaixo) descer(true); else if (i == sel) descer(false); else escolher(i); } });
    }
    // seta que pulsa: tem mais jogos para baixo
    float a = 1 - lim(painel * 3, 0, 1);
    if (a > 0) {
        float p = std::sin(tempo * 3.2f) * 3, cy = h - 74, lt = 190, cx = w / 2 - lt / 2;
        caixa(vg, cx, cy - 18, lt, 36, 18, nvgRGBAf(.03f, .04f, .07f, .62f * a));
        contorno(vg, cx, cy - 18, lt, 36, 18, 1.5f, rgba(cor.r, cor.g, cor.b, .75f * a));
        texto(vg, cx + 20, cy + 1, 16, nvgRGBAf(1, 1, 1, a), "Mais jogos", NVG_ALIGN_LEFT);
        nvgBeginPath(vg); nvgMoveTo(vg, cx + lt - 36, cy - 4 + p); nvgLineTo(vg, cx + lt - 27, cy + 5 + p); nvgLineTo(vg, cx + lt - 18, cy - 4 + p);
        nvgStrokeWidth(vg, 2.8f); nvgLineCap(vg, NVG_ROUND); nvgLineJoin(vg, NVG_ROUND); nvgStrokeColor(vg, nvgRGBAf(1, 1, 1, a)); nvgStroke(vg);
        if (!embaixo) areas.push_back({ cx, cy - 24, lt, 48, /* alvo maior que o desenho */ [this] { descer(true); } });
    }
}

void Tela::biblioteca(NVGcontext* vg, float w, float h) {
    const float topoY = 58, lado = 232, fim = h - 46;
    // menu lateral
    caixa(vg, 0, topoY, lado, fim - topoY, 0, nvgRGBAf(.03f, .04f, .065f, .74f));
    caixa(vg, lado, topoY, 1, fim - topoY, 0, nvgRGBAf(1, 1, 1, .13f));
    caixa(vg, lado + 1, topoY, w - lado - 1, fim - topoY, 0, nvgRGBAf(.03f, .035f, .06f, .4f));
    auto marca = [&](float y, float alt, bool ligado, bool foco) {
        if (ligado || foco) caixa(vg, 16, y, lado - 32, alt, 8, nvgRGBAf(1, 1, 1, foco ? .2f : .1f));
        if (ligado) caixa(vg, 16, y + 9, 3, alt - 18, 1.5f, rgba(cor.r, cor.g, cor.b, 1));
        if (foco) contorno(vg, 16, y, lado - 32, alt, 8, 2, nvgRGBAf(1, 1, 1, .95f));
    };
    const float yb = topoY + 20;
    caixa(vg, 16, yb, lado - 32, 46, 8, nvgRGBAf(1, 1, 1, .1f));
    if (!naGrade && !item_) contorno(vg, 16, yb, lado - 32, 46, 8, 2, nvgRGBAf(1, 1, 1, .95f));
    nvgBeginPath(vg); nvgCircle(vg, 35, yb + 21, 7); nvgMoveTo(vg, 40, yb + 26); nvgLineTo(vg, 45, yb + 31); nvgLineCap(vg, NVG_ROUND); nvgStrokeWidth(vg, 2); nvgStrokeColor(vg, nvgRGB(190, 198, 206)); nvgStroke(vg);
    texto(vg, 56, yb + 24, 16, busca.empty() ? nvgRGB(160, 168, 176) : nvgRGB(255, 255, 255), busca.empty() ? "Buscar" : caber(vg, busca, 16, lado - 84));
    areas.push_back({ 16, yb, lado - 32, 46, [this] { naGrade = false; item_ = 0; buscar(); } });
    for (int i = 0; i < 5; i++) {
        const float y = yb + 62 + i * 52;
        const bool ligado = filtro == i, foco = !naGrade && item_ == i + 1;
        marca(y, 48, ligado, foco);
        texto(vg, 36, y + 25, 17, ligado || foco ? nvgRGB(255, 255, 255) : nvgRGB(200, 206, 212), FILTROS[i]);
        texto(vg, lado - 34, y + 25, 15, nvgRGB(150, 158, 166), std::to_string(std::count_if(jogos.begin(), jogos.end(), [&](const Jogo& g) { return passa(g, i); })), NVG_ALIGN_RIGHT);
        areas.push_back({ 16, y, lado - 32, 48, [this, i] { naGrade = false; som.tocar(Som::Passo); filtrarPor(i); } });
    }

    const float x0 = lado + 28;
    if (visiveis.empty()) {
        const char* t = !busca.empty() ? "Nenhum jogo com esse nome" : filtro == 1 ? "Nenhum favorito ainda" : "Nenhum jogo aqui";
        const char* s = !busca.empty() ? "Aperte B para limpar a busca" : filtro == 1 ? "Marque um jogo com X" : jogos.empty() ? (pc == Pc::Ligado ? "No PC, abra o PRISMA! e entre em Ajustes" : "A lista chega sozinha quando o PC estiver ligado") : "Escolha outro filtro";
        texto(vg, (lado + w) / 2, h / 2 - 16, 26, nvgRGB(255, 255, 255), t, NVG_ALIGN_CENTER, true);
        texto(vg, (lado + w) / 2, h / 2 + 18, 17, nvgRGB(180, 188, 196), s, NVG_ALIGN_CENTER);
        return;
    }
    texto(vg, x0, 86, 26, nvgRGB(255, 255, 255), caber(vg, jogos[sel].nome, 26, w - x0 - 40), NVG_ALIGN_LEFT, true);
    texto(vg, x0, 117, 15, nvgRGB(198, 204, 210), jogos[sel].info);

    const float gy = 134, lc = 140, ac = 210, px = (w - x0 - 36 - lc) / (COLUNAS - 1), py = ac + 46, vis = fim - gy;
    const int n = (int)visiveis.size(), p = (int)(std::find(visiveis.begin(), visiveis.end(), sel) - visiveis.begin());
    const float total = ((n - 1) / COLUNAS + 1) * py + 16;
    rolaBib += (lim((p / COLUNAS) * py - (vis - py) / 2, 0, std::max(0.f, total - vis)) - rolaBib) * .18f;
    nvgSave(vg);
    nvgIntersectScissor(vg, lado + 1, gy, w - lado - 1, vis);
    for (int i = 0; i < n; i++) {
        const int k = visiveis[i];
        const float x = x0 + (i % COLUNAS) * px, y = gy + 14 + (i / COLUNAS) * py - rolaBib;
        if (y > fim || y + py < gy) continue;
        const bool foco = k == sel && naGrade;
        if (foco) {
            caixa(vg, x - 36, y - 36, lc + 72, ac + 72, 0, nvgBoxGradient(vg, x - 3, y - 3, lc + 6, ac + 6, 12, 30, rgba(cor.r, cor.g, cor.b, .9f), rgba(cor.r, cor.g, cor.b, 0)));
        }
        const int img = imagens.pegar(vg, pasta + jogos[k].id + "-capa.jpg");
        if (img) caixa(vg, x, y, lc, ac, 7, nvgImagePattern(vg, x, y, lc, ac, 0, img, 1)); else caixa(vg, x, y, lc, ac, 7, escuro(jogos[k].cor, .3f));
        if (jogos[k].favorito) estrela(vg, x + lc - 17, y + 17, 10, nvgRGBAf(1, .78f, .24f, 1), true);
        if (foco) contorno(vg, x - 4, y - 4, lc + 8, ac + 8, 10, 3, nvgRGB(255, 255, 255));
        texto(vg, x + lc / 2, y + ac + 22, 14, foco ? nvgRGB(255, 255, 255) : nvgRGB(200, 206, 212), caber(vg, jogos[k].nome, 14, std::min(px - 8, lc + 22)), NVG_ALIGN_CENTER);
        const float ay = std::max(gy, y), ab = std::min(fim, y + ac + 36);
        if (ab > ay) areas.push_back({ x, ay, lc, ab - ay, [this, k] { if (k == sel && naGrade) jogar(); else { naGrade = true; escolher(k); } } });
    }
    nvgRestore(vg);
    if (total > vis + 1) { // onde estou na lista
        const float alt = vis - 24, b = std::max(40.f, alt * vis / total);
        caixa(vg, w - 12, gy + 12 + (alt - b) * rolaBib / (total - vis), 4, b, 2, nvgRGBAf(1, 1, 1, .35f));
    }
}

void Tela::rodape(NVGcontext* vg, float w, float h) {
    caixa(vg, 0, h - 46, w, 46, 0, nvgRGBA(7, 9, 16, 205));
    std::vector<std::pair<std::string, std::string>> d;
    if (aba == 1) {
        d = { { "+", "Ajustes" }, { "B", busca.empty() ? "Voltar" : "Limpar busca" }, { "Y", "Buscar" } };
        if (naGrade) { d.push_back({ "X", "Favorito" }); d.push_back({ "A", pc == Pc::Parear ? "Autorizar" : "Jogar" }); }
        else if (!item_ || !visiveis.empty()) d.push_back({ "A", item_ ? "Ver jogos" : "Digitar" });
    }
    else if (embaixo) d = { { "+", "Ajustes" }, { "B", "Voltar" }, { "X", "Favorito" }, { "A", "Escolher" } };
    else d = { { "+", "Ajustes" }, { "Y", "Música" }, { "X", "Favorito" }, { "A", botao ? "Favoritar" : pc == Pc::Parear ? "Autorizar" : "Jogar" } };
    d.insert(d.begin() + 1, { "−", "Conexão" });
    float x = w - 44;
    for (auto& i : d) { x -= texto(vg, x, h - 22, 16, nvgRGB(230, 234, 238), i.second, NVG_ALIGN_RIGHT) + 32; tecla(vg, x, h - 23, i.first, nvgRGB(255, 255, 255), nvgRGB(21, 24, 30)); x -= 24; }
    if (aba == 1) texto(vg, 24, h - 22, 15, nvgRGB(160, 168, 176), visiveis.size() == 1 ? "1 jogo" : std::to_string(visiveis.size()) + " jogos");
    else if (!jogos.empty()) texto(vg, 46, h - 22, 15, nvgRGB(160, 168, 176), std::to_string(sel + 1) + " de " + std::to_string(jogos.size()));
}

// Os cristais chegam de longe, tres sombras coloridas se juntam e formam o nome.
void Tela::abertura(NVGcontext* vg, float w, float h, float dt) {
    tIntro += dt;
    float t = tIntro, alfa = lim((2.75f - t) / .45f, 0, 1);
    if (alfa <= 0) return;
    nvgSave(vg);
    nvgGlobalAlpha(vg, alfa);
    degrade(vg, 0, 0, w, h * .5f, nvgRGB(1, 2, 10), nvgRGB(5, 11, 40));
    degrade(vg, 0, h * .5f, w, h * .26f, nvgRGB(5, 11, 40), nvgRGB(11, 37, 96));
    degrade(vg, 0, h * .76f, w, h * .24f + 1, nvgRGB(11, 37, 96), nvgRGB(2, 5, 20));
    cristaisIntro.recuo = 9 * (1 - suave(t / 2));
    cristaisIntro.quadro(dt);
    cristaisIntro.desenhar(vg, w, h, { 70, 170, 255 }, 0, 1);
    float a = lim((t - .55f) / .6f, 0, 1), nome = lim((t - 1.05f) / .45f, 0, 1), falta = 1 - lim((t - .55f) / 1.05f, 0, 1), sep = falta * falta, z = 1.16f - .16f * suave(a);
    nvgTranslate(vg, w / 2, h / 2 + 46);
    nvgScale(vg, z, z);
    if (nome > 0) {
        nvgGlobalAlpha(vg, alfa * nome);
        nvgSave(vg);
        nvgScale(vg, 1, .5f); // brilho oval
        caixa(vg, -430, -430, 860, 860, 0, nvgRadialGradient(vg, 0, 0, 20, 425, nvgRGBA(26, 159, 255, 95), nvgRGBA(26, 159, 255, 0)));
        nvgRestore(vg);
        gema(vg, -52, -246, 162);
    }
    if (a > 0) {
        const NVGcolor cores[] = { nvgRGB(255, 59, 92), nvgRGB(53, 240, 160), nvgRGB(61, 139, 255), nvgRGB(255, 255, 255) };
        nvgTextLetterSpacing(vg, 11);
        for (int i = 0; i < 4; i++) {
            if (i < 3 && sep <= .0005f) continue; // ja juntas: so o branco
            nvgGlobalAlpha(vg, alfa * (i < 3 ? a * .75f : nome));
            texto(vg, i < 3 ? (i - 1) * 78 * sep : 0, i < 3 ? (i == 1 ? -18 : 10) * sep : 0, 116, cores[i], "PRISMA!", NVG_ALIGN_CENTER, true);
        }
        nvgTextLetterSpacing(vg, 0);
    }
    nvgRestore(vg);
    float luz = t < .55f ? 0 : .28f * lim(1 - (t - .55f) / .5f, 0, 1);
    if (luz > 0) caixa(vg, 0, 0, w, h, 0, nvgRGBAf(1, 1, 1, luz));
}

void Tela::draw(NVGcontext* vg, float x, float y, float w, float h, Style style, FrameContext* ctx) {
    Time ag = getCPUTimeUsec();
    const bool frente = Application::getCurrentFocus() == this;
    if (ultimo && ag - ultimo > 1000000) proxima = 0; // voltou de um jogo ou de outra tela
    if (frente && tempo >= proxima) ligar();
    if (frente && !ofereceu && tIntro >= 2.75f) { ofereceu = true; if (Settings::instance().hosts().empty()) conexao(); } // primeira vez
    if (ensaio) ensaiar();
    float dt = ultimo ? lim((ag - ultimo) / 1000000.f, 0, .1f) : .016f;
    ultimo = ag; tempo += dt;
    painel += ((embaixo ? 1.f : 0.f) - painel) * std::min(1.f, dt * 10);
    if (std::fabs(painel - (embaixo ? 1 : 0)) < .002f) painel = embaixo ? 1 : 0;
    troca = std::min(1.f, troca + dt / .35f);
    entrada = std::min(1.f, entrada + dt / .28f);
    if (!jogos.empty()) { const Cor& a = jogos[sel].cor; float k = std::min(1.f, dt * 8); cor.r += (a.r - cor.r) * k; cor.g += (a.g - cor.g) * k; cor.b += (a.b - cor.b) * k; }
    fJogar += ((botao ? 0.f : 1.f) - fJogar) * std::min(1.f, dt * 14);
    fFav += ((botao ? 1.f : 0.f) - fFav) * std::min(1.f, dt * 14);
    cristais.quadro(dt);
    imagens.receber(vg);
    areas.clear();

    som.quadro(frente && !semMusica && tIntro > 1.6f);

    nvgSave(vg);
    nvgTranslate(vg, x, y);
    if (tIntro < 2.3f) { // enquanto a abertura cobre tudo, so adianta as artes
        for (size_t i = 0; i < jogos.size() && i < 10; i++) imagens.pegar(vg, pasta + jogos[i].id + "-capa.jpg");
        if (!jogos.empty() && jogos[sel].logo) imagens.pegar(vg, pasta + jogos[sel].id + "-logo.png");
        if (!jogos.empty() && jogos[sel].fundo) imagens.pegar(vg, pasta + jogos[sel].id + "-fundo.jpg");
        if (!jogos.empty() && jogos[sel].fundo) imagens.pegar(vg, pasta + jogos[sel].id + "-faixa.jpg");
        abertura(vg, w, h, dt);
        nvgRestore(vg);
        return;
    }
    degrade(vg, 0, 0, w, h * .5f, nvgRGB(2, 2, 4), escuro(cor, .13f));
    degrade(vg, 0, h * .5f, w, h * .27f + 1, escuro(cor, .13f), escuro(cor, .4f));
    degrade(vg, 0, h * .77f, w, h * .23f + 1, escuro(cor, .4f), nvgRGB(3, 3, 6));
    if (!jogos.empty() && aba == 0) {
        if (troca < 1) fundo(vg, anterior, w, h, 1);
        fundo(vg, sel, w, h, suave(troca) * entrada);
        // a arte termina se desfazendo na cor do jogo, logo atras das capas
        float fim = h * 1.02f + (ALTURA_ARTE - h * 1.02f) * painel, some = 280 - 110 * painel;
        degrade(vg, 0, fim - some, w, some + 1, escuro(cor, .2f, 0), escuro(cor, .2f, 1));
        if (fim < h) degrade(vg, 0, fim, w, h - fim, escuro(cor, .2f), nvgRGB(5, 6, 10));
        // sombra so atras do nome e dos botoes, para nao apagar a arte
        float sy = h - 190 - painel * 170;
        caixa(vg, 0, 0, w, h, 0, nvgRadialGradient(vg, 120, sy, 60, 560, escuro(cor, .07f, .8f), escuro(cor, .07f, 0)));
    }
    cristais.desenhar(vg, w, h, cor, painel * .55f, 1);
    nvgSave(vg);
    if (entrada < 1) { nvgGlobalAlpha(vg, entrada); nvgTranslate(vg, vemDe * 46 * (1 - suave(entrada)), 0); }
    if (aba == 1) biblioteca(vg, w, h);
    else if (!jogos.empty()) { faixa(vg, w, h); destaque(vg, h); }
    else { texto(vg, w / 2, h / 2 - 20, 40, nvgRGB(255, 255, 255), "Nenhum jogo ainda", NVG_ALIGN_CENTER, true); texto(vg, w / 2, h / 2 + 28, 22, nvgRGB(200, 206, 212), (pc == Pc::Ligado ? "No PC, abra o PRISMA! e entre em Ajustes" : "A lista chega sozinha quando o PC estiver ligado"), NVG_ALIGN_CENTER); }
    nvgRestore(vg);
    topo(vg, w);
    rodape(vg, w, h);
    desenharRecado(vg, w, h, dt);
    if (tIntro < 2.75f) abertura(vg, w, h, dt);
    if (!pin.empty()) telaPin(vg, w, h);
    if (troca >= 1 && embaixo) for (int v : { sel - 1, sel + 1 }) if (v >= 0 && v < (int)jogos.size() && jogos[v].fundo) imagens.pegar(vg, pasta + jogos[v].id + "-faixa.jpg"); // vizinhos prontos
    nvgRestore(vg);
    // toque usa coordenadas da tela
    for (Area& a : areas) { a.x += x; a.y += y; }
    imagens.limitar(vg, "-fundo.jpg", 3); // 8 MB cada
    imagens.limitar(vg, "-faixa.jpg", 6);
    imagens.limitar(vg, "-capa.jpg", 60);

}

// ---------- pausa, por cima da transmissao ----------
Pausa::Pausa(StreamingView* t) : transmissao(t) {
    setFocusable(true);
    setHideHighlight(true);
    const std::string nome = t->openedName;
    itens.push_back({ "Continuar", "", [this] { dismiss(); } });
    itens.push_back({ "Voltar ao menu", nome.empty() ? "O PC continua como está" : nome + " continua aberto no PC", [this] { StreamingView* v = transmissao; dismiss([v] { v->terminate(false); }); } });
    if (nome.empty()) itens.push_back({ "Encerrar", "Termina a sessão no PC", [this] { StreamingView* v = transmissao; dismiss([v] { v->terminate(true); }); } });
    else itens.push_back({ "Fechar " + nome, "O que não foi salvo se perde", [this] { fechar(); }, true });
    itens.push_back({ "Controlar o mouse", "Analógico move, ZR clica, X abre o teclado", [this] { StreamingView* v = transmissao; dismiss([v] { Application::pushActivity(new Activity(new StreamingInputOverlay(v))); }); } });
    itens.push_back({ "Mais opções", "Imagem, som e botões", [this] { StreamingView* v = transmissao; dismiss([v] { Application::pushActivity(new Activity(new IngameOverlay(v))); }); } });
    auto liga = [this](ControllerButton b, std::function<void()> f, bool r = false) { registerAction("", b, [this, f](View*) { if (fechando < 0) f(); return true; }, true, r); };
    liga(BUTTON_NAV_DOWN, [this] { marcar(sel + 1); }, true);
    liga(BUTTON_NAV_UP, [this] { marcar(sel - 1); }, true);
    liga(BUTTON_A, [this] { usar(sel); });
    liga(BUTTON_B, [this] { dismiss(); });
    addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus s, Sound*) {
        if (s.state != GestureState::END || fechando >= 0) return;
        if (s.position.x > LARGURA) { dismiss(); return; }
        for (int i = 0; i < (int)itens.size(); i++) if (s.position.y >= linha(i) && s.position.y < linha(i) + ALTURA) { sel = i; usar(i); return; }
    }));
}

float Pausa::linha(int i) const { return topoY + 132 + i * (ALTURA + 8); }
void Pausa::marcar(int n) { n = std::max(0, std::min((int)itens.size() - 1, n)); if (n != sel) { sel = n; confirmar = -1; } }

void Pausa::usar(int i) {
    if (itens[i].confirma && confirmar != i) { confirmar = i; return; } // jogo: pede uma segunda vez
    auto f = itens[i].fazer; // dismiss apaga esta tela
    f();
}

// Pede ao PRISMA! do PC para fechar (Ctrl+Alt+Shift+F24). Quando o jogo fecha, o PC encerra a transmissao sozinho.
void Pausa::fechar() {
    fechando = 0;
    Logger::info("PRISMA: pedindo ao PC para fechar");
    const char mods = MODIFIER_CTRL | MODIFIER_ALT | MODIFIER_SHIFT;
    LiSendKeyboardEvent(0x87, KEY_ACTION_DOWN, mods);
    delay(80, [mods] { LiSendKeyboardEvent(0x87, KEY_ACTION_UP, mods); });
}

void Pausa::draw(NVGcontext* vg, float x, float y, float w, float h, Style style, FrameContext* ctx) {
    const Time ag = getCPUTimeUsec();
    const float dt = ultimo ? lim((ag - ultimo) / 1000000.f, 0, .1f) : 0;
    ultimo = ag;
    chega = std::min(1.f, chega + dt / .22f);
    if (fechando >= 0 && (fechando += dt) > 7) { // o PC nao respondeu ao pedido
        fechando = -1; confirmar = -1;
        StreamingView* v = transmissao;
        brls::sync([this, v] { dismiss([v] { v->terminate(true); }); });
        return;
    }
    if (prisma::teste("PRISMA_PAUSA") && fechando < 0) { // ensaio: escolhe Fechar e confirma
        ensaio += dt;
        if (ensaio > 1 && !sel) marcar(2);
        if (ensaio > 3 && confirmar < 0) usar(2);
        if (ensaio > 5) usar(2);
    }
    if (fechando >= 0) { // cobre a transmissao na hora: dela para a frente, so o PRISMA!
        fechou = std::min(1.f, fechou + dt / .16f);
        nvgSave(vg);
        nvgGlobalAlpha(vg, suave(fechou));
        degrade(vg, x, y, w, h * .55f + 1, nvgRGB(2, 3, 8), nvgRGB(8, 14, 38));
        degrade(vg, x, y + h * .55f, w, h * .45f + 1, nvgRGB(8, 14, 38), nvgRGB(4, 6, 16));
        const float cx = x + w / 2, cy = y + h / 2, l = 280, bl = l / 3, passo = std::fmod(fechando * .75f, 1.f), bx = cx - l / 2 + (l + bl) * passo - bl;
        gema(vg, cx - 36, cy - 128 + 4 * std::sin(fechando * 3), 72);
        texto(vg, cx, cy, 34, nvgRGB(255, 255, 255), caber(vg, transmissao->openedName, 34, w - 200), NVG_ALIGN_CENTER, true);
        texto(vg, cx, cy + 42, 19, nvgRGB(190, 198, 206), fechando < 4 ? "Fechando e voltando ao menu…" : "Quase lá…", NVG_ALIGN_CENTER);
        caixa(vg, cx - l / 2, cy + 84, l, 4, 2, nvgRGBAf(1, 1, 1, .16f));
        const float a = std::max(bx, cx - l / 2), b = std::min(bx + bl, cx + l / 2);
        if (b > a) caixa(vg, a, cy + 84, b - a, 4, 2, nvgRGB(255, 255, 255));
        nvgRestore(vg);
        return;
    }
    const float s = suave(chega), px = x - LARGURA * (1 - s);
    topoY = y + 34;
    caixa(vg, x, y, w, h, 0, nvgRGBAf(0, 0, 0, .45f * s));
    caixa(vg, px, y, LARGURA, h, 0, nvgLinearGradient(vg, 0, y, 0, y + h, nvgRGBAf(.045f, .06f, .1f, .97f), nvgRGBAf(.02f, .025f, .045f, .97f)));
    caixa(vg, px + LARGURA, y, 1, h, 0, nvgRGBAf(1, 1, 1, .16f));
    gema(vg, px + 34, topoY, 30);
    texto(vg, px + 66, topoY + 15, 20, nvgRGB(255, 255, 255), "PRISMA!", NVG_ALIGN_LEFT, true);
    const std::string nome = transmissao->openedName.empty() ? transmissao->getApp().name : transmissao->openedName;
    texto(vg, px + 34, topoY + 74, 28, nvgRGB(255, 255, 255), caber(vg, nome, 28, LARGURA - 68), NVG_ALIGN_LEFT, true);
    texto(vg, px + 34, topoY + 104, 15, nvgRGB(160, 168, 176), "Transmitindo do PC");
    for (int i = 0; i < (int)itens.size(); i++) {
        const float yy = linha(i);
        const bool foco = i == sel, pede = confirmar == i;
        if (foco) caixa(vg, px + 20, yy, LARGURA - 40, ALTURA, 11, pede ? nvgRGB(255, 196, 107) : nvgRGB(255, 255, 255));
        const NVGcolor c = foco ? nvgRGB(14, 17, 25) : nvgRGBAf(1, 1, 1, .95f), c2 = foco ? nvgRGB(70, 76, 88) : nvgRGBAf(.63f, .66f, .69f, 1);
        const std::string sub = pede ? "Aperte A de novo para fechar" : itens[i].detalhe;
        texto(vg, px + 38, yy + (sub.empty() ? ALTURA / 2 + 1 : 22), 19, c, caber(vg, itens[i].nome, 19, LARGURA - 80), NVG_ALIGN_LEFT, foco);
        if (!sub.empty()) texto(vg, px + 38, yy + 43, 14, pede ? nvgRGB(60, 40, 5) : c2, caber(vg, sub, 14, LARGURA - 80));
    }
    float bx = px + 34;
    for (auto& b : { std::make_pair("A", "Escolher"), std::make_pair("B", "Continuar") }) { bx += tecla(vg, bx, y + h - 30, b.first, nvgRGB(255, 255, 255), nvgRGB(21, 24, 30)) + 8; bx += texto(vg, bx, y + h - 29, 15, nvgRGB(230, 234, 238), b.second) + 24; }
}

// ---------- avisos ----------
Aviso* Aviso::atual = nullptr;

Aviso::Aviso(const std::string& titulo, const std::string& texto, const Cor& cor) : titulo(titulo), texto_(texto), r(cor.r), g(cor.g), b(cor.b) {
    setFocusable(true);
    setHideHighlight(true);
    auto liga = [this](ControllerButton k, std::function<void()> f, bool repete = false) { registerAction("", k, [this, f](View*) { if (!saindo) f(); return true; }, true, repete); };
    liga(BUTTON_NAV_DOWN, [this] { marcar(sel + 1); }, true);
    liga(BUTTON_NAV_UP, [this] { marcar(sel - 1); }, true);
    liga(BUTTON_A, [this] { usar(sel); });
    liga(BUTTON_B, [this] { for (int i = 0; i < (int)botoes.size(); i++) if (botoes[i].volta) { usar(i); return; } });
    addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus s, Sound*) {
        if (s.state != GestureState::END || saindo) return;
        for (int i = 0; i < (int)botoes.size(); i++) { const Botao& q = botoes[i]; if (q.w && s.position.x >= q.x && s.position.x <= q.x + q.w && s.position.y >= q.y && s.position.y <= q.y + 52) { sel = i; usar(i); return; } }
    }));
}
Aviso::~Aviso() { if (atual == this) atual = nullptr; }
Aviso* Aviso::botao(const std::string& nome, std::function<void()> fazer, bool volta) { botoes.push_back({ nome, std::move(fazer), volta }); return this; }
void Aviso::abrir() { atual = this; Application::pushActivity(new Activity(this)); }
void Aviso::marcar(int n) { sel = std::max(0, std::min((int)botoes.size() - 1, n)); }

void Aviso::usar(int i) {
    if (saindo || i < 0 || i >= (int)botoes.size()) return;
    saindo = true;
    auto f = botoes[i].fazer; // popActivity apaga esta tela
    Application::popActivity(TransitionAnimation::FADE, [f] { f(); });
}

void Aviso::draw(NVGcontext* vg, float x, float y, float w, float h, Style style, FrameContext* ctx) {
    const Time ag = getCPUTimeUsec();
    chega = std::min(1.f, chega + (ultimo ? lim((ag - ultimo) / 1000000.f, 0, .1f) : 0) / .2f);
    ultimo = ag;
    const float s = suave(chega), lw = 600, m = 44, vao = 10, ab = 52;
    nvgFontFaceId(vg, Application::getDefaultFont());
    float bt[4], bx[4];
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgTextLineHeight(vg, 1.2f); nvgFontSize(vg, 27); nvgTextBoxBounds(vg, 0, 0, lw - 2 * m - 48, titulo.c_str(), nullptr, bt);
    nvgTextLineHeight(vg, 1.4f); nvgFontSize(vg, 21); nvgTextBoxBounds(vg, 0, 0, lw - 2 * m, texto_.c_str(), nullptr, bx);
    const float at = bt[3] - bt[1], ax = texto_.empty() ? 0 : bx[3] - bx[1], lh = 40 + at + 18 + ax + 28 + botoes.size() * (ab + vao) - vao + 34;
    const float px = x + (w - lw) / 2, py = y + (h - lh) / 2 + 24 * (1 - s);
    caixa(vg, x, y, w, h, 0, nvgRGBAf(.01f, .015f, .03f, .74f * s));
    nvgSave(vg);
    nvgGlobalAlpha(vg, s);
    caixa(vg, px - 90, py - 90, lw + 180, lh + 180, 0, nvgBoxGradient(vg, px, py, lw, lh, 18, 80, rgba(r, g, b, .38f), rgba(r, g, b, 0)));
    caixa(vg, px, py, lw, lh, 16, nvgLinearGradient(vg, 0, py, 0, py + lh, rgba(18 + r * .16f, 22 + g * .16f, 32 + b * .16f, 1), nvgRGB(12, 15, 23)));
    contorno(vg, px + .75f, py + .75f, lw - 1.5f, lh - 1.5f, 16, 1.5f, nvgLinearGradient(vg, 0, py, 0, py + lh, rgba(r, g, b, .95f), rgba(r, g, b, .22f)));
    gema(vg, px + m + 4, py + 40, 34);
    nvgFontFaceId(vg, Application::getDefaultFont());
    nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
    nvgFillColor(vg, nvgRGB(255, 255, 255));
    nvgTextLineHeight(vg, 1.2f); nvgFontSize(vg, 27);
    for (float d : { -.4f, .4f }) nvgTextBox(vg, px + m + 48 + d, py + 41, lw - 2 * m - 48, titulo.c_str(), nullptr);
    nvgTextLineHeight(vg, 1.4f); nvgFontSize(vg, 21); nvgFillColor(vg, nvgRGB(205, 212, 220));
    nvgTextBox(vg, px + m, py + 40 + at + 18, lw - 2 * m, texto_.c_str(), nullptr);
    nvgTextLineHeight(vg, 1);
    float yb = py + 40 + at + 18 + ax + 28;
    for (int i = 0; i < (int)botoes.size(); i++, yb += ab + vao) {
        Botao& q = botoes[i];
        const bool foco = i == sel;
        q.x = px + m; q.y = yb; q.w = lw - 2 * m;
        if (foco) caixa(vg, q.x - 30, yb - 30, q.w + 60, ab + 60, 0, nvgBoxGradient(vg, q.x, yb + 2, q.w, ab, 12, 26, rgba(r, g, b, .6f), rgba(r, g, b, 0)));
        caixa(vg, q.x, yb, q.w, ab, 11, foco ? nvgRGB(255, 255, 255) : nvgRGBAf(1, 1, 1, .08f));
        texto(vg, px + lw / 2, yb + ab / 2 + 1, 19, foco ? nvgRGB(14, 17, 25) : nvgRGB(230, 234, 238), caber(vg, q.nome, 19, q.w - 40), NVG_ALIGN_CENTER, foco);
    }
    nvgRestore(vg);
}

// ---------- conexao: em casa ou fora ----------
Conexao* Conexao::atual = nullptr;
static const Cor COR_CASA { 34, 197, 139 }, COR_FORA { 79, 140, 255 };

bool Conexao::fora(const std::string& pasta) { return std::ifstream(pasta + "fora-de-casa.txt").good(); }
bool Conexao::pcSalvo(Host& h) { auto l = Settings::instance().hosts(); if (l.empty()) return false; h = l[0]; return true; }
Host Conexao::destino(const Host& salvo, bool fora) { Host h = salvo; if (fora) h.address = salvo.remoteAddress; h.remoteAddress.clear(); return h; }
bool Conexao::isTranslucent() { static const bool teste = prisma::teste("PRISMA_ROTEIRO"); return teste; } // no teste, a tela de baixo segue contando o tempo

Conexao::Conexao(const std::string& pasta, const Cor& cor, std::function<void(const std::string&)> mudou) : pasta(pasta), cor(cor), mudou(std::move(mudou)) {
    atual = this;
    setFocusable(true);
    setHideHighlight(true);
    temPc = pcSalvo(salvo);
    usando = fora(pasta);
    lado = usando;
    auto liga = [this](ControllerButton b, std::function<void()> f, bool r = false) { registerAction("", b, [this, f](View*) { if (!prisma::teste("PRISMA_ROTEIRO")) f(); return true; }, true, r); };
    liga(BUTTON_NAV_DOWN, [this] { andar(0, 1); }, true);
    liga(BUTTON_NAV_UP, [this] { andar(0, -1); }, true);
    liga(BUTTON_NAV_LEFT, [this] { andar(-1, 0); });
    liga(BUTTON_NAV_RIGHT, [this] { andar(1, 0); });
    liga(BUTTON_A, [this] { confirmar(); });
    liga(BUTTON_B, [this] { fechar(""); });
    addGestureRecognizer(new TapGestureRecognizer([this](TapGestureStatus s, Sound*) {
        if (s.state != GestureState::END || conferindo) return;
        for (const Area& a : areas) if (s.position.x >= a.x && s.position.x <= a.x + a.w && s.position.y >= a.y && s.position.y <= a.y + a.h) { auto f = a.fazer; f(); return; }
    }));
    procurar();
}

Conexao::~Conexao() { if (busca) busca->parar = true; if (atual == this) atual = nullptr; }

void Conexao::procurar() {
    if (busca) busca->parar = true;
    auto b = busca = std::make_shared<Busca>();
    brls::async([b] {
        if (!b->parar) procurarPcs(b->parar, [b](const PcAchado& pc) { std::lock_guard<std::mutex> l(b->trava); if (b->pcs.size() < 3) b->pcs.push_back(pc); });
        b->fim = true;
    });
}

std::vector<Conexao::Linha> Conexao::linhas() {
    std::vector<Linha> r;
    if (!lado) {
        std::vector<PcAchado> l;
        { std::lock_guard<std::mutex> t(busca->trava); l = busca->pcs; }
        for (const PcAchado& p : l) r.push_back({ p.nome.empty() ? "PC sem nome" : p.nome, p.endereco + (temPc && salvo.address == p.endereco ? "  ·  o seu PC" : ""), [this, p] { guardar(false, p); }, true });
        r.push_back({ "Digitar o endereço", temPc && !salvo.address.empty() ? "Guardado: " + salvo.address : "Se o PC não aparecer aqui", [this] { digitar(false, salvo.address); } });
        r.push_back({ busca->fim ? "Procurar de novo" : "Procurando…", "O PC precisa estar ligado e no mesmo Wi-Fi", [this] { if (busca->fim) procurar(); } });
    } else {
        r.push_back({ salvo.remoteAddress.empty() ? "Colocar o endereço de fora" : "Trocar o endereço de fora", salvo.remoteAddress.empty() ? "Só precisa fazer uma vez" : "Guardado: " + salvo.remoteAddress, [this] { digitar(true, salvo.remoteAddress); } });
        r.push_back({ "Como funciona?", "O que instalar no PC e como levar o Switch", [this] { explicar(); } });
    }
    return r;
}

void Conexao::andar(int dx, int dy) {
    if (conferindo) return;
    if (dx && linha < 0) lado = dx > 0;
    if (dy) linha = std::max(-1, std::min((int)linhas().size() - 1, linha + dy));
}

void Conexao::confirmar() {
    if (conferindo) return;
    if (linha < 0) { usar(lado); return; }
    auto l = linhas();
    if (linha < (int)l.size()) l[linha].fazer();
}

void Conexao::usar(bool paraFora) {
    lado = paraFora;
    if ((paraFora ? salvo.remoteAddress : salvo.address).empty()) { linha = 0; return; } // falta o endereco: leva para a lista
    if (paraFora) std::ofstream(pasta + "fora-de-casa.txt") << "1"; else std::remove((pasta + "fora-de-casa.txt").c_str());
    fechar(paraFora ? "Conectando pela internet" : "Conectando pelo Wi-Fi de casa");
}

void Conexao::digitar(bool paraFora, const std::string& antes) {
    ASYNC_RETAIN
    Application::getPlatform()->getImeManager()->openForText([ASYNC_TOKEN, paraFora](std::string t) { ASYNC_RELEASE receber(paraFora, t); },
        paraFora ? "Endereço de fora de casa" : "Endereço do PC em casa", paraFora ? "O número ou nome do PC no Tailscale" : "Exemplo: 192.168.0.10", 120, antes);
}

void Conexao::receber(bool paraFora, const std::string& texto) {
    if (texto.find_first_not_of(' ') == std::string::npos) return;
    const std::string e = limparEndereco(texto);
    if (e.empty()) { (new Aviso("Esse endereço não vale", "Use um número como 192.168.0.10 ou um nome como meu-pc. Sem espaços.", cor))->botao("Tentar de novo", [this, paraFora, texto] { digitar(paraFora, texto); })->botao("Cancelar", [] {}, true)->abrir(); return; }
    if (paraFora && !doTailscale(e)) {
        const bool casa = daRede(e);
        (new Aviso(casa ? "Esse endereço parece ser de casa" : "Cuidado com esse endereço", casa ? "Endereços assim só funcionam no Wi-Fi de casa, a não ser que você use uma VPN própria. No Tailscale, o número começa com 100." : "Ele não parece ser do Tailscale. Se for o endereço público da sua internet, o PC ficaria exposto para qualquer pessoa tentar entrar.", cor))
            ->botao("Digitar outro", [this] { digitar(true, ""); })->botao("Usar assim mesmo", [this, e] { conferir(true, e); })->botao("Cancelar", [] {}, true)->abrir();
        return;
    }
    conferir(paraFora, e);
}

void Conexao::conferir(bool paraFora, const std::string& e) {
    conferindo = true;
    busca->parar = true; // a fila e uma so: nao espera a busca
    http_set_slow_network(paraFora);
    ASYNC_RETAIN
    brls::async([ASYNC_TOKEN, paraFora, e] {
        PcAchado pc;
        const bool ok = perguntarAoPc(e, pc);
        brls::sync([ASYNC_TOKEN, paraFora, e, ok, pc] {
            ASYNC_RELEASE
            conferindo = false;
            busca->fim = true;
            if (ok) { guardar(paraFora, pc); return; }
            (new Aviso("Nenhum PC respondeu", paraFora ? "Confira se o PC está ligado e se a rede privada está ativa nos dois lados. Você pode guardar o endereço agora e testar depois." : "Confira se o PC está ligado, com o Sunshine aberto e no mesmo Wi-Fi.", cor))
                ->botao("Digitar outro", [this, paraFora, e] { digitar(paraFora, e); })->botao("Guardar assim mesmo", [this, paraFora, e] { guardar(paraFora, { e, "", "" }, true); })->botao("Cancelar", [] {}, true)->abrir();
        });
    });
}

void Conexao::guardar(bool paraFora, const PcAchado& pc, bool certeza) {
    if (temPc && !certeza && !salvo.serverCert.empty() && !pc.nome.empty() && pc.nome != salvo.hostname) {
        (new Aviso("Trocar de PC?", "Este é o " + pc.nome + ". O PRISMA! está ligado ao " + salvo.hostname + ", e a autorização dele sai deste aparelho.", cor))
            ->botao("Trocar para " + pc.nome, [this, paraFora, pc] { salvo = Host(); guardar(paraFora, pc, true); })->botao("Cancelar", [] {}, true)->abrir();
        return;
    }
    (paraFora ? salvo.remoteAddress : salvo.address) = pc.endereco;
    if (!pc.nome.empty()) salvo.hostname = pc.nome;
    if (salvo.mac.empty()) salvo.mac = pc.mac.empty() ? "00:00:00:00:00:00" : pc.mac;
    Settings::instance().set_main_host(salvo);
    temPc = true;
    usar(paraFora);
}

void Conexao::explicar() {
    (new Aviso("Jogar fora de casa", "1. No PC e no celular, instale o Tailscale e entre com a mesma conta. Ele cria uma rede só sua, sem abrir o PC para a internet.\n2. No Switch desbloqueado, use o tailscale-nx (não oficial) ou um roteador de viagem com Tailscale.\n3. Coloque aqui o número do PC no Tailscale, que começa com 100.", cor))->botao("Entendi", [] {}, true)->abrir();
}

void Conexao::fechar(const std::string& recado) {
    busca->parar = true;
    auto f = mudou;
    Application::popActivity(TransitionAnimation::FADE, [f, recado] { f(recado); });
}

void Conexao::ensaiar(const std::string& a) {
    if (a == "baixo") andar(0, 1); else if (a == "cima") andar(0, -1); else if (a == "dir") andar(1, 0); else if (a == "esq") andar(-1, 0); else if (a == "A") confirmar(); else if (a == "B") fechar("");
    else if (a.rfind("casa:", 0) == 0) receber(false, a.substr(5)); else if (a.rfind("fora:", 0) == 0) receber(true, a.substr(5));
    std::lock_guard<std::mutex> l(busca->trava);
    Logger::info("PRISMA: conexao lado {} linha {} achados {} fim {} aviso {}", lado, linha, busca->pcs.size(), busca->fim.load(), Aviso::atual != nullptr);
}

// Desenhos simples, no lugar de icones prontos.
static void casinha(NVGcontext* vg, float x, float y, float t, NVGcolor c) {
    nvgStrokeWidth(vg, 2.6f); nvgStrokeColor(vg, c); nvgLineJoin(vg, NVG_ROUND); nvgLineCap(vg, NVG_ROUND);
    nvgBeginPath(vg); nvgMoveTo(vg, x - t, y - t * .05f); nvgLineTo(vg, x, y - t * .9f); nvgLineTo(vg, x + t, y - t * .05f); nvgStroke(vg);
    nvgBeginPath(vg); nvgMoveTo(vg, x - t * .72f, y); nvgLineTo(vg, x - t * .72f, y + t * .85f); nvgLineTo(vg, x + t * .72f, y + t * .85f); nvgLineTo(vg, x + t * .72f, y); nvgStroke(vg);
}
static void globo(NVGcontext* vg, float x, float y, float t, NVGcolor c) {
    nvgStrokeWidth(vg, 2.6f); nvgStrokeColor(vg, c);
    nvgBeginPath(vg); nvgCircle(vg, x, y, t * .95f); nvgEllipse(vg, x, y, t * .42f, t * .95f); nvgMoveTo(vg, x - t * .95f, y); nvgLineTo(vg, x + t * .95f, y); nvgStroke(vg);
}

void Conexao::draw(NVGcontext* vg, float x, float y, float w, float h, Style style, FrameContext* ctx) {
    const Time ag = getCPUTimeUsec();
    const float dt = ultimo ? lim((ag - ultimo) / 1000000.f, 0, .1f) : 0;
    ultimo = ag; tempo += dt; chega = std::min(1.f, chega + dt / .3f);
    const Cor& a = lado ? COR_FORA : COR_CASA;
    const float k = std::min(1.f, dt * 7);
    cor.r += (a.r - cor.r) * k; cor.g += (a.g - cor.g) * k; cor.b += (a.b - cor.b) * k;
    cristais.quadro(dt);
    areas.clear();
    const auto l = linhas();
    linha = std::min(linha, (int)l.size() - 1);
    nvgSave(vg);
    nvgTranslate(vg, x, y);
    degrade(vg, 0, 0, w, h * .5f, nvgRGB(2, 2, 4), escuro(cor, .13f));
    degrade(vg, 0, h * .5f, w, h * .27f + 1, escuro(cor, .13f), escuro(cor, .34f));
    degrade(vg, 0, h * .77f, w, h * .23f + 1, escuro(cor, .34f), nvgRGB(3, 3, 6));
    cristais.desenhar(vg, w, h, cor, 0, .55f);
    nvgGlobalAlpha(vg, suave(chega));
    const float m = 90, lc = (w - 2 * m - 24) / 2;
    gema(vg, m, 44, 38);
    texto(vg, m + 48, 62, 30, nvgRGB(255, 255, 255), temPc ? "Como você quer se conectar?" : "Vamos achar o seu PC", NVG_ALIGN_LEFT, true);
    for (int i = 0; i < 2; i++) {
        const float cx = m + i * (lc + 24), cy = 112, ch = 150;
        const bool aberto = i == lado, foco = aberto && linha < 0, emUso = temPc && i == (int)usando && !(i ? salvo.remoteAddress : salvo.address).empty();
        const Cor& c = i ? COR_FORA : COR_CASA;
        if (foco) caixa(vg, cx - 40, cy - 40, lc + 80, ch + 80, 0, nvgBoxGradient(vg, cx, cy, lc, ch, 16, 36, rgba(c.r, c.g, c.b, .7f), rgba(c.r, c.g, c.b, 0)));
        caixa(vg, cx, cy, lc, ch, 14, aberto ? nvgLinearGradient(vg, 0, cy, 0, cy + ch, rgba(c.r * .5f, c.g * .5f, c.b * .5f, .96f), rgba(c.r * .22f, c.g * .22f, c.b * .22f, .96f)) : nvgLinearGradient(vg, 0, cy, 0, cy + ch, nvgRGBA(24, 28, 40, 225), nvgRGBA(13, 16, 25, 225)));
        contorno(vg, cx + 1, cy + 1, lc - 2, ch - 2, 14, foco ? 2.5f : 1, foco ? nvgRGB(255, 255, 255) : nvgRGBAf(1, 1, 1, aberto ? .4f : .16f));
        (i ? globo : casinha)(vg, cx + 56, cy + 56, 24, nvgRGBAf(1, 1, 1, aberto ? 1 : .6f));
        const NVGcolor claro = nvgRGBAf(1, 1, 1, aberto ? 1 : .75f), suave2 = nvgRGBAf(.86f, .89f, .93f, aberto ? .95f : .65f);
        texto(vg, cx + 104, cy + 44, 26, claro, i ? "Fora de casa" : "Em casa", NVG_ALIGN_LEFT, true);
        texto(vg, cx + 104, cy + 76, 17, suave2, i ? "Pela internet, por uma rede só sua" : "No mesmo Wi-Fi que o PC");
        const std::string e = i ? salvo.remoteAddress : salvo.address;
        texto(vg, cx + 30, cy + 122, 16, suave2, caber(vg, e.empty() ? (i ? "Falta colocar o endereço" : "Escolha o seu PC abaixo") : (salvo.hostname.empty() ? e : salvo.hostname + "  ·  " + e), 16, lc - (emUso ? 160 : 60)));
        if (emUso) { caixa(vg, cx + lc - 106, cy + 108, 80, 28, 14, nvgRGB(255, 255, 255)); texto(vg, cx + lc - 66, cy + 123, 14, nvgRGB(14, 17, 25), "Em uso", NVG_ALIGN_CENTER, true); }
        areas.push_back({ x + cx, y + cy, lc, ch, [this, i] { if (lado == i) { linha = -1; usar(i); } else { lado = i; linha = -1; } } });
    }
    float ly = 308;
    size_t pcs = 0;
    for (const Linha& i : l) pcs += i.pc;
    std::string sobre = lado ? "ENDEREÇO DO PC FORA DE CASA" : conferindo || !busca->fim ? "PROCURANDO NA SUA REDE" + std::string((int)(tempo * 2.5f) % 4, '.') : pcs ? "PCS ENCONTRADOS" : "NENHUM PC APARECEU";
    if (conferindo) sobre = "FALANDO COM O PC" + std::string((int)(tempo * 2.5f) % 4, '.');
    texto(vg, m, ly - 18, 14, nvgRGB(170, 178, 188), sobre, NVG_ALIGN_LEFT, true);
    for (int i = 0; i < (int)l.size(); i++, ly += 64) {
        const bool foco = i == linha;
        const float lw = w - 2 * m;
        if (foco) caixa(vg, m - 30, ly - 30, lw + 60, 116, 0, nvgBoxGradient(vg, m, ly + 2, lw, 56, 12, 28, rgba(cor.r, cor.g, cor.b, .55f), rgba(cor.r, cor.g, cor.b, 0)));
        caixa(vg, m, ly, lw, 56, 11, foco ? nvgRGB(255, 255, 255) : nvgRGBA(22, 26, 38, 215));
        const float tx = m + (l[i].pc ? 62 : 24);
        if (l[i].pc) { const NVGcolor c = foco ? nvgRGB(14, 17, 25) : nvgRGB(255, 255, 255); contorno(vg, m + 22, ly + 16, 26, 17, 2, 2, c); caixa(vg, m + 28, ly + 38, 14, 2, 0, c); }
        const float fim = texto(vg, m + lw - 24, ly + 29, 16, foco ? nvgRGB(70, 76, 88) : nvgRGB(170, 178, 188), caber(vg, l[i].detalhe, 16, lw * .5f), NVG_ALIGN_RIGHT);
        texto(vg, tx, ly + 29, 20, foco ? nvgRGB(14, 17, 25) : nvgRGB(240, 243, 246), caber(vg, l[i].nome, 20, lw - fim - 120), NVG_ALIGN_LEFT, foco || l[i].pc);
        areas.push_back({ x + m, y + ly, lw, 56, [this, i] { linha = i; confirmar(); } });
    }
    caixa(vg, 0, h - 46, w, 46, 0, nvgRGBA(7, 9, 16, 205));
    float bx = w - 44;
    for (auto& i : { std::make_pair("B", "Voltar"), std::make_pair("A", "Escolher") }) { bx -= texto(vg, bx, h - 22, 16, nvgRGB(230, 234, 238), i.second, NVG_ALIGN_RIGHT) + 32; tecla(vg, bx, h - 23, i.first, nvgRGB(255, 255, 255), nvgRGB(21, 24, 30)); bx -= 24; }
    areas.push_back({ x + w - 150, y + h - 46, 150, 46, [this] { fechar(""); } });
    nvgRestore(vg);
}

void avisoSimples(const std::string& titulo, const std::string& texto, const std::function<void()>& depois) { (new Aviso(titulo, texto, Cor { 90, 160, 255 }))->botao("Entendi", depois, true)->abrir(); }

} // namespace prisma
