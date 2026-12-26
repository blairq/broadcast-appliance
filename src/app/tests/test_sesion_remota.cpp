// test_sesion_remota.cpp — la banca virtual (asamblea/SesionRemota): link y
// PIN con el mismo hash que verifica el gateway, conectar → esperar →
// habilitar, la gracia al reconectar, presentes sin contar dos veces, registro.
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QTemporaryDir>

#include <cstdio>
#include <fstream>

#include "asamblea/Cuerpo.hpp"
#include "asamblea/SesionRemota.hpp"
#include "asamblea/ConferenciaDcn.hpp"
#include "asamblea/OrdenDelDia.hpp"
#include "asamblea/Quorum.hpp"
#include "asamblea/Votaciones.hpp"
#include "control/BusEventos.hpp"
#include "evento/CierreEvento.hpp"
#include "evento/FotosConfig.hpp"
#include "evento/Historico.hpp"
#include "persist/ArchivoConfig.hpp"
#include "persist/Escritor.hpp"
#include "asamblea/VotacionUnificada.hpp"
#include "persist/ColaEscritura.hpp"
#include "plugins/Plugins.hpp"

using namespace ba::app;
using json = nlohmann::json;

// La central de verdad se maneja con un plugin, y eso es de ba-app: acá no hay ninguno.
namespace ba::app::plugins {
json Plugins::estado(const std::string&) const { return json::object(); }
json Plugins::aprobar(const std::string&, const std::string&) { return json::object(); }
bool Plugins::aprobadoVigente(const std::string&) const { return false; }
std::string Plugins::desdeEjemplo(const std::string&, const std::string&) { return "-"; }
void Plugins::activar(const std::string&, bool, std::function<void(json)>) {}
void Plugins::pedir(const std::string&, const std::string&, const json&, std::function<void(json)>, int) {}
} // namespace ba::app::plugins

namespace {
int g_fallas = 0;
#define CHECK(c, m)                                                   \
    do {                                                              \
        if (!(c)) {                                                   \
            std::printf("FALLO: %s (linea %d)\n", m, __LINE__);       \
            ++g_fallas;                                               \
        } else {                                                      \
            std::printf("ok: %s\n", m);                               \
        }                                                             \
    } while (0)
std::string sha256(const std::string& s) {
    return QCryptographicHash::hash(QByteArray::fromStdString(s), QCryptographicHash::Sha256).toHex().toStdString();
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    const std::filesystem::path d = dir.path().toStdString();
    // El acceso fijo guarda en Credenciales/ del equipo: que sea la carpeta temporal.
    qputenv("BA_DATA_ROOT", dir.path().toUtf8());
    asamblea::Cuerpo cuerpo(d / "cuerpo.json");
    std::string err;
    const std::string ana = cuerpo.guardar({{"nombre", "Ana Pérez"}, {"banca", "3"}}, &err);
    const std::string juan = cuerpo.guardar({{"nombre", "Juan Gómez"}, {"banca", "7"}}, &err);
    asamblea::SesionRemota s(cuerpo, d);
    std::vector<json> enviados;
    QObject::connect(&s, &asamblea::SesionRemota::enviar,
                     [&](const QString&, const nlohmann::json& m) { enviados.push_back(m); });
    int cortes = 0;
    QObject::connect(&s, &asamblea::SesionRemota::cortar, [&](const QString&, const QString&) { ++cortes; });

    // La consola de la presidencia: sin origen no se entrega un link roto («/presidencia/#…»).
    CHECK(s.generarConsola("Presidencia").contains("error") && s.consolas().empty(),
          "sin origen, el acceso a la consola no se crea");
    s.setOrigenes("https://sesion.ejemplo.org", "");
    {
        const json k = s.generarConsola("Presidencia");
        CHECK(k.value("link", std::string()).rfind("https://sesion.ejemplo.org/presidencia/#c=", 0) == 0,
              "el link de la consola lleva el origen");
        s.revocarConsola(k.value("id", std::string()));
    }
    const json c = s.generar(ana);
    CHECK(c.value("pin", std::string()).size() == 6, "PIN de 6 dígitos");
    const std::string link = c.value("link", std::string());
    CHECK(link.rfind("https://sesion.ejemplo.org/sesion/#i=" + ana + "&t=", 0) == 0, "link con el origen y el fragmento");
    CHECK(c.value("qr", json::array()).size() > 20, "trae el QR del link");
    const std::string token = link.substr(link.find("&t=") + 3);
    CHECK(token.size() == 64, "token de 256 bits");
    // Lo que va al gateway verifica con la misma cuenta que hace Sesion.cpp.
    const json g = s.paraGateway();
    CHECK(g.size() == 1 && g[0].value("banca", std::string()) == "3", "una credencial, con su banca");
    const std::string sal = g[0].value("sal", std::string());
    CHECK(g[0].value("hash_token", std::string()) == sha256(sal + token), "hash del token como el gateway");
    CHECK(g[0].value("hash_pin", std::string()) == sha256(sal + ":" + c.value("pin", std::string()) + ":" + token),
          "hash del PIN como el gateway");
    CHECK(g[0].dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).find(token) == std::string::npos && g[0].dump(-1, ' ', false, nlohmann::json::error_handler_t::replace).find(c.value("pin", std::string())) == std::string::npos,
          "ni el token ni el PIN viajan en claro");
    // Persistencia: otra instancia lee lo mismo.
    {
        asamblea::SesionRemota otra(cuerpo, d);
        CHECK(otra.tieneCredencial(ana) && !otra.tieneCredencial(juan), "las credenciales se guardan");
    }

    // Entra → espera → la presidencia lo habilita.
    s.evento({{"tipo", "conexion"}, {"id", ana}, {"conectado", true}, {"ip", "190.1.2.3"}, {"lugar", "afuera"}});
    CHECK(s.presentes() == 0 && s.conectados() == 1, "conectado pero sin habilitar: no es presente");
    CHECK(!s.presente(ana), "conectado pero sin habilitar: no sesiona desde el navegador");
    CHECK(!enviados.empty() && enviados.back().value("estado", std::string()) == "conectado", "le avisa que espera");
    CHECK(s.habilitar(ana, true, "presidencia").empty() && s.presentes() == 1, "habilitado: presente");
    CHECK(s.presente(ana) && !s.presente(juan), "habilitado y conectado: es remoto; el que no entró, no");
    CHECK(enviados.back().value("estado", std::string()) == "habilitado", "le avisa que está habilitado");
    CHECK(s.presentesBancas() == std::vector<std::string>{"3"}, "su banca");
    CHECK(!s.habilitar(juan, true, "operador").empty(), "no se habilita a alguien que no está conectado");

    // Se cae y vuelve dentro de la gracia: sigue habilitado.
    s.evento({{"tipo", "conexion"}, {"id", ana}, {"conectado", false}});
    CHECK(s.presentes() == 0 && !s.presente(ana), "caído no cuenta (ni es remoto)");
    s.evento({{"tipo", "conexion"}, {"id", ana}, {"conectado", true}, {"lugar", "sala"}});
    CHECK(s.presentes() == 1, "volvió enseguida: sigue habilitado");

    // Expulsado: corta, y si vuelve hay que habilitarlo de nuevo.
    CHECK(s.expulsar(ana, "presidencia", "").empty() && cortes == 1, "expulsar corta la conexión");
    s.evento({{"tipo", "conexion"}, {"id", ana}, {"conectado", false}});
    s.evento({{"tipo", "conexion"}, {"id", ana}, {"conectado", true}});
    CHECK(s.presentes() == 0, "después de expulsado, vuelve esperando");

    // Votación por el celular (R4): habilitado vota; el voto combinado con la central.
    s.evento({{"tipo", "conexion"}, {"id", juan}, {"conectado", true}, {"lugar", "sala"}});
    s.habilitar(juan, true, "presidencia");
    CHECK(s.abrirVotacion(4, "Proyecto 12", asamblea::SesionRemota::opcionesDeMenu("si_no_abstencion"), 60, "central").empty(),
          "abre la votación");
    CHECK(enviados.back().value("type", std::string()) == "votacion" && enviados.back().value("estado", std::string()) == "abierta",
          "le llega el cartel de votación");
    s.evento({{"tipo", "entrada"}, {"id", juan}, {"msg", {{"type", "voto"}, {"votacion", 4}, {"opcion", "negativo"}}}});
    CHECK(enviados.back().value("ok", false), "voto aceptado");
    s.evento({{"tipo", "entrada"}, {"id", juan}, {"msg", {{"type", "voto"}, {"votacion", 4}, {"opcion", "inventada"}}}});
    CHECK(!enviados.back().value("ok", true), "opción inválida: rechazado");
    s.evento({{"tipo", "entrada"}, {"id", ana}, {"msg", {{"type", "voto"}, {"votacion", 4}, {"opcion", "afirmativo"}}}});
    CHECK(s.votacion().value("votos", json::array()).size() == 1, "el que no está habilitado no vota");
    // Un mensaje con campos de otro tipo no cierra el programa: se descarta.
    for (const json& raro : {json{{"type", "palabra"}, {"accion", true}}, json{{"type", "voto"}, {"votacion", 4}, {"opcion", 1}},
                             json{{"type", "voto"}, {"votacion", "4"}, {"opcion", "afirmativo"}}, json{{"type", 7}},
                             json{{"type", "voto"}, {"votacion", 4.5}, {"opcion", json::array()}}}) {
        bool cayo = false;
        try {
            s.evento({{"tipo", "entrada"}, {"id", juan}, {"msg", raro}});
        } catch (const std::exception&) {
            cayo = true;
        }
        CHECK(!cayo, ("un mensaje raro no lanza: " + raro.dump()).c_str());
    }
    CHECK(s.votacion().value("votos", json::array()).size() == 1, "y ninguno cuenta como voto");
    // La central: banca 7 votó afirmativo en su unidad, banca 9 negativo; el celular de la 7 pisa.
    const json comb = s.resultadoCombinado(json::array({{{"banca", "7"}, {"nombre", "Juan Gómez"}, {"voto", "afirmativo"}},
                                                        {{"banca", "9"}, {"nombre", "Otro"}, {"voto", "negativo"}}}));
    CHECK(comb["totales"].value("negativo", 0) == 2 && comb["totales"].value("afirmativo", 0) == 0,
          "un voto por integrante: vale el del celular");
    CHECK(comb.value("observaciones", json::array()).size() == 1, "queda la observación del doble voto");
    // Lo que dibuja la consola de presidencia (G-3): resuelto acá, no en la página.
    {
        const auto combinar = [&s](const json& n) { return s.resultadoCombinado(n); };
        const json central{{"estado", "abierta"},
                           {"tema", "Proyecto 12"},
                           {"menu", "si_no_abstencion"},
                           {"totales", {{"afirmativo", 1}, {"negativo", 1}}},
                           {"nominal", json::array({{{"banca", "7"}, {"voto", "afirmativo"}}, {{"banca", "9"}, {"voto", "negativo"}}})}};
        json u = asamblea::votacionUnificada(central, s.votacion(), combinar, &asamblea::SesionRemota::opcionesDeMenu);
        CHECK(u["estado"] == "abierta" && u["totales"].value("negativo", 0) == 2 && u["totales"].value("afirmativo", 0) == 0,
              "consola: un voto por integrante (no central + celulares sumados)");
        CHECK(u["totales"].contains("abstencion"), "consola: todas las opciones, aunque estén en cero");
        json sinNominal = central;
        sinNominal.erase("nominal");
        u = asamblea::votacionUnificada(sinNominal, s.votacion(), combinar, &asamblea::SesionRemota::opcionesDeMenu);
        CHECK(u["totales"].value("negativo", 0) == 2 && u["origen"] == "central + celulares (sumados)",
              "sin la nominal de la central se suman, y se dice");
        u = asamblea::votacionUnificada(json::object(), s.votacion(), combinar, &asamblea::SesionRemota::opcionesDeMenu);
        CHECK(u["origen"] == "celulares" && u["totales"].value("negativo", 0) == 1, "sin central: los celulares");
        u = asamblea::votacionUnificada({{"estado", "sin_preparar"}}, s.votacion(), combinar, &asamblea::SesionRemota::opcionesDeMenu);
        CHECK(u["origen"] == "celulares", "una central sin votación preparada no manda");
    }
    s.cerrarVotacion();

    // La palabra: si se le corta y vuelve («hola»), la sigue teniendo con lo que le queda.
    std::vector<QString> medios, siguientes;
    QObject::connect(&s, &asamblea::SesionRemota::mediosA, [&](const QStringList& ids, const QString& sig) {
        medios.push_back(ids.join(","));
        siguientes.push_back(sig);
    });
    s.darPalabra(juan, true, 120);
    CHECK(!medios.empty() && medios.back().toStdString() == juan, "con la palabra, sus medios van a la sala");
    enviados.clear();
    s.evento({{"tipo", "entrada"}, {"id", juan}, {"msg", {{"type", "hola"}}}});
    bool volvio = false;
    for (const json& m : enviados)
        if (m.value("type", std::string()) == "palabra" && m.value("activa", false) && m.value("segundos", 0) > 0 &&
            m.value("segundos", 0) <= 120)
            volvio = true;
    CHECK(volvio, "al volver le llega la palabra de nuevo, con el tiempo que le queda");
    enviados.clear();
    s.evento({{"tipo", "entrada"}, {"id", ana}, {"msg", {{"type", "hola"}}}});
    bool aOtro = false;
    for (const json& m : enviados) aOtro = aOtro || m.value("type", std::string()) == "palabra";
    CHECK(!aOtro, "a otro que vuelve no le llega la palabra");
    // Un debate entre remotos: los dos a la vez, cada uno por su canal.
    s.darPalabra(ana, true, 60);
    CHECK(medios.back().toStdString() == juan + "," + ana, "dos con la palabra: canal 1 y 2");
    CHECK(s.tienePalabra(juan) && s.tienePalabra(ana), "los dos la tienen");
    s.darPalabra(juan, false, 0);
    CHECK(medios.back().toStdString() == ana, "sale uno: queda el otro");
    s.darPalabra(ana, false, 0);
    CHECK(medios.back().isEmpty(), "sin la palabra, nadie manda medios");
    // El siguiente de la fila (remoto, habilitado): su cámara se precarga en la sala.
    s.evento({{"tipo", "conexion"}, {"id", ana}, {"conectado", true}, {"lugar", "afuera"}});
    s.habilitar(ana, true, "presidencia");
    s.fila({ana}, "");
    CHECK(!siguientes.empty() && siguientes.back().toStdString() == ana, "la siguiente de la fila precarga su cámara");
    CHECK(s.siguiente() == ana, "y se la puede preguntar (para reenviarla si la sala vuelve)");
    s.darPalabra(ana, true, 60);
    CHECK(medios.back().toStdString() == ana && siguientes.back().isEmpty(), "con la palabra deja de ser la siguiente");
    s.darPalabra(ana, false, 0);
    s.fila({}, "");
    CHECK(siguientes.back().isEmpty() && s.siguiente().empty(), "fila vacía: nadie se precarga");
    s.evento({{"tipo", "entrada"}, {"id", juan}, {"msg", {{"type", "voto"}, {"votacion", 4}, {"opcion", "afirmativo"}}}});
    CHECK(!enviados.back().value("ok", true), "cerrada: no se vota más");

    // Bloqueo e intentos van al registro y al acta.
    s.evento({{"tipo", "intento"}, {"id", juan}, {"ip", "1.2.3.4"}, {"motivo", "pin"}});
    s.evento({{"tipo", "bloqueo"}, {"id", juan}, {"minutos", 15}});
    const std::string acta = s.anexoActa();
    CHECK(acta.find("Ana Pérez (banca 3): habilitado por presidencia") != std::string::npos, "el acta dice quién habilitó");
    CHECK(acta.find("bloqueado por PIN errado") != std::string::npos, "el acta registra el bloqueo");

    // Usuario y contraseña.
    CHECK(s.generarClave(juan).contains("error"), "sin link no hay contraseña");
    const json k = s.generarClave(ana, "Ana.Perez");
    CHECK(k.value("usuario", std::string()) == "ana.perez" && k.value("clave", std::string()).size() == 12,
          "usuario en minúsculas y contraseña de 12");
    const json g2 = s.paraGateway();
    CHECK(g2[0].value("usuario", std::string()) == "ana.perez" &&
              g2[0].value("hash_clave", std::string()) ==
                  sha256(g2[0].value("sal", std::string()) + ":clave:" + k.value("clave", std::string())),
          "hash de la contraseña como el gateway");
    s.generar(juan);
    CHECK(s.generarClave(juan, "ana.perez").contains("error"), "el usuario no se repite");
    CHECK(s.setDatos(ana, {{"email", "ana@ejemplo.org"}, {"telefono", "11 5555-0000"}}).empty(), "datos de contacto");
    const json c2 = s.generar(ana); // link nuevo: conserva usuario y datos, la contraseña no
    const json g3 = s.paraGateway();
    bool ok3 = false;
    for (const auto& x : g3)
        if (x.value("id", std::string()) == ana)
            ok3 = x.value("usuario", std::string()) == "ana.perez" && x.value("hash_clave", std::string()).empty();
    CHECK(ok3, "con link nuevo conserva el usuario y pide contraseña nueva");

    // Revocar: deja de ir al gateway.
    CHECK(s.revocar(ana) && s.revocar(juan) && s.paraGateway().empty(), "revocado ya no va al gateway");

    // PIN en el QR: el link con PIN aparte; el de siempre, sin.
    s.setPinEnQr(true);
    const json q = s.generar(ana);
    CHECK(q.value("link_con_pin", std::string()) == q.value("link", std::string()) + "&p=" + q.value("pin", std::string()),
          "link_con_pin = link + &p=PIN");
    CHECK(q.value("link", std::string()).find("&p=") == std::string::npos, "el link común no lleva el PIN");
    s.setPinEnQr(false);
    CHECK(!s.generar(ana).contains("link_con_pin"), "sin la opción, no hay link con PIN");

    // Acceso fijo: el primero que se da queda; pedirlo de nuevo devuelve el mismo.
    s.setAccesoFijo(true);
    const json f1 = s.generar(ana, true);
    const json f2 = s.generar(ana);
    CHECK(f2.value("repetido", false) && f2.value("link", std::string()) == f1.value("link", std::string())
              && f2.value("pin", std::string()) == f1.value("pin", std::string()), "fijo: mismo link y mismo PIN");
    {
        asamblea::SesionRemota otra(cuerpo, d);
        const json f3 = otra.generar(ana);
        CHECK(otra.accesoFijo() && f3.value("pin", std::string()) == f1.value("pin", std::string()), "fijo: sobrevive al reinicio");
    }
    const json f4 = s.generar(ana, true);
    CHECK(!f4.value("repetido", false) && f4.value("link", std::string()) != f1.value("link", std::string()), "renovar de prepo cambia el link");
    CHECK(s.accesoGuardado(ana), "guardado en Credenciales");
    std::string crudo;
    for (const auto& e : std::filesystem::directory_iterator(d / "Credenciales")) {
        std::ifstream in(e.path(), std::ios::binary);
        crudo += std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    }
    ba::persist::cola().vaciar(); // lo guardado, al disco
    std::ifstream cfg(d / "Config" / "sesion-remota.json");
    crudo += std::string((std::istreambuf_iterator<char>(cfg)), std::istreambuf_iterator<char>());
    const std::string tok4 = f4.value("link", std::string()).substr(f4.value("link", std::string()).find("&t=") + 3);
    CHECK(crudo.find(tok4) == std::string::npos, "el token no queda en claro en ningún archivo");
    s.setAccesoFijo(false);
    CHECK(!s.accesoGuardado(ana), "apagarlo borra los guardados");
    CHECK(!s.generar(ana).value("repetido", false), "sin fijo, cada vez uno nuevo");
    s.setAccesoFijo(true);
    s.generar(ana, true);
    CHECK(s.revocar(ana) && !s.accesoGuardado(ana), "revocar borra el guardado");

    // Juan votó por el celular y después lo borran del Cuerpo: la votación (que QML lee
    // en cada cambio) y sus eventos no pueden tirar (json().value() sobre el que no
    // está rompía el motor de QML y la app se caía en la emisión siguiente).
    CHECK(cuerpo.borrar(juan), "se borra a Juan del Cuerpo");
    bool tiro = false;
    try {
        const json v = s.votacion();
        CHECK(v.value("votos", json::array()).size() == 1 && v["votos"][0].value("nombre", std::string()) == juan,
              "su voto sigue, con el id por nombre");
        s.resultadoCombinado(json::array());
        s.votacionUi();
        s.evento({{"tipo", "conexion"}, {"id", juan}, {"conectado", true}, {"lugar", "afuera"}});
        s.evento({{"tipo", "entrada"}, {"id", juan}, {"msg", {{"type", "pedir"}}}});
    } catch (const std::exception& e) {
        tiro = true;
        std::printf("  tiró: %s\n", e.what());
    }
    CHECK(!tiro, "un integrante borrado no hace tirar a la votación ni a sus eventos");

    // En sesión reservada, nada de lo que se vota ni se trata pasa por el bus: lo leen la bitácora del
    // evento, los plugins, la botonera y el asistente.
    {
        QTemporaryDir otro;
        const std::filesystem::path r = otro.path().toStdString();
        control::BusEventos bus;
        std::string oido;
        bus.suscribir("#", [&](const std::string& t, const json& v) { oido += t + v.dump() + "\n"; });
        bool reservada = false;
        asamblea::SesionRemota remota(cuerpo, r);
        asamblea::ConferenciaDcn dcn({}, bus, r);
        asamblea::Quorum quorum(r, [] { return 2; }, [] { return 2; });
        quorum.setReservada([&] { return reservada; });
        remota.setReservada([&] { return reservada; });
        for (const std::string& id : {ana, juan}) {
            remota.evento({{"tipo", "conexion"}, {"id", id}, {"conectado", true}, {"lugar", "sala"}});
            remota.habilitar(id, true, "presidencia");
        }
        const auto votar = [&](int numero, const std::string& op) {
            remota.evento({{"tipo", "entrada"}, {"id", ana}, {"msg", {{"type", "voto"}, {"votacion", numero}, {"opcion", op}}}});
        };
        asamblea::Votaciones votaciones(remota, dcn, quorum, bus);
        asamblea::OrdenDelDia orden(r, bus);
        int n = 0;
        orden.cargar("1. A la vista\n2. Otro", &n);
        orden.siguiente();
        votaciones.cargarOficial({{"asunto", "A la vista"}, {"afirmativos", 2}});
        CHECK(oido.find("sesion/votacion") != std::string::npos && oido.find("A la vista") != std::string::npos, "bus: lo público se publica");
        reservada = true;
        orden.reservar(true);
        orden.editar(0, {{"titulo", "SECRETO sobre tablas"}});
        orden.punto(3, "en_tratamiento", "SECRETO resultado");
        remota.abrirVotacion(1, "SECRETO asunto", asamblea::SesionRemota::opcionesDeMenu("si_no_abstencion"), 60, "app");
        votar(1, "negativo");
        CHECK(remota.votacion()["totales"]["negativo"] == 1, "reserva: el voto del celular cuenta");
        remota.cerrarVotacion();
        remota.darPalabra(juan, true, 60);
        const json oficial = votaciones.cargarOficial({{"asunto", "SECRETO asunto"}, {"afirmativos", 1}, {"negativos", 1},
                                                       {"nominal", json::array({{{"nombre", "SECRETO Ana"}, {"voto", "afirmativo"}}})}});
        CHECK(oficial.value("reservada", false) && quorum.publicos().size() == 1, "bus: lo que se carga en reserva queda reservado, venga de donde venga");
        reservada = false;
        orden.reservar(false);
        remota.darPalabra(juan, false, 0);
        emit remota.cambio();
        CHECK(oido.find("SECRETO") == std::string::npos && bus.temas("").dump().find("SECRETO") == std::string::npos,
              "bus: ni el asunto, ni los votos, ni el tema agregado, tampoco al volver a pública");
        orden.siguiente();
        CHECK(bus.ultimo("sesion/punto")["valor"]["titulo"] == "Otro", "bus: el punto que sigue, a la vista, se publica");

        // Tampoco sale por lo que se entrega: el acta, el registro, las fotos de la configuración y la copia para llevar.
        const auto textoDe = [&](const char* que) {
            std::string t;
            for (const auto& e : remota.registro())
                if (e.value("que", std::string()) == que) t += e.dump() + "\n";
            return t;
        };
        CHECK(textoDe("voto").empty() && textoDe("palabra").empty() && textoDe("fin_palabra").empty(), "registro: ni quién votó ni quién habló en reserva");
        CHECK(textoDe("votacion_abierta").find("\"votacion\":1") != std::string::npos, "registro: que hubo una votación, sí");
        remota.abrirVotacion(2, "A la vista", asamblea::SesionRemota::opcionesDeMenu("si_no_abstencion"), 60, "app");
        votar(2, "afirmativo");
        remota.cerrarVotacion();
        remota.darPalabra(juan, true, 60);
        remota.darPalabra(juan, false, 0);
        CHECK(!textoDe("voto").empty() && !textoDe("palabra").empty() && !textoDe("fin_palabra").empty(), "registro: en público sigue como siempre");

        const std::filesystem::path cfg = r / "Config", objetos = r / "Eventos" / ".objetos", ev = r / "Eventos" / "ev";
        ba::persist::escribir(cfg / "sesion-cuerpo.json",
                              R"({"votacion": {"asunto": "SECRETO"}, "registro": [{"que": "abre"}, {"que": "reservada"}, {"que": "nota", "detalle": "SECRETO nota"}]})");
        ba::evento::FotosConfig fotos(cfg, objetos);
        const json f = fotos.foto(1000);
        CHECK(f["archivos"].contains("orden-del-dia.json") && f["archivos"].contains("votaciones-oficiales.json"), "la foto trae los archivos de la sesión");
        ba::evento::FotosConfig::guardar(ev / "config" / "ultima.json", f);
        ba::evento::CierreEvento::copiarAsamblea(cfg, ev);
        ba::evento::CierreEvento::recortarRegistros(r / "Logs", 1, 0, ev / "registro");
        std::filesystem::path copia;
        CHECK(ba::evento::Historico::exportar(ev, objetos, r / "llevar", false, &copia).empty(), "la copia para llevar sale");
        std::string todo = remota.anexoActa() + remota.registro().dump();
        int archivos = 0;
        for (const auto& raiz : {copia, ev, objetos})
            for (const auto& e : std::filesystem::recursive_directory_iterator(raiz)) {
                if (!e.is_regular_file()) continue;
                std::string t;
                ba::persist::leerArchivo(e.path(), t);
                todo += t;
                ++archivos;
            }
        CHECK(archivos > 8 && todo.find("A la vista") != std::string::npos, "se miró lo que se entrega");
        CHECK(todo.find("SECRETO") == std::string::npos, "nada de lo reservado en el acta, el registro, las fotos ni la copia");
    }

    std::printf(g_fallas ? "\n%d fallas\n" : "\ntodo ok\n", g_fallas);
    return g_fallas ? 1 : 0;
}
