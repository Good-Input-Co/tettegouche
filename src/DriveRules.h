#pragma once

#include <KLocalizedString>
#include <Solid/Device>
#include <Solid/Predicate>
#include <Solid/StorageDrive>
#include <Solid/StorageVolume>
#include <QFile>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>
#include <QVariantMap>
#include <QXmlStreamReader>

// Which storage KDE lists as drives, shared by Files and Ambient.
namespace DriveRules {

// The rule KDE's places model lists storage by.
inline QString storageRule() {
    return QStringLiteral(
        "[[[[ StorageVolume.ignored == false AND [ StorageVolume.usage == 'FileSystem' OR StorageVolume.usage == 'Encrypted' ]]"
        " OR [ IS StorageAccess AND StorageDrive.driveType == 'Floppy' ]]"
        " OR OpticalDisc.availableContent & 'Audio' ] OR StorageAccess.ignored == false ]");
}
inline const Solid::Predicate &storage() {
    static const auto predicate = Solid::Predicate::fromString(storageRule());
    return predicate;
}

// The device, or the nearest one it sits on, that has the interface.
inline Solid::Device ancestor(const Solid::Device &device, Solid::DeviceInterface::Type type) {
    for (auto parent = device; parent.isValid(); parent = parent.parent())
        if (parent.isDeviceInterface(type)) return parent;
    return {};
}

// Plugged in rather than built in: an optical disc, or a volume on removable
// or hot-pluggable media, such as a USB stick or a memory card.
inline bool removable(const Solid::Device &device) {
    if (ancestor(device, Solid::DeviceInterface::OpticalDrive).isValid()) return true;
    const auto driveDevice = ancestor(device, Solid::DeviceInterface::StorageDrive);
    const auto *drive = driveDevice.as<Solid::StorageDrive>();
    return drive && (drive->isRemovable() || drive->isHotpluggable());
}

// A whole drive plugged in that holds nothing a computer can use yet: no
// partition table, no partition, and no file system, encryption or volume
// group written straight on it, such as a new drive out of its box. From
// UDisks2's object for the block device (the interfaces it has and its Block
// properties) and its Drive's properties. The computer's own drives, hidden
// ones and read-only ones never count.
inline bool blankDisk(const QStringList &interfaces, const QVariantMap &block, const QVariantMap &drive) {
    const auto udisks = [](const char *name) { return QStringLiteral("org.freedesktop.UDisks2.") + QLatin1String(name); };
    if (!interfaces.contains(udisks("Block")) || interfaces.contains(udisks("PartitionTable"))
            || interfaces.contains(udisks("Partition")) || interfaces.contains(udisks("Filesystem")))
        return false;
    if (!block.value(QStringLiteral("IdUsage")).toString().isEmpty() || block.value(QStringLiteral("HintIgnore")).toBool()
            || block.value(QStringLiteral("ReadOnly")).toBool() || block.value(QStringLiteral("Size")).toULongLong() == 0)
        return false;
    const auto bus = drive.value(QStringLiteral("ConnectionBus")).toString();
    return drive.value(QStringLiteral("Removable")).toBool() || bus == QLatin1String("usb")
        || bus == QLatin1String("ieee1394") || bus == QLatin1String("sdio");
}

// What a drive calls itself on its label: its maker and model, such as
// "OWC Express 1M2", from UDisks2's Drive properties.
inline QString driveModel(const QVariantMap &drive) {
    return QStringList{drive.value(QStringLiteral("Vendor")).toString().trimmed(),
                       drive.value(QStringLiteral("Model")).toString().trimmed()}.join(QLatin1Char(' ')).trimmed();
}

// A drive's name as Files and Ambient show it: KDE's own, except a Mac's
// disk with no label of its own, which KDE names by its size alone.
inline QString name(const Solid::Device &device) {
    if (const auto *volume = device.as<Solid::StorageVolume>(); volume && volume->label().isEmpty()) {
        const auto type = volume->fsType();
        if (type == QLatin1String("apfs") || type == QLatin1String("hfsplus") || type == QLatin1String("hfs"))
            return i18n("macOS disk");
    }
    return device.description();
}

// What the person hid in Dolphin's places, by device and by group; read
// afresh each time, since Dolphin writes it at any time.
struct Hidden { QSet<QString> devices; bool fixed = false, removable = false; };
inline Hidden hiddenInDolphin() {
    Hidden hidden;
    QFile file(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/user-places.xbel"));
    if (!file.open(QIODevice::ReadOnly)) return hidden;
    QXmlStreamReader xml(&file);
    QString udi;
    bool isHidden = false;
    while (!xml.atEnd()) {
        xml.readNext();
        const auto name = xml.name();
        if (xml.isStartElement()) {
            if (name == QLatin1String("bookmark") || name == QLatin1String("separator")) { udi.clear(); isHidden = false; }
            else if (name == QLatin1String("UDI")) udi = xml.readElementText();
            else if (name == QLatin1String("IsHidden")) isHidden = xml.readElementText() == QLatin1String("true");
            else if (name == QLatin1String("GroupState-Devices-IsHidden")) hidden.fixed = xml.readElementText() == QLatin1String("true");
            else if (name == QLatin1String("GroupState-RemovableDevices-IsHidden")) hidden.removable = xml.readElementText() == QLatin1String("true");
        } else if (xml.isEndElement() && (name == QLatin1String("bookmark") || name == QLatin1String("separator"))) {
            if (isHidden && !udi.isEmpty()) hidden.devices.insert(udi);
        }
    }
    return hidden;
}

}
