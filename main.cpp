#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QCoreApplication> // Often needed for basic application structure

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QGuiApplication guiApp(&app);

    QQmlApplicationEngine engine;

    // Load the main QML view
    const QUrl url(QStringLiteral("qrc:/qml/MainView.qml"));

    // Note: In a real project, you would typically use a resource file (qrc:/...) 
    // for easier deployment, but for simplicity with basic file loading:
    // We'll load from the file system path.
    url.setFile(QStringLiteral("qml/MainView.qml"));
    
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
        &app, []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);
    engine.load(url);

    return app.exec();
}