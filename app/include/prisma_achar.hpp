// PRISMA! - acha o PC na rede de casa e confere enderecos digitados (GPL-3.0).
#pragma once
#include <atomic>
#include <functional>
#include <string>

namespace prisma {
struct PcAchado { std::string endereco, nome, mac; };

// Tenta so a porta do Sunshine, so na rede deste aparelho. Nenhum servidor de fora e consultado.
void procurarPcs(const std::atomic<bool>& parar, const std::function<void(const PcAchado&)>& achou);
bool perguntarAoPc(const std::string& endereco, PcAchado& pc);
// Tira espacos, http:// e barras; devolve vazio se nao for um nome ou IPv4 (com porta opcional).
std::string limparEndereco(std::string t);
bool daRede(const std::string& endereco);   // 192.168.x.x, 10.x.x.x, 172.16-31.x.x
bool doTailscale(const std::string& endereco); // 100.64.0.0/10 ou nome .ts.net
}
