#include <QGuiApplication>
#include <QQmlApplicationEngine>


int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
  
    QQmlApplicationEngine engine;

    // Load the main QML view
    const QUrl url(QStringLiteral("qml/main.qml"));
    
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QGuiApplication::exit(-1); }, Qt::QueuedConnection);

    engine.load(url);

    return app.exec();
}