// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "session.hpp"
#include "markers.hpp"
#include "paint.hpp"
#include "audio.hpp"
#include <QMainWindow>
#include <QThreadPool>
#include <QComboBox>
#include <QVBoxLayout>
#include <QCloseEvent>

namespace nr::ui {
class Monitor final : public QWidget{
public:
    Wave audio;Pitch pitch;bool freeTime=false;
    const Capture* live=nullptr;
    Monitor(){setMinimumHeight(140);setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);}
    void paintEvent(QPaintEvent*)override;
};
class Studio final : public QMainWindow {
    friend class PlaybackPanel;
    friend struct FixturePort;
    // Hosted drafts have no implicit directory. Keep each render pool inside
    // the editor lifetime: a host can unload this module after destroy().
    const bool hosted;
    uint64_t windowEpoch=0;
    QThreadPool jobs;
    std::function<void()> syncPanel;
    QString root,path;bool dirty=false;
    Session song;
    Port sound;
    enum class Mode {Voice,Scale,A,B};
    Mode mode=Mode::Voice;
    std::array<QPushButton*,4> tabs{};
    std::array<History,2> cuts{History(false),History(true)};
    void resetCuts(){for(auto& c:cuts)c.clear();}
    QVBoxLayout* console(Mode);
    void updateTabs();
    void scale();
    void deck(bool natural,int selectedRegion=0);
    struct FreeRec {
        Monitor* trace=nullptr;
        QComboBox *name=nullptr,*delivery=nullptr;
        QLabel *elapsed=nullptr;
        QPushButton *record=nullptr,*cancel=nullptr,*back=nullptr;
    } extra;
    void exportDialog(bool natural);
    void recordB();
    void keepB(Wave take);
    void updateB();
    bool confirmRebuild();
    bool rendering=false,tuned=false;
    void transform(QString message,std::function<Session(Session)> run,std::function<void()> complete,bool commit=true);
    void centerTakes();
    int selected=0;
    int recording=-1;
    struct Mic {
        Monitor* trace=nullptr;
        std::array<QPushButton*,5> choose{},raw{};
        std::array<QLabel*,5> length{};
        QLabel *which=nullptr,*seconds=nullptr,*help=nullptr;
        QPushButton *record=nullptr,*stop=nullptr,*center=nullptr,*listen=nullptr;
    } mic;
    void updateMic();
    void armVowel();
    void captured(Wave);
    void changed();
    void halt();
    QComboBox *presets;
    QVBoxLayout* page;
    QLabel* status;
    QPushButton *saveButton,*saveAsButton;
    void refreshList();
    bool leave();
    void create();
    void open(QString,bool ask=true);
    bool write();
    bool saveAs();
    void home();
    void closer();
    void edit();
    void keyPressEvent(QKeyEvent*)override;
    void closeEvent(QCloseEvent*)override;
    void hideEvent(QHideEvent*)override;
public:
    explicit Studio(QString presetDir,bool simulate=false,bool embedded=false);
    ~Studio() override;
    void notice(QString text,bool fail=false);
    const Session& session()const{return song;}
    QString file()const{return path;}
};
#ifdef NOREF_TEST
int uiTest(QString dir);
#endif
}
