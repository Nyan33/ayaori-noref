// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "studio.hpp"
#include "ay_editor_bank_v1.h"

namespace nr::ui {
// Internal C++ factory for the shared window. Only the C companion API is exported.
std::unique_ptr<Studio> hostedWindow(const AyEditorHostV1&,const AyEditorBankV1*,bool simulate=false);
}
