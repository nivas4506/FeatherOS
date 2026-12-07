#include "parts.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QVariantMap>

namespace Parts
{
const QList<Part> &all()
{
    static const QList<Part> parts{
        {QStringLiteral("files"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Files")), {QStringLiteral("featheros-files")}, QStringLiteral("featheros-files")},
        {QStringLiteral("settings"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Settings")), {QStringLiteral("featheros-settings")}, QStringLiteral("featheros-settings")},
        {QStringLiteral("store"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Store")), {QStringLiteral("featheros-store"), QStringLiteral("packagekitd"), QStringLiteral("flatpak")},
         QStringLiteral("featheros-store")},
        {QStringLiteral("mail"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Mail")),
         {QStringLiteral("featheros-mail"), QStringLiteral("evolution-source-registry"), QStringLiteral("evolution-addressbook-factory")},
         QStringLiteral("featheros-mail")},
        {QStringLiteral("calendar"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Calendar")),
         {QStringLiteral("featheros-calendar"), QStringLiteral("featheros-mail"), QStringLiteral("evolution-calendar-factory")}, QStringLiteral("featheros-mail")},
        {QStringLiteral("remote"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Remote")), {QStringLiteral("featheros-remote")}, QStringLiteral("featheros-remote")},
        {QStringLiteral("pdf"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "PDF")), {QStringLiteral("featheros-pdf")}, QStringLiteral("featheros-pdf")},
        {QStringLiteral("notes"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Notes")), {QStringLiteral("featheros-notes")}, QStringLiteral("featheros-notes")},
        {QStringLiteral("capture"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Capture")), {QStringLiteral("featheros-capture"), QStringLiteral("featheros-screenshot")},
         QStringLiteral("featheros-capture")},
        {QStringLiteral("music"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Music")), {QStringLiteral("featheros-music")}, QStringLiteral("featheros-music")},
        {QStringLiteral("videos"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Videos")), {QStringLiteral("featheros-videos")}, QStringLiteral("featheros-videos")},
        {QStringLiteral("taskmanager"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Task Manager")), {QStringLiteral("featheros-taskmanager")}, QStringLiteral("featheros-taskmanager")},
        {QStringLiteral("terminal"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Terminal")), {QStringLiteral("featheros-terminal")}, QStringLiteral("featheros-terminal")},
        {QStringLiteral("office"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Write and Tables")), {QStringLiteral("soffice.bin"), QStringLiteral("oosplash")},
         QStringLiteral("featheros-office")},
        {QStringLiteral("windows"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Windows mode")),
         {QStringLiteral("featheros-winmode"), QStringLiteral("featheros-winmode-agent"), QStringLiteral("featheros-rdp"), QStringLiteral("wild-run"),
          QStringLiteral("featheros-appbridge")},
         QStringLiteral("featheros-winmode")},
        {QStringLiteral("desktop"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Desktop, Start and taskbar")),
         {QStringLiteral("plasmashell"), QStringLiteral("kwin_wayland"), QStringLiteral("ksmserver"), QStringLiteral("startplasma-wayland")},
         QStringLiteral("featheros-shell")},
        {QStringLiteral("signin"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Signing in and the lock screen")),
         {QStringLiteral("sddm"), QStringLiteral("sddm-greeter-qt6"), QStringLiteral("kscreenlocker_greet")}, QStringLiteral("featheros-branding")},
        {QStringLiteral("network"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Wi-Fi and network")),
         {QStringLiteral("NetworkManager"), QStringLiteral("wpa_supplicant"), QStringLiteral("nm-applet")}, {}},
        {QStringLiteral("bluetooth"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Bluetooth")), {QStringLiteral("bluetoothd")}, {}},
        {QStringLiteral("sound"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Sound")),
         {QStringLiteral("pipewire"), QStringLiteral("wireplumber"), QStringLiteral("pipewire-pulse")}, {}},
        {QStringLiteral("updates"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Updates")),
         {QStringLiteral("packagekitd"), QStringLiteral("unattended-upgrade"), QStringLiteral("apt"), QStringLiteral("apt-get"),
          QStringLiteral("featheros-store")},
         {}},
        {QStringLiteral("welcome"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Welcome")), {QStringLiteral("featheros-welcome")}, QStringLiteral("featheros-welcome")},
        {QStringLiteral("system"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Starting up, sleep or shutting down")), {}, {}},
        {QStringLiteral("other"), QStringLiteral(QT_TRANSLATE_NOOP("Parts", "Something else")), {}, {}},
    };
    return parts;
}

const Part &byId(const QString &id)
{
    for (const Part &part : all()) {
        if (part.id == id) {
            return part;
        }
    }
    return all().last();
}

bool known(const QString &id)
{
    for (const Part &part : all()) {
        if (part.id == id) {
            return true;
        }
    }
    return false;
}

const Part &byProgram(const QString &program)
{
    const QString name = QFileInfo(program).fileName();
    for (const Part &part : all()) {
        if (part.programs.contains(name)) {
            return part;
        }
    }
    return all().last();
}

QString shownName(const Part &part)
{
    return QCoreApplication::translate("Parts", part.name.toUtf8().constData());
}

QVariantList choices()
{
    QVariantList list;
    for (const Part &part : all()) {
        list.append(QVariantMap{{QStringLiteral("value"), part.id}, {QStringLiteral("text"), shownName(part)}});
    }
    return list;
}
}
