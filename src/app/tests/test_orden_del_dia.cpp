// test_orden_del_dia.cpp — puntos desde texto y CSV, estados, uso de la palabra y anexo del acta.
#include <QCoreApplication>
#include <QEventLoop>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdio>

#include "control/BusEventos.hpp"
#include "asamblea/OrdenDelDia.hpp"

using namespace ba::app;
using json = nlohmann::json;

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
void esperar(int ms) {
    QEventLoop l;
    QTimer::singleShot(ms, &l, &QEventLoop::quit);
    l.exec();
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    control::BusEventos bus;
    asamblea::OrdenDelDia od(dir.path().toStdString(), bus);
    int n = 0;
    CHECK(od.cargar("1. Expte. 123/24 – Ley de bosques\n2) Homenaje a los veteranos\n\n3 - Expediente Nº 77/25: Presupuesto", &n).empty() && n == 3,
          "tres puntos de texto");
    const json p = od.puntos();
    CHECK(p[0]["expediente"] == "123/24" && p[0]["titulo"] == "Ley de bosques", "expediente y título");
    CHECK(p[1]["expediente"] == "" && p[1]["titulo"] == "Homenaje a los veteranos", "sin expediente");
    CHECK(p[2]["n"] == 3 && p[2]["expediente"] == "77/25" && p[2]["titulo"] == "Presupuesto", "«Expediente Nº»");
    CHECK(od.cargar("n;expediente;titulo\n5;10/26;Otro\n6;;Varios", &n).empty() && n == 2 && od.puntos()[0]["n"] == 5,
          "CSV con encabezado");
    od.cargar("1. Uno\n2. Dos", &n);

    CHECK(od.siguiente().empty() && od.actual()["n"] == 1, "siguiente: el 1 en tratamiento");
    CHECK(bus.ultimo("sesion/punto")["valor"]["titulo"] == "Uno", "publicado en el bus");
    bus.publicar("oradores/al_aire", {{"nombre", "Ana Pérez"}, {"banca", "3"}});
    esperar(1300);
    CHECK(od.punto(2, "en_tratamiento", "").empty(), "el 2 en tratamiento");
    CHECK(od.puntos()[0]["estado"] == "tratado", "el anterior, sin votación, queda tratado (no votado)");
    od.resultados({{1, "Aprobado, 8 a 3"}});
    CHECK(od.puntos()[0]["estado"] == "votado" && od.puntos()[0]["resultado"] == "Aprobado, 8 a 3", "con su resultado, votado");
    od.resultados({});
    CHECK(od.puntos()[0]["estado"] == "tratado" && od.puntos()[0]["resultado"] == "", "se anuló: vuelve a tratado");
    CHECK(od.editar(2, {{"autor", "Bloque A"}, {"mayoria", "tres_cuartos_miembros"}}).empty() &&
              od.puntos()[1]["autor"] == "Bloque A", "los datos de un punto");
    CHECK(!od.editar(2, {{"mayoria", "rara"}}).empty(), "una mayoría que no existe, no");
    esperar(1200);
    bus.publicar("oradores/al_aire", json::object());
    const json tp = od.tiemposPalabra(json::array({{{"nombre", "Remoto"}, {"segundos", 40}}}));
    bool ana = false, remoto = false;
    for (const auto& o : tp) {
        if (o["nombre"] == "Ana Pérez" && o["segundos"] >= 2 && o["por_punto"].contains("1") && o["por_punto"].contains("2")) ana = true;
        if (o["nombre"] == "Remoto" && o["segundos"] == 40) remoto = true;
    }
    CHECK(ana, "el tiempo de Ana repartido entre los puntos 1 y 2");
    CHECK(remoto, "los remotos suman su tiempo");
    od.punto(2, "comision", "pasa a Asuntos Generales");
    const std::string a = od.anexoActa(json::array());
    CHECK(a.find("## Orden del día") != std::string::npos && a.find("a comisión") != std::string::npos &&
              a.find("Asuntos Generales") != std::string::npos && a.find("## Uso de la palabra") != std::string::npos,
          "anexo del acta");
    CHECK(!od.punto(9, "votado", "").empty(), "punto inexistente");
    CHECK(!od.punto(1, "raro", "").empty(), "estado inválido");
    // Los capítulos para YouTube: desde que arrancó la grabación; sin grabación, nada.
    CHECK(od.capitulosTexto(0).empty(), "sin grabación no hay capítulos");
    {
        const std::string t = od.capitulosTexto(od.puntos()[0].value("inicio_ms", 0LL));
        CHECK(t.rfind("0:00 Punto 1: Uno\n", 0) == 0 && t.find("Punto 2: Dos\n") != std::string::npos,
              "capítulos como texto, uno por línea");
    }
    {
        asamblea::OrdenDelDia otra(dir.path().toStdString(), bus);
        CHECK(otra.puntos().size() == 2, "queda guardado");
    }
    od.volverAlComienzo();
    CHECK(od.puntos().size() == 2 && od.puntos()[1]["estado"] == "pendiente" && od.puntos()[0]["inicio_ms"] == 0 &&
              od.puntos()[1]["resultado"] == "" && od.actual().empty() && od.anexoActa(json::array()).find("Uso de la palabra") == std::string::npos,
          "después de un ensayo, los mismos puntos sin tratar");
    od.punto(1, "votado", "Aprobado");
    od.punto(2, "en_tratamiento", "");
    od.dejarSinTratar();
    CHECK(od.puntos().size() == 1 && od.puntos()[0]["titulo"] == "Dos" && od.puntos()[0]["n"] == 1 && od.puntos()[0]["estado"] == "pendiente",
          "para la próxima, solo lo que quedó sin tratar, desde el 1");
    // Un punto que se deja y se retoma: cada rato con su hora.
    od.cargar("1. A\n2. B", &n);
    od.punto(1, "en_tratamiento", "");
    od.punto(2, "en_tratamiento", "");
    od.punto(1, "en_tratamiento", "");
    CHECK(od.puntos()[0]["veces"].size() == 2 && od.puntos()[0]["veces"][0].value("hasta", 0LL) > 0 && od.puntos()[0]["veces"][1]["hasta"] == 0 &&
              od.puntos()[0]["fin_ms"] == 0 && !od.publicos(false)[0].contains("veces"),
          "retomado: dos ratos, el segundo abierto");
    // Sesión reservada: de lo que se trató no sale nada, ni durante ni después.
    od.cargar("1. Público\n2. Reservado\n3. Empieza en reserva\n4. Otro", &n);
    od.punto(2, "en_tratamiento", "");
    od.reservar(true);
    json q = od.publicos(false);
    CHECK(q[1]["estado"] == "sin_decir" && q[1]["inicio_ms"] == 0 && od.puntos()[1]["estado"] == "en_tratamiento",
          "en reserva, del punto que se vio empezar no se dice nada: ni pendiente ni tratado");
    od.punto(2, "en_tratamiento", "Se acordó el pago");
    od.punto(3, "en_tratamiento", "");
    od.punto(4, "retirado", "Por acuerdo");
    CHECK(od.actual()["n"] == 3 && od.actualPublico().empty(), "si se levanta en reserva, lo que quedó puesto no va a la página ni a los rótulos");
    bus.publicar("oradores/al_aire", {{"nombre", "En reserva"}, {"banca", "3"}});
    esperar(1100);
    bus.publicar("oradores/al_aire", json::object());
    CHECK(od.tiemposPalabra(json::array()).dump().find("En reserva") == std::string::npos, "ni quién habló");
    q = od.publicos(false);
    CHECK(q[1]["resultado"] == "" && q[2]["estado"] == "pendiente" && q[3]["estado"] == "pendiente" && q[3]["resultado"] == "",
          "ni el resultado escrito a mano ni lo decidido sobre otro punto");
    CHECK(q.dump().find("reservado\":") == std::string::npos && !q[2].contains("publico_ms"), "tampoco que hubo algo reservado");
    CHECK(od.editar(0, {{"titulo", "Sobre tablas"}}).empty() && od.publicos(false).dump().find("Sobre tablas") == std::string::npos &&
              od.anexoActa(json::array()).find("Sobre tablas") == std::string::npos && od.sinReservados().dump().find("Sobre tablas") == std::string::npos,
          "un tema agregado en reserva no se dice en ningún lado");
    od.reservar(false);
    CHECK(od.publicos(false)[2]["estado"] == "pendiente" && od.actualPublico().empty() && od.publicos(false).size() == 4,
          "al volver a pública, el que empezó en reserva sigue reservado");
    od.punto(3, "en_tratamiento", "");
    q = od.publicos(false);
    CHECK(q[2]["estado"] == "en_tratamiento" && q[2].value("inicio_ms", 0LL) >= od.puntos()[2].value("inicio_ms", 0LL) && q[2].value("inicio_ms", 0LL) > 0,
          "al volver a ser pública, el que se sigue tratando se ve, desde ese momento");
    od.punto(1, "en_tratamiento", "");
    q = od.publicos(true);
    CHECK(q[1]["estado"] == "sin_decir" && q[1]["resultado"] == "" && q[1]["inicio_ms"] == 0 && q[2]["estado"] == "tratado",
          "levantada: del reservado no se dice nada, ni que quedó sin tratar");
    CHECK(od.capitulosTexto(1).find("Reservado") == std::string::npos && od.capitulosTexto(1).find("Público") != std::string::npos,
          "ni en los capítulos del video");
    CHECK(od.anexoActa(json::array()).find("Se acordó el pago") == std::string::npos &&
              od.anexoActa(json::array()).find("en sesión reservada") != std::string::npos && od.puntos()[1]["resultado"] == "Se acordó el pago",
          "el acta dice solo que se trató en reserva; la Secretaría lo sigue viendo en su lista");
    od.resultados({{2, "Aprobado"}});
    CHECK(od.publicos(true)[1]["estado"] == "votado" && od.publicos(true)[1]["resultado"] == "Aprobado" && od.publicos(true)[1]["inicio_ms"] == 0,
          "lo votado en público sí, sin el momento del video");
    CHECK(od.editar(4, {{"reservado", false}}).empty() && od.publicos(true)[3]["resultado"] == "", "con editar no alcanza para decirlo");
    CHECK(od.revelar(4).empty() && od.publicos(true)[3]["resultado"] == "Por acuerdo", "la Secretaría puede decidir que se diga");
    CHECK(od.revelar(5).empty() && od.publicos(true).dump().find("Sobre tablas") != std::string::npos, "también el tema agregado");
    // Tratado entero en reserva, y se vuelve antes de pasar al siguiente.
    od.cargar("1. Primero\n2. Legajo\n3. Tercero", &n);
    od.reservar(true);
    od.punto(2, "en_tratamiento", "");
    od.reservar(false);
    od.siguiente();
    CHECK(od.publicos(true)[1]["estado"] == "sin_decir" && od.anexoActa(json::array()).find("Legajo | en sesión reservada |") != std::string::npos,
          "no queda como tratado, ni con su hora");
    // El que se empezó a la vista y siguió en reserva: queda el rato público, para su video, y nada más.
    od.cargar("1. Primero\n2. Legajo\n3. Tercero", &n);
    od.punto(1, "en_tratamiento", "");
    esperar(20);
    od.reservar(true);
    esperar(20);
    od.punto(2, "en_tratamiento", "");
    od.reservar(false);
    od.siguiente();
    {
        const json s = od.sinReservados(), crudo = od.puntos();
        CHECK(s[0]["veces"].size() == 1 && s[0]["inicio_ms"] == crudo[0]["veces"][0]["desde"] && s[0]["fin_ms"] == crudo[0]["veces"][0]["hasta"] &&
                  crudo[0]["veces"].size() == 2 && s[0]["fin_ms"] <= crudo[0]["veces"][1]["desde"],
              "quedan sus ratos públicos, hasta que se pasó a reserva");
        CHECK(!s[1].contains("veces") && !s[1].contains("inicio_ms"), "del tratado entero en reserva, ninguna hora");
    }
    // Al levantar, nada sigue en tratamiento; al reabrir, vuelve; y si no se votó, pasa a la próxima.
    od.cargar("1. Uno\n2. Dos", &n);
    od.punto(1, "en_tratamiento", "");
    od.levantar(true);
    CHECK(od.actual().empty() && od.puntos()[0]["estado"] == "tratado" && !od.publicos(true)[0].contains("al_levantar"), "levantada: cerrado");
    od.levantar(false);
    CHECK(od.actual()["n"] == 1 && od.puntos()[0]["veces"].size() == 2, "reabierta: se sigue tratando");
    od.levantar(true);
    od.dejarSinTratar();
    CHECK(od.puntos().size() == 2 && od.puntos()[0]["estado"] == "pendiente", "cortado sin votar: queda para la próxima");
    od.cargar("1. Primero\n2. Legajo\n3. Tercero", &n);
    od.reservar(true);
    od.punto(2, "en_tratamiento", "");
    od.volverAlComienzo();
    CHECK(!od.puntos()[1].contains("reservado"), "la que sigue empieza limpia");
    using asamblea::adondeFueron;
    const auto temas = [](std::initializer_list<std::tuple<int, const char*, const char*>> l) {
        json j = json::array();
        for (const auto& [n, t, e] : l) j.push_back({{"n", n}, {"titulo", t}, {"expediente", e}});
        return j;
    };
    CHECK((adondeFueron(temas({{1, "a", ""}, {2, "b", ""}, {3, "c", ""}}), temas({{1, "c", ""}, {2, "d", ""}})) == std::map<int, int>{{3, 1}}),
          "lo del tema que sigue va con él; lo de los otros no queda en uno ajeno");
    CHECK((adondeFueron(temas({{1, "a", ""}, {2, "b", "10/24"}}), temas({{1, "a", ""}, {2, "b corregido", "10/24"}})) == std::map<int, int>{{1, 1}, {2, 2}}),
          "corregir un título no suelta lo suyo: es el mismo expediente");
    CHECK((adondeFueron(temas({{1, "a", ""}, {2, "b", ""}}), temas({{1, "c", ""}, {2, "d", ""}})).empty()), "otra sesión, otros temas");
    CHECK((adondeFueron(temas({{10, "Diez", ""}, {20, "Veinte", ""}}), temas({{1, "Diez", ""}, {2, "Veinte", ""}})) == std::map<int, int>{{10, 1}, {20, 2}}),
          "habla en números de punto, no en posiciones");
    CHECK((adondeFueron(temas({{1, "Actas", ""}, {2, "Subsidio al club", ""}}), temas({{1, "Actas", ""}, {2, "Expropiación del lote 4", ""}})) ==
           std::map<int, int>{{1, 1}}),
          "otro tema en el mismo lugar no hereda los documentos del que estaba");
    CHECK((adondeFueron(temas({{1, "Dictamen", "10/24"}}), temas({{1, "Dictamen", "11/24"}})).empty()), "el mismo título con otro expediente es otro tema");

    // --- Lo que encontró el análisis adversarial ---------------------------------------------------
    {
        // Cargar la lista en reserva no publica el tema nuevo: ni la página, ni el bus, ni el acta, ni los capítulos.
        QTemporaryDir d2;
        control::BusEventos bus2;
        std::string alBus;
        bus2.suscribir("sesion/punto", [&](const std::string&, const json& v) { alBus += v.dump(); });
        asamblea::OrdenDelDia o(d2.path().toStdString(), bus2);
        o.cargar("1. Actas\n2. Obras", &n);
        o.reservar(true);
        CHECK(o.cargar("1. Actas\n2. Obras\n3. Sumario a Juan Pérez", &n).empty() && o.puntos().size() == 3, "en reserva, la lista nueva entra");
        o.punto(3, "en_tratamiento", "");
        CHECK(o.publicos(false).dump().find("Pérez") == std::string::npos && alBus.find("Pérez") == std::string::npos,
              "el tema agregado al recargar en reserva no sale en la página ni en el bus");
        // Editar en reserva un punto que ya se veía: lo nuevo no sale hasta que la Secretaría lo diga.
        o.editar(2, {{"titulo", "Legajo de Juan Pérez"}, {"resumen", "acoso"}});
        const std::string pub = o.publicos(false).dump();
        CHECK(pub.find("acoso") == std::string::npos && pub.find("Pérez") == std::string::npos && pub.find("Obras") != std::string::npos,
              "editado en reserva: la página sigue con el texto de antes");
        CHECK(o.puntos()[1]["titulo"] == "Legajo de Juan Pérez", "la mesa ve lo que se escribió");
        // Recargar la lista sin el tema oculto no lo pierde.
        CHECK(o.cargar("1. Actas\n2. Obras", &n).empty() && o.puntos().size() == 3 && o.puntos()[2]["titulo"] == "Sumario a Juan Pérez" &&
                  o.puntos()[2]["n"] == 3,
              "los temas agregados en reserva que no vienen en la lista siguen");
        o.reservar(false);
        CHECK(o.anexoActa({}).find("Pérez") == std::string::npos && o.anexoActa({}).find("acoso") == std::string::npos &&
                  o.capitulosTexto(1).find("Pérez") == std::string::npos,
              "ni en el acta ni en los capítulos");
        CHECK(o.revelar(2).empty() && o.publicos(false).dump().find("acoso") != std::string::npos, "la Secretaría lo dice: ahora sí");

        // Un tema agregado en reserva que pasa a la sesión siguiente y se trata en público se ve.
        asamblea::OrdenDelDia c(QTemporaryDir().path().toStdString(), bus2);
        c.cargar("1. Actas", &n);
        c.reservar(true);
        c.editar(0, {{"titulo", "Convenio"}});
        c.punto(2, "en_tratamiento", "");
        c.reservar(false);
        c.levantar(true);
        c.volverAlComienzo();
        CHECK(c.publicos(false).dump().find("Convenio") == std::string::npos, "en la sesión siguiente sigue oculto: no se dice solo");
        c.punto(2, "en_tratamiento", "");
        c.resultados({{2, "Aprobado"}});
        CHECK(c.publicos(false).dump().find("Convenio") != std::string::npos && c.anexoActa({}).find("Tema agregado en sesión reservada") == std::string::npos,
              "tratado en público: la página y el acta lo nombran");
    }
    {
        // Un punto agregado y votado en reserva: la mesa ve cómo quedó; afuera nada, hasta decirlo, y entonces lo verdadero.
        QTemporaryDir d4;
        control::BusEventos bus4;
        asamblea::OrdenDelDia o(d4.path().toStdString(), bus4);
        o.cargar("1. Actas", &n);
        o.reservar(true);
        o.editar(0, {{"titulo", "Sumario"}});
        o.punto(2, "en_tratamiento", "");
        o.resultados({}, {{2, "Aprobado: 7 a favor, 2 en contra"}});
        o.reservar(false);
        o.punto(1, "en_tratamiento", ""); // se pasa a otro: el 2 queda atrás
        const json p2 = o.puntos()[1];
        CHECK(p2["estado"] == "votado" && p2["resultado"] == "Aprobado: 7 a favor, 2 en contra" && p2["resultado_reservado"] == true,
              "la mesa ve que se votó en reserva y cómo quedó, no «sin votación»");
        o.resultados({}, {{2, "Aprobado: 7 a favor, 2 en contra"}});
        const std::string pub = o.publicos(true).dump();
        CHECK(pub.find("7 a favor") == std::string::npos && pub.find("tratado") == std::string::npos && o.anexoActa({}).find("7 a favor") == std::string::npos,
              "la página y el acta no dicen nada: ni el resultado ni «sin votación»");
        CHECK(o.revelar(2).empty(), "la Secretaría lo dice");
        o.resultados({}, {{2, "Aprobado: 7 a favor, 2 en contra"}}); // las votaciones se vuelven a leer
        CHECK(o.publicos(true).dump().find("Aprobado: 7 a favor, 2 en contra") != std::string::npos &&
                  o.anexoActa({}).find("Aprobado: 7 a favor, 2 en contra") != std::string::npos,
              "dicho, la página y el acta tienen el resultado verdadero, también al volver a leer las votaciones");
        o.resultados({}, {});
        CHECK(o.puntos()[1]["resultado"] == "" && o.puntos()[1]["estado"] == "tratado", "si se anula la votación, se le saca el resultado");
    }
    {
        QTemporaryDir d3;
        control::BusEventos bus3;
        asamblea::OrdenDelDia o(d3.path().toStdString(), bus3);
        o.cargar("1. Uno", &n);
        // Números repetidos (una lista con secciones): no se carga y dice dónde.
        const std::string e = o.cargar("HOMENAJES\n1. Al club\n2. A la escuela\nDESPACHOS\n1. Expte 10/24 - Presupuesto\n2. Expte 11/24 - Tasas", &n);
        CHECK(e.find("renglones 1, 2") != std::string::npos && o.puntos().size() == 1, "números repetidos: no reemplaza la lista y dice los renglones");
        CHECK(!asamblea::OrdenDelDia::entender("1. A\n1. B", nullptr).size(), "entender tampoco los acepta");
        // Un número que no entra no cierra el programa.
        CHECK(o.cargar("30712345678 - Licitación", &n).empty() && o.puntos()[0]["titulo"] == "30712345678 - Licitación", "un CUIT al principio es parte del título");
        CHECK(o.cargar("20301234567;Pérez;Pensión", &n).empty() && o.puntos().size() == 1, "un documento en la primera columna, también");
        // El «;» en el título no saltea el punto.
        CHECK(o.cargar("1. Actas\n2. Expte 1/24 - Declarar de interés la feria; adherir a la ley 27.000\n3. Obras", &n).empty() && n == 3 &&
                  o.puntos()[1]["titulo"] == "Declarar de interés la feria; adherir a la ley 27.000",
              "un título con «;» entra entero");
        // Un expediente con guiones no es el número de punto.
        o.cargar("123-DE-2024 Pavimento\n2024-1234 Luminarias\n12.500 viviendas", &n);
        CHECK(o.puntos()[0]["n"] == 1 && o.puntos()[0]["titulo"] == "123-DE-2024 Pavimento" && o.puntos()[1]["n"] == 2 && o.puntos()[2]["n"] == 3,
              "«123-DE-2024» y «2024-1234» son expedientes, «12.500» es parte del título");
        // De una planilla se saltea solo el encabezado de la primera línea.
        CHECK(o.cargar("N.º;Expediente;Título\n1;10/24;Presupuesto\n2;11/24;Tasas", &n).empty() && n == 2 && o.puntos()[1]["expediente"] == "11/24",
              "el encabezado de la planilla se saltea");
        o.cargar("1. Obras | Vialidad", &n);
        CHECK(o.anexoActa({}).find("Obras \\| Vialidad") != std::string::npos, "un «|» en el título no parte la tabla del acta");
        o.cargar("N.º;Expediente;Título\n1;10/24;Presupuesto\n2;11/24;Tasas", &n);
        const json vista = asamblea::OrdenDelDia::entender("1. Uno\n2. Dos", nullptr);
        CHECK(vista.size() == 2 && o.puntos()[1]["titulo"] == "Tasas", "lo que se entendería, sin cargarlo");
    }
    std::printf(g_fallas ? "\n%d fallas\n" : "\ntodo ok\n", g_fallas);
    return g_fallas ? 1 : 0;
}
