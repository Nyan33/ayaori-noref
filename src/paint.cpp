// SPDX-License-Identifier: AGPL-3.0-only
#include "paint.hpp"
#include <QPainterPath>
#include <QStyleFactory>
#include <QMouseEvent>
#include <numbers>
#include <cmath>

namespace nr::ui {
QFont font(int size,int weight,bool italic){
    QFont f;f.setFamilies({"DejaVu Sans","Segoe UI","Noto Sans"});
    f.setPixelSize(size);f.setWeight(QFont::Weight(weight));f.setItalic(italic);return f;
}
template<class Target> static void finishStyle(Target& app){
    app.setFont(font(14,500));
    QPalette pal;
    pal.setColor(QPalette::Window,plum);pal.setColor(QPalette::WindowText,white);
    pal.setColor(QPalette::Base,ink);pal.setColor(QPalette::Text,white);
    pal.setColor(QPalette::Button,plum);pal.setColor(QPalette::ButtonText,white);
    pal.setColor(QPalette::Highlight,sky);pal.setColor(QPalette::HighlightedText,ink);
    app.setPalette(pal);
    app.setStyleSheet(R"(
        QLabel { background:transparent; }
        QComboBox,QSpinBox,QDoubleSpinBox,QLineEdit {
          color:#d5e5e0;
          background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #090e10,stop:.15 #131b1c,stop:1 #141a1d);
          border:2px solid #111416; border-top-color:#070b0c; border-bottom-color:#51595b;
          padding:6px; border-radius:5px;min-height:20px;selection-background-color:#83c1be;selection-color:#101415;
        }
        QComboBox::drop-down {width:23px;border:0;border-left:1px solid #293033;}
        QComboBox::down-arrow { image:none; }
        QScrollBar#regions:horizontal { background:#151b1c; border-radius:5px; height:12px; }
        QScrollBar#regions::handle:horizontal { background:#53666a; min-width:28px; border:1px solid #293638; border-radius:5px; }
        QScrollBar#regions::handle:horizontal:hover { background:#7ab9b2; }
        QScrollBar#regions::add-line:horizontal,QScrollBar#regions::sub-line:horizontal { width:0; }
        QScrollBar#regions::add-page:horizontal,QScrollBar#regions::sub-page:horizontal { background:transparent; }
        QComboBox#presets { font-size:15px; font-weight:600; padding-left:13px; }
        QComboBox QAbstractItemView {background:#232a2d;outline:none;
          selection-background-color:#9edfd4;selection-color:#14181a; border:2px solid #0a0c0d; padding:4px;}
        QComboBox QAbstractItemView::item { min-height:30px; padding-left:8px; }
        QMenu { background:#272d30; color:#f1ece5; border:1px solid #0b1113; padding:5px; }
        QMenu::item {padding:8px 18px;} QMenu::item:selected {background:#a3eadd;color:#131619;}
        QToolTip {color:#121516;background:#e8e5de;border:1px solid #141516;padding:3px 6px;}
    )");
}
void style(QApplication& app){
    app.setStyle(QStyleFactory::create("Fusion"));
    finishStyle(app);
}
void style(QWidget& window){
    // Never set the host application's style, font, palette or default locale.
    finishStyle(window);
}
void Selector::paintEvent(QPaintEvent* event){
    QComboBox::paintEvent(event);
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(isEnabled()?sky:dim,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    const auto center=QPointF(layoutDirection()==Qt::RightToLeft?13:width()-13,height()/2.);
    p.drawPolyline(QPolygonF{center+QPointF(-4,-2),center+QPointF(0,2),center+QPointF(4,-2)});
}
namespace {
void face(QPainter& p,QRectF r,QColor hi,QColor lo,QColor outline,double radius=4){
    QLinearGradient g(r.topLeft(),r.bottomLeft());g.setColorAt(0,hi);g.setColorAt(1,lo);
    p.setBrush(g);p.setPen(QPen(outline,1));p.drawRoundedRect(r,radius,radius);
}
class Key final:public QPushButton{
public:
    explicit Key(QString text):QPushButton(text){setFont(ui::font(14,650));}
    QSize sizeHint()const override{
        int sz=fontMetrics().horizontalAdvance(text())+(icon().isNull()?0:iconSize().width()+(text().isEmpty()?0:8));
        return {sz+32,42};
    }
    void paintEvent(QPaintEvent*)override{
        QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
        const auto role=property("role").toString();
        bool lit=isChecked(),down=isDown(),enabled=isEnabled();
        bool color=(role=="record"||role=="primary"||role=="yellow")&&enabled;
        QColor base=role=="record"?QColor("#da5a41"):role=="primary"?QColor("#c3dcd7"):
                    role=="yellow"?QColor("#e9b569"):QColor("#4d5356");
        if(!enabled)base=QColor("#34393c");
        else if(lit)base=QColor("#353d40");
        if(underMouse()&&enabled&&!down)base=base.lighter(109);
        QRectF a=QRectF(rect()).adjusted(1.5,1.5,-1.5,-1.5);
        face(p,a.translated(0,1),QColor("#1a1e20"),QColor("#16191b"),QColor("#5a6162"),6);
        face(p,a,QColor("#06090b"),QColor("#111517"),QColor("#080b0c"),6);
        a.adjust(2,2, -2,-2);
        face(p,a,base.darker(185),base.darker(198),QColor("#0a0e10"));
        a.adjust(0,down?2.:0.,0,down?0.:-3.);
        face(p,a,base.lighter(down?96:116),base.darker(down?116:111),base.darker(145));
        face(p,a.adjusted(.8,.8,-.8,-.8),base.lighter(down?100:111),base.darker(106),QColor(255,255,255,15));
        p.setPen(QPen(QColor(255,255,255,down?22:76),1));
        p.drawLine(a.topLeft()+QPointF(4,1),a.topRight()+QPointF(-4,1));
        const int space=isCheckable()?13:0;
        const int iw=icon().isNull()?0:iconSize().width();
        const int gap=iw>0&&!text().isEmpty()?7:0;
        int tw=std::min(int(a.width()-iw-gap-space-6),fontMetrics().horizontalAdvance(text())+2);
        int x=qRound(a.center().x()-(std::max(tw,0)+gap+iw+space)/2.);
        const auto center=a.center().y()+.4;
        if(isCheckable()){
            QPointF t(x+3.5,center);
            if(lit&&enabled){
                QRadialGradient light(t,10);light.setColorAt(0,QColor(255,182,85,110));light.setColorAt(1,Qt::transparent);
                p.setPen(Qt::NoPen);p.setBrush(light);p.drawEllipse(t,10,10);
            }
            p.setPen(QPen(QColor("#161c1d"),1.2));p.setBrush(lit&&enabled?butter:QColor("#24292b"));
            p.drawEllipse(t,3.8,3.8);x+=space;
        }
        if(iw>0){
            icon().paint(&p,QRect(x,qRound(center-iw*.5),iw,iw),Qt::AlignCenter,enabled?QIcon::Normal:QIcon::Disabled);
            x+=iw+gap;
        }
        if(tw>0){
            QRectF r(x,a.top(),tw,a.height());
            auto title=fontMetrics().elidedText(text(),Qt::ElideRight,tw);
            p.setPen(color?QColor(255,255,255,72):QColor(0,0,0,165));p.drawText(r.translated(0,1),Qt::AlignCenter,title);
            p.setPen(enabled?(color?ink:lit?butter:white):QColor("#929a9c"));p.drawText(r,Qt::AlignCenter,title);
        }
        if(hasFocus()&&focusPolicy()!=Qt::NoFocus&&focusWidget()==this&&testAttribute(Qt::WA_KeyboardFocusChange)){
            p.setBrush(Qt::NoBrush);p.setPen(QPen(butter,1));p.drawRoundedRect(a,4,4);
        }
    }
};
}
QIcon icon(Glyph g,QColor color){
    QPixmap pm(64,64);pm.fill(Qt::transparent);
    QPainter p(&pm);p.scale(64./24,64./24);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(color,2.1,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    switch(g){
    case Glyph::Open:
        p.drawPolyline(QPolygonF{{2,18},{2,5},{9,5},{11,8},{20,8},{20,10}});
        p.drawPolygon(QPolygonF{{2,19},{5,10},{22,10},{19,19}});break;
    case Glyph::Save:p.drawPolygon(QPolygonF{{3,3},{17,3},{21,7},{21,21},{3,21}});
        p.drawRect(7,13,10,8);p.drawPolyline(QPolygonF{{8,3},{8,8},{15,8},{15,3}});break;
    case Glyph::New:p.drawLine(4,12,20,12);p.drawLine(12,4,12,20);break;
    case Glyph::Play:p.setBrush(color);p.drawPolygon(QPolygonF{{6,4},{19,12},{6,20}});break;
    case Glyph::Stop:p.setBrush(color);p.drawRoundedRect(5,5,14,14,2,2);break;
    case Glyph::Mic:p.drawRoundedRect(9,2,6,12,3,3);p.drawArc(5,4,14,14,180*16,180*16);
        p.drawLine(12,18,12,22);p.drawLine(8,22,16,22);break;
    case Glyph::Repeat:p.drawArc(4,4,16,16,120*16,290*16);
        p.drawPolyline(QPolygonF{{12,1},{8,5},{13,7}});break;
    case Glyph::Export:p.drawLine(12,2,12,15);p.drawPolyline(QPolygonF{{7,10},{12,15},{17,10}});
        p.drawPolyline(QPolygonF{{3,15},{3,21},{21,21},{21,15}});break;
    case Glyph::Back:p.drawPolyline(QPolygonF{{15,4},{7,12},{15,20}});break;
    case Glyph::Next:p.drawPolyline(QPolygonF{{9,4},{17,12},{9,20}});break;
    case Glyph::Undo:
    case Glyph::Redo:{
        if(g==Glyph::Redo){p.translate(24,0);p.scale(-1,1);}
        QPainterPath q;q.moveTo(20,18);q.cubicTo(20,7,17,8,4,8);p.drawPath(q);
        p.drawPolyline(QPolygonF{{9,3},{4,8},{9,13}});break;}
    case Glyph::Settings:for(int y:{5,12,19}){
            int x=y==12?16:8;p.drawLine(3,y,x-3,y);p.drawLine(x+3,y,21,y);p.drawEllipse(QPoint(x,y),2,2);
        }break;
    case Glyph::Trash:p.drawLine(3,5,21,5);p.drawLine(9,2,15,2);
        p.drawPolyline(QPolygonF{{5,6},{7,21},{17,21},{19,6}});p.drawLine(10,9,10,17);p.drawLine(14,9,14,17);break;
    }
    p.end();return QIcon(pm);
}
QPushButton* button(QString id,QString text,QString hint,QString role){
    auto b=new Key(text);b->setObjectName(id);b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(38);b->setToolTip(hint);b->setAccessibleName(hint.isEmpty()?text:hint);
    if(!role.isEmpty()) b->setProperty("role",role);
    return b;
}
QPushButton* glyph(QString id,Glyph g,QString hint,QString role){
    auto b=button(id,"",hint,role.isEmpty()?"square":role);
    b->setIcon(icon(g,role.isEmpty()?white:ink));b->setIconSize(QSize(21,21));b->setFixedSize(44,40);return b;
}
QLabel* label(QString text,int size,QColor color,int weight){
    auto l=new QLabel(text);l->setFont(font(size,weight));l->setTextFormat(Qt::PlainText);
    l->setStyleSheet("background:transparent;color:"+color.name()+";");return l;
}

void logo(QPainter& p,QRectF r){
    p.setRenderHint(QPainter::Antialiasing);
    auto f=font(25,800);f.setLetterSpacing(QFont::AbsoluteSpacing,1);p.setFont(f);
    p.setPen(QColor("#12171b"));p.drawText(r.translated(0,1.3),Qt::AlignCenter,"NoRef");
    p.setPen(white);p.drawText(r,Qt::AlignCenter,"NoRef");
    // Routed status lamp beside an engraved wordmark.
    QPointF c(r.center().x()-57,r.center().y());
    p.setPen(QPen(QColor("#101313"),1.8));p.setBrush(butter);p.drawEllipse(c,4.2,4.2);
    p.setBrush(Qt::white);p.setPen(Qt::NoPen);p.drawEllipse(c-QPointF(.9,.9),1,1);
}
void panel(QPainter& p,QRectF r,bool flat){
    p.save();p.setRenderHint(QPainter::Antialiasing);
    p.setClipRect(r);
    QLinearGradient g(r.topLeft(),r.bottomLeft());
    g.setColorAt(0,flat?QColor("#41474a"):QColor("#40454a"));
    g.setColorAt(.28,QColor("#373c40"));g.setColorAt(1,QColor("#282d30"));
    p.fillRect(r,g);
    // Fine horizontal grain made deterministically in the native widget's
    // coordinate system. Never stretch a screenshot to match the viewport.
    static QPixmap surface;
    if(surface.isNull()){
        surface=QPixmap(517,479);surface.fill(Qt::transparent);
        QPainter b(&surface);
        uint32_t v=81013;
        auto random=[&](){v=v*1664525u+1013904223;return int(v>>16);};
        for(int y=0;y<surface.height();++y){
            bool dark=(random()&1);
            for(int x=0;x<surface.width();){
                int n=random()%150+3;
                auto color=dark?QColor(0,0,0,random()%11):QColor(255,255,255,random()%4);
                b.fillRect(x,y,n,1,color);x+=n;
            }
        }
    }
    p.drawTiledPixmap(r.toRect(),surface);
    p.setPen(QColor(255,255,255,72));p.drawLine(r.topLeft()+QPointF(1,1),r.topRight()+QPointF(-1,1));
    p.setPen(QColor(0,0,0,130));p.drawLine(r.bottomLeft()-QPointF(-1,1),r.bottomRight()-QPointF(1,1));
    p.setBrush(Qt::NoBrush);p.setPen(QPen(QColor("#0b0e11"),1));p.drawRect(r.adjusted(.5,.5,-.5,-.5));
    p.restore();
}
void screen(QPainter& p,QRectF r){
    p.save();p.setRenderHint(QPainter::Antialiasing);r.adjust(1,1,-1,-1);
    face(p,r,QColor("#090b0d"),QColor("#525b5e"),QColor("#505557"),8);
    face(p,r.adjusted(1.3,1.3,-1.3,-1.3),QColor("#050708"),QColor("#1b2122"),QColor("#07090b"),7);
    face(p,r.adjusted(4,4,-4,-4),QColor("#10181a"),QColor("#162021"),QColor("#050809"),5);
    r.adjust(5,5,-5,-5);
    QLinearGradient light(r.topLeft(),r.bottomLeft());
    light.setColorAt(0,QColor(0,0,0,100));light.setColorAt(.1,QColor(0,0,0,0));
    light.setColorAt(1,QColor(0,0,0,8));
    p.fillRect(r,light);p.setPen(Qt::NoPen);p.setBrush(QColor(210,240,240,5));
    p.drawPolygon(QPolygonF{r.topLeft(),r.topRight(),QPointF(r.right(),r.top()+r.height()*.10),QPointF(r.left(),r.top()+r.height()*.4)});
    p.restore();
}
void Plate::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::SmoothPixmapTransform);
    panel(p,rect(),objectName()=="header");
    if(objectName()=="card"){
        static const QPixmap bolt(":/org.ayaori.noref/resources/socket.png");
        for(int x:{4,width()-19})for(int y:{4,height()-19})p.drawPixmap(QRect(x,y,15,15),bolt);
    }
}
void Backdrop::paintEvent(QPaintEvent*){QPainter p(this);p.fillRect(rect(),QColor("#181c1e"));}
Encoder::Encoder(QString id,QString name,int lo,int hi,int value,int reset):resetTo(reset){
    setObjectName(id);setAccessibleName(name);
    setToolTip(name+" • Drag up or down. Shift: fine. Double-click: reset.");
    setMinimumSize(74,74);setMaximumSize(142,142);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Expanding);setFocusPolicy(Qt::StrongFocus);
    setRange(lo,hi);setValue(value);setSingleStep(1);setPageStep(std::max(1,(hi-lo)/12));
    setCursor(Qt::SizeVerCursor);
}
void Encoder::mousePressEvent(QMouseEvent* e){
    if(e->button()!=Qt::LeftButton||!isEnabled())return;
    held=true;start=e->position().toPoint();original=value();setSliderDown(true);update();
}
void Encoder::mouseMoveEvent(QMouseEvent* e){
    if(!held)return;
    const auto delta=e->position().toPoint()-start;
    const double scale=e->modifiers()&Qt::ShiftModifier?1./3.:std::max(.17,(maximum()-minimum())/170.);
    setValue(original+qRound((delta.x()-delta.y())*scale));
}
void Encoder::mouseReleaseEvent(QMouseEvent*){
    held=false;setSliderDown(false);update();
}
void Encoder::mouseDoubleClickEvent(QMouseEvent* e){
    if(e->button()==Qt::LeftButton)setValue(resetTo);
    held=false;setSliderDown(false);update();
}
void Encoder::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHints(QPainter::Antialiasing|QPainter::SmoothPixmapTransform);
    const double size=std::min(width(),height());
    p.translate(width()*.5,height()*.5);p.scale(size/128.,size/128.);
    auto v=(value()-minimum())/double(std::max(1,maximum()-minimum()));
    if(!isEnabled())p.setOpacity(.38);
    QRadialGradient shadow(QPointF(1,5),58);shadow.setColorAt(0,QColor(0,0,0,235));
    shadow.setColorAt(.78,QColor(0,0,0,200));shadow.setColorAt(1,QColor(0,0,0,0));
    p.setPen(Qt::NoPen);p.setBrush(shadow);p.drawEllipse(QPointF(1,5),58,58);
    p.setPen(QPen(QColor("#14191a"),2));p.setBrush(QColor("#0b0f10"));p.drawEllipse(QPointF(),48,48);
    for(int i=0;i<=24;++i){
        p.save();p.rotate(i*11.25-135);
        p.setPen(QPen(i/24.<=v&&isEnabled()?butter:QColor("#80888a"),i%6==0?2.5:1.55));
        p.drawLine(0,-53,0,i%6==0?-61:-57);p.restore();
    }
    static const QPixmap cap(":/org.ayaori.noref/resources/encoder.png");
    p.drawPixmap(QRect(-50,-50,100,100),cap);
    p.translate(0,-1.5);p.rotate(v*270.-135);
    p.setPen(QPen(QColor("#191e20"),6));p.drawLine(0,-30,0,-13);
    p.setPen(QPen(held||hasFocus()?white:butter,3.8));p.drawLine(0,-30,0,-13);
}
}
