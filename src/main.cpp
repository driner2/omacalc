#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml/qqml.h>
#include <QQmlError>
#include <QQuickStyle>
#include <QUrl>
#include <QWindow>
#include <QFile>

#include "backend.h"
#include "chemistry.h"
#include "graphtheory.h"
#include "graphview.h"
#include "mathtools.h"
#include "programmer.h"
#include "sceneview.h"
#include "sciences.h"
#include "systemtheme.h"
#include "translator.h"
#include "units.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("omacalc"));
    app.setDesktopFileName(QStringLiteral("omacalc"));
    app.setWindowIcon(QIcon::fromTheme(QStringLiteral("omacalc")));

    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/iAWriterMonoS-Regular.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/iAWriterMonoS-Bold.ttf"));
    app.setOrganizationName(QStringLiteral("Omacom"));
    app.setOrganizationDomain(QStringLiteral("omacom.io"));

    QQuickStyle::setStyle(QStringLiteral("Material"));

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    translator.setOverride(Translator::savedOverride());
    app.installTranslator(&translator);

    Backend backend(&app);
    SystemTheme systemTheme(&app);
    backend.setDarkMode(systemTheme.darkMode());
    QObject::connect(&systemTheme, &SystemTheme::darkModeChanged, &backend,
                     &Backend::setDarkMode);

    // Carry the desktop's text scale into the default font so the chrome that
    // inherits it (menus, dialogs) grows along with the keypad.
    const QFont interfaceFont(QStringLiteral("iA Writer Mono S"));
    const qreal basePointSize = interfaceFont.pointSizeF() > 0
        ? interfaceFont.pointSizeF()
        : app.font().pointSizeF();
    const auto applyInterfaceFont = [&app, interfaceFont, basePointSize](qreal textScale) {
        QFont scaled = interfaceFont;
        scaled.setPointSizeF(basePointSize * textScale);
        app.setFont(scaled);
    };
    applyInterfaceFont(systemTheme.textScale());

    backend.setTextScale(systemTheme.textScale());
    QObject::connect(&systemTheme, &SystemTheme::textScaleChanged, &backend,
                     [&backend, applyInterfaceFont](qreal textScale) {
        applyInterfaceFont(textScale);
        backend.setTextScale(textScale);
    });

    // Declared before the engine so it outlives it: locals are destroyed in
    // reverse order, and the engine's bindings still call it while tearing down.
    MathTools mathTools(&app);
    Programmer programmer(&app);
    UnitConverter unitConverter(&app);
    Sciences sciences(&app);
    Chemistry chemistry(&app);
    GraphLab graphLab(&app);

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    // The display is C++ text ("Error"), which retranslate() doesn't reach.
    QObject::connect(&translator, &Translator::changed, &backend, &Backend::calculationChanged);
    QObject::connect(&engine, &QQmlApplicationEngine::warnings, &app,
                     [](const QList<QQmlError> &warnings) {
        for (const QQmlError &warning : warnings)
            qWarning().noquote() << warning.toString();
    });
    engine.rootContext()->setContextProperty(QStringLiteral("backend"), &backend);
    engine.rootContext()->setContextProperty(QStringLiteral("mathTools"), &mathTools);
    engine.rootContext()->setContextProperty(QStringLiteral("programmer"), &programmer);
    engine.rootContext()->setContextProperty(QStringLiteral("unitConverter"), &unitConverter);
    engine.rootContext()->setContextProperty(QStringLiteral("translator"), &translator);
    engine.rootContext()->setContextProperty(QStringLiteral("sciences"), &sciences);
    engine.rootContext()->setContextProperty(QStringLiteral("chemistry"), &chemistry);
    engine.rootContext()->setContextProperty(QStringLiteral("graphLab"), &graphLab);
    qmlRegisterType<GraphView>("Omacalc", 1, 0, "GraphView");
    qmlRegisterType<SceneView>("Omacalc", 1, 0, "SceneView");

    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty()) {
        qCritical() << "Could not load the Omacalc interface; resource available:"
                    << QFile::exists(QStringLiteral(":/Main.qml"));
        return -1;
    }

    return app.exec();
}
