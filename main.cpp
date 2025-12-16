#include "WebGraphApp.h"
#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    WebGraphApp window;
    window.show();

    return app.exec();
}
