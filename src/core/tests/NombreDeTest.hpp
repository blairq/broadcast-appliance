// Los nombres de memoria compartida de los tests, con el número de proceso: son de toda la
// máquina, y dos copias del mismo test a la vez (dos compilaciones en paralelo) se los pisaban.
#pragma once

#include <deque>
#include <mutex>
#include <string>

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

inline int pidDeTest() {
#if defined(_WIN32)
    return _getpid();
#else
    return getpid();
#endif
}

/// L"BA.Test.Algo" → L"BA.Test.Algo.<pid>": el mismo puntero vale hasta que termina el proceso.
inline const wchar_t* nombreDeTest(const wchar_t* base) {
    static std::mutex mu;
    static std::deque<std::wstring> todos; // no mueve lo que ya tiene
    const std::wstring n = std::wstring(base) + L"." + std::to_wstring(pidDeTest());
    const std::lock_guard<std::mutex> l(mu);
    for (const std::wstring& x : todos)
        if (x == n) return x.c_str();
    return todos.emplace_back(n).c_str();
}
