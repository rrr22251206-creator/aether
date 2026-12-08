#include "Diagnostics.h"
#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>
#include <QTimer>

#include <string>

int main(int argc, char** argv)
{
    bool smoke = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--smoke")
            smoke = true;
    }

    if (smoke) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
        qputenv("QT_PLUGIN_PATH", "C:/Qt/5.9.9/mingw53_32/plugins");
    } else {
        QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
        QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
    }

    QApplication app(argc, argv);
    app.setApplicationName("Aether");
    app.setOrganizationName("Aether");
    aether::applyTheme(app);

    aether::TestReport report = aether::runAll();
    aether::MainWindow window(report, smoke);
    window.resize(1360, 860);
    window.show();
    if (smoke)
        QTimer::singleShot(0, &window, [&window]() { window.runSmoke(); });
    return app.exec();
}
