#include <jni.h>
#include <android/asset_manager_jni.h>
#include <android/log.h>
#include <android/bitmap.h>
#include <GLES3/gl3.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "../entity/features/SpawnLayout.hpp"
#include "../entity/features/PositionEditor.hpp"
#include "imgui.h"
#include "imgui_impl_opengl3.h"

static ImFont* font;
static constexpr float PI = 3.14159265359f;
static ImVec2 V(float x, float y) {
    return {x, y};
}
static constexpr bool demoScene = false;
#include "../ui/MenuRenderer.hpp"

#define JNI_FN extern "C" JNIEXPORT
#define BRIDGE(name) JNICALL Java_dev_samsara_menu_NativeBridge_##name
static bool ready = false;
static bool initialized = false;

JNI_FN jboolean BRIDGE(create)(JNIEnv* env, jclass, jobject assets, jstring path) {
    ready = false;
    gameAccountCommands.clear();
    musicState.texture=0;musicState.coverVersion=-1;musicRegions.clear();musicCommands.clear();musicConfigVolume=-1;musicConfigOffset=99999;musicConfigMode=-1;
    if (ImGui::GetCurrentContext()) {
        // GLSurfaceView invokes this callback again after context loss.
        if (ImGui::GetIO().BackendRendererUserData)
            ImGui_ImplOpenGL3_Shutdown();
        ImGui::DestroyContext();
    }
    releaseSystemFonts();
    zhFace = nullptr;
    const char* raw = env->GetStringUTFChars(path, nullptr);
    root = raw;
    GameFeatures::storage(root.string());
    env->ReleaseStringUTFChars(path, raw);
    auto mgr = AAssetManager_fromJava(env, assets);
    GameFeatures::assets(mgr);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    if (!mgr || !loadFonts(mgr) || !loadSprites(mgr) || !ImGui_ImplOpenGL3_Init("#version 300 es")) {
        __android_log_print(ANDROID_LOG_ERROR, "Samsara", "Unable to load fonts, textures or GLES backend");
        return JNI_FALSE;
    }
    if (!initialized) {
        init();
        initialized = true;
        chinese = false; // English is the default; the Language setting restores explicit choices.
    } else {
        drag = -1;
        moving = nullptr;
        binding = nullptr;
        resetWindows();
        popup = nullptr;
        configs = false;
        listOpen = nullptr;
        notices.clear();
        animated.clear();

    }
    partySelected=-1;partyRegions.clear();
    resetUiContextClock();
    configurationDirty = true;
    ready = true;
    return JNI_TRUE;
}

JNI_FN jint BRIDGE(frame)(JNIEnv*, jclass, jint width, jint height, jint bufferWidth, jint bufferHeight, jfloat seconds, jfloat density) {
    if (!ready || width < 2 || height < 2 || bufferWidth < 2 || bufferHeight < 2)
        return 0;
    auto& io = ImGui::GetIO();
    screenDensity = isfinite(density) && density > 0 ? density : 1;
    io.DisplaySize = V(width, height);
    io.DisplayFramebufferScale = V(float(bufferWidth)/width,float(bufferHeight)/height);
    io.DeltaTime = clamp(seconds, .001f, .08f);
    glViewport(0, 0, bufferWidth, bufferHeight);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    render();
    autosaveConfiguration();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    return (chinese ? 1 : 0) | (menu ? 2 : 0) | (edit ? 4 : 0) | (style() << 3) |
           ((focusSearch && menu) ? 32 : 0) | (captureExcluded() ? 64 : 0) | (textEditing?128:0);
}

JNI_FN void BRIDGE(pointer)(JNIEnv*, jclass, jint action, jfloat x, jfloat y, jfloat amount) {
    if (!ready)
        return;
    configurationDirty = true;
    auto& io = ImGui::GetIO();
    io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
    io.AddMousePosEvent(x, y);
    switch (action) {
    case 0:
        io.AddMouseButtonEvent(0, true);
        break;
    case 1:
        io.AddMouseButtonEvent(0, false);
        break;
    case 2:
        break;
    case 3:
        io.AddMouseButtonEvent(1, true);
        io.AddMouseButtonEvent(1, false);
        break;
    case 4:
        io.AddMouseWheelEvent(0, amount);
        break;
    }
}
JNI_FN void BRIDGE(command)(JNIEnv*, jclass, jint cmd) {
    if (!ready || (start < 0 && cmd != 13 && cmd != 14 && cmd != 15))
        return;
    configurationDirty = true;
    switch (cmd) {
    case 0:
    case 1:
    case 2:
        switchTo(cmd);
        break;
    case 3:
        focusSearch = false;
        if (edit) {
            edit = false;
            change(true);
        } else
            change(!menu);
        break;
    case 4:
        focusSearch = false;
        edit = !edit;
        change(!edit);
        break;
    case 5:
        gui->items[2].v = !gui->items[2].v;
        break;
    case 6:
        if (edit) {
            edit = false;
            change(true);
        } else if (listOpen)
            listOpen = nullptr;
        else if (popup || configs) {
            for (auto& w : windows)
                w.visible = false;
            popup = nullptr;
            configs = false;
        } else if (menu)
            change(false);
        break;
    case 7:
        if (start >= 0)
            save(0);
        saveConfiguration();
        break;
    case 8:
        focusSearch = false;
        textEditing=nullptr;
        break;
    case 9:
        break;
    case 10:
        hud->items[4].v = !hud->items[4].v;
        break;
    case 11:
        break;
    case 13:
        setMenuVisible(!menu && !edit);
        break;
    case 14:
        setMenuVisible(false);
        break;
    case 15:
        if (!menu || edit) setMenuVisible(true);
        break;
    case 12:
        message("Scaffold Toggled", 1);
        break;
    }
}
JNI_FN void BRIDGE(search)(JNIEnv* env, jclass, jstring text) {
    if (!ready)
        return;
    auto raw = env->GetStringUTFChars(text, nullptr);
    if(textEditing){
        S value=raw;
        for(char& c:value)if(c=='\r'||c=='\n')c=';';
        if(value.size()<=4096)textEditing->text=value;
        textEditing=nullptr;focusSearch=false;configurationDirty=true;
    }else query = raw;
    ndest = 0;
    nscroll = 0;
    page = 0;
    env->ReleaseStringUTFChars(text, raw);
}





JNI_FN jfloatArray BRIDGE(quickRegions)(JNIEnv* env, jclass) {
    auto array = env->NewFloatArray(int((quickRegions.size()+partyRegions.size()+musicRegions.size()+editorRegions.size()) * 4));
    vector<float> values;
    for (const auto& region : quickRegions) {
        values.push_back(region.x); values.push_back(region.y);
        values.push_back(region.w); values.push_back(region.h);
    }
    for(const auto& region:partyRegions){values.push_back(region.x);values.push_back(region.y);values.push_back(region.w);values.push_back(region.h);}
    for(const auto& region:musicRegions){values.push_back(region.x);values.push_back(region.y);values.push_back(region.w);values.push_back(region.h);}
    for(const auto& region:editorRegions){values.push_back(region.x);values.push_back(region.y);values.push_back(region.w);values.push_back(region.h);}
    if (!values.empty()) env->SetFloatArrayRegion(array, 0, int(values.size()), values.data());
    return array;
}
JNI_FN void BRIDGE(quickTouch)(JNIEnv*, jclass, jint action, jfloat x, jfloat y, jfloat dx, jfloat dy) {
    if (ready) shortcutTouch(action, x, y, dx, dy);
}





static S musicUtf8(JNIEnv* env,jstring value){
    if(!value)return {};int size=env->GetStringLength(value);if(size>8192)size=8192;
    const jchar* chars=env->GetStringChars(value,nullptr);S out;
    for(int i=0;i<size;i++){
        unsigned c=chars[i];if(c>=0xd800&&c<=0xdbff&&i+1<size&&chars[i+1]>=0xdc00&&chars[i+1]<=0xdfff)c=0x10000+((c-0xd800)<<10)+(chars[++i]-0xdc00);
        else if(c>=0xd800&&c<=0xdfff)c=0xfffd;
        if(c<0x80)out+=char(c);else if(c<0x800){out+=char(0xc0|(c>>6));out+=char(0x80|(c&63));}
        else if(c<0x10000){out+=char(0xe0|(c>>12));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
        else {out+=char(0xf0|(c>>18));out+=char(0x80|((c>>12)&63));out+=char(0x80|((c>>6)&63));out+=char(0x80|(c&63));}
    }
    env->ReleaseStringChars(value,chars);return out;
}
JNI_FN void BRIDGE(musicFeed)(JNIEnv* env,jclass,jobjectArray strings,jintArray numbers,jfloat highlight,jbyteArray cover,jobjectArray tracks){
    if(!ready||!strings||!numbers||env->GetArrayLength(strings)!=5||env->GetArrayLength(numbers)!=6)return;
    S* targets[]={&musicState.title,&musicState.artist,&musicState.line,&musicState.secondary,&musicState.status};
    for(int i=0;i<5;i++){auto value=(jstring)env->GetObjectArrayElement(strings,i);*targets[i]=musicUtf8(env,value);env->DeleteLocalRef(value);}
    jint n[6];env->GetIntArrayRegion(numbers,0,6,n);
    musicState.playing=n[0]&1;musicState.loading=n[0]&2;musicState.logged=n[0]&4;musicState.karaoke=n[4]!=0;musicState.position=max(0,n[1]);musicState.duration=max(0,n[2]);musicState.highlight=isfinite(highlight)?clamp(highlight,0.f,1.f):0;
    if(n[3]!=musicState.coverVersion){
        if(musicState.texture)glDeleteTextures(1,&musicState.texture);musicState.texture=0;musicState.coverVersion=n[3];
        if(cover&&env->GetArrayLength(cover)==96*96*4){
            vector<unsigned char> pixels(96*96*4);env->GetByteArrayRegion(cover,0,int(pixels.size()),reinterpret_cast<jbyte*>(pixels.data()));
            glGenTextures(1,&musicState.texture);glBindTexture(GL_TEXTURE_2D,musicState.texture);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,96,96,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
        }
    }
    musicState.tracks.clear();if(tracks)for(int i=0;i<min(100,env->GetArrayLength(tracks));i++){auto value=(jstring)env->GetObjectArrayElement(tracks,i);musicState.tracks.push_back(musicUtf8(env,value));env->DeleteLocalRef(value);}
}
JNI_FN jintArray BRIDGE(musicCommands)(JNIEnv* env,jclass){
    vector<jint> values;for(auto [command,value]:musicCommands){values.push_back(command);values.push_back(value);}musicCommands.clear();
    auto result=env->NewIntArray(int(values.size()));if(!values.empty())env->SetIntArrayRegion(result,0,int(values.size()),values.data());return result;
}
JNI_FN jstring BRIDGE(musicQuery)(JNIEnv* env,jclass){return env->NewStringUTF(musicRequest.c_str());}

JNI_FN jintArray BRIDGE(gameAccounts)(JNIEnv* env,jclass,jstring status){
    gameAccountStatus=musicUtf8(env,status);
    vector<jint> values{saveGameAccounts?1:0};values.insert(values.end(),gameAccountCommands.begin(),gameAccountCommands.end());gameAccountCommands.clear();
    auto result=env->NewIntArray(values.size());env->SetIntArrayRegion(result,0,values.size(),values.data());return result;
}
JNI_FN jboolean BRIDGE(layoutPickerRequested)(JNIEnv*,jclass){
    bool requested=layoutPickerRequest;layoutPickerRequest=false;return requested;
}
JNI_FN void BRIDGE(layoutSelection)(JNIEnv* env,jclass,jstring path,jstring error){
    S message=musicUtf8(env,error),source=musicUtf8(env,path);
    if(!message.empty()){layoutPickerStatus=message;return;}
    auto directory=root/"features";
    auto candidate=filesystem::path(source);
    if(candidate.parent_path()!=directory||candidate.filename().string().rfind("layout-",0)!=0){
        layoutPickerStatus="Invalid imported file";return;
    }
    ifstream input(candidate,ios::binary|ios::ate);auto size=input.tellg();
    SpawnLayout::Layout layout;
    if(!input||size<=0){
        layoutPickerStatus="Invalid or oversized layout";filesystem::remove(candidate);return;
    }
    S text(size_t(size),'\0');input.seekg(0);input.read(text.data(),text.size());input.close();
    if(!SpawnLayout::parse(text,layout)){
        layoutPickerStatus="Invalid JSON layout: configid / entities / xyz";filesystem::remove(candidate);return;
    }
    auto destination=directory/"spawn-layout.json";
    if(rename(candidate.string().c_str(),destination.string().c_str())!=0){
        layoutPickerStatus="Cannot save imported layout";filesystem::remove(candidate);return;
    }
    for(auto& panel:panels)for(auto& row:panel.rows)if(row.id=="Entity Spawn")
        for(auto& setting:row.items)if(setting.name=="Layout File")setting.text=destination.string();
    PositionEditor::select(layout,destination.string());
    configurationDirty=true;
    layoutPickerStatus="Layout ready: ID "+to_string(layout.id)+" / "+to_string(layout.points.size())+" points";
}

JNI_FN void BRIDGE(cancelInput)(JNIEnv*,jclass){
    if(!ready)return;
    cancelPointerState();
}

JNI_FN jfloatArray BRIDGE(titleRegions)(JNIEnv* env,jclass){
    vector<jfloat> values;for(auto& r:menuTitleRegions){values.push_back(r.x);values.push_back(r.y);values.push_back(r.z);values.push_back(r.w);}
    auto result=env->NewFloatArray(values.size());if(!values.empty())env->SetFloatArrayRegion(result,0,values.size(),values.data());return result;
}
