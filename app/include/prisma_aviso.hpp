// PRISMA! - avisos e perguntas com a cara do app (GPL-3.0).
#pragma once
#include <borealis.hpp>
#include <functional>
#include <string>
#include <vector>

namespace prisma {

struct Cor;

// Uso: (new Aviso("Titulo", "Texto", cor))->botao("Entendi")->abrir(). B escolhe o botao marcado com volta.
class Aviso : public brls::Box {
  public:
    Aviso(const std::string& titulo, const std::string& texto, const Cor& cor);
    ~Aviso() override;
    Aviso* botao(const std::string& nome, std::function<void()> fazer = [] {}, bool volta = false);
    void abrir();
    void draw(NVGcontext* vg, float x, float y, float w, float h, brls::Style style, brls::FrameContext* ctx) override;
    brls::View* getDefaultFocus() override { return this; }
    bool isTranslucent() override { return true; }
    void marcar(int n);
    void usar(int i);
    static Aviso* atual; // o que esta na tela, para os testes

  private:
    struct Botao { std::string nome; std::function<void()> fazer; bool volta; float x = 0, y = 0, w = 0; };
    std::string titulo, texto_;
    float r, g, b;
    std::vector<Botao> botoes;
    int sel = 0;
    bool saindo = false;
    float chega = 0;
    brls::Time ultimo = 0;
};

// Para as telas que vieram do Moonlight: um aviso com um botao so.
void avisoSimples(const std::string& titulo, const std::string& texto, const std::function<void()>& depois);

}
