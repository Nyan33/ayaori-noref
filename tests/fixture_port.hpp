// SPDX-License-Identifier: AGPL-3.0-only
// Only compiled by the standalone smoke runner and the isolated capture test.
// The exported plug-in never contains a fixture source or test entry point.
#pragma once
#include "studio.hpp"
namespace nr::ui {
struct FixturePort final {
private:
    Port& port;
public:
    const Capture& capture;
    explicit FixturePort(Studio& w):port(w.sound),capture(port.capture){
        require(port.simulated,"Expected a synthetic audio port");
    }
    bool busy()const{return port.busy();}
    bool playing()const{return port.playing();}
    QByteArray monitor()const{return port.preview.data();}
    void feedFixture(QByteArray bytes){
        require(capture.active(),"Inactive fixture port");
        QBuffer device(&bytes);require(device.open(QIODevice::ReadOnly),"fixture stream");
        port.read(device);
    }
};
}
