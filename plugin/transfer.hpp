// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "ay_editor_bank_v1.h"
#include "session.hpp"
#include <QByteArray>

namespace nr::ui {
// Playback banks are detached values, never paths or raw .noref sessions.
// Encoding / decoding belongs on a worker; all host calls stay on the UI thread.
struct Playback {
    QByteArray bytes, digest;
    static Playback encode(const Session&, bool natural);
    Session decode() const;
};

class Transfer final {
    AyEditorBankV1 host{};
    AyBankHeaderV1 expected{};
    bool valid = false;
    bool fetch(AyBankHeaderV1&) const;
public:
    explicit Transfer(const AyEditorBankV1* service);
    bool available() const { return host.header != nullptr; }
    bool ready() const { return valid && expected.status==AY_BANK_READY; }
    bool missing() const { return valid && expected.status==AY_BANK_MISSING; }
    bool editable() const { return valid && expected.status!=AY_BANK_MISSING; }
    bool current() const;
    bool refresh();
    QString label() const;
    int choose();
    Playback read() const;
    bool apply(const Playback&);
};
} // namespace nr::ui
