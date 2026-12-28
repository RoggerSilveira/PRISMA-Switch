// PRISMA! - escolher entre a rede de casa e a internet, e achar o PC (GPL-3.0).
#pragma once
#include <borealis.hpp>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "prisma_achar.hpp"
#include "prisma_view.hpp"

namespace prisma {

class Conexao : public brls::Box {
  public:
    // mudou recebe o que dizer na tela inicial
    Conexao(const std::string& pasta, const Cor& cor, std::function<void(const std::string&)> mudou);
    ~Conexao() override;
    void draw(NVGcontext* vg, float x, float y, float w, float h, brls::Style style, brls::FrameContext* ctx) override;
    brls::View* getDefaultFocus() override { return this; }
    bool isTranslucent() override;
    static bool fora(const std::string& pasta);
    static bool pcSalvo(Host& h);
    static Host destino(const Host& salvo, bool fora); // o mesmo PC, so com o endereco escolhido
    void ensaiar(const std::string& a);
    static Conexao* atual;

  private:
    struct Linha { std::string nome, detalhe; std::function<void()> fazer; bool pc = false; };
    struct Area { float x, y, w, h; std::function<void()> fazer; };
    struct Busca { std::atomic<bool> parar { false }, fim { false }; std::mutex trava; std::vector<PcAchado> pcs; };
    std::string pasta;
    Cor cor;
    std::function<void(const std::string&)> mudou;
    std::shared_ptr<Busca> busca;
    std::vector<Area> areas;
    Cristais cristais;
    int lado = 0, linha = -1; // linha -1: nos cartoes
    bool usando = false, temPc = false, conferindo = false;
    Host salvo;
    float tempo = 0, chega = 0;
    brls::Time ultimo = 0;
    void procurar();
    std::vector<Linha> linhas();
    void andar(int dx, int dy);
    void confirmar();
    void usar(bool paraFora);
    void digitar(bool paraFora, const std::string& antes);
    void receber(bool paraFora, const std::string& texto);
    void conferir(bool paraFora, const std::string& endereco);
    void guardar(bool paraFora, const PcAchado& pc, bool certeza = false);
    void explicar();
    void fechar(const std::string& recado);
};

}
