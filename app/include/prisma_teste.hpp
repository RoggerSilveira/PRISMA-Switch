#pragma once
#include <cstdlib>

// Atalhos usados só nos testes (variáveis de ambiente PRISMA_*). Só existem na
// versão compilada com -DPRISMA_TESTE=ON; na versão normal nunca respondem.
namespace prisma {
#ifdef PRISMA_TESTE
inline const char* teste(const char* nome) { return std::getenv(nome); }
#else
constexpr const char* teste(const char*) { return nullptr; }
#endif
}
