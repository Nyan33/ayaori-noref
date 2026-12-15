// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "host.hpp"
#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QDial>
#include <QLabel>
#include <QMainWindow>
#include <QPushButton>
#include <QTest>
#include <QThread>
#include <QTimer>
#include <iostream>

namespace nrt {
inline void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
inline void flush(){qApp->sendPostedEvents(nullptr,QEvent::DeferredDelete);qApp->processEvents();}
struct Surface {
    QMainWindow& w;
    template<class T=QPushButton> T* control(QString id){
        auto item=w.findChild<T*>(id);
        check(item && item->isVisible(),qPrintable("No visible control: "+id));return item;
    }
    void click(QString id){
        auto b=control(id);check(b->isEnabled(),qPrintable("Disabled control: "+id));
        QTest::mouseClick(b,Qt::LeftButton);flush();
    }
    void wait(){
        check(QTest::qWaitFor([this]{return w.centralWidget()->isEnabled();},30000),"Render timed out");flush();
    }
    void snap(QString path){
        flush();
        check(w.grab().save(path),"No screenshot");
    }
    void layout(){
        for(auto size:{QSize(870,640),QSize(1180,772)}){
            w.resize(size);flush();
            check(w.size()==size,"Layout grew past the available area");
            for(auto* item:w.findChildren<QWidget*>()){
                if(!item->isVisible()||item->window()!=&w)continue;
                if(!qobject_cast<QAbstractButton*>(item)&&!qobject_cast<QComboBox*>(item)&&
                   !qobject_cast<QAbstractSpinBox*>(item)&&!qobject_cast<QDial*>(item)&&
                   item->objectName()!="slices"&&item->objectName()!="piano")continue;
                QRect r(item->mapTo(&w,QPoint()),item->size());
                check(w.rect().contains(r)&&r.width()>=14&&r.height()>=14,
                      qPrintable("Clipped control: "+item->objectName()));
            }
        }
    }
};
}
