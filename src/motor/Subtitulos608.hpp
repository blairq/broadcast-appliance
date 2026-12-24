// SPDX-License-Identifier: GPL-2.0-or-later
// ============================================================================
// src/motor/Subtitulos608.hpp — los subtítulos ocultos dentro del video (CEA-608)
//
// Quien mira los prende o los apaga en su reproductor. Van como los de la televisión:
// de a dos bytes por cuadro (canal 1, campo 1), en un mensaje SEI del H.264 (ATSC A/53,
// «GA94»), que RTMP y SRT llevan sin enterarse. Así viajan pegados al cuadro: con
// retardo se demoran lo mismo, y lo que se tira al tapar se lleva los suyos.
//
//   Codificador608   el texto → los pares de bytes, con su ritmo: tres renglones que van
//                    subiendo (roll-up), en la última línea, y se borran tras un silencio.
//   seiSubtitulos    los pares de un cuadro → la unidad NAL.
//   lugarDelSei      dónde va adentro de un cuadro H.264 (byte-stream).
//
// Solo entra el alfabeto latino (los de España, América, Portugal, Francia, Alemania…):
// el ruso y el chino no existen en CEA-608 (`cabe`).
//
// Sin GStreamer (test_subtitulos608).
// ============================================================================
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace ba::motor {

using Par608 = std::array<std::uint8_t, 2>;

/// Un byte con su paridad impar (el bit 7).
inline std::uint8_t paridad608(std::uint8_t b) {
    b &= 0x7F;
    int unos = 0;
    for (int i = 0; i < 7; ++i) unos += (b >> i) & 1;
    return static_cast<std::uint8_t>(unos % 2 == 0 ? b | 0x80 : b);
}

/// Lo que se manda por un carácter: uno común (`a`), uno especial (`codigo`, dos bytes) o uno
/// extendido (`a` es la letra que ve un decodificador viejo; el código la reemplaza).
struct Caracter608 {
    std::uint8_t a = 0;
    Par608 codigo{0, 0};
    bool existe() const { return a != 0 || codigo[0] != 0; }
};

inline Caracter608 caracter608(char32_t c) {
    // El juego básico es ASCII, menos estos lugares, que son letras con acento.
    switch (c) {
        case U'á': return {0x2A, {}};
        case U'é': return {0x5C, {}};
        case U'í': return {0x5E, {}};
        case U'ó': return {0x5F, {}};
        case U'ú': return {0x60, {}};
        case U'ç': return {0x7B, {}};
        case U'÷': return {0x7C, {}};
        case U'Ñ': return {0x7D, {}};
        case U'ñ': return {0x7E, {}};
        case U'’': case U'‘': case U'`': case U'´': return {'\'', {}};
        case U'“': case U'”': case U'„': return {'"', {}};
        case U'–': return {'-', {}};
        case U'\u00A0': case U'\t': case U'\n': case U'\r': return {' ', {}};
        default: break;
    }
    struct Fila { char32_t c; std::uint8_t a, b1, b2; };
    static constexpr Fila kFilas[] = {
        // Los especiales (no necesitan letra de respaldo).
        {U'®', 0, 0x11, 0x30}, {U'°', 0, 0x11, 0x31}, {U'º', 0, 0x11, 0x31}, {U'½', 0, 0x11, 0x32}, {U'¿', 0, 0x11, 0x33},
        {U'™', 0, 0x11, 0x34}, {U'¢', 0, 0x11, 0x35}, {U'£', 0, 0x11, 0x36}, {U'♪', 0, 0x11, 0x37}, {U'à', 0, 0x11, 0x38},
        {U'è', 0, 0x11, 0x3A}, {U'â', 0, 0x11, 0x3B}, {U'ê', 0, 0x11, 0x3C}, {U'î', 0, 0x11, 0x3D}, {U'ô', 0, 0x11, 0x3E},
        {U'û', 0, 0x11, 0x3F},
        // Los extendidos: español y francés.
        {U'Á', 'A', 0x12, 0x20}, {U'É', 'E', 0x12, 0x21}, {U'Ó', 'O', 0x12, 0x22}, {U'Ú', 'U', 0x12, 0x23}, {U'Ü', 'U', 0x12, 0x24},
        {U'ü', 'u', 0x12, 0x25}, {U'¡', '!', 0x12, 0x27}, {U'*', '.', 0x12, 0x28}, {U'—', '-', 0x12, 0x2A}, {U'©', 'c', 0x12, 0x2B},
        {U'•', '.', 0x12, 0x2D}, {U'À', 'A', 0x12, 0x30}, {U'Â', 'A', 0x12, 0x31}, {U'Ç', 'C', 0x12, 0x32}, {U'È', 'E', 0x12, 0x33},
        {U'Ê', 'E', 0x12, 0x34}, {U'Ë', 'E', 0x12, 0x35}, {U'ë', 'e', 0x12, 0x36}, {U'Î', 'I', 0x12, 0x37}, {U'Ï', 'I', 0x12, 0x38},
        {U'ï', 'i', 0x12, 0x39}, {U'Ô', 'O', 0x12, 0x3A}, {U'Ù', 'U', 0x12, 0x3B}, {U'ù', 'u', 0x12, 0x3C}, {U'Û', 'U', 0x12, 0x3D},
        {U'«', '"', 0x12, 0x3E}, {U'»', '"', 0x12, 0x3F},
        // Portugués y alemán.
        {U'Ã', 'A', 0x13, 0x20}, {U'ã', 'a', 0x13, 0x21}, {U'Í', 'I', 0x13, 0x22}, {U'Ì', 'I', 0x13, 0x23}, {U'ì', 'i', 0x13, 0x24},
        {U'Ò', 'O', 0x13, 0x25}, {U'ò', 'o', 0x13, 0x26}, {U'Õ', 'O', 0x13, 0x27}, {U'õ', 'o', 0x13, 0x28}, {U'{', '(', 0x13, 0x29},
        {U'}', ')', 0x13, 0x2A}, {U'\\', '/', 0x13, 0x2B}, {U'^', ' ', 0x13, 0x2C}, {U'_', '-', 0x13, 0x2D}, {U'|', '/', 0x13, 0x2E},
        {U'~', '-', 0x13, 0x2F}, {U'Ä', 'A', 0x13, 0x30}, {U'ä', 'a', 0x13, 0x31}, {U'Ö', 'O', 0x13, 0x32}, {U'ö', 'o', 0x13, 0x33},
        {U'ß', 's', 0x13, 0x34}, {U'¥', 'Y', 0x13, 0x35}, {U'Å', 'A', 0x13, 0x38}, {U'å', 'a', 0x13, 0x39}, {U'Ø', 'O', 0x13, 0x3A},
        {U'ø', 'o', 0x13, 0x3B},
    };
    for (const Fila& f : kFilas)
        if (f.c == c) return {f.a, {f.b1, f.b2}};
    if (c >= 0x20 && c < 0x7F) return {static_cast<std::uint8_t>(c), {}};
    return {};
}

/// UTF-8 → caracteres (lo que no se entiende se saltea; «…» son tres puntos y «€» es EUR).
inline std::u32string caracteres608(std::string_view s) {
    std::u32string out;
    for (std::size_t i = 0; i < s.size();) {
        const auto b = static_cast<std::uint8_t>(s[i]);
        const int n = b < 0x80 ? 1 : b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : b >= 0xC0 ? 2 : 0;
        if (n == 0 || i + static_cast<std::size_t>(n) > s.size()) {
            ++i;
            continue;
        }
        char32_t c = n == 1 ? b : b & (0x7F >> n);
        for (int k = 1; k < n; ++k) c = (c << 6) | (static_cast<std::uint8_t>(s[i + static_cast<std::size_t>(k)]) & 0x3F);
        i += static_cast<std::size_t>(n);
        if (c == U'…') out += U"...";
        else if (c == U'€') out += U"EUR";
        else out += c;
    }
    return out;
}

/// Si el texto se puede escribir: la mitad de sus caracteres, o más, existen en CEA-608.
inline bool cabe608(std::string_view s) {
    const std::u32string t = caracteres608(s);
    const auto hay = std::count_if(t.begin(), t.end(), [](char32_t c) { return c != U' ' && caracter608(c).existe(); });
    const auto todos = std::count_if(t.begin(), t.end(), [](char32_t c) { return c != U' '; });
    return hay > 0 && hay * 2 >= todos;
}

class Codificador608 {
   public:
    static constexpr std::size_t kColumnas = 32, kRenglones = 3, kRenglonesEnEspera = 24;
    /// Un par cada 1/29,97 s, por más cuadros que tenga el video (con un resto de holgura).
    static constexpr std::int64_t kEntreParesNs = 32'000'000;
    /// Cada renglón se deja leer; si se junta mucho atrasado, se apura.
    static constexpr std::int64_t kRenglonNs = 1'500'000'000, kRenglonApuradoNs = 700'000'000;

    /// Una frase más, a mostrar al menos `segundos` después de su último renglón.
    void texto(std::string_view utf8, double segundos) {
        std::u32string t;
        for (char32_t c : caracteres608(utf8))
            if (caracter608(c).existe()) t += c;
        std::u32string renglon, palabra;
        const auto soltar = [&] {
            if (!renglon.empty()) espera_.push_back(renglon);
            renglon.clear();
        };
        const auto poner = [&] {
            while (palabra.size() > kColumnas) {
                soltar();
                espera_.push_back(palabra.substr(0, kColumnas));
                palabra.erase(0, kColumnas);
            }
            if (palabra.empty()) return;
            if (!renglon.empty() && renglon.size() + 1 + palabra.size() > kColumnas) soltar();
            if (!renglon.empty()) renglon += U' ';
            renglon += palabra;
            palabra.clear();
        };
        for (char32_t c : t) {
            if (caracter608(c).a == ' ' && caracter608(c).codigo[0] == 0) poner();
            else palabra += c;
        }
        poner();
        soltar();
        while (espera_.size() > kRenglonesEnEspera) espera_.pop_front();
        quedaNs_ = static_cast<std::int64_t>(std::clamp(segundos, 2.0, 10.0) * 1e9);
        if (!espera_.empty()) activo_ = true;
    }
    /// Saca lo que se ve y tira lo que espera.
    void borrar() {
        espera_.clear();
        pares_.clear();
        if (activo_) control(0x14, 0x2C);
        seVe_ = false;
    }
    /// Alguna vez hubo un subtítulo: desde ahí cada cuadro lleva el suyo, aunque sea vacío.
    bool activo() const { return activo_; }

    /// El par del cuadro que sale a `ts`. false si a este no le toca (más de 30 por segundo).
    bool par(std::int64_t ts, Par608& p) {
        if (ts < ultimo_) ultimo_ = renglonNs_ = ts - kEntreParesNs; // otra hora (se rearmó)
        if (hubo_ && ts - ultimo_ < kEntreParesNs) return false;
        if (!hubo_) renglonNs_ = ts - kRenglonNs;
        hubo_ = true;
        ultimo_ = ts;
        if (pares_.empty() && !espera_.empty()) {
            const std::int64_t cada = espera_.size() > kRenglones ? kRenglonApuradoNs : kRenglonNs;
            // Con la pantalla vacía no hay nada que dejar leer.
            if (!seVe_ || ts - renglonNs_ >= cada) {
                renglon(espera_.front());
                espera_.pop_front();
                renglonNs_ = ts;
                seVe_ = true;
            }
        } else if (pares_.empty() && seVe_ && ts - renglonNs_ >= quedaNs_ + kRenglonNs) {
            control(0x14, 0x2C); // EDM: se borra
            seVe_ = false;
        }
        p = {0x80, 0x80};
        if (!pares_.empty()) {
            p = pares_.front();
            pares_.pop_front();
        }
        return true;
    }

   private:
    /// Un código de control: dos veces seguidas (así lo pide la norma: si se pierde uno).
    void control(std::uint8_t a, std::uint8_t b) {
        for (int i = 0; i < 2; ++i) pares_.push_back({paridad608(a), paridad608(b)});
    }
    void renglon(const std::u32string& t) {
        control(0x14, 0x26); // RU3: tres renglones que suben
        control(0x14, 0x2D); // CR: sube uno
        control(0x14, 0x70); // PAC: renglón 15, primera columna, blanco
        int suelto = -1;
        const auto uno = [&](std::uint8_t a) {
            if (suelto < 0) {
                suelto = a;
                return;
            }
            pares_.push_back({paridad608(static_cast<std::uint8_t>(suelto)), paridad608(a)});
            suelto = -1;
        };
        const auto completar = [&] {
            if (suelto >= 0) uno(0);
        };
        for (char32_t c : t) {
            const Caracter608 k = caracter608(c);
            if (k.a != 0) uno(k.a);
            if (k.codigo[0] != 0) {
                completar();
                control(k.codigo[0], k.codigo[1]);
            }
        }
        completar();
    }

    std::deque<std::u32string> espera_;
    std::deque<Par608> pares_;
    std::int64_t ultimo_ = 0, renglonNs_ = 0, quedaNs_ = 4'000'000'000;
    bool activo_ = false, hubo_ = false, seVe_ = false;
};

/// La unidad NAL (con su código de inicio) de un cuadro: `par` o, si a este no le toca, vacío.
/// `lugares`: cuántos tripletes lleva cada cuadro (600 por segundo: 20 a 30 cuadros).
inline std::vector<std::uint8_t> seiSubtitulos(const Par608* par, int lugares) {
    lugares = std::clamp(lugares, 2, 31);
    std::vector<std::uint8_t> c = {0xB5, 0x00, 0x31, 'G', 'A', '9', '4', 0x03, static_cast<std::uint8_t>(0x40 | lugares), 0xFF};
    for (int i = 0; i < lugares; ++i) {
        if (i == 0 && par != nullptr) c.insert(c.end(), {0xFC, (*par)[0], (*par)[1]}); // campo 1
        else c.insert(c.end(), {0xFA, 0x00, 0x00});                                    // relleno
    }
    c.push_back(0xFF);
    std::vector<std::uint8_t> cuerpo = {0x04, static_cast<std::uint8_t>(c.size())}; // user_data_registered_itu_t_t35
    cuerpo.insert(cuerpo.end(), c.begin(), c.end());
    cuerpo.push_back(0x80);
    std::vector<std::uint8_t> nal = {0, 0, 0, 1, 0x06};
    int ceros = 0;
    for (std::uint8_t b : cuerpo) {
        if (ceros >= 2 && b <= 3) { // nada adentro se puede parecer a un código de inicio
            nal.push_back(3);
            ceros = 0;
        }
        nal.push_back(b);
        ceros = b == 0 ? ceros + 1 : 0;
    }
    return nal;
}

/// Dónde se mete el SEI en un cuadro (byte-stream): antes de su primer pedazo de imagen,
/// después de los parámetros. `n` si el cuadro no tiene imagen (no se mete).
inline std::size_t lugarDelSei(const std::uint8_t* d, std::size_t n) {
    for (std::size_t i = 0; i + 3 < n; ++i) {
        if (d[i] != 0 || d[i + 1] != 0 || d[i + 2] != 1) continue;
        const int tipo = d[i + 3] & 0x1F;
        if (tipo >= 1 && tipo <= 5) return i > 0 && d[i - 1] == 0 ? i - 1 : i;
        i += 3;
    }
    return n;
}

} // namespace ba::motor
