// PRISMA! - menu de pausa por cima da transmissao (GPL-3.0).
#pragma once
#include <borealis.hpp>
#include <functional>
#include <string>
#include <vector>

class StreamingView;

namespace prisma {

class Pausa : public brls::Box {
  public:
    explicit Pausa(StreamingView* transmissao);
    void draw(NVGcontext* vg, float x, float y, float w, float h, brls::Style style, brls::FrameContext* ctx) override;
    brls::View* getDefaultFocus() override { return this; }
    bool isTranslucent() override { return true; }

  private:
    static constexpr float LARGURA = 400, ALTURA = 60;
    struct Item { std::string nome, detalhe; std::function<void()> fazer; bool confirma = false; };
    StreamingView* transmissao;
    std::vector<Item> itens;
    int sel = 0, confirmar = -1;
    float chega = 0, fechando = -1, fechou = 0, topoY = 0, ensaio = 0;
    brls::Time ultimo = 0;
    float linha(int i) const;
    void marcar(int n);
    void usar(int i);
    void fechar();
};

}
