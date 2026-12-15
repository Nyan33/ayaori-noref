// SPDX-License-Identifier: AGPL-3.0-only
#include "bridge.hpp"
#include "ay_editor_export.h"
#include <QThread>

namespace {
using nr::ui::Studio;
bool uiThread() noexcept {
    auto* app=qobject_cast<QApplication*>(QCoreApplication::instance());
    return app && QThread::currentThread()==app->thread();
}
void* make(const AyEditorHostV1* host,const AyEditorBankV1* service) noexcept {
    if(!uiThread() || !host || host->abi!=AY_EDITOR_ABI_V1 || host->size<sizeof(*host) ||
       host->reserved || !host->read || !host->edit || !host->preview || !host->meters ||
       host->assetBytes)return nullptr;
    try{return nr::ui::hostedWindow(*host,service).release();}catch(...){return nullptr;}
}
void* create(const AyEditorHostV1* host) noexcept {return make(host,nullptr);}
int32_t show(void* handle) noexcept try{
    if(!uiThread()||!handle)return 0;
    auto& w=*static_cast<Studio*>(handle);
    if(w.isMinimized())w.showNormal();else w.show();
    if(QApplication::platformName()!="offscreen"){w.raise();w.activateWindow();}
    return w.isVisible()?1:0;
}catch(...){return 0;}
int32_t visible(const void* handle) noexcept {
    return uiThread()&&handle&&static_cast<const Studio*>(handle)->isVisible()?1:0;
}
void closeEditor(void* handle) noexcept {
    if(uiThread()&&handle)static_cast<Studio*>(handle)->hide();
}
void destroy(void* handle) noexcept {
    if(!uiThread()||!handle)return;
    closeEditor(handle);
    delete static_cast<Studio*>(handle);
}
constexpr AyEditorV1 api{AY_EDITOR_ABI_V1,sizeof(AyEditorV1),0,0,"org.ayaori.noref",
    create,show,visible,closeEditor,destroy};
}
extern "C" AY_EDITOR_EXPORT const AyEditorV1* ayaori_editor_v1(uint32_t requested) {
    return requested==AY_EDITOR_ABI_V1?&api:nullptr;
}
extern "C" AY_EDITOR_EXPORT void* ayaori_editor_bank_v1(const AyEditorHostV1* h,const AyEditorBankV1* b) {
    return b?make(h,b):nullptr;
}
