#include <QApplication>
#include "slavemainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("ModbusSlaveTool");
    SlaveMainWindow w;
    w.show();
    return app.exec();
}
