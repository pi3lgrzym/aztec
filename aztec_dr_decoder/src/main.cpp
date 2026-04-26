#include "MainWindow.h"

#include <QApplication>
#include <QLocale>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("AztecDR");
    QApplication::setOrganizationName("AztecDR");
    QApplication::setApplicationDisplayName("Dekoder Aztec - Polski Dowod Rejestracyjny");

    MainWindow w;
    w.show();
    return app.exec();
}
