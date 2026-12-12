// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "markers.hpp"
#include "paint.hpp"
#include <functional>
#include <QScrollBar>
namespace nr::ui {
class Slices final:public QWidget{
    const Deck& d;
    bool natural;
    int start=0,visible=0,drag=-1;
    int x0=0,rawTarget=0,preview=0;
    QScrollBar* scroll;
    QPixmap wave;
    void paintEvent(QPaintEvent*)override;
    void mousePressEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
    void mouseDoubleClickEvent(QMouseEvent*)override;
    void wheelEvent(QWheelEvent*)override;
    void keyPressEvent(QKeyEvent*)override;
    void cache();
    int toFrame(int x)const;
    int hit(int x)const;
    void scrollTo(int x);
public:
    int selected=0;
    std::function<void()> changed,erase;
    std::function<void(int)> play,split;
    std::function<void(int,int)> moved;
    Slices(const Deck& deck,bool b,QScrollBar* track);
    void cancel();
    void zoom(double factor,int focus=-1);
    void select(int index,bool reveal=true);
    int toX(int frame)const;
};
}
