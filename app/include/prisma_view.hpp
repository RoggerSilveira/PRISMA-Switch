// PRISMA! - tela inicial propria, sobre a base do Moonlight-Switch (GPL-3.0).
#pragma once

#include <borealis.hpp>
#include "prisma_som.hpp"
#include "GameStreamClient.hpp"
#include "Settings.hpp"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace prisma {

struct Cor { float r = 90, g = 160, b = 255; };
struct Vec { float x, y, z; };

// Cristais low-poly desenhados com NanoVG, poucas faces para caber no Switch.
class Cristais {
  public:
    enum Cena { Menu, Roda }; // Roda: em volta do nome, na abertura
    explicit Cristais(Cena cena = Menu);
    void quadro(float dt);
    void desenhar(NVGcontext* vg, float w, float h, const Cor& cor, float sobe, float alfa);
    float empurrao = 0, recuo = 0;

  private:
    struct Peca { std::vector<Vec> tri; Vec pos, eixo; float esc, vel, fase, flutua, op; bool liquida; };
    std::vector<Peca> pecas;
    float tempo = 0;
    void add(std::vector<Vec> tri, float op, Vec pos, float esc, float vel, bool liquida);
};

// Le imagens em segundo plano, para a tela nunca parar.
class Imagens {
  public:
    Imagens();
    ~Imagens();
    int pegar(NVGcontext* vg, const std::string& arq); // 0 enquanto carrega
    void receber(NVGcontext* vg);
    void limitar(NVGcontext* vg, const std::string& sufixo, size_t maximo);
    void esquecer(NVGcontext* vg, const std::string& arq); // o arquivo mudou

  private:
    struct Item { int img = 0; bool pedido = false, falhou = false; unsigned long uso = 0; };
    struct Pronta { std::string arq; unsigned char* px; int w, h; };
    std::map<std::string, Item> itens;
    std::deque<std::string> fila;
    std::vector<Pronta> prontas;
    std::mutex trava;
    std::condition_variable aviso;
    std::atomic<bool> fim { false };
    unsigned long relogio = 0;
    std::thread leitor;
};

struct Jogo { std::string id, nome, info; Cor cor; float foco = .5f; bool favorito = false, fundo = false, logo = false, steam = false, recente = false; };

class Tela : public brls::Box {
  public:
    Tela();
    ~Tela() override { GameStreamClient::instance().cancel_pair(); } // sem isso, fechar com o codigo na tela espera minutos
    void draw(NVGcontext* vg, float x, float y, float w, float h, brls::Style style, brls::FrameContext* ctx) override;
    brls::View* getDefaultFocus() override { return this; }

  private:
    struct Area { float x, y, w, h; std::function<void()> fazer; };
    std::string pasta;
    std::vector<Jogo> jogos;
    std::vector<Area> areas;
    Cristais cristais, cristaisIntro { Cristais::Roda };
    Som som;
    float tIntro = 0; // segundos de abertura; termina em 2.75
    bool semMusica = false;
    Imagens imagens;
    int sel = 0, anterior = -1, botao = 0;
    bool embaixo = false;           // false: arte e Jogar; true: escolhendo na faixa
    float fJogar = 1, fFav = 0; // quanto cada botao esta marcado
    float painel = 0, rola = 0, troca = 1, tempo = 0;
    Cor cor;
    brls::Time ultimo = 0;

    // conexao com o PC
    enum class Pc { Procurando, Fora, Parear, Ligado } pc = Pc::Procurando;
    std::string pin; // pin preenchido = esperando autorizacao no Sunshine
    Host host;
    AppInfoList lista;
    int abertoNoPc = 0, pedidoPin = 0, pedidoLigar = 0;
    bool ocupado = false, fora = false, ofereceu = false, avisouTroca = false; // fora: pela internet
    void conexao();
    void outroPc();
    float proxima = 0;
    void ligar();
    // lista que vem do PC
    std::string pediu, avisoVisto; // o que foi aberto por ultimo e o ultimo aviso do PC que ja chegou
    void avisar(const std::string& aviso);
    std::string recadoTexto; // mensagem curta que some sozinha
    float recadoTempo = 0;
    void recado(const std::string& t) { recadoTexto = t; recadoTempo = 3.6f; }
    void desenharRecado(NVGcontext* vg, float w, float h, float dt);
    std::string nomeDe(const std::string& id) const;
    bool pcPronto(); // ligado e autorizado; se nao, explica
    void trocarPara(const AppInfo& novo, const std::string& id);
    void fecharNoPc();
    std::string pacote, abertoId; // marca das artes que ja estao aqui; jogo aberto pelo PRISMA! no PC
    bool baixando = false;
    const AppInfo* item(const char* nome) const;
    void capa(const char* nome, std::function<void(std::shared_ptr<Data>)> f);
    void sincronizar();
    void receberJogos(const std::string& indice, const std::string& marca, const std::vector<std::string>& mudaram);
    void parear();
    void cancelarPin();
    void transmitir(const AppInfo& app, const std::string& jogo = "");
    // PRISMA_ROTEIRO="6:jogar,9:cancelar": testes sem depender de teclado e mouse
    std::deque<std::pair<float, std::string>> roteiro;
    bool ensaio = false;
    void ensaiar();
    void telaPin(NVGcontext* vg, float w, float h);

    void carregar();
    void abertura(NVGcontext* vg, float w, float h, float dt);
    void musica();
    void botoes();
    void escolher(int n);
    void andar(int dx, int dy); // direcional
    void confirmar();           // A
    void voltar();              // B
    // abas
    int aba = 0;                // 0 inicio, 1 biblioteca
    float entrada = 1, vemDe = 1, marcaX = 0, marcaL = 0; // chegada da aba nova e risco embaixo do nome
    void mudarAba(int n);
    // biblioteca
    std::vector<int> visiveis;  // posicoes em jogos que passam no filtro e na busca
    std::string busca;
    int filtro = 0, item_ = 1;  // item_ no menu lateral: 0 busca, 1 a 5 filtros
    bool naGrade = true;
    float rolaBib = 0;
    bool passa(const Jogo& g, int f) const;
    void filtrar();
    void filtrarPor(int f);
    void buscar();
    void biblioteca(NVGcontext* vg, float w, float h);
    void descer(bool sim);
    void jogar();
    void favoritar();
    void salvarFavoritos();
    void fundo(NVGcontext* vg, int n, float w, float h, float alfa);
    void topo(NVGcontext* vg, float w);
    void destaque(NVGcontext* vg, float h);
    void faixa(NVGcontext* vg, float w, float h);
    void rodape(NVGcontext* vg, float w, float h);
};

class Atividade : public brls::Activity {
  public:
    brls::View* createContentView() override { return new Tela(); }
};

} // namespace prisma
