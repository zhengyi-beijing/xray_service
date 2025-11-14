#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include "RayClientBackend.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    
    qmlRegisterType<RayClientBackend>("com.xray", 1, 0, "RayClientBackend");

    QQmlApplicationEngine engine;
    engine.load(QUrl(QStringLiteral("qrc:/main.qml")));

    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
