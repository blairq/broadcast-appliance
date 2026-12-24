// ============================================================================
// src/app/evento/ExportarWeb.cpp — ver ExportarWeb.hpp
// ============================================================================
#include "evento/ExportarWeb.hpp"

#include "evento/PaginaPropia.hpp"
#include "i18n/I18nIdioma.hpp"
#include "i18n/I18nPerfiles.hpp"
#include "i18n/I18nTexto.hpp"
#include "persist/Escritor.hpp"
#include "tema/TemaWeb.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <system_error>

namespace ba::evento {

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

fs::path deU8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string aU8(const fs::path& p) {
    const std::u8string u = p.u8string();
    return {u.begin(), u.end()};
}
bool nombreSuelto(const std::string& n) {
    return !n.empty() && n.front() != '.' && n.find_first_of("/\\:") == std::string::npos;
}

struct SinEspacio : std::runtime_error {
    using std::runtime_error::runtime_error;
};

void escribir(const fs::path& a, const std::string& texto) {
    std::error_code ec;
    fs::create_directories(a.parent_path(), ec);
    if (!ba::persist::escribir(a, texto)) throw SinEspacio(aU8(a.filename()));
}
/// false si el origen no está (una foto que se borró: la página muestra el nombre).
bool copiar(const fs::path& de, const fs::path& a) {
    std::error_code ec;
    if (!fs::is_regular_file(fs::symlink_status(de, ec))) return false;
    fs::create_directories(a.parent_path(), ec);
    fs::copy_file(de, a, fs::copy_options::overwrite_existing, ec);
    if (ec) throw SinEspacio(aU8(a.filename()));
    return true;
}
std::string leer(const fs::path& a) {
    std::string s;
    ba::persist::leerArchivo(a, s);
    return s;
}
void reemplazar(std::string& s, const std::string& que, const std::string& por) {
    for (auto p = s.find(que); p != std::string::npos; p = s.find(que, p + por.size())) s.replace(p, que.size(), por);
}

/// «/evento/…» y «/comun/…» entre comillas (o en un url()), relativos a la página.
std::string relativo(std::string s) {
    for (const char* antes : {"\"", "'", "`", "("})
        for (const char* raiz : {"evento/", "comun/"}) reemplazar(s, std::string(antes) + "/" + raiz, std::string(antes) + raiz);
    return s;
}
void relativo(json& j) {
    if (j.is_structured()) {
        for (json& x : j) relativo(x);
    } else if (j.is_string()) {
        std::string s = j.get<std::string>();
        if (s.rfind("/evento/", 0) != 0 && s.rfind("/comun/", 0) != 0) return;
        j = s.substr(1, s.find('?') == std::string::npos ? std::string::npos : s.find('?') - 1);
    }
}

/// El estado, quieto: lo que solo tiene sentido con el programa abierto se va.
void aquietar(json& e, bool& sinVideo) {
    const std::string est = e.value("estado", std::string());
    if (est == "en_vivo" || est == "pausa") e["estado"] = "terminado";
    const bool termino = e["estado"] == "terminado";
    for (const char* k : {"inscripcion", "aire", "votacion", "oradores", "seccion", "siguiente", "publicoUrl", "votacionAbierta", "conClave", "parteConClave"}) e.erase(k);
    for (const char* k : {"participacion", "preguntasPublico", "invitados", "barra"}) e[k] = false;
    e["preguntas"] = json::array();
    e["habla"] = "";
    e["enLaSala"] = 0;
    if (!termino) return;
    e["aviso"] = nullptr;
    if (e.contains("secciones") && e["secciones"].is_array())
        for (json& s : e["secciones"])
            if (s.is_object() && s.contains("estado")) s["estado"] = "hecha";
    json quedan = json::array();
    for (json v : e.value("vivos", json::array())) {
        // Un canal ya no muestra este evento: solo sirve lo que lleva a su video.
        const std::string url = v.value("url", std::string()), pl = v.value("plataforma", std::string());
        if (pl == "twitch" || (pl == "youtube" && url.find("v=") == std::string::npos)) continue;
        // El minuto de cada cosa se sigue contando desde que se salió al aire (oficio.js, enElMinuto).
        if (v.value("enVivo", false)) v["delVivo"] = true;
        v["enVivo"] = false;
        std::string em = v.value("embed", std::string());
        for (const auto& [de, a] : {std::pair{"autoplay=1", "autoplay=0"}, {"mute=1", "mute=0"}, {"autoplay=true", "autoplay=false"}, {"mute=true", "mute=false"}})
            reemplazar(em, de, a);
        v["embed"] = em;
        quedan.push_back(std::move(v));
    }
    sinVideo = quedan.empty();
    e["vivos"] = std::move(quedan);
}

/// Los textos del idioma del evento (y sus respaldos), solo los de las páginas.
void idiomas(const std::string& codigo, json& datos) {
    json lista = json::array();
    std::vector<std::string> pendientes{codigo};
    for (const auto& p : ba::i18n::idiomas())
        if (p.fuente) pendientes.push_back(p.codigo);
    std::set<std::string> ya;
    for (std::size_t i = 0; i < pendientes.size(); ++i) {
        const auto p = ba::i18n::perfil(pendientes[i]);
        if (p.codigo.empty() || !ya.insert(p.codigo).second) continue;
        lista.push_back({{"codigo", p.codigo}, {"nombre", p.nombre}, {"rtl", p.derechaAIzquierda}, {"plural", p.plural},
                         {"respaldo", p.respaldo}, {"fuente", p.fuente}, {"pseudo", p.pseudo}});
        json mensajes = json::object();
        const json cat = json::parse(leer(ba::i18n::carpetaCatalogos() / (p.codigo + ".json")), nullptr, false);
        if (cat.is_object() && cat.contains("mensajes") && cat["mensajes"].is_object())
            for (const char* c : {"web/evento", "web/comun"})
                if (cat["mensajes"].contains(c)) mensajes[c] = cat["mensajes"][c];
        datos["comun/i18n/" + p.codigo + ".json"] = {{"mensajes", mensajes}};
        pendientes.insert(pendientes.end(), p.respaldo.begin(), p.respaldo.end());
    }
    datos["comun/i18n/idiomas.json"] = {{"idiomas", lista}, {"evento", codigo}, {"app", ""}};
}

/// La hoja del tema del evento, su logo y sus letras.
void ponerTema(const PedidoExportar& p, const fs::path& a, json& datos) {
    if (!p.tema.is_object() || p.tema.empty()) {
        escribir(a / "comun" / "tema.css", ba::tema::hojaCss(json::object(), "", ""));
        datos["comun/tema.json"] = {{"tema", nullptr}, {"evento", nullptr}};
        return;
    }
    const std::string v = ba::tema::huella(p.tema.dump());
    escribir(a / "comun" / "tema.css", ba::tema::hojaCss(p.tema, "tema/", v)); // relativo a la hoja
    std::set<std::string> archivos;
    const json m = p.tema.value("marca", json::object()), col = p.tema.value("colores", json::object());
    const auto marca = [&](const char* k) {
        const std::string n = m.value(k, std::string());
        if (n.empty() || !ba::tema::esImagenDeMarca(n)) return std::string();
        archivos.insert(n);
        return "comun/tema/" + n;
    };
    json ev = {{"v", v}, {"nombre", m.value("nombre", std::string())}, {"modo", p.tema.value("modo", std::string())},
               {"fondo", col.value("fondo", std::string())}, {"logo", marca("logo")}, {"logoClaro", marca("logoClaro")},
               {"favicon", marca("favicon")}, {"alcance", p.tema.value("alcance", json::object())}};
    for (const json& f : p.tema.value("tipografia", json::object()).value("archivos", json::array())) {
        const std::string n = f.value("archivo", std::string());
        if (ba::tema::esFuente(n)) archivos.insert(n);
    }
    for (const std::string& n : archivos) copiar(p.carpetaTema / deU8(n), a / "comun" / "tema" / deU8(n));
    datos["comun/tema.json"] = {{"tema", nullptr}, {"evento", ev}};
}

/// Los archivos del programa que nombra una página («/evento/_/vivo.js», «/comun/i18n.js»).
void copiarDelPrograma(const std::string& html, const PedidoExportar& p, const fs::path& a) {
    for (const auto& [raiz, de] : {std::pair<std::string, fs::path>{"/evento/_/", p.web / "evento"}, {"/comun/", p.web / "comun"}})
        for (auto i = html.find("\"" + raiz); i != std::string::npos; i = html.find("\"" + raiz, i + 1)) {
            const auto ini = i + 1 + raiz.size();
            const std::string n = html.substr(ini, html.find_first_of("\"?", ini) - ini);
            if (!nombreSuelto(n) || n == "tema.css") continue; // propio/ va entero; la hoja del tema se arma
            std::error_code ec;
            if (fs::is_regular_file(de / n, ec)) escribir(a / raiz.substr(1) / n, n.ends_with(".js") || n.ends_with(".css") ? relativo(leer(de / n)) : leer(de / n));
        }
}

/// `codigo`: lo que dicen los .js de la página, para saber qué datos de Web/ pide.
void copiarPropia(const fs::path& a, std::string& codigo) {
    const fs::path de = carpetaPropia();
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(de, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        const std::string ext = aU8(it->path().extension());
        if (ext == ".html" || ext == ".json") continue; // la página ya está armada; las reglas no son de nadie de afuera
        const fs::path rel = fs::relative(it->path(), de, ec);
        if (ext == ".js") {
            const std::string js = leer(it->path());
            codigo += js;
            escribir(a / "evento" / "_" / "propio" / rel, relativo(js));
        }
        else copiar(it->path(), a / "evento" / "_" / "propio" / rel);
    }
}

/// ¿La carpeta la hizo esto?
bool esExportada(const fs::path& c) {
    std::error_code ec;
    return fs::is_regular_file(c / "datos.js", ec) && fs::is_regular_file(c / "index.html", ec);
}

void armar(const PedidoExportar& p, const fs::path& a, WebExportada& r) {
    json estado = p.cuerpo.value("estado", json::object());
    const json reservado = p.cuerpo.value("reservado", json::object());
    r.reservado = reservado.is_object() && !reservado.empty();
    aquietar(estado, r.sinVideo);

    // Los documentos: con clave, ni la lista ni los archivos.
    if (reservado.is_object() && reservado.contains("documentos")) estado["documentos"] = json::array();
    const fs::path docs = deU8(p.cuerpo.value("docs_dir", std::string()));
    const json archivos = p.cuerpo.value("docs_archivos", json::object());
    json quedan = json::array();
    for (json d : estado.value("documentos", json::array())) {
        const std::string id = d.value("id", std::string()), n = archivos.value(id, std::string());
        if (id.empty() || id.find_first_not_of("0123456789abcdef") != std::string::npos || !nombreSuelto(n)) continue;
        const fs::path va = a / "evento" / "docs";
        if (!copiar(docs / "archivos" / deU8(n), va / (id + ".pdf"))) continue;
        if (d.contains("miniatura") && !copiar(docs / "miniaturas" / (id + ".jpg"), va / (id + ".jpg"))) d.erase("miniatura");
        std::error_code ec;
        if (fs::file_size(va / (id + ".pdf"), ec) > kArchivoGrandeWeb) r.grandes.push_back(d.value("titulo", n));
        quedan.push_back(std::move(d));
    }
    estado["documentos"] = std::move(quedan);

    // Las páginas: la propia es una sola; el sitio general tiene portada, secciones y cierre.
    const fs::path web = deU8(p.cuerpo.value("dir", std::string()));
    const bool propia = hayPaginaPropia();
    std::set<std::string> paginas{"portada.html"};
    std::string primera = "portada.html";
    if (!propia) {
        paginas.insert("cierre.html");
        for (const json& s : estado.value("secciones", json::array())) paginas.insert(s.value("pagina", std::string("portada.html")));
        if (estado["estado"] == "terminado") primera = "cierre.html";
    } else if (estado.contains("secciones") && estado["secciones"].is_array()) {
        for (json& s : estado["secciones"]) s["pagina"] = "index.html";
    }
    estado["pagina"] = propia ? "index.html" : primera;

    std::vector<std::pair<std::string, std::string>> html;
    std::string todo = estado.dump(-1, ' ', false, json::error_handler_t::replace);
    for (const std::string& n : paginas) {
        if (!nombreSuelto(n)) continue;
        std::string h = leer(web / deU8(n));
        if (h.empty()) continue;
        copiarDelPrograma(h, p, a);
        todo += h;
        html.emplace_back(n, std::move(h));
    }
    if (std::none_of(html.begin(), html.end(), [&](const auto& x) { return x.first == primera; })) {
        r.error = ba::i18n::traducir("evento", "el evento todavía no tiene su página armada");
        return;
    }
    copiar(p.web / "comun" / "i18n.js", a / "comun" / "i18n.js"); // un sitio viejo la pide desde vivo.js
    escribir(a / "evento" / "_" / "estatico.js", leer(p.web / "evento" / "estatico.js"));
    std::string codigo;
    if (propia) copiarPropia(a, codigo);

    // De Web/, solo lo que nombra la página o sus datos: puede haber quedado una foto que se sacó.
    reemplazar(todo, "%20", " ");
    std::vector<std::string> sueltos;
    std::error_code ec;
    for (const auto& x : fs::directory_iterator(web, ec)) {
        const std::string n = aU8(x.path().filename());
        const std::string ext = aU8(x.path().extension());
        if (!nombreSuelto(n) || ext == ".html" || ext == ".json" || todo.find(n) == std::string::npos) continue;
        if (ext == ".css" || ext == ".js") escribir(a / "evento" / x.path().filename(), relativo(leer(x.path())));
        else if (!copiar(x.path(), a / "evento" / x.path().filename())) continue;
        sueltos.push_back(n);
    }
    for (auto& [n, h] : html) {
        h = relativo(std::move(h));
        for (const std::string& s : sueltos)
            for (const char* attr : {"src=\"", "href=\""}) reemplazar(h, attr + s, attr + ("evento/" + s));
        const std::string guiones = "\n  <script src=\"datos.js\"></script>\n  <script src=\"evento/_/estatico.js\"></script>";
        const auto cab = h.find("<head>");
        h.insert(cab == std::string::npos ? 0 : cab + 6, guiones);
        if (!propia) escribir(a / deU8(n), h);
        if (n == primera) escribir(a / "index.html", h);
    }

    json datos = json::object();
    // Los datos que el programa deja al lado de la página y ella pide por su nombre (las
    // decisiones de las sesiones anteriores, en OurCouncil).
    for (const auto& x : fs::directory_iterator(web, ec)) {
        const std::string n = aU8(x.path().filename());
        if (!n.ends_with(".json") || n == "sitio.json" || codigo.find("\"" + n + "\"") == std::string::npos) continue;
        json j = json::parse(leer(x.path()), nullptr, false);
        if (!j.is_discarded()) datos[n] = std::move(j);
    }
    idiomas(estado.value("idioma", std::string()), datos);
    ponerTema(p, a, datos);
    relativo(estado);
    datos["api/v1/evento"] = std::move(estado);
    escribir(a / "datos.js", "window.BAEstatico = " + datos.dump(-1, ' ', false, json::error_handler_t::replace) + ";\n");
}

} // namespace

WebExportada exportarWeb(const PedidoExportar& p) {
    WebExportada r;
    std::error_code ec;
    const json estado = p.cuerpo.value("estado", json::object());
    if (!p.cuerpo.value("activo", false) || !estado.is_object() || !estado.contains("nombre")) {
        r.error = ba::i18n::traducir("evento", "el evento todavía no tiene su página armada");
        return r;
    }
    // Una página que pide con clave el nombre (OurMeet) o el oficio entero (OurClass) es lo mismo que
    // una privada: guardada, quedaría la portada vacía.
    const json reservado = p.cuerpo.value("reservado", json::object());
    if (estado.value("privada", false) || (reservado.is_object() && !p.cuerpo.value("parte", false) && (reservado.contains("nombre") || reservado.contains("oficio")))) {
        r.error = ba::i18n::traducir("evento", "esta página es solo para quien tiene el enlace completo: no se puede guardar para publicarla");
        return r;
    }
    if (!fs::is_directory(p.destino, ec)) {
        r.error = ba::i18n::traducir("evento", "no se encontró la carpeta donde guardarla");
        return r;
    }
    const std::string base = nombreSuelto(p.nombre) ? p.nombre : "pagina";
    fs::path final = p.destino / deU8(base);
    for (int i = 2; fs::exists(final, ec) && !esExportada(final); ++i) final = p.destino / deU8(base + "-" + std::to_string(i));
    fs::path nueva = final;
    nueva += ".armando";
    fs::remove_all(nueva, ec);
    try {
        armar(p, nueva, r);
        if (r.error.empty()) {
            for (const auto& x : fs::recursive_directory_iterator(nueva))
                if (x.is_regular_file()) r.bytes += x.file_size();
            fs::remove_all(final);
            fs::rename(nueva, final);
            r.carpeta = final;
        }
    } catch (const std::exception&) { // disco lleno, sin permiso, el pendrive que se sacó, un dato con otra forma
        r = {};
        r.error = ba::i18n::traducir("evento", "no se pudo guardar la página: fijate que haya lugar y que se pueda escribir en esa carpeta");
    }
    fs::remove_all(nueva, ec);
    return r;
}

} // namespace ba::evento
