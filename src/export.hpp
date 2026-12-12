// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "session.hpp"
namespace nr {
enum class FileFormat {PCM24, Float32, Map, Bank};
QByteArray voiceBank(const Deck&,bool natural);
void exportDeck(const Session& s,bool deckB,FileFormat format,const QString& path);
}
