// PRISMA! - musica de fundo e efeitos, misturados aqui mesmo (GPL-3.0).
#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace prisma {

class Som {
  public:
    enum Efeito { Abertura, Passo, Confirma, Total };
    ~Som();
    void iniciar(const std::string& musica);
    void tocar(Efeito e);
    void quadro(bool comMusica); // a tela avisa que esta viva; sem aviso a musica some sozinha
    void misturar(short* saida, int quadros); // 48 kHz, estereo

  private:
    struct Voz { int efeito; size_t pos; };
    std::vector<float> efeitos[Total];
    std::vector<short> faixa; // estereo
    std::vector<Voz> vozes;
    std::mutex trava;
    std::thread carga, saida;
    std::atomic<bool> pronta { false }, ligado { false }, fim { false }, quer { false };
    std::atomic<long long> visto { 0 };
    double pos = 0, passo = 1;
    float nivel = 0;
    unsigned aparelho = 0;       // SDL2
    void* fluxo = nullptr;       // SDL3
    std::vector<short> bloco;
    void ler(const std::string& arq);
};

} // namespace prisma
