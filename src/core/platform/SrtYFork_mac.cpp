// src/core/platform/SrtYFork_mac.cpp — ver SrtYFork.hpp
//
// dyld avisa de cada biblioteca que se carga, ya enlazada y antes de sus inicializadores.
// En la de SRT se cambia adónde apunta su import de pthread_atfork, por uno que no registra
// nada. Solo en esa: las demás (la del sistema, Qt, GLib) siguen con la de verdad.

#include "platform/SrtYFork.hpp"

#include <dlfcn.h>
#include <mach-o/dyld.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach/mach.h>
#include <unistd.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>

namespace ba::platform {
namespace {
std::atomic<bool> g_anulada{false};

int noRegistrar(void (*)(), void (*)(), void (*)()) { return 0; }

bool esSrt(const mach_header* mh) {
    Dl_info info{};
    if (dladdr(mh, &info) == 0 || info.dli_fname == nullptr) return false;
    const char* barra = std::strrchr(info.dli_fname, '/');
    return std::strncmp(barra != nullptr ? barra + 1 : info.dli_fname, "libsrt", 6) == 0;
}

/// Escribe un puntero en una tabla de imports. Las de __DATA_CONST dyld las deja de solo lectura y
/// así vuelven a quedar; las de __DATA no: en la misma página hay variables de la biblioteca.
bool escribir(void** donde, void* valor, bool soloLectura) {
    const auto pagina = static_cast<vm_address_t>(getpagesize());
    const vm_address_t base = reinterpret_cast<vm_address_t>(donde) & ~(pagina - 1);
    if (vm_protect(mach_task_self(), base, pagina, FALSE, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY) != KERN_SUCCESS)
        return false;
    *donde = valor;
    if (soloLectura) vm_protect(mach_task_self(), base, pagina, FALSE, VM_PROT_READ);
    return true;
}

void alCargar(const mach_header* mh, std::intptr_t corrida) {
    if (mh->magic != MH_MAGIC_64 || !esSrt(mh)) return;
    const auto* cab = reinterpret_cast<const mach_header_64*>(mh);
    const segment_command_64* linkedit = nullptr;
    const symtab_command* simbolos = nullptr;
    const dysymtab_command* dinamicos = nullptr;
    const auto cada = [cab](auto&& hacer) {
        const auto* p = reinterpret_cast<const std::uint8_t*>(cab + 1);
        for (std::uint32_t i = 0; i < cab->ncmds; ++i) {
            const auto* c = reinterpret_cast<const load_command*>(p);
            hacer(c);
            p += c->cmdsize;
        }
    };
    cada([&](const load_command* c) {
        if (c->cmd == LC_SEGMENT_64) {
            const auto* s = reinterpret_cast<const segment_command_64*>(c);
            if (std::strncmp(s->segname, SEG_LINKEDIT, sizeof s->segname) == 0) linkedit = s;
        } else if (c->cmd == LC_SYMTAB) {
            simbolos = reinterpret_cast<const symtab_command*>(c);
        } else if (c->cmd == LC_DYSYMTAB) {
            dinamicos = reinterpret_cast<const dysymtab_command*>(c);
        }
    });
    if (linkedit == nullptr || simbolos == nullptr || dinamicos == nullptr) return;
    const auto base = static_cast<std::uintptr_t>(corrida) + linkedit->vmaddr - linkedit->fileoff;
    const auto* tabla = reinterpret_cast<const nlist_64*>(base + simbolos->symoff);
    const auto* textos = reinterpret_cast<const char*>(base + simbolos->stroff);
    const auto* indirectos = reinterpret_cast<const std::uint32_t*>(base + dinamicos->indirectsymoff);
    cada([&](const load_command* c) {
        if (c->cmd != LC_SEGMENT_64) return;
        const auto* s = reinterpret_cast<const segment_command_64*>(c);
        const auto* sec = reinterpret_cast<const section_64*>(s + 1);
        for (std::uint32_t i = 0; i < s->nsects; ++i, ++sec) {
            const std::uint32_t tipo = sec->flags & SECTION_TYPE;
            if (tipo != S_NON_LAZY_SYMBOL_POINTERS && tipo != S_LAZY_SYMBOL_POINTERS) continue;
            auto* punteros = reinterpret_cast<void**>(static_cast<std::uintptr_t>(corrida) + sec->addr);
            for (std::uint64_t k = 0; k < sec->size / sizeof(void*); ++k) {
                const std::uint32_t cual = indirectos[sec->reserved1 + k];
                if ((cual & (INDIRECT_SYMBOL_ABS | INDIRECT_SYMBOL_LOCAL)) != 0 || cual >= simbolos->nsyms) continue;
                if (std::strcmp(textos + tabla[cual].n_un.n_strx, "_pthread_atfork") != 0) continue;
                if (escribir(punteros + k, reinterpret_cast<void*>(&noRegistrar), (s->flags & SG_READ_ONLY) != 0))
                    g_anulada.store(true);
            }
        }
    });
}
} // namespace

void srtSinLimpiezaAlFork() {
    static std::once_flag una;
    std::call_once(una, []() { _dyld_register_func_for_add_image(&alCargar); });
}

bool srtSinLimpieza() { return g_anulada.load(); }

} // namespace ba::platform
