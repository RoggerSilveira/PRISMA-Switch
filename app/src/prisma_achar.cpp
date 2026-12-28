// PRISMA! - acha o PC na rede de casa e confere enderecos digitados (GPL-3.0).
#include "prisma_achar.hpp"
#include "client.h"
#include "errors.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
typedef SOCKET Soquete;
static void fecharSoquete(Soquete s) { closesocket(s); }
static bool soltar(Soquete s) { u_long um = 1; return ioctlsocket(s, FIONBIO, &um) == 0; }
static bool esperando() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static bool valido(Soquete s) { return s != INVALID_SOCKET; }
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Soquete;
static void fecharSoquete(Soquete s) { close(s); }
static bool soltar(Soquete s) { int f = fcntl(s, F_GETFL, 0); return f >= 0 && fcntl(s, F_SETFL, f | O_NONBLOCK) == 0; }
static bool esperando() { return errno == EINPROGRESS || errno == EWOULDBLOCK; }
static bool valido(Soquete s) { return s >= 0 && s < FD_SETSIZE; }
#endif
#ifdef __SWITCH__
#include <switch.h>
#endif

namespace prisma {

static bool ipv4(const std::string& t, unsigned v[4]) {
    char resto = 0;
    return std::sscanf(t.c_str(), "%3u.%3u.%3u.%3u%c", v, v + 1, v + 2, v + 3, &resto) == 4 && v[0] < 256 && v[1] < 256 && v[2] < 256 && v[3] < 256;
}
static std::string semPorta(const std::string& t) { return t.substr(0, t.find(':')); }

bool daRede(const std::string& e) {
    unsigned v[4];
    return ipv4(semPorta(e), v) && (v[0] == 10 || (v[0] == 192 && v[1] == 168) || (v[0] == 172 && v[1] >= 16 && v[1] < 32));
}
bool doTailscale(const std::string& e) {
    unsigned v[4];
    const std::string t = semPorta(e), f = ".ts.net";
    if (ipv4(t, v)) return v[0] == 100 && v[1] >= 64 && v[1] < 128;
    return t.size() > f.size() && t.compare(t.size() - f.size(), f.size(), f) == 0;
}

std::string limparEndereco(std::string t) {
    t.erase(std::remove_if(t.begin(), t.end(), [](unsigned char c) { return std::isspace(c); }), t.end());
    std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    for (const char* p : { "http://", "https://" }) if (t.rfind(p, 0) == 0) t.erase(0, std::char_traits<char>::length(p));
    t = t.substr(0, t.find('/'));
    const size_t dois = t.find(':');
    std::string nome = t.substr(0, dois), porta = dois == std::string::npos ? "" : t.substr(dois + 1);
    if (nome.empty() || nome.size() > 200 || nome.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") != std::string::npos || !std::isalnum((unsigned char)nome[0]) || !std::isalnum((unsigned char)nome.back()) || nome.find("..") != std::string::npos) return "";
    if (nome.find_first_not_of("0123456789.") == std::string::npos) { unsigned v[4]; if (!ipv4(nome, v) || !v[0] || v[0] >= 224) return ""; }
    if (dois != std::string::npos) { if (porta.empty() || porta.size() > 5 || porta.find_first_not_of("0123456789") != std::string::npos || std::stoi(porta) < 1 || std::stoi(porta) > 65535) return ""; return nome + ":" + porta; }
    return nome;
}

bool perguntarAoPc(const std::string& endereco, PcAchado& pc) {
    SERVER_DATA d {};
    if (gs_init(&d, endereco) != GS_OK) return false;
    pc = { endereco, d.hostname, d.mac };
    return true;
}

// Os enderecos deste aparelho que ficam em uma rede de casa.
static std::vector<uint32_t> meusEnderecos() {
    std::vector<uint32_t> r;
#if defined(__SWITCH__)
    u32 a = 0;
    if (R_SUCCEEDED(nifmGetCurrentIpAddress(&a)) && a) r.push_back(ntohl(a));
#elif defined(_WIN32)
    ULONG n = 32768;
    std::vector<unsigned char> b(n);
    auto* l = (IP_ADAPTER_ADDRESSES*)b.data();
    if (GetAdaptersAddresses(AF_INET, GAA_FLAG_INCLUDE_GATEWAYS, nullptr, l, &n) == NO_ERROR)
        for (; l; l = l->Next) if (l->OperStatus == IfOperStatusUp && l->FirstGatewayAddress)
            for (auto* u = l->FirstUnicastAddress; u; u = u->Next) r.push_back(ntohl(((sockaddr_in*)u->Address.lpSockaddr)->sin_addr.s_addr));
#else
    int s = socket(AF_INET, SOCK_DGRAM, 0); // nao envia nada: so pergunta por qual placa sairia
    sockaddr_in d {}, eu {};
    socklen_t n = sizeof eu;
    d.sin_family = AF_INET; d.sin_port = htons(9); d.sin_addr.s_addr = htonl(0xC0A80001);
    if (s >= 0) { if (!connect(s, (sockaddr*)&d, sizeof d) && !getsockname(s, (sockaddr*)&eu, &n)) r.push_back(ntohl(eu.sin_addr.s_addr)); close(s); }
#endif
    if (r.size() > 3) r.resize(3);
    return r;
}
static std::string escrever(uint32_t a) { return std::to_string(a >> 24) + "." + std::to_string(a >> 16 & 255) + "." + std::to_string(a >> 8 & 255) + "." + std::to_string(a & 255); }

void procurarPcs(const std::atomic<bool>& parar, const std::function<void(const PcAchado&)>& achou) {
#ifdef _WIN32
    static const bool pronta = [] { WSADATA d; return WSAStartup(MAKEWORD(2, 2), &d) == 0; }(); // na primeira vez, nada ligou a rede ainda
    if (!pronta) return;
#endif
    const int LOTE = 32; // poucos por vez: o Switch tem limite de conexoes
    for (uint32_t eu : meusEnderecos()) {
        if (!daRede(escrever(eu))) continue;
        for (int ini = 1; ini < 255 && !parar; ini += LOTE) {
            std::vector<std::pair<Soquete, uint32_t>> abertos;
            fd_set pronto, falha;
            FD_ZERO(&pronto); FD_ZERO(&falha);
            Soquete maior = 0;
            for (int i = ini; i < ini + LOTE && i < 255; i++) {
                const uint32_t a = (eu & 0xFFFFFF00u) | (uint32_t)i;
                Soquete s = socket(AF_INET, SOCK_STREAM, 0);
                if (!valido(s)) continue;
                sockaddr_in d {};
                d.sin_family = AF_INET; d.sin_port = htons(47989); d.sin_addr.s_addr = htonl(a);
                if (!soltar(s) || (connect(s, (sockaddr*)&d, sizeof d) != 0 && !esperando())) { fecharSoquete(s); continue; }
                FD_SET(s, &pronto); FD_SET(s, &falha);
                maior = std::max(maior, s);
                abertos.push_back({ s, a });
            }
            std::vector<uint32_t> vivos;
            for (int volta = 0; volta < 3 && !abertos.empty() && !parar; volta++) { // quem responde rapido nao espera os outros
                fd_set p = pronto, f = falha;
                timeval t {}; t.tv_usec = 180000;
                if (select((int)maior + 1, nullptr, &p, &f, &t) <= 0) continue;
                for (size_t i = 0; i < abertos.size();) {
                    const Soquete s = abertos[i].first;
                    if (!FD_ISSET(s, &p) && !FD_ISSET(s, &f)) { i++; continue; }
                    int erro = 0; socklen_t n = sizeof erro;
                    if (FD_ISSET(s, &p) && getsockopt(s, SOL_SOCKET, SO_ERROR, (char*)&erro, &n) == 0 && !erro) vivos.push_back(abertos[i].second);
                    FD_CLR(s, &pronto); FD_CLR(s, &falha);
                    fecharSoquete(s);
                    abertos.erase(abertos.begin() + i);
                }
            }
            for (auto& a : abertos) fecharSoquete(a.first);
            for (uint32_t a : vivos) { PcAchado pc; if (!parar && perguntarAoPc(escrever(a), pc)) achou(pc); }
        }
    }
}

}
