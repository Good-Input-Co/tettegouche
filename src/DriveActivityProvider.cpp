#include "DriveActivityProvider.h"
#include "ActivityUtils.h"
#include "DriveRules.h"
#include <KLocalizedString>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QLocale>
#include <QTimer>
#include <Solid/DeviceNotifier>
#include <Solid/PortableMediaPlayer>
#include <Solid/StorageAccess>
#include <Solid/StorageDrive>
#include <Solid/StorageVolume>

namespace {
const QString Service = QStringLiteral("org.freedesktop.Notifications");
const QString Path = QStringLiteral("/org/freedesktop/Notifications");
const QString Prefix = QStringLiteral("drive:");
const QString UDisks = QStringLiteral("org.freedesktop.UDisks2");
const QString UDisksBlocks = QStringLiteral("/org/freedesktop/UDisks2/block_devices/");
// How long a new volume is given to be mounted by something else before its
// island shows.
constexpr int SettleMs = 2000;
// UDisks2's GetManagedObjects answer: each object's interfaces and their
// properties.
using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;
// The freedesktop reasons a notice closes for good: dismissed, or closed by
// its sender. One that merely expired stays in the history, actions and all.
constexpr uint Dismissed = 2, Closed = 3;
qint64 nowMs() { return Ambient::nowUs() / 1000; }
QString sizeText(qint64 bytes) {
    return bytes > 0 ? QLocale().formattedDataSize(bytes, 1, QLocale::DataSizeSIFormat) : QString();
}
}

DriveActivityProvider::DriveActivityProvider(const QDBusConnection &bus, QObject *parent, int lingerMs, bool watchDevices)
    : QObject(parent), m_bus(bus), m_lingerMs(lingerMs) {
    m_expiry.setSingleShot(true);
    connect(&m_expiry, &QTimer::timeout, this, &DriveActivityProvider::expire);
    m_bus.connect(Service, Path, Service, QStringLiteral("ActionInvoked"), this, SLOT(actionInvoked(uint,QString)));
    m_bus.connect(Service, Path, Service, QStringLiteral("NotificationClosed"), this, SLOT(notificationClosed(uint,uint)));
    if (!watchDevices) return;
    auto *notifier = Solid::DeviceNotifier::instance();
    connect(notifier, &Solid::DeviceNotifier::deviceAdded, this, &DriveActivityProvider::deviceAdded);
    connect(notifier, &Solid::DeviceNotifier::deviceRemoved, this, &DriveActivityProvider::unplugged);
}

void DriveActivityProvider::deviceAdded(const QString &udi) {
    Solid::Device device(udi);
    auto *access = device.as<Solid::StorageAccess>();
    // A block device with no volume to open may be a blank disk. Solid gives
    // a blank one only its Block interface (no StorageDrive, and it calls it
    // a system device), so UDisks' own Drive decides, in blankDisk.
    if (!access && udi.startsWith(UDisksBlocks)) {
        checkBlank(udi);
        return;
    }
    if (!access || access->isAccessible() || device.is<Solid::PortableMediaPlayer>()
            || !DriveRules::storage().matches(device) || !DriveRules::removable(device)) return;
    const auto hidden = DriveRules::hiddenInDolphin();
    if (hidden.removable || hidden.devices.contains(udi)) return;
    // A volume that something mounts as it arrives (the automounter, or
    // Settings finishing a format) needs no island: wait a moment, so one
    // doesn't flash up and leave again.
    QTimer::singleShot(SettleMs, this, [this, udi] {
        Solid::Device device(udi);
        auto *access = device.as<Solid::StorageAccess>();
        if (!access || access->isAccessible()) return;
        m_held.insert(udi, device);
        connect(access, &Solid::StorageAccess::accessibilityChanged, this, [this, udi](bool accessible) {
            if (accessible) mounted(udi);
        });
        const auto *volume = device.as<Solid::StorageVolume>();
        plugged({udi, DriveRules::name(device), device.icon(), volume ? qint64(volume->size()) : -1});
    });
}

void DriveActivityProvider::checkBlank(const QString &udi) {
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
    auto call = QDBusMessage::createMethodCall(UDisks, QStringLiteral("/org/freedesktop/UDisks2"),
        QStringLiteral("org.freedesktop.DBus.ObjectManager"), QStringLiteral("GetManagedObjects"));
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(call), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, udi] {
        watcher->deleteLater();
        const QDBusPendingReply<Objects> reply = *watcher;
        if (reply.isError()) return;
        const auto objects = reply.value();
        const auto block = objects.value(QDBusObjectPath(udi));
        const auto blockProps = block.value(UDisks + QStringLiteral(".Block"));
        const auto drivePath = blockProps.value(QStringLiteral("Drive")).value<QDBusObjectPath>();
        const auto drive = objects.value(drivePath).value(UDisks + QStringLiteral(".Drive"));
        if (!DriveRules::blankDisk(block.keys(), blockProps, drive)) return;
        const auto model = DriveRules::driveModel(drive);
        Solid::Device device(udi);
        m_held.insert(udi, device);
        Drive blank;
        blank.udi = udi;
        blank.label = model.isEmpty() ? i18n("New drive") : model;
        blank.icon = device.icon();
        blank.sizeBytes = qint64(blockProps.value(QStringLiteral("Size")).toULongLong());
        blank.unformatted = true;
        plugged(blank);
    });
}

void DriveActivityProvider::plugged(const Drive &drive) {
    take(drive.udi);
    if (drive.unformatted) m_unformatted.insert(drive.udi);
    else m_unformatted.remove(drive.udi);
    m_waiting.append({drive, ++m_generation, nowMs() + m_lingerMs});
    if (!m_expiry.isActive()) m_expiry.start(m_lingerMs);
    Q_EMIT changed();
}

bool DriveActivityProvider::take(const QString &udi, Waiting *taken) {
    for (auto it = m_waiting.begin(); it != m_waiting.end(); ++it) {
        if (it->drive.udi != udi) continue;
        if (taken) *taken = *it;
        m_waiting.erase(it);
        return true;
    }
    return false;
}

void DriveActivityProvider::unplugged(const QString &udi) {
    m_held.remove(udi);
    m_unformatted.remove(udi);
    for (auto it = m_filed.begin(); it != m_filed.end();) {
        if (it.value() != udi) { ++it; continue; }
        auto call = QDBusMessage::createMethodCall(Service, Path, Service, QStringLiteral("CloseNotification"));
        call.setArguments({it.key()});
        m_bus.asyncCall(call);
        it = m_filed.erase(it);
    }
    if (take(udi)) Q_EMIT changed();
}

void DriveActivityProvider::mounted(const QString &udi) {
    if (take(udi)) Q_EMIT changed();
}

QVariantList DriveActivityProvider::activities() const {
    QVariantList rows;
    for (const auto &waiting : m_waiting) {
        QVariantMap row{{QStringLiteral("id"), QString(Prefix + waiting.drive.udi)}, {QStringLiteral("generation"), waiting.generation},
            {QStringLiteral("kind"), QStringLiteral("drive")}, {QStringLiteral("state"), QStringLiteral("waiting")},
            {QStringLiteral("title"), waiting.drive.label}, {QStringLiteral("icon"), waiting.drive.icon},
            {QStringLiteral("capabilities"), QVariantMap{{QStringLiteral("open"), true}}}};
        if (waiting.drive.unformatted) row[QStringLiteral("unformatted")] = true;
        if (waiting.drive.sizeBytes > 0) row[QStringLiteral("sizeBytes")] = waiting.drive.sizeBytes;
        rows.append(row);
    }
    return rows;
}

void DriveActivityProvider::open(const QString &id) {
    const auto udi = id.mid(Prefix.size());
    if (!id.startsWith(Prefix) || !take(udi)) return;
    Q_EMIT changed();
    request(udi);
}

// A blank drive opens where it can be formatted; any other, in Files.
void DriveActivityProvider::request(const QString &udi) {
    if (m_unformatted.contains(udi)) Q_EMIT formatRequested(udi);
    else Q_EMIT openRequested(udi);
}

void DriveActivityProvider::setAside(const QString &id) {
    Waiting waiting;
    if (!id.startsWith(Prefix) || !take(id.mid(Prefix.size()), &waiting)) return;
    file(waiting.drive);
    Q_EMIT changed();
}

void DriveActivityProvider::expire() {
    const auto now = nowMs();
    qint64 next = 0;
    bool filed = false;
    for (auto it = m_waiting.begin(); it != m_waiting.end();) {
        if (it->deadline > now) {
            next = next ? qMin(next, it->deadline) : it->deadline;
            ++it;
            continue;
        }
        file(it->drive);
        it = m_waiting.erase(it);
        filed = true;
    }
    if (next) m_expiry.start(int(qMax<qint64>(1, next - now)));
    if (filed) Q_EMIT changed();
}

void DriveActivityProvider::file(const Drive &drive) {
    const auto size = sizeText(drive.sizeBytes);
    const auto body = drive.unformatted ? (size.isEmpty() ? i18n("Not formatted") : i18n("%1, not formatted", size))
        : size.isEmpty() ? i18n("Plugged in") : i18n("%1, plugged in", size);
    const QStringList actions{QStringLiteral("default"), QString(), QStringLiteral("open"),
                              drive.unformatted ? i18n("Format") : i18n("Open in Files")};
    // The freedesktop category for a device plugged in.
    const QVariantMap hints{{QStringLiteral("category"), QStringLiteral("device.added")},
        {QStringLiteral("desktop-entry"), QStringLiteral("io.github.carlsonjm.Tettegouche.Files")}};
    auto call = QDBusMessage::createMethodCall(Service, Path, Service, QStringLiteral("Notify"));
    call.setArguments({i18n("Files"), uint(0), drive.icon, drive.label, body, actions, hints, -1});
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(call), this);
    const auto udi = drive.udi;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, udi] {
        watcher->deleteLater();
        const auto reply = watcher->reply();
        if (reply.type() == QDBusMessage::ReplyMessage) m_filed.insert(reply.arguments().value(0).toUInt(), udi);
    });
}

void DriveActivityProvider::actionInvoked(uint id, const QString &action) {
    const auto found = m_filed.constFind(id);
    if (found == m_filed.cend()) return;
    if (action == QLatin1String("open") || action == QLatin1String("default")) request(*found);
}

void DriveActivityProvider::notificationClosed(uint id, uint reason) {
    if (reason == Dismissed || reason == Closed) m_filed.remove(id);
}
