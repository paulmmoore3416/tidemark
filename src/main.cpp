// Tidemark — a local-first journal and scheduler for Omarchy and Debian.

#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTextStream>
#include <QUrl>

#include "backend.h"
#include "cli.h"
#include "core.h"
#include "theme.h"
#include "translator.h"

#ifndef TIDEMARK_VERSION
#define TIDEMARK_VERSION "1.0.0"
#endif

int main(int argc, char *argv[]) {
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    const QString command = args.value(0);

    // Commands run without a display, so scripts, status bars and agents can
    // use them over SSH or from a systemd unit.
    if (Cli::handles(command)) {
        QCoreApplication app(argc, argv);
        app.setApplicationName("tidemark");
        app.setApplicationVersion(TIDEMARK_VERSION);
        return Cli::run(args);
    }
    if (!command.isEmpty() && command != "open" && command != "capture") {
        QTextStream(stderr) << "Unknown command: " << command << "\n\n";
        QCoreApplication app(argc, argv);
        app.setApplicationVersion(TIDEMARK_VERSION);
        QTextStream(stderr) << Cli::usage();
        return 1;
    }
    const bool capture = command == "capture";

    QGuiApplication app(argc, argv);
    app.setApplicationName("tidemark");
    app.setOrganizationName("tidemark");
    app.setApplicationVersion(TIDEMARK_VERSION);
    // The capture window has its own app id so a Hyprland rule can float it.
    app.setDesktopFileName(capture ? "tidemark-capture" : "tidemark");
    app.setWindowIcon(QIcon::fromTheme("tidemark"));
    QQuickStyle::setStyle("Material");

    Translator translator;
    app.installTranslator(&translator);
    Theme theme;

    Core core;
    QString error;
    if (!core.open(&error)) {
        QTextStream(stderr) << error << "\n";
        return 1;
    }
    Backend backend(&core);
    if (!capture)
        backend.startServices();

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl(capture ? "qrc:/qml/Capture.qml" : "qrc:/qml/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
