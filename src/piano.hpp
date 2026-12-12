// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "paint.hpp"
#include "session.hpp"
#include <ayplug_v2.h>
#include <functional>
#include <memory>

namespace nr::ui {
// Standalone, offline note monitor. This is the same ABI implementation as
// the package, built into the application rather than loaded from user input.
class Prepared {
    QByteArray bytes;
    const AyPluginV2* api;
    void* player=nullptr;
    bool natural;
    std::array<std::vector<int>,128> notes;
    std::array<int,128> next{};
    uint32_t ticket=0;
public:
    Prepared(const Deck& d,bool b);
    Prepared(const Prepared&)=delete;
    ~Prepared();
    int row(int key);
    Audio render(const Deck&,int index,int key);
};
class Piano final:public QWidget{
    const Deck& d;
    bool natural;
    int first=36,last=60,light=-1,page=0;
    struct Key {QRectF area;int pitch;bool black,active;};
    std::vector<Key> keys;
    void paintEvent(QPaintEvent*)override;
    void mousePressEvent(QMouseEvent*)override;
    void keyPressEvent(QKeyEvent*)override;
    void build();
    void trigger(int key);
public:
    Piano(const Deck& deck,bool b);
    std::shared_ptr<Prepared> bank;
    std::function<void(int,Audio)> sound;
    std::function<void(QString)> error;
    QPoint keyCenter(int key);
    void showFor(int index);
    void invalidate();
};
}
