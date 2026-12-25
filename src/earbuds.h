// Talks to Bose earbuds over their BMAP control channel (Bluetooth RFCOMM).
#ifndef EARBUDS_H
#define EARBUDS_H

#include <QByteArray>
#include <QList>
#include <QMap>
#include <QObject>
#include <QSettings>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QTimer>
#include <QVariantList>

class QDBusPendingCallWatcher;
class QSocketNotifier;

class Earbuds : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    Q_PROPERTY(QString name READ name NOTIFY infoChanged)
    Q_PROPERTY(QString firmware READ firmware NOTIFY infoChanged)
    Q_PROPERTY(int batteryLeft READ batteryLeft NOTIFY batteryChanged)
    Q_PROPERTY(int batteryRight READ batteryRight NOTIFY batteryChanged)
    Q_PROPERTY(int batteryCase READ batteryCase NOTIFY batteryChanged)
    Q_PROPERTY(int mode READ mode NOTIFY modeChanged)
    Q_PROPERTY(QVariantList modes READ modes NOTIFY modesChanged)
    Q_PROPERTY(bool canAddMode READ canAddMode NOTIFY modesChanged)
    Q_PROPERTY(int favouriteMask READ favouriteMask NOTIFY favouritesChanged)
    Q_PROPERTY(int bass READ bass NOTIFY eqChanged)
    Q_PROPERTY(int mid READ mid NOTIFY eqChanged)
    Q_PROPERTY(int treble READ treble NOTIFY eqChanged)
    Q_PROPERTY(int eqMin READ eqMin NOTIFY eqChanged)
    Q_PROPERTY(int eqMax READ eqMax NOTIFY eqChanged)
    Q_PROPERTY(bool eqPerMode READ eqPerMode WRITE setEqPerMode NOTIFY eqPerModeChanged)
    Q_PROPERTY(bool audioKnown READ audioKnown NOTIFY audioChanged)
    Q_PROPERTY(int noiseLevel READ noiseLevel NOTIFY audioChanged)
    Q_PROPERTY(int spatial READ spatial NOTIFY audioChanged)
    Q_PROPERTY(QVariantList shortcutButtons READ shortcutButtons NOTIFY shortcutButtonsChanged)

public:
    explicit Earbuds(QObject *parent = nullptr);
    ~Earbuds();

    bool connected() const { return m_present; }
    QString name() const { return m_name; }
    QString firmware() const { return m_firmware; }
    // Battery levels in percent, -1 when the earbuds do not report one.
    int batteryLeft() const { return m_battery[2]; }
    int batteryRight() const { return m_battery[1]; }
    int batteryCase() const { return m_battery[3]; }
    int mode() const { return m_mode; }
    // Usable listening modes, each a map with "index", "name", "editable"
    // (a custom mode), "noise", "spatial" and "prompt" (the name the earbuds
    // speak when the mode is reached, 0 for none).
    QVariantList modes() const { return m_modes; }
    // Modes the touch shortcut cycles through: bit n set for mode n, -1
    // until the earbuds sent the list.
    int favouriteMask() const { return m_favouriteCount > 0 ? m_favouriteMask : -1; }
    // Adds a mode to that list or takes it out; the last one stays.
    Q_INVOKABLE void setModeFavourite(int index, bool favourite);
    // Whether a slot is left for one more custom mode.
    bool canAddMode() const { return !m_freeSlots.isEmpty(); }
    // Whether a custom mode may take this name; index is the mode being
    // renamed, or -1 for a new one.
    Q_INVOKABLE bool modeNameAllowed(const QString &name, int index) const;
    // Creates (index -1) or rewrites a custom mode. A new mode becomes the
    // current one.
    Q_INVOKABLE void saveMode(int index, const QString &name, int noiseLevel, int spatial, int prompt);
    Q_INVOKABLE void deleteMode(int index);
    int bass() const { return m_eq[0]; }
    int mid() const { return m_eq[1]; }
    int treble() const { return m_eq[2]; }
    int eqMin() const { return m_eqMin; }
    int eqMax() const { return m_eqMax; }
    // The earbuds hold a single equaliser. With this on, the phone remembers
    // one per listening mode and writes it whenever the mode changes, which
    // takes an open control channel: see release().
    bool eqPerMode() const { return m_eqPerMode; }
    void setEqPerMode(bool enabled);
    // Never writes anything on its own initiative (for "--probe").
    void setReadOnly(bool readOnly) { m_readOnly = readOnly; }
    // Live sound settings of the current mode, once the earbuds sent them.
    bool audioKnown() const { return m_audio.size() >= 5; }
    // Noise control as the earbuds count it: 0 cancels the most noise,
    // 10 lets the most ambient sound through.
    int noiseLevel() const { return audioKnown() ? static_cast<quint8>(m_audio.at(0)) : 0; }
    // Immersive audio: 0 off, 1 still, 2 motion (follows the head).
    int spatial() const { return audioKnown() ? static_cast<quint8>(m_audio.at(2)) : 0; }
    Q_INVOKABLE void setNoiseLevel(int level);
    Q_INVOKABLE void setSpatial(int spatial);
    // Identifiers of the touch surfaces that can be remapped (4 left, 3 right).
    QVariantList shortcutButtons() const;
    // Action currently assigned to a touch surface, -1 when unknown.
    Q_INVOKABLE int shortcutAction(int button) const;
    // Actions the earbuds accept for a touch surface.
    Q_INVOKABLE QVariantList shortcutActions(int button) const;
    Q_INVOKABLE void setShortcut(int button, int action);

    // Looks for connected Bose earbuds and opens the control channel.
    Q_INVOKABLE void connectToDevice();
    // Closes the control channel while the application is out of sight, so
    // that it neither keeps the link busy nor wakes the phone. The last
    // values stay readable. The channel stays open when each mode has its
    // own equaliser, which has to follow mode changes made on the earbuds.
    Q_INVOKABLE void release();
    // Reads everything again, or looks for the earbuds when disconnected.
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void refreshBattery();
    Q_INVOKABLE void setMode(int index);
    // band: 0 bass, 1 mid, 2 treble.
    Q_INVOKABLE void setEq(int band, int value);

signals:
    void connectedChanged();
    void infoChanged();
    void batteryChanged();
    void modeChanged();
    void modesChanged();
    void favouritesChanged();
    void eqChanged();
    void eqPerModeChanged();
    void audioChanged();
    void shortcutButtonsChanged();
    void shortcutsChanged();

private slots:
    void onDevicesListed(QDBusPendingCallWatcher *watcher);
    void onSocketWritable();
    void onSocketReadable();
    void onRequestTimeout();
    void onBluezProperties(const QString &interface, const QVariantMap &changed,
                           const QStringList &invalidated);

private:
    void openSocket(const QString &address);
    void closeSocket();
    void dropLink();
    void setPresent(bool present);
    void writeAudio(int position, int value);
    void writeMode(int index, const QByteArray &name, int noiseLevel, int spatial, int prompt);
    bool isCustomMode(int index) const;
    void storeModeEq(int index, const int values[3]);
    void applyModeEq();
    void requestAll();
    void enqueue(int fblock, int function, int op, const QByteArray &payload = QByteArray());
    void sendNext();
    void handlePacket(int fblock, int function, int op, const QByteArray &payload);

    int m_fd = -1;
    bool m_searching = false;
    // m_linked: the control channel is open. m_present: the earbuds were
    // there at the last attempt, which is what the interface shows.
    bool m_linked = false;
    bool m_present = false;
    QSocketNotifier *m_readNotifier = nullptr;
    QSocketNotifier *m_writeNotifier = nullptr;
    QByteArray m_buffer;

    // Requests go out one at a time: the next one waits for the answer.
    QList<QByteArray> m_queue;
    QByteArray m_current;
    bool m_pending = false;
    QTimer m_timeout;

    QString m_name;
    QString m_firmware;
    int m_battery[5] = { -1, -1, -1, -1, -1 };
    int m_mode = -1;
    QVariantList m_modes;
    QVariantList m_modesIncoming;
    QList<int> m_freeSlots;
    QList<int> m_freeIncoming;
    int m_favouriteCount = 0;
    int m_favouriteMask = 0;
    int m_eq[3] = { 0, 0, 0 };
    int m_eqMin = -10;
    int m_eqMax = 10;
    // Per-mode equaliser: m_eqKnown turns true with the first reading on a
    // link, m_eqTarget is what was last asked of the earbuds.
    QSettings m_settings;
    bool m_eqPerMode = false;
    bool m_eqKnown = false;
    bool m_readOnly = false;
    int m_eqTarget[3] = { 0, 0, 0 };
    QByteArray m_audio;

    struct Shortcut {
        int event;
        int action;
        QVariantList supported;
    };
    QMap<int, Shortcut> m_shortcuts;
};

#endif
