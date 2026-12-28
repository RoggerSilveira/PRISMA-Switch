// PRISMA! - lista e artes que vem do PC, coladas no fim da "capa" de um item do Sunshine (GPL-3.0).
#pragma once
#include "Data.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace prisma {
bool idValido(const std::string& id);
uint32_t numeroDoJogo(const std::string& id); // a mesma conta do PC (Rede.cs)
bool abrirCapa(const Data& png, const unsigned char*& dados, size_t& tamanho);
// Grava as artes em pasta. Devolve falso se o pacote nao bate com a marca ou nao coube.
bool gravarPacote(const Data& png, const std::string& marca, const std::string& pasta, std::vector<std::string>& mudaram);
bool gravarArquivo(const std::string& arq, const unsigned char* b, size_t n);
}
