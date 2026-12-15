// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <QApplication>
#include <QComboBox>
#include <QPainter>
#include <QPushButton>
#include <QWidget>
#include <QFrame>
#include <QDial>
#include <QLabel>

namespace nr::ui {
inline const QColor ink("#0c1012"), sky("#94e8dc"), pink("#ff705e"),
    butter("#ffc36c"), white("#eeeae4"), dim("#b7bdc0"), plum("#2e3337");
enum class Glyph {Open,Save,New,Play,Stop,Mic,Repeat,Export,Back,Undo,Redo,Settings,Trash,Next};
void style(QApplication&);
void style(QWidget&);
QIcon icon(Glyph g,QColor color=white);
QFont font(int size,int weight=700,bool italic=false);
QPushButton* button(QString id,QString text,QString hint="",QString role="");
QPushButton* glyph(QString id,Glyph g,QString hint,QString role="");
QLabel* label(QString text,int size=14,QColor color=white,int weight=600);
void logo(QPainter&,QRectF);
void panel(QPainter& p,QRectF r,bool flat=false);
void screen(QPainter& p,QRectF r);
// Keep the drop-down affordance visible even when the host uses a dark style.
class Selector final:public QComboBox {
    void paintEvent(QPaintEvent*)override;
};
class Plate final:public QFrame{
public:
    void paintEvent(QPaintEvent*)override;
};
class Logo final:public QWidget{
public:
    Logo(){setFixedSize(152,63);}
    void paintEvent(QPaintEvent*)override{QPainter p(this);logo(p,rect());}
};
class Backdrop final:public QWidget{
public:
    void paintEvent(QPaintEvent*)override;
};
class Encoder final:public QDial{
    int resetTo;
    QPoint start;
    int original=0;
    bool held=false;
    void paintEvent(QPaintEvent*)override;
    void mousePressEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
    void mouseDoubleClickEvent(QMouseEvent*)override;
public:
    QSize sizeHint()const override{return {142,142};}
    Encoder(QString id,QString name,int lo,int hi,int value,int reset);
};
}
