#include <QApplication>
#include <QLabel>
#include <qapplication.h>

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "linuxfb:fb=/dev/fb0");

    QApplication app(argc, argv);
    QLabel label("Hello,World");
    label.show();
    return app.exec();
}