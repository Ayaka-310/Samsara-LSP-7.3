#pragma once
#include <cstdlib>
#include <string>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <map>
#include <mutex>

namespace GameStoragePaths {
static std::string package() {
    char text[128]{};
    FILE* f = fopen("/proc/self/cmdline", "rb");
    if (f) {
        fread(text, 1, sizeof(text) - 1, f);
        fclose(f);
    }
    if (!strcmp(text, "com.miHoYo.ys.bilibili") || !strcmp(text, "com.miHoYo.Yuanshen") || !strcmp(text, "com.miHoYo.Yuanshen.xiyu")) return text;
    return "com.miHoYo.Yuanshen";
}

static const std::string& base() {
    static const std::string path = []() {
        const char* p = std::getenv("SAMSARA_FEATURE_FILES");
        return p&&p[0]=='/'?std::string(p):"/data/user/"+std::to_string(getuid()/100000)+"/"+package()+"/files/samsara-ui-v3/features";
    }();
    return path;
}

static std::string child(const char* name) {
    return base() + "/" + name;
}

static const char* esp(const char* name = "") {
    static std::mutex mutex;
    static std::map<std::string, std::string> paths;
    std::lock_guard<std::mutex> guard(mutex);
    auto it = paths.emplace(name, base() + "/" + name).first;
    return it->second.c_str();
}

static std::string privateBase() {
    const char* p = getenv("MODGLASS_GAME_PRIVATE");
    return p && p[0] == '/'
               ? p
               : "/data/user/" + std::to_string(getuid() / 100000) + "/" + package() + "/files";
}
}
