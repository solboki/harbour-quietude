#include "earbuds.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QQmlContext>
#include <QQuickView>
#include <QScopedPointer>
#include <QTextStream>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <sailfishapp.h>

#include <cstring>

// "--probe" reads the earbuds once and prints what they report, without
// opening the interface. Meant for checking the link from a terminal.
static int probe(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    Earbuds earbuds;
    earbuds.setReadOnly(true);
    earbuds.connectToDevice();
    QTimer::singleShot(6000, [&]() {
        QTextStream out(stdout);
        out << "connected: " << (earbuds.connected() ? "yes" : "no") << "\n"
            << "name: " << earbuds.name() << "\n"
            << "firmware: " << earbuds.firmware() << "\n"
            << "battery left/right/case: " << earbuds.batteryLeft() << " "
            << earbuds.batteryRight() << " " << earbuds.batteryCase() << "\n"
            << "mode: " << earbuds.mode() << "\n";
        foreach (const QVariant &mode, earbuds.modes()) {
            const QVariantMap map = mode.toMap();
            out << "  mode " << map.value("index").toInt() << ": "
                << map.value("name").toString() << "\n";
        }
        out << "equaliser bass/mid/treble: " << earbuds.bass() << " "
            << earbuds.mid() << " " << earbuds.treble()
            << " (range " << earbuds.eqMin() << " to " << earbuds.eqMax() << ")\n";
        foreach (const QVariant &button, earbuds.shortcutButtons()) {
            out << "shortcut " << button.toInt() << ": action "
                << earbuds.shortcutAction(button.toInt()) << ", accepted";
            foreach (const QVariant &action, earbuds.shortcutActions(button.toInt()))
                out << " " << action.toInt();
            out << "\n";
        }
        out << "favourite modes mask: " << earbuds.favouriteMask() << "\n";
        out << "sound settings known: " << (earbuds.audioKnown() ? "yes" : "no")
            << ", noise level " << earbuds.noiseLevel()
            << ", immersive audio " << earbuds.spatial() << "\n";
        out.flush();
        app.quit();
    });
    return app.exec();
}

int main(int argc, char *argv[])
{
    if (argc > 1 && strcmp(argv[1], "--probe") == 0)
        return probe(argc, argv);

    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    Earbuds earbuds;
    view->rootContext()->setContextProperty(QStringLiteral("earbuds"), &earbuds);
    // QUIETUDE_QML points at a main QML file to try the interface from the
    // source tree without installing the package.
    const QByteArray override = qgetenv("QUIETUDE_QML");
    view->setSource(override.isEmpty() ? SailfishApp::pathToMainQml()
                                       : QUrl::fromLocalFile(QString::fromLocal8Bit(override)));
    view->show();
    return app->exec();
}
