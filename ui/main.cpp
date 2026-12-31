#include "TriShot.hpp"
#include <QTextCodec>
#include <bb/cascades/AbstractPane>
#include <bb/cascades/Application>
#include <bb/cascades/QmlDocument>
using namespace bb::cascades;

Q_DECL_EXPORT int main(int argc, char **argv)
{
    QTextCodec::setCodecForCStrings(QTextCodec::codecForName("UTF-8"));
    Application app(argc, argv);
    TriShot *shot = new TriShot(&app);
    QmlDocument *qml = QmlDocument::create("asset:///main.qml").parent(&app);
    qml->setContextProperty("shot", shot);
    app.setScene(qml->createRootObject<AbstractPane>());
    return Application::exec();
}
