#pragma once
#include <android/asset_manager.h>
#include <android/imagedecoder.h>
#include <GLES3/gl3.h>
#include <memory>
#include <android/font.h>
#include <android/font_matcher.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

struct Sprite {
    GLuint view;
    int w, h;
};
static map<S, Sprite> sprites;
static ImFont *google, *regular, *bold, *product, *rock, *rockM, *rockB;
using Asset = unique_ptr<AAsset, decltype(&AAsset_close)>;

#include "EmbeddedFonts.hpp"
static vector<pair<void*,size_t>> systemFonts;
static void releaseSystemFonts(){for(auto mapping:systemFonts)munmap(mapping.first,mapping.second);systemFonts.clear();}
static ImFont* loadSystemChinese(){
    auto* matcher=AFontMatcher_create();
    AFontMatcher_setLocales(matcher,"zh-Hans-CN");AFontMatcher_setStyle(matcher,400,false);
    const uint16_t text[]={0x4e2d,0x6587,0x6b4c,0x8bcd};
    auto* match=AFontMatcher_match(matcher,"sans-serif",text,4,nullptr);
    S path=AFont_getFontFilePath(match);size_t index=AFont_getCollectionIndex(match);
    AFont_close(match);AFontMatcher_destroy(matcher);
    int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC);if(fd<0)return nullptr;
    struct stat info{};if(fstat(fd,&info)||info.st_size<=0||info.st_size>128*1024*1024||index>128){close(fd);return nullptr;}
    void* data=mmap(nullptr,size_t(info.st_size),PROT_READ,MAP_PRIVATE,fd,0);close(fd);if(data==MAP_FAILED)return nullptr;
    ImFontConfig config;config.FontDataOwnedByAtlas=false;config.FontNo=ImU32(index);
    auto* result=ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data,int(info.st_size),16,&config);
    if(result)systemFonts.emplace_back(data,size_t(info.st_size));else munmap(data,size_t(info.st_size));
    return result;
}
static ImFont* loadFont(const S& name) {
    for (const auto& data : embeddedFonts) if (name == data.name) {
        ImFontConfig config;
        config.FontDataOwnedByAtlas = false; // Read-only data belongs to the shared library.
        return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char*>(data.data), int(data.size), 16, &config);
    }
    return nullptr;
}
static bool loadFonts(AAssetManager*) {
    google = font = loadFont("googlesans-medium");
    regular = loadFont("googlesans-regular");
    bold = loadFont("googlesans-bold");
    product = loadFont("productsans-medium");
    rock = loadFont("rockstar-regular");
    rockM = loadFont("rockstar-medium");
    rockB = loadFont("rockstar-bold");
    if (!font || !regular || !bold || !product || !rock || !rockM || !rockB)
        return false;
    zhFace = loadSystemChinese();
    if(!zhFace)zhFace = loadFont("NotoSansSC-Regular");
    ImGui::GetIO().FontDefault = google;
    return zhFace != nullptr;
}
static bool decode(AAssetManager* mgr, const S& path) {
    Asset a(AAssetManager_open(mgr, path.c_str(), AASSET_MODE_BUFFER), AAsset_close);
    AImageDecoder* raw = nullptr;
    if (!a || AImageDecoder_createFromAAsset(a.get(), &raw) != ANDROID_IMAGE_DECODER_SUCCESS)
        return false;
    unique_ptr<AImageDecoder, decltype(&AImageDecoder_delete)> decoder(raw, AImageDecoder_delete);
    auto header = AImageDecoder_getHeaderInfo(raw);
    int w = AImageDecoderHeaderInfo_getWidth(header), h = AImageDecoderHeaderInfo_getHeight(header);
    AImageDecoder_setAndroidBitmapFormat(raw, ANDROID_BITMAP_FORMAT_RGBA_8888);
    AImageDecoder_setUnpremultipliedRequired(raw, true);
    vector<unsigned char> data(w * h * 4);
    if (AImageDecoder_decodeImage(raw, data.data(), w * 4, data.size()) != ANDROID_IMAGE_DECODER_SUCCESS)
        return false;
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data.data());
    sprites[filesystem::path(path).stem().string()] = {tex, w, h};
    return true;
}
static AAssetManager* portraitAssets=nullptr;
static bool loadSprites(AAssetManager* mgr) {sprites.clear();portraitAssets=mgr;return mgr!=nullptr;}
bool portraitUI(const S& hint,bool character,unsigned config,float x,float y,float w,float h) {
    auto entry=findPortrait(hint,character,config);
    if(!entry||!portraitAssets)return false;
    S id="portraits-"+to_string(entry->page);
    if(!sprites.count(id)&&!decode(portraitAssets,"portraits/"+id+".webp"))return false;
    auto& image=sprites.at(id);
    dl->AddImageRounded((ImTextureID)image.view,pt(x,y),pt(x+w,y+h),
        V((entry->x+.5f)/1024,(entry->y+.5f)/1024),
        V((entry->x+127.5f)/1024,(entry->y+127.5f)/1024),color(0xffffff),4*z);
    return true;
}

static void frost(float,float,float,float,float,float = 1) {}
