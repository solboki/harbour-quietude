#include "earbuds.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QSocketNotifier>
#include <QVariantMap>

#include <cerrno>
#include <cstring>
#include <sys/socket.h>
#include <unistd.h>

typedef QMap<QString, QVariantMap> InterfaceMap;
typedef QMap<QDBusObjectPath, InterfaceMap> ObjectMap;
Q_DECLARE_METATYPE(InterfaceMap)
Q_DECLARE_METATYPE(ObjectMap)

namespace {

// The BlueZ headers are not installed on the phone, so the few definitions
// needed for an RFCOMM socket are repeated here.
const int kBtProtoRfcomm = 3;
struct SockaddrRc {
    sa_family_t family;
    quint8 bdaddr[6];
    quint8 channel;
};

// BMAP is served on RFCOMM channel 2 on the QC Ultra 2 generation.
const int kBmapChannel = 2;
// Bluetooth vendor prefix of Bose in the BlueZ "Modalias" property.
const char kBoseModalias[] = "bluetooth:v009E";

// BMAP operators.
enum { OpGet = 1, OpSetGet = 2, OpStatus = 3, OpError = 4, OpStart = 5, OpResult = 6 };

// Battery component identifiers of the earbuds.
enum { BatteryRight = 1, BatteryLeft = 2, BatteryCase = 3 };

}

Earbuds::Earbuds(QObject *parent)
    : QObject(parent)
    , m_settings(QStringLiteral("harbour-quietude"), QStringLiteral("harbour-quietude"))
{
    m_eqPerMode = m_settings.value(QStringLiteral("eqPerMode"), false).toBool();
    // Earbuds coming back while the application is out of sight: BlueZ says
    // so, which spares polling for them.
    QDBusConnection::systemBus().connect(
        QStringLiteral("org.bluez"), QString(),
        QStringLiteral("org.freedesktop.DBus.Properties"),
        QStringLiteral("PropertiesChanged"), this,
        SLOT(onBluezProperties(QString, QVariantMap, QStringList)));
    qDBusRegisterMetaType<InterfaceMap>();
    qDBusRegisterMetaType<ObjectMap>();
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(2000);
    connect(&m_timeout, &QTimer::timeout, this, &Earbuds::onRequestTimeout);
}

Earbuds::~Earbuds()
{
    closeSocket();
}

void Earbuds::connectToDevice()
{
    if (m_fd >= 0 || m_searching)
        return;
    m_searching = true;
    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.bluez"), QStringLiteral("/"),
        QStringLiteral("org.freedesktop.DBus.ObjectManager"),
        QStringLiteral("GetManagedObjects"));
    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(
        QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished,
            this, &Earbuds::onDevicesListed);
}

void Earbuds::onBluezProperties(const QString &interface, const QVariantMap &changed,
                                const QStringList &)
{
    if (!m_eqPerMode || m_readOnly || m_fd >= 0
            || interface != QLatin1String("org.bluez.Device1")
            || !changed.value(QStringLiteral("Connected")).toBool())
        return;
    // The control channel is refused for a moment after the earbuds connect.
    foreach (int delay, QList<int>() << 3000 << 8000 << 20000)
        QTimer::singleShot(delay, this, &Earbuds::connectToDevice);
}

void Earbuds::onDevicesListed(QDBusPendingCallWatcher *watcher)
{
    watcher->deleteLater();
    m_searching = false;
    QDBusPendingReply<ObjectMap> reply = *watcher;
    if (reply.isError()) {
        qWarning() << "BlueZ:" << reply.error().message();
        setPresent(false);
        return;
    }
    const ObjectMap objects = reply.value();
    for (ObjectMap::const_iterator it = objects.constBegin(); it != objects.constEnd(); ++it) {
        const QVariantMap device = it.value().value(QStringLiteral("org.bluez.Device1"));
        if (!device.value(QStringLiteral("Connected")).toBool())
            continue;
        const QString modalias = device.value(QStringLiteral("Modalias")).toString();
        if (!modalias.startsWith(QLatin1String(kBoseModalias), Qt::CaseInsensitive))
            continue;
        const QString alias = device.value(QStringLiteral("Alias")).toString();
        if (m_name != alias) {
            m_name = alias;
            emit infoChanged();
        }
        openSocket(device.value(QStringLiteral("Address")).toString());
        return;
    }
    setPresent(false);
}

void Earbuds::openSocket(const QString &address)
{
    const QByteArray mac = QByteArray::fromHex(address.toLatin1().replace(':', ""));
    if (mac.size() != 6)
        return;
    m_fd = ::socket(AF_BLUETOOTH, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, kBtProtoRfcomm);
    if (m_fd < 0) {
        qWarning() << "socket:" << strerror(errno);
        setPresent(false);
        return;
    }
    SockaddrRc addr;
    memset(&addr, 0, sizeof(addr));
    addr.family = AF_BLUETOOTH;
    for (int i = 0; i < 6; ++i)
        addr.bdaddr[i] = static_cast<quint8>(mac.at(5 - i));
    addr.channel = kBmapChannel;
    if (::connect(m_fd, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) < 0
            && errno != EINPROGRESS && errno != EAGAIN) {
        qWarning() << "connect:" << strerror(errno);
        dropLink();
        return;
    }
    // The connection completes in the background: the socket turns writable.
    m_writeNotifier = new QSocketNotifier(m_fd, QSocketNotifier::Write, this);
    connect(m_writeNotifier, &QSocketNotifier::activated, this, &Earbuds::onSocketWritable);
}

void Earbuds::onSocketWritable()
{
    m_writeNotifier->setEnabled(false);
    m_writeNotifier->deleteLater();
    m_writeNotifier = nullptr;

    int error = 0;
    socklen_t length = sizeof(error);
    if (::getsockopt(m_fd, SOL_SOCKET, SO_ERROR, &error, &length) < 0)
        error = errno;
    if (error != 0) {
        qWarning() << "connect:" << strerror(error);
        dropLink();
        return;
    }
    m_readNotifier = new QSocketNotifier(m_fd, QSocketNotifier::Read, this);
    connect(m_readNotifier, &QSocketNotifier::activated, this, &Earbuds::onSocketReadable);
    m_linked = true;
    setPresent(true);
    // Ask to be told about listening mode changes (function block 31), such
    // as those made with a touch shortcut. The request lasts as long as the
    // link. Payload: 1, then a big-endian mask of function blocks.
    if (!m_readOnly)
        enqueue(9, 2, OpSetGet, QByteArray::fromHex("0180000000"));
    requestAll();
}

void Earbuds::closeSocket()
{
    if (m_readNotifier) {
        m_readNotifier->setEnabled(false);
        m_readNotifier->deleteLater();
        m_readNotifier = nullptr;
    }
    if (m_writeNotifier) {
        m_writeNotifier->setEnabled(false);
        m_writeNotifier->deleteLater();
        m_writeNotifier = nullptr;
    }
    if (m_fd >= 0) {
        ::close(m_fd);
        m_fd = -1;
    }
    m_buffer.clear();
    m_queue.clear();
    m_pending = false;
    m_timeout.stop();
    m_linked = false;
    m_eqKnown = false;
}

void Earbuds::dropLink()
{
    closeSocket();
    setPresent(false);
}

void Earbuds::release()
{
    if (m_eqPerMode)
        return;
    closeSocket();
}

void Earbuds::setPresent(bool present)
{
    if (present == m_present)
        return;
    m_present = present;
    emit connectedChanged();
}

void Earbuds::refresh()
{
    if (m_linked)
        requestAll();
    else
        connectToDevice();
}

void Earbuds::requestAll()
{
    enqueue(0, 5, OpGet);    // firmware version
    enqueue(2, 2, OpGet);    // battery
    enqueue(31, 3, OpGet);   // current listening mode
    enqueue(1, 7, OpGet);    // equaliser
    enqueue(1, 9, OpGet);    // touch shortcuts
    enqueue(31, 10, OpGet);  // live sound settings
    enqueue(31, 8, OpGet);   // modes cycled by the touch shortcut
    enqueue(31, 1, OpStart); // list of listening modes
}

void Earbuds::refreshBattery()
{
    if (m_linked)
        enqueue(2, 2, OpGet);
}

void Earbuds::setMode(int index)
{
    if (!m_linked || index < 0 || index > 255)
        return;
    QByteArray payload;
    payload.append(static_cast<char>(index));
    payload.append('\0'); // no voice announcement
    enqueue(31, 3, OpStart, payload);
}

void Earbuds::setEq(int band, int value)
{
    if (!m_linked || band < 0 || band > 2)
        return;
    value = qBound(m_eqMin, value, m_eqMax);
    m_eqTarget[band] = value;
    if (m_eqPerMode && m_eqKnown && m_mode >= 0 && m_mode != 255)
        storeModeEq(m_mode, m_eqTarget);
    QByteArray payload;
    payload.append(static_cast<char>(value));
    payload.append(static_cast<char>(band));
    enqueue(1, 7, OpSetGet, payload);
}

void Earbuds::setEqPerMode(bool enabled)
{
    if (enabled == m_eqPerMode)
        return;
    m_eqPerMode = enabled;
    m_settings.setValue(QStringLiteral("eqPerMode"), enabled);
    if (enabled && m_eqKnown) {
        // Nothing changes to the ear at first: every mode that has no
        // equaliser of its own yet starts from the current one.
        foreach (const QVariant &entry, m_modes) {
            const int index = entry.toMap().value(QStringLiteral("index")).toInt();
            if (!m_settings.contains(QStringLiteral("modeEq/%1").arg(index)))
                storeModeEq(index, m_eqTarget);
        }
        applyModeEq();
    }
    emit eqPerModeChanged();
}

void Earbuds::storeModeEq(int index, const int values[3])
{
    m_settings.setValue(QStringLiteral("modeEq/%1").arg(index),
                        QStringLiteral("%1,%2,%3").arg(values[0]).arg(values[1]).arg(values[2]));
}

void Earbuds::applyModeEq()
{
    // Mode 255 stands for settings outside any mode: nothing to recall.
    if (!m_eqPerMode || m_readOnly || !m_linked || !m_eqKnown || m_mode < 0 || m_mode == 255)
        return;
    const QStringList stored = m_settings.value(QStringLiteral("modeEq/%1").arg(m_mode))
                                   .toString().split(',');
    if (stored.size() != 3) {
        // A mode met for the first time keeps the equaliser it was found with.
        storeModeEq(m_mode, m_eqTarget);
        return;
    }
    for (int band = 0; band < 3; ++band) {
        const int value = qBound(m_eqMin, stored.at(band).toInt(), m_eqMax);
        if (value != m_eqTarget[band])
            setEq(band, value);
    }
}

void Earbuds::setModeFavourite(int index, bool favourite)
{
    if (!m_linked || m_favouriteCount <= 0 || index < 0 || index >= m_favouriteCount || index > 15)
        return;
    int mask = m_favouriteMask;
    if (favourite)
        mask |= 1 << index;
    else
        mask &= ~(1 << index);
    if (mask == 0 || mask == m_favouriteMask)
        return;
    // Number of modes, then the mask on two bytes, high byte first.
    QByteArray payload;
    payload.append(static_cast<char>(m_favouriteCount));
    payload.append(static_cast<char>((mask >> 8) & 0xff));
    payload.append(static_cast<char>(mask & 0xff));
    enqueue(31, 8, OpSetGet, payload);
}

bool Earbuds::isCustomMode(int index) const
{
    foreach (const QVariant &entry, m_modes) {
        const QVariantMap mode = entry.toMap();
        if (mode.value(QStringLiteral("index")).toInt() == index)
            return mode.value(QStringLiteral("editable")).toBool();
    }
    return false;
}

bool Earbuds::modeNameAllowed(const QString &name, int index) const
{
    const QString wanted = name.trimmed();
    // "None" is how the earbuds name an empty slot.
    if (wanted.isEmpty() || wanted.compare(QLatin1String("None"), Qt::CaseInsensitive) == 0)
        return false;
    foreach (const QVariant &entry, m_modes) {
        const QVariantMap mode = entry.toMap();
        if (mode.value(QStringLiteral("index")).toInt() != index
                && mode.value(QStringLiteral("name")).toString().compare(wanted, Qt::CaseInsensitive) == 0)
            return false;
    }
    return true;
}

void Earbuds::saveMode(int index, const QString &name, int noiseLevel, int spatial, int prompt)
{
    if (!m_linked || !modeNameAllowed(name, index))
        return;
    const bool creating = index < 0;
    if (creating) {
        if (m_freeSlots.isEmpty())
            return;
        index = m_freeSlots.first();
    } else if (!isCustomMode(index)) {
        return;
    }
    // The name field holds 31 bytes; cut on a character boundary.
    QString text = name.trimmed();
    while (text.toUtf8().size() > 31)
        text.chop(1);
    writeMode(index, text.toUtf8(), qBound(0, noiseLevel, 10), qBound(0, spatial, 2),
              qBound(0, prompt, 255));
    if (creating) {
        // A new mode starts with the equaliser in use while it was made.
        if (m_eqPerMode && m_eqKnown)
            storeModeEq(index, m_eqTarget);
        else
            m_settings.remove(QStringLiteral("modeEq/%1").arg(index));
        setMode(index);
    }
    enqueue(31, 1, OpStart);
    enqueue(31, 10, OpGet);
}

void Earbuds::deleteMode(int index)
{
    if (!m_linked || !isCustomMode(index))
        return;
    // An empty slot has no place among the modes the shortcut cycles.
    setModeFavourite(index, false);
    // Leave the mode before emptying its slot.
    if (index == m_mode)
        setMode(0);
    // Writing the name and settings of an empty slot frees it again.
    writeMode(index, QByteArray("None"), 10, 0, 0);
    m_settings.remove(QStringLiteral("modeEq/%1").arg(index));
    enqueue(31, 1, OpStart);
}

void Earbuds::writeMode(int index, const QByteArray &name, int noiseLevel, int spatial, int prompt)
{
    QByteArray payload;
    payload.append(static_cast<char>(index));
    // Spoken name, picked in the earbuds' own list of recordings.
    payload.append('\0');
    payload.append(static_cast<char>(prompt));
    payload.append(name.leftJustified(32, '\0', true));
    payload.append(static_cast<char>(noiseLevel));
    payload.append('\0');                    // automatic noise level, refused
    payload.append(static_cast<char>(spatial));
    payload.append('\0');                    // wind block off
    payload.append('\1');                    // noise cancelling on
    enqueue(31, 6, OpSetGet, payload);
}

void Earbuds::setNoiseLevel(int level)
{
    writeAudio(0, qBound(0, level, 10));
}

void Earbuds::setSpatial(int spatial)
{
    writeAudio(2, qBound(0, spatial, 2));
}

void Earbuds::writeAudio(int position, int value)
{
    if (!m_linked || !audioKnown())
        return;
    // The five settings travel together: noise level, automatic noise
    // level, immersive audio, wind block, noise cancelling on or off.
    QByteArray payload = m_audio.left(5);
    payload[position] = static_cast<char>(value);
    payload[1] = 0; // the earbuds refuse the automatic noise level
    enqueue(31, 10, OpSetGet, payload);
}

QVariantList Earbuds::shortcutButtons() const
{
    // Highest identifier first, so that the left earbud comes before the right.
    QVariantList buttons;
    foreach (int button, m_shortcuts.keys())
        buttons.prepend(button);
    return buttons;
}

int Earbuds::shortcutAction(int button) const
{
    return m_shortcuts.contains(button) ? m_shortcuts.value(button).action : -1;
}

QVariantList Earbuds::shortcutActions(int button) const
{
    return m_shortcuts.value(button).supported;
}

void Earbuds::setShortcut(int button, int action)
{
    if (!m_linked || !m_shortcuts.contains(button))
        return;
    const Shortcut shortcut = m_shortcuts.value(button);
    // Only actions the earbuds listed themselves are ever written.
    if (!shortcut.supported.contains(action))
        return;
    QByteArray payload;
    payload.append(static_cast<char>(button));
    payload.append(static_cast<char>(shortcut.event));
    payload.append(static_cast<char>(action));
    enqueue(1, 9, OpSetGet, payload);
}

void Earbuds::enqueue(int fblock, int function, int op, const QByteArray &payload)
{
    QByteArray packet;
    packet.append(static_cast<char>(fblock));
    packet.append(static_cast<char>(function));
    packet.append(static_cast<char>(op));
    packet.append(static_cast<char>(payload.size()));
    packet.append(payload);
    m_queue.append(packet);
    sendNext();
}

void Earbuds::sendNext()
{
    if (m_fd < 0 || !m_linked || m_pending || m_queue.isEmpty())
        return;
    m_current = m_queue.takeFirst();
    if (m_current.at(0) == 31 && m_current.at(1) == 1)
    {
        m_modesIncoming.clear();
        m_freeIncoming.clear();
    }
    if (::write(m_fd, m_current.constData(), m_current.size()) != m_current.size()) {
        qWarning() << "write:" << strerror(errno);
        dropLink();
        return;
    }
    m_pending = true;
    m_timeout.start();
}

void Earbuds::onRequestTimeout()
{
    // No answer: give up on this request and carry on with the next one.
    m_pending = false;
    sendNext();
}

void Earbuds::onSocketReadable()
{
    char chunk[4096];
    const ssize_t count = ::read(m_fd, chunk, sizeof(chunk));
    if (count < 0 && (errno == EAGAIN || errno == EINTR))
        return;
    if (count <= 0) {
        dropLink();
        return;
    }
    m_buffer.append(chunk, static_cast<int>(count));
    // Packet: function block, function, flags (operator in the low four
    // bits), payload length, payload.
    while (m_buffer.size() >= 4) {
        const int length = static_cast<quint8>(m_buffer.at(3));
        if (m_buffer.size() < 4 + length)
            break;
        const int fblock = static_cast<quint8>(m_buffer.at(0));
        const int function = static_cast<quint8>(m_buffer.at(1));
        const int op = m_buffer.at(2) & 0x0f;
        const QByteArray payload = m_buffer.mid(4, length);
        m_buffer.remove(0, 4 + length);
        handlePacket(fblock, function, op, payload);
        if (m_fd < 0)
            return;
    }
}

void Earbuds::handlePacket(int fblock, int function, int op, const QByteArray &payload)
{
    const bool answer = op == OpStatus || op == OpResult;

    if (fblock == 0 && function == 5 && answer) {
        const QString firmware = QString::fromLatin1(payload).section('+', 0, 0);
        if (firmware != m_firmware) {
            m_firmware = firmware;
            emit infoChanged();
        }
    } else if (fblock == 2 && function == 2 && answer) {
        // Four-byte records: level, two unused bytes, component identifier.
        for (int i = 0; i + 3 < payload.size(); i += 4) {
            const int level = static_cast<quint8>(payload.at(i));
            const int component = static_cast<quint8>(payload.at(i + 3));
            if (component >= 1 && component <= 4)
                m_battery[component] = level > 100 ? -1 : level;
        }
        emit batteryChanged();
    } else if (fblock == 31 && function == 3 && answer && !payload.isEmpty()) {
        const int mode = static_cast<quint8>(payload.at(0));
        if (mode != m_mode) {
            m_mode = mode;
            emit modeChanged();
            // Each mode carries its own sound settings.
            enqueue(31, 10, OpGet);
            applyModeEq();
        }
    } else if (fblock == 1 && function == 7 && answer) {
        // Four-byte records: minimum, maximum, current value, band.
        for (int i = 0; i + 3 < payload.size(); i += 4) {
            const int band = static_cast<quint8>(payload.at(i + 3));
            if (band > 2)
                continue;
            m_eqMin = static_cast<qint8>(payload.at(i));
            m_eqMax = static_cast<qint8>(payload.at(i + 1));
            m_eq[band] = static_cast<qint8>(payload.at(i + 2));
        }
        emit eqChanged();
        if (!m_eqKnown) {
            m_eqKnown = true;
            for (int band = 0; band < 3; ++band)
                m_eqTarget[band] = m_eq[band];
            applyModeEq();
        }
    } else if (fblock == 31 && function == 8 && answer && payload.size() >= 3) {
        m_favouriteCount = static_cast<quint8>(payload.at(0));
        m_favouriteMask = (static_cast<quint8>(payload.at(1)) << 8)
                          | static_cast<quint8>(payload.at(2));
        emit favouritesChanged();
    } else if (fblock == 31 && function == 10 && answer && payload.size() >= 5) {
        m_audio = payload;
        emit audioChanged();
    } else if (fblock == 1 && function == 9 && answer && payload.size() >= 3) {
        // Touch surface, gesture, assigned action, then a big-endian mask
        // of the actions that may be assigned (bit n for action n).
        const int button = static_cast<quint8>(payload.at(0));
        const bool known = m_shortcuts.contains(button);
        Shortcut shortcut;
        shortcut.event = static_cast<quint8>(payload.at(1));
        shortcut.action = static_cast<quint8>(payload.at(2));
        if (payload.size() >= 7) {
            quint32 mask = 0;
            for (int i = 3; i < 7; ++i)
                mask = (mask << 8) | static_cast<quint8>(payload.at(i));
            for (int action = 1; action < 32; ++action) {
                if (mask & (1u << action))
                    shortcut.supported.append(action);
            }
        } else if (known) {
            shortcut.supported = m_shortcuts.value(button).supported;
        }
        m_shortcuts.insert(button, shortcut);
        if (!known)
            emit shortcutButtonsChanged();
        emit shortcutsChanged();
    } else if (fblock == 31 && function == 6 && op == OpStatus && payload.size() >= 48) {
        // One record per mode while the list is being read. Byte 3 marks a
        // custom slot and byte 4 tells whether that slot is in use; factory
        // modes are always listed. (Byte 5 only says whether the touch
        // shortcut cycles through the mode.)
        const bool custom = payload.at(3) != 0;
        if (!custom || payload.at(4) != 0) {
            QByteArray name = payload.mid(6, 32);
            const int end = name.indexOf('\0');
            if (end >= 0)
                name.truncate(end);
            QVariantMap mode;
            mode.insert(QStringLiteral("index"), static_cast<quint8>(payload.at(0)));
            mode.insert(QStringLiteral("name"), QString::fromUtf8(name));
            mode.insert(QStringLiteral("editable"), payload.at(3) != 0);
            mode.insert(QStringLiteral("noise"), static_cast<quint8>(payload.at(42)));
            mode.insert(QStringLiteral("spatial"), static_cast<quint8>(payload.at(44)));
            mode.insert(QStringLiteral("prompt"), static_cast<quint8>(payload.at(2)));
            m_modesIncoming.append(mode);
        } else {
            m_freeIncoming.append(static_cast<quint8>(payload.at(0)));
        }
    } else if (fblock == 31 && function == 1 && op == OpResult) {
        if (m_modesIncoming != m_modes || m_freeIncoming != m_freeSlots) {
            m_modes = m_modesIncoming;
            m_freeSlots = m_freeIncoming;
            emit modesChanged();
        }
    } else if (op == OpError) {
        qWarning() << "BMAP error for" << fblock << function << payload.toHex();
        // A refused sound setting: show again what the earbuds really use.
        if (fblock == 31 && function == 10) {
            emit audioChanged();
            if (m_pending && m_current.size() > 2 && m_current.at(2) == OpSetGet)
                enqueue(31, 10, OpGet);
        }
    }

    // The request in flight is over once its own answer or error came back.
    if (m_pending && (answer || op == OpError)
            && fblock == static_cast<quint8>(m_current.at(0))
            && function == static_cast<quint8>(m_current.at(1))) {
        m_pending = false;
        m_timeout.stop();
        sendNext();
    }
}
