// PRISMA!: when the app dies, leave the reason and the call stack in prisma\queda.txt
#ifdef _WIN32
#include "prisma_queda.hpp"

#include <windows.h>

#include <csignal>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <exception>

namespace {
void anotar(const char* motivo, const char* detalhe) {
    static volatile LONG ja = 0;
    if (InterlockedExchange(&ja, 1)) return;
    CreateDirectoryA("prisma", nullptr);
    FILE* f = fopen("prisma\\queda.txt", "w");
    if (!f) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    fprintf(f, "%04d-%02d-%02d %02d:%02d:%02d %s: %s (thread %lu)\n", t.wYear, t.wMonth, t.wDay, t.wHour,
            t.wMinute, t.wSecond, motivo, detalhe, GetCurrentThreadId());
    void* pilha[48];
    const USHORT n = CaptureStackBackTrace(0, 48, pilha, nullptr);
    for (USHORT i = 0; i < n; i++) {
        HMODULE m = nullptr;
        char nome[MAX_PATH] = "?";
        GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           (LPCSTR)pilha[i], &m);
        if (m) GetModuleFileNameA(m, nome, MAX_PATH);
        const char* b = strrchr(nome, '\\');
        fprintf(f, "%s+%llx\n", b ? b + 1 : nome, (unsigned long long)((char*)pilha[i] - (char*)m));
    }
    fclose(f);
}

void fim() {
    const char* o = "sem excecao";
    try {
        if (auto e = std::current_exception()) std::rethrow_exception(e);
    } catch (const std::exception& e) {
        o = e.what();
    } catch (...) {
        o = "excecao desconhecida";
    }
    anotar("terminate", o);
    std::abort();
}

LONG WINAPI falha(EXCEPTION_POINTERS* e) {
    char s[96];
    snprintf(s, sizeof(s), "codigo %08lx em %p (base %p)", e->ExceptionRecord->ExceptionCode,
             e->ExceptionRecord->ExceptionAddress, (void*)GetModuleHandleA(nullptr));
    anotar("falha", s);
    return EXCEPTION_CONTINUE_SEARCH;
}
}

void prisma::vigiarQuedas() {
    std::set_terminate(fim);
    std::signal(SIGABRT, [](int) { anotar("abort", "chamado direto"); });
    SetUnhandledExceptionFilter(falha);
}
#endif
