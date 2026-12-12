// SPDX-License-Identifier: AGPL-3.0-only
#include "studio.hpp"
#include <QScreen>
#include <QStandardPaths>
#include <QDir>
#include <QLocale>
int main(int argc,char** argv){
    QLocale::setDefault(QLocale(QLocale::English,QLocale::UnitedStates));
    QApplication app(argc,argv);
    app.setApplicationName("NoRef");app.setOrganizationName("Ayaori");
    nr::ui::style(app);
    const auto args=app.arguments();
#ifdef NOREF_TEST
    if(args.value(1)=="--smoke")return nr::ui::uiTest(args.value(2));
#endif
    nr::ui::Studio w(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)+"/Presets");
    w.resize(QSize(1180,720).boundedTo(app.primaryScreen()->availableSize()-QSize(40,70)));
    w.show();
    return app.exec();
}
