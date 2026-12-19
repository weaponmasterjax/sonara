#include <QApplication>
#include <QTimer>
#include "mainwindow.h"
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("sonara");
    app.setOrganizationName("sonara");
    app.setApplicationDisplayName("Sonara");
    MainWindow w;
    w.show();
    // Developer aid: `sonara --shot out.png` saves a screenshot after 4 s and exits.
    const QStringList a = app.arguments();
    if (int i = a.indexOf("--shot"); i >= 0 && i + 1 < a.size()) {
        QTimer::singleShot(4000, &app, [&w, path = a[i + 1], &app] { w.grab().save(path); app.quit(); });
    }
    return app.exec();
}
