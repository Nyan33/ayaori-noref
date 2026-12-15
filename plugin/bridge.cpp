// SPDX-License-Identifier: AGPL-3.0-only
#include "bridge.hpp"
#include "transfer.hpp"
#include <QDoubleSpinBox>
#include <QScopedValueRollback>
#include <QScreen>
#include <QSignalBlocker>
#include <cmath>

namespace nr::ui {
class PlaybackPanel final:public QObject {
    Studio& w;
    AyEditorHostV1 host;
    Transfer transfer;
    QTimer poll;
    bool busy=false;
    QLabel* bankLabel=nullptr;
    QPushButton *choose=nullptr,*apply=nullptr,*refresh=nullptr,*edit=nullptr;
    QWidget* controls=nullptr;
    QComboBox* trigger=nullptr;
    QDoubleSpinBox *out=nullptr,*release=nullptr,*page=nullptr;

    void updateBank(){
        if(!transfer.available())return;
        // The microphone refreshes its meter every 12 ms. Do not query
        // Studio or rebuild labels on every audio chunk.
        if(w.sound.capture.active()){
            refresh->setEnabled(false);choose->setEnabled(false);
            edit->setEnabled(false);apply->setEnabled(false);
            return;
        }
        const bool synced=!busy&&transfer.current();
        const bool free=!w.rendering&&!busy;
        const bool useB=w.mode==Studio::Mode::B;
        const bool hasDeck=useB?(w.song.b.audio&&!w.extra.trace):(w.mode==Studio::Mode::A&&w.song.a.audio);
        // Studio cannot commit playback changes while the bank is missing.
        // Leave the local deck editable and make the required relink clear.
        controls->setEnabled(!transfer.missing());
        bankLabel->setText(busy?"Working…":synced?transfer.label():"Bank changed");
        bankLabel->setToolTip(synced?"Bank on this track. Draft edits are applied only with Apply.":"Refresh to review the current track bank.");
        refresh->setEnabled(free);
        choose->setEnabled(free&&synced);
        choose->setText(transfer.missing()?"Relink .nrb":"Load .nrb");
        choose->setAccessibleName(choose->text());
        edit->setEnabled(free&&synced&&transfer.ready());
        apply->setText(hasDeck?(useB?"Apply B":"Apply A"):"Apply");
        apply->setAccessibleName(apply->text());
        apply->setEnabled(free&&synced&&transfer.editable()&&hasDeck);
    }
    void chooseBank(){
        if(busy||w.rendering||w.sound.capture.active())return;
        w.halt();
        int result;
        {
            QScopedValueRollback guard(busy,true);
            updateBank();result=transfer.choose();
        }
        updateBank();
        if(result==1)w.notice("Bank loaded on this track. Edit bank opens a copy of the slices.");
        else if(result<0)w.notice("Bank not loaded. Check the file or refresh the track.",true);
        else w.notice("Cancelled. The track bank is unchanged.");
    }
    void editBank()try{
        if(busy||w.rendering||w.sound.capture.active()||!w.leave())return;
        // Take an immutable copy on the UI thread, never a path or a DSP handle.
        auto source=transfer.read();
        auto draft=std::make_shared<Session>();
        w.transform("Checking the bank and reading its slices…",
            [source=std::move(source),draft](Session s){
                *draft=source.decode();return s;
            },[this,draft]{
                if(!transfer.current()){
                    w.notice("The track changed. Refresh and retry. Your draft was kept.",true);
                    updateBank();return;
                }
                w.closer();w.song=std::move(*draft);w.path.clear();w.dirty=false;
                w.selected=0;w.resetCuts();w.setWindowTitle("NoRef   /   "+w.song.name);
                w.refreshList();w.deck(bool(w.song.b.audio));
                w.notice("Editing a copy of the slices. Original takes are only in the .noref project.");
            },false);
    }catch(const std::exception& e){w.notice(e.what(),true);updateBank();}
    void applyBank(){
        if(busy||w.rendering||w.sound.capture.active()||!transfer.editable()||!transfer.current()){
            w.notice("Refresh the track before applying a bank.",true);updateBank();return;
        }
        const bool useB=w.mode==Studio::Mode::B;
        if(useB?(!w.song.b.audio||w.extra.trace):(w.mode!=Studio::Mode::A||!w.song.a.audio))return;
        auto replacement=std::make_shared<Playback>();
        w.transform("Preparing this deck for Studio…",
            [replacement,useB](Session s){
                *replacement=Playback::encode(s,useB);return s;
            },[this,replacement,useB]{
                bool ok;
                {
                    QScopedValueRollback guard(busy,true);
                    updateBank();ok=transfer.apply(*replacement);
                }
                updateBank();
                if(ok)w.notice(QString("Deck %1 applied to this track. Save .noref separately to keep the draft.").arg(useB?"B":"A"));
                else w.notice("Could not confirm Apply. Refresh the track and check the bank. Your draft was kept.",true);
            },false);
    }
    bool read(uint32_t id,float& value) const {
        return host.read(host.context,id,&value)==1 && std::isfinite(value);
    }
    void commit(uint32_t id,float value){
        if(!w.isVisible()||w.rendering||busy)return;
        float old=0;
        const bool fresh=transfer.current();
        bool ok=read(id,old);
        if(ok && old!=value){
            QScopedValueRollback guard(busy,true);
            ok=host.edit(host.context,AY_EDIT_BEGIN,id,old)==1;
            if(ok){
                ok=host.edit(host.context,AY_EDIT_SET,id,value)==1;
                if(ok)ok=host.edit(host.context,AY_EDIT_END,id,value)==1;
                else host.edit(host.context,AY_EDIT_CANCEL,id,old);
            }
            // An acknowledged gesture advances the revision. Never refresh
            // a previously stale bank on behalf of an unrelated change.
            if(ok && fresh)transfer.refresh();
        }
        if(!ok)w.notice("Playback setting was not accepted.",true);
        updateValues(true);updateBank();
    }
    void updateValues(bool force=false){
        if(busy)return;
        auto sync=[&](uint32_t id,QDoubleSpinBox* field){
            if(!force&&field->hasFocus())return;
            float v=0;QSignalBlocker guard(field);
            bool ok=read(id,v)&&v>=field->minimum()&&v<=field->maximum();
            field->setEnabled(ok);if(ok)field->setValue(v);
        };
        sync(7101,out);sync(7103,release);sync(7104,page);
        float v=0;QSignalBlocker guard(trigger);
        bool ok=read(7102,v)&&(v==0||v==1);
        trigger->setEnabled(ok);if(ok)trigger->setCurrentIndex(int(v));
    }
    QDoubleSpinBox* scalar(QHBoxLayout* row,const char* name,uint32_t id,double lo,double hi,int decimals,double step){
        auto field=new QDoubleSpinBox;field->setFont(ui::font(14,650));
        field->setAccessibleName(name);field->setObjectName("host"+QString::number(id));
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setAlignment(Qt::AlignCenter);field->setKeyboardTracking(false);
        field->setDecimals(decimals);field->setRange(lo,hi);field->setSingleStep(step);field->setFixedWidth(88);
        auto title=label(name,12,dim);title->setBuddy(field);row->addWidget(title);row->addWidget(field);
        connect(field,&QDoubleSpinBox::valueChanged,this,[this,id](double v){commit(id,float(v));});
        return field;
    }
public:
    PlaybackPanel(Studio& window,const AyEditorHostV1& h,const AyEditorBankV1* service)
        :QObject(&window),w(window),host(h),transfer(service){
        host.asset=nullptr;host.assetBytes=0;
        auto main=static_cast<QVBoxLayout*>(w.centralWidget()->layout());
        auto plate=new Plate;plate->setObjectName("studioPlayback");
        main->insertWidget(1,plate);
        auto column=new QVBoxLayout(plate);column->setContentsMargins(21,6,21,6);column->setSpacing(6);
        auto row=new QHBoxLayout;column->addLayout(row);row->setSpacing(7);
        row->addWidget(label("TRACK",11,dim,800));
        bankLabel=label(transfer.label(),13,sky);bankLabel->setObjectName("trackBank");
        row->addWidget(bankLabel);row->addStretch();
        if(transfer.available()){
            refresh=glyph("bankRefresh",Glyph::Repeat,"Refresh the track bank without changing this draft");
            choose=button("bankChoose","Load .nrb","Choose a playback bank in Studio");
            edit=button("bankEdit","Edit bank","Edit a copy of the active bank. Original takes are not stored in .nrb.");
            apply=button("bankApply","Apply","Put the open deck on this track. Does not save the .noref project.","primary");
            row->addWidget(refresh);row->addWidget(choose);row->addWidget(edit);row->addWidget(apply);row->addSpacing(8);
            connect(choose,&QPushButton::clicked,this,[this]{chooseBank();});
            connect(edit,&QPushButton::clicked,this,[this]{editBank();});
            connect(apply,&QPushButton::clicked,this,[this]{applyBank();});
            connect(refresh,&QPushButton::clicked,this,[this]{
                bool ok=transfer.refresh();updateBank();
                w.notice(ok?"Track refreshed. Your editable draft is unchanged.":"This track is not available.",!ok);
            });
        }
        auto toggle=button("playback","Playback","Show the track's playback settings");
        toggle->setCheckable(true);toggle->setMinimumWidth(128);row->addWidget(toggle);
        controls=new QWidget;column->addWidget(controls);
        auto fields=new QHBoxLayout(controls);fields->setContentsMargins(0,0,0,0);fields->setSpacing(8);
        out=scalar(fields,"Output",7101,0,1,3,.01);
        trigger=new Selector;trigger->setObjectName("host7102");trigger->setAccessibleName("Trigger");
        trigger->setFont(ui::font(14,650));trigger->addItems({"Gate","One-shot"});trigger->setMinimumWidth(125);
        fields->addWidget(label("Trigger",12,dim));fields->addWidget(trigger);
        connect(trigger,&QComboBox::activated,this,[this](int n){commit(7102,float(n));});
        release=scalar(fields,"Release (ms)",7103,.5,150,1,.5);
        page=scalar(fields,"Deck B page",7104,1,128,0,1);
        fields->addStretch();controls->hide();
        connect(toggle,&QPushButton::toggled,this,[this](bool on){controls->setVisible(on);if(on)updateValues(true);});
        w.syncPanel=[this]{updateBank();};
        updateBank();
        connect(&poll,&QTimer::timeout,this,[this]{
            if(!busy && w.isVisible() && !w.rendering && !w.sound.capture.active()){
                updateBank();if(controls->isVisible())updateValues();
            }
        });
        poll.start(300);
    }
};
std::unique_ptr<Studio> hostedWindow(const AyEditorHostV1& h,const AyEditorBankV1* service,bool simulate) {
    auto w=std::make_unique<Studio>(QString(),simulate,true);
    w->setAttribute(Qt::WA_QuitOnClose,false);
    new PlaybackPanel(*w,h,service);
    auto size=QSize(1180,772);
    if(auto screen=QApplication::primaryScreen())size=size.boundedTo(screen->availableSize()-QSize(40,70));
    w->resize(size);
    return w;
}
} // namespace nr::ui
