#include "RelatedInfo.h"
#include <QCoreApplication>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (argc > 1) {
        RelatedInfo info;
        const auto key = QString::fromLocal8Bit(argv[1]);
        info.items(key);
        QTimer::singleShot(2500, &app, [&]() {
            std::cout << key.toStdString() << ": " << info.items(key).size() << " child rows\n";
            app.quit();
        });
        return app.exec();
    }
    if (RelatedInfo::keyForSetting(QStringLiteral("krunner_systemsettings_kcm_pulseaudio")) != QStringLiteral("audio")) return 1;
    if (!RelatedInfo::keyForSetting(QStringLiteral("some-file-kcm_pulseaudio.txt")).isEmpty()) return 2;
    const auto audio = RelatedInfo::audioRows(R"([{"name":"speaker","description":"Speakers","mute":true},{"name":"speaker.monitor","description":"Monitor"}])", QStringLiteral("Output"));
    if (audio.size() != 1 || !audio.first().toMap().value(QStringLiteral("status")).toString().contains(QStringLiteral("Muted"))) return 3;
    const auto display = RelatedInfo::displayRows(R"({"outputs":[{"name":"Panel","connected":true,"enabled":true,"currentModeId":"1","scale":1.5,"modes":[{"id":"1","name":"2560x1600@180"}]},{"connected":false}]})");
    if (display.size() != 1 || !display.first().toMap().value(QStringLiteral("status")).toString().contains(QStringLiteral("150%"))) return 4;
    const auto network = RelatedInfo::networkRows("Home:Office:802-11-wireless:wlan0\nlo:loopback:lo\nWork:vpn:tun0\n");
    if (network.size() != 2 || network.first().toMap().value(QStringLiteral("label")).toString() != QStringLiteral("Home:Office")) return 5;
    if (!RelatedInfo::displayRows("invalid").isEmpty() || !RelatedInfo::audioRows("{}", {}).isEmpty()) return 6;

    // Search stays running: what a page says about itself is read again each
    // time Search opens, and the old answer holds until the new one is in.
    QTemporaryDir bin;
    const QString said = bin.filePath(QStringLiteral("said"));
    const auto say = [&said](const char *devices) {
        QFile file(said);
        if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) file.write(devices);
    };
    QFile tool(bin.filePath(QStringLiteral("kdeconnect-cli")));
    if (!tool.open(QIODevice::WriteOnly)) return 10;
    tool.write("#!/bin/sh\ncat '" + said.toUtf8() + "'\n");
    tool.close();
    tool.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    qputenv("PATH", QByteArray(bin.path().toUtf8() + ':' + qgetenv("PATH")));
    RelatedInfo info;
    const auto key = QStringLiteral("connect");
    const auto settle = [&info] {
        QEventLoop wait;
        QObject::connect(&info, &RelatedInfo::changed, &wait, &QEventLoop::quit);
        QTimer::singleShot(3000, &wait, &QEventLoop::quit);
        wait.exec();
    };
    say("Phone\n");
    info.items(key);
    settle();
    if (info.items(key).size() != 1) return 7;
    say("Phone\nLaptop\n");
    info.refresh();
    if (info.items(key).size() != 1) return 8;
    settle();
    if (info.items(key).size() != 2) return 9;
    return 0;
}
