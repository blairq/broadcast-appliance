// ============================================================================
// src/app/ui/ChatOverlayRenderer.hpp — Dibuja la fuente "Chat en vivo"
//
// Junta los mensajes que la app ya tiene (chat del vivo de YouTube, que lee
// YouTubeViewModel, y chat de la sala, que llega en el snapshot de B), los
// dibuja con QPainter sobre fondo transparente (burbujas con nombre en color)
// y entrega el cuadro a cada instancia de la fuente (ChatOverlaySource), con
// su propio tamaño y estilo. Solo redibuja cuando algo cambio.
//
// DOS HILOS. Juntar los mensajes es leer modelos de la interfaz: eso queda en
// la interfaz (cuando algún chat avisa que cambió: `mensajesCambio`, que también
// escucha el vigía de las alarmas), y deja una COPIA. Filtrar, desvanecer los viejos
// (fade_sec), dibujar y entregar corre en su hilo («chat-aire», ver
// emision/PintorAire.hpp): con la interfaz trabada, el chat al aire sigue
// desvaneciendo lo que tiene.
// ============================================================================
#pragma once

#include <QHash>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QStringList>

#include <memory>
#include <mutex>
#include <vector>

namespace ba::app::fuentes {
class PintorAire;
}

namespace ba::app {

class YouTubeViewModel;
class ConferenceViewModel;
class TwitchViewModel;
class FacebookViewModel;

class ChatOverlayRenderer : public QObject {
    Q_OBJECT
   public:
    struct Message {
        QString key;    ///< unico (para saber si cambio algo)
        QString source; ///< youtube | twitch | facebook | room
        QString color;  ///< color propio del autor (Twitch), "" = el de la plataforma
        QString author;
        QString text;
        qint64 atMs = 0;
        QString role; ///< owner | moderator | member | "" (YouTube)
        QString id;     ///< el de la plataforma (para borrarlo)
        QString cuenta; ///< de quién es: el identificador, no el nombre (dos personas pueden llamarse igual)
        /// Sala: el id de esta entrada (cada vez que entra es otro). `cuenta` es la marca de su teléfono,
        /// que dura entre entradas; si el navegador no la guardó, las dos son la entrada.
        QString entrada;
        /// "" = un mensaje. Si no, un aviso del canal: suscripcion | miembro | regalo | raid | superchat | bits
        QString tipo;
        int cantidad = 0; ///< meses, cuántas regaló, cuántos llegan
        QString monto;    ///< «$ 5,00», ya escrito
    };

    ChatOverlayRenderer(YouTubeViewModel& yt, ConferenceViewModel& conf, TwitchViewModel& tw,
                        FacebookViewModel& fb, QObject* parent = nullptr);
    ~ChatOverlayRenderer() override;

    /// Dibuja un cuadro (lo usan tambien los tests y el MCP para mostrarlo).
    static QImage render(const std::vector<Message>& msgs, int width, int height, int fontSize, int bgOpacity,
                         bool showNames, bool tagSource);
    std::vector<Message> collect() const;
    /// Destacar un mensaje (por su `key`, de collect()) para que salga en los
    /// overlays en modo «solo destacados». false si no está entre los recientes.
    /// Se saca solo a los `chat.destacadoS` segundos (0 = queda hasta que lo saquen).
    bool destacar(const QString& key);
    void quitarDestacado(const QString& key); ///< "" = todos
    QStringList destacados() const { return QStringList(destacados_.begin(), destacados_.end()); }
    /// Deja de verse acá y en la imagen, ya: no espera a que la plataforma lo borre. Con `cuenta`, todo lo
    /// de quien lo escribió, también lo que mande después. Devuelve el mensaje, o uno sin `key` si no está.
    Message ocultar(const QString& key, bool cuenta);

   signals:
    /// Llegó (o se fue) un mensaje de algún chat: collect() cambió.
    void mensajesCambio();

   private:
    /// Algún chat avisó: se junta una vez, con todo lo que llegó en esta vuelta del bucle.
    void alCambiar();
    /// En la interfaz: junta los mensajes y deja la copia para el hilo que pinta.
    void recoger();
    /// En el hilo que pinta: filtra, desvanece, dibuja y entrega lo que cambió.
    void pintar();
    YouTubeViewModel& yt_;
    ConferenceViewModel& conf_;
    TwitchViewModel& tw_;
    FacebookViewModel& fb_;
    bool recogerPendiente_ = false;
    std::vector<Message> juntar() const; ///< todos, también los ocultos
    QSet<QString> destacados_; // keys de los mensajes destacados (interfaz)
    QSet<QString> ocultos_;    // keys, y «plataforma:cuenta» de los suspendidos
    /// La copia que pinta el otro hilo (bajo fotoM_).
    std::mutex fotoM_;
    std::vector<Message> foto_;
    QSet<QString> fotoDestacados_;
    QHash<quint64, QString> lastSig_; // instancia -> firma de lo ultimo entregado (solo el hilo que pinta)
    std::unique_ptr<fuentes::PintorAire> pintor_; ///< último: se apaga primero
};

} // namespace ba::app
