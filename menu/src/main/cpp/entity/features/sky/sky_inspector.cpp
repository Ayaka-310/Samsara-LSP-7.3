#include <android/log.h>
#include <dlfcn.h>
#include <pthread.h>
#include <unistd.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <unordered_map>
#include <stdexcept>
#include <cstdio>
#include <cstdarg>
#include <ctime>
#include <link.h>
#include <sys/file.h>
#include <fcntl.h>
#include <cstdlib>
#include <fstream>

static std::string skyPath(const char* name) {
    const char* base = std::getenv("SAMSARA_SKY_FILES");
    if (!base || base[0] != '/')
        throw std::runtime_error("Sky storage unavailable");
    return std::string(base) + "/" + name;
}

static std::string assetGeneration;

static void selectSkyAssets() {
    std::ifstream pointer(skyPath("active_generation.txt"));
    std::string id;
    pointer >> id;
    if (id.size() != 36 || id.find_first_not_of("0123456789abcdef-") != std::string::npos)
        throw std::runtime_error("Sky asset generation unavailable");
    assetGeneration = "generation-" + id;
}

static std::string skyAssetPath(const char* name) {
    if (assetGeneration.empty())
        throw std::runtime_error("Sky assets not selected");
    return skyPath((assetGeneration + "/" + name).c_str());
}

static void skyStatus(const std::string& value) {
    try {
        std::ofstream output(skyPath("sky_status.tmp"), std::ios::trunc);
        output << value;
        output.close();
        std::rename(skyPath("sky_status.tmp").c_str(), skyPath("sky_status.txt").c_str());
    } catch (...) {
    }
}

extern "C" int DobbyHook(void*, void*, void**);

namespace {
using P = void*;
constexpr const char* Tag = "SkyInspector";
std::atomic<bool> requested{true};
std::atomic<bool> ready{false};
std::atomic<bool> initialized{false};
thread_local bool inspecting = false;
std::mutex setupMutex;
P (*compatMethodPointer)(P) = nullptr;
uint32_t (*arrayHeaderSize)() = nullptr;
unsigned nodes = 0;
unsigned failures = 0;
unsigned truncations = 0;

void log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    __android_log_vprint(ANDROID_LOG_INFO, Tag, format, args);
    va_end(args);
}

// Opaque metadata and objects: no dump-specific instance offsets or fixed RVAs.
struct Api {
    P (*domain_get)();
    const P* (*domain_get_assemblies)(P, size_t*);
    P (*assembly_get_image)(P);
    P (*class_from_name)(P, const char*, const char*);
    P (*class_get_parent)(P);
    const char* (*class_get_name)(P);
    const char* (*class_get_namespace)(P);
    P (*class_get_methods)(P, P*);
    P (*class_get_field_from_name)(P, const char*);
    P (*class_get_type)(P);
    P (*type_get_object)(P);
    char* (*type_get_name)(P);
    void (*free)(P);
    const char* (*method_get_name)(P);
    uint32_t (*method_get_param_count)(P);
    P (*method_get_param)(P, uint32_t);
    uint32_t (*method_get_flags)(P, uint32_t*);
    P (*method_get_return_type)(P);
    P (*object_get_class)(P);
    P (*object_unbox)(P);
    void (*field_get_value)(P, P, P);
    P (*runtime_invoke)(P, P, P*, P*);
    uintptr_t (*array_length)(P);
    P (*array_addr_with_size)(P, int32_t, uintptr_t);
    int32_t (*string_length)(P);
    const char16_t* (*string_chars)(P);
    uint32_t (*gchandle_new)(P, bool);
    void (*gchandle_free)(uint32_t);
    P (*thread_attach)(P);
    void (*thread_detach)(P);
} api{};

bool bind(P handle) {
    bool ok = true;
#define BIND(name)                                                                                 \
    api.name = reinterpret_cast<decltype(api.name)>(dlsym(handle, "il2cpp_" #name));               \
    if (!api.name) {                                                                               \
        log("MISSING_API il2cpp_%s", #name);                                                       \
        ok = false;                                                                                \
    }
    BIND(domain_get)
    BIND(domain_get_assemblies)
    BIND(assembly_get_image)
    BIND(class_from_name)
    BIND(class_get_parent)
    BIND(class_get_name)
    BIND(class_get_namespace)
    BIND(class_get_methods)
    BIND(class_get_field_from_name)
    BIND(class_get_type)
    BIND(type_get_object)
    BIND(type_get_name)
    BIND(free)
    BIND(method_get_name)
    BIND(method_get_param_count)
    BIND(method_get_param)
    BIND(method_get_flags)
    BIND(method_get_return_type)
    BIND(object_get_class)
    BIND(object_unbox)
    BIND(field_get_value)
    BIND(runtime_invoke)
    BIND(array_length)
    BIND(string_length)
    BIND(string_chars)
    BIND(gchandle_new)
    BIND(gchandle_free)
    BIND(thread_attach)
    BIND(thread_detach)
#undef BIND
    api.array_addr_with_size = reinterpret_cast<decltype(api.array_addr_with_size)>(
        dlsym(handle, "il2cpp_array_addr_with_size"));
    arrayHeaderSize = reinterpret_cast<decltype(arrayHeaderSize)>(
        dlsym(handle, "il2cpp_array_object_header_size"));
    if (!api.array_addr_with_size && !arrayHeaderSize) {
        log("MISSING_API array address/header size");
        ok = false;
    }
    compatMethodPointer = reinterpret_cast<decltype(compatMethodPointer)>(
        dlsym(handle, "il2cpp_compat_method_pointer"));
    return ok;
}

std::string typeName(P type) {
    char* name = api.type_get_name(type);
    std::string result = name ? name : "?";
    if (name) {
        api.free(name);
    }
    return result;
}

P klass(const char* space, const char* name) {
    size_t count = 0;
    const P* assemblies = api.domain_get_assemblies(api.domain_get(), &count);
    for (size_t i = 0; i < count; ++i) {
        P result = api.class_from_name(api.assembly_get_image(assemblies[i]), space, name);
        if (result) {
            return result;
        }
    }
    return nullptr;
}

P method(P cls, const char* name, int count, const char* firstType = nullptr) {
    for (; cls; cls = api.class_get_parent(cls)) {
        P iterator = nullptr;
        while (P candidate = api.class_get_methods(cls, &iterator)) {
            if (strcmp(api.method_get_name(candidate), name) != 0 ||
                api.method_get_param_count(candidate) != static_cast<unsigned>(count)) {
                continue;
            }
            if (firstType &&
                (count == 0 || typeName(api.method_get_param(candidate, 0)) != firstType)) {
                continue;
            }
            return candidate;
        }
    }
    return nullptr;
}

// Pin all managed return values for the duration of this bounded scan.
struct Roots {
    std::vector<uint32_t> handles;

    void add(P object) {
        if (!object) {
            return;
        }
        const auto handle = api.gchandle_new(object, true);
        if (!handle) {
            throw std::runtime_error("Unable to root managed object");
        }
        handles.push_back(handle);
    }

    ~Roots() {
        for (auto handle : handles) {
            api.gchandle_free(handle);
        }
    }
};

Roots* roots = nullptr; // Used only in the serialized Tick callback.
P runtimeHandle = nullptr;
#ifdef SKY_REPLACER
void processSkyCommand(P sky);
void stopSkyAfterFailure();
using Frame = void (*)(P, P);
Frame originalFrame = nullptr;
P skyGetter = nullptr;

void frameHook(P camera, P info) {
    originalFrame(camera, info);
    if (inspecting) {
        return;
    }
    inspecting = true;
    try {
        processSkyCommand(nullptr);
    } catch (const std::exception& error) {
        try {
            stopSkyAfterFailure();
        } catch (...) {
        }
        skyStatus(std::string("天空应用失败：") + error.what());
        log("REPLACE_FAILED %s", error.what());
    }
    inspecting = false;
}
#endif

P invoke(P mi, P object, P* args = nullptr) {
    if (!mi) {
        ++failures;
        return nullptr;
    }
    P exception = nullptr;
    P result = api.runtime_invoke(mi, object, args, &exception);
    if (exception) {
        log("MANAGED_EXCEPTION method=%s type=%s",
            api.method_get_name(mi),
            api.class_get_name(api.object_get_class(exception)));
        ++failures;
        return nullptr;
    }
    if (roots) {
        roots->add(result);
    }
    return result;
}

P get(P object, const char* name) {
    return object ? invoke(method(api.object_get_class(object), name, 0), object) : nullptr;
}

int number(P boxed, int fallback = -1) {
    return boxed ? *static_cast<int32_t*>(api.object_unbox(boxed)) : fallback;
}

std::string string(P object) {
    if (!object) {
        return "null";
    }
    int count = api.string_length(object);
    if (count < 0 || count > 16384) {
        return "<invalid string length>";
    }
    const char16_t* chars = api.string_chars(object);
    std::string result;
    for (int i = 0; i < count; ++i) {
        uint32_t c = chars[i];
        if (c >= 0xd800 && c <= 0xdbff && i + 1 < count && chars[i + 1] >= 0xdc00 &&
            chars[i + 1] <= 0xdfff) {
            c = 0x10000 + ((c - 0xd800) << 10) + (chars[++i] - 0xdc00);
        } else if (c >= 0xd800 && c <= 0xdfff) {
            c = 0xfffd;
        }
        if (c < 0x80) {
            result += (c < 32 || c == 127) ? '?' : static_cast<char>(c);
        } else if (c < 0x800) {
            result += static_cast<char>(0xc0 | (c >> 6));
            result += static_cast<char>(0x80 | (c & 63));
        } else if (c < 0x10000) {
            result += static_cast<char>(0xe0 | (c >> 12));
            result += static_cast<char>(0x80 | ((c >> 6) & 63));
            result += static_cast<char>(0x80 | (c & 63));
        } else {
            result += static_cast<char>(0xf0 | (c >> 18));
            result += static_cast<char>(0x80 | ((c >> 12) & 63));
            result += static_cast<char>(0x80 | ((c >> 6) & 63));
            result += static_cast<char>(0x80 | (c & 63));
        }
    }
    return result;
}

std::string describe(P object) {
    if (!object) {
        return "null";
    }
    P cls = api.object_get_class(object);
    return std::string(api.class_get_namespace(cls)) + "." + api.class_get_name(cls) +
           " name=" + string(get(object, "get_name")) +
           " id=" + std::to_string(number(get(object, "GetInstanceID")));
}

P field(P object, const char* name) {
    if (!object) {
        return nullptr;
    }
    P info = api.class_get_field_from_name(api.object_get_class(object), name);
    if (!info) {
        log("MISSING_FIELD %s", name);
        ++failures;
        return nullptr;
    }
    P result = nullptr;
    api.field_get_value(object, info, &result);
    roots->add(result);
    return result;
}

template <typename F> void array(P value, size_t limit, F callback) {
    if (!value) {
        return;
    }
    size_t count = api.array_length(value);
    if (count > limit) {
        log("TRUNCATED array count=%zu limit=%zu", count, limit);
        ++truncations;
    }
    for (size_t i = 0; i < count && i < limit; ++i) {
        P address = api.array_addr_with_size
                        ? api.array_addr_with_size(value, sizeof(P), i)
                        : static_cast<char*>(value) + arrayHeaderSize() + i * sizeof(P);
        P object = *static_cast<P*>(address);
        roots->add(object);
        callback(object, i);
    }
}

struct Material {
    P object;
    std::vector<std::string> users;
};

std::unordered_map<P, Material> materials;

void record(P material, const std::string& user) {
    if (!material) {
        log("NULL_MATERIAL user=%s", user.c_str());
        return;
    }
    auto it = materials.find(material);
    if (it == materials.end()) {
        if (materials.size() >= 128) {
            ++truncations;
            return;
        }
        it = materials.emplace(material, Material{material, {}}).first;
    }
    it->second.users.push_back(user);
}

void walk(P go, const std::string& path, int depth, P componentType) {
    if (!go) {
        return;
    }
    if (nodes >= 256 || depth > 24) {
        log("TRUNCATED hierarchy path=%s", path.c_str());
        ++truncations;
        return;
    }
    ++nodes;
    log("NODE path=%s %s", path.c_str(), describe(go).c_str());
    P args[] = {componentType};
    P components =
        invoke(method(api.object_get_class(go), "GetComponents", 1, "System.Type"), go, args);
    array(components, 64, [&](P component, size_t) {
        if (!component) {
            log("COMPONENT null/missing path=%s", path.c_str());
            return;
        }
        P cls = api.object_get_class(component);
        const std::string kind = api.class_get_name(cls);
        log("COMPONENT path=%s %s", path.c_str(), describe(component).c_str());
        if (method(cls, "get_sharedMaterials", 0)) {
            array(get(component, "get_sharedMaterials"), 32, [&](P material, size_t index) {
                record(material,
                       path + " :: " + kind + " sharedMaterials[" + std::to_string(index) + "]");
            });
        }
        if (method(cls, "get_custom_cloud_material", 0)) {
            record(get(component, "get_custom_cloud_material"),
                   path + " :: CloudRenderer.custom_cloud_material");
        }
    });
    P transform = get(go, "get_transform");
    int count = number(get(transform, "get_childCount"), 0);
    P childMethod = transform
                        ? method(api.object_get_class(transform), "GetChild", 1, "System.Int32")
                        : nullptr;
    for (int index = 0; index < count && nodes < 256; ++index) {
        P childArgs[] = {&index};
        P child = get(invoke(childMethod, transform, childArgs), "get_gameObject");
        walk(child,
             path + "/" + string(get(child, "get_name")) + "[" + std::to_string(index) + "]",
             depth + 1,
             componentType);
    }
    if (nodes >= 256) {
        ++truncations;
    }
}

bool scan(P sky) {
    Roots localRoots;

    struct Reset {
        ~Reset() {
            roots = nullptr;
            materials.clear();
        }
    } reset;

    roots = &localRoots;
    roots->add(sky);
    nodes = failures = truncations = 0;
    materials.clear();
    P components = field(sky, "Components");
    P atmosphere = field(components, "Atmosphere");
    if (!atmosphere) {
        return false;
    }
    P componentClass = klass("UnityEngine", "Component");
    if (!componentClass) {
        log("MISSING_CLASS UnityEngine.Component");
        return true;
    }
    P componentType = api.type_get_object(api.class_get_type(componentClass));
    roots->add(componentType);
    log("BEGIN read-only native scan");
    walk(atmosphere, "Atmosphere", 0, componentType);
    const char* layers[] = {"Sun",
                            "Moon",
                            "Clouds",
                            "CloudsEmitter",
                            "CloudsEmitter1",
                            "CloudsEmitter2",
                            "Galaxy",
                            "Aurora"};
    for (const char* layer : layers) {
        walk(field(components, layer), layer, 0, componentType);
    }
    record(field(sky, "FALENLHNKCF"), "EnviroSky.FALENLHNKCF");
    record(field(sky, "IIPLHEGOJCA"), "EnviroSky.IIPLHEGOJCA");
    array(field(sky, "GNFJMFAGHFC"), 32, [&](P material, size_t index) {
        record(material, "EnviroSky.GNFJMFAGHFC[" + std::to_string(index) + "]");
    });
    log("CACHED_RENDERER %s", describe(field(sky, "OJDFMEILFGF")).c_str());
    for (const auto& entry : materials) {
        P material = entry.second.object;
        log("MATERIAL %s", describe(material).c_str());
        for (const auto& user : entry.second.users) {
            log("USED_BY %s", user.c_str());
        }
        log("SHADER %s", describe(get(material, "get_shader")).c_str());
        log("MAIN_TEXTURE %s", describe(get(material, "get_mainTexture")).c_str());
        P getTexture = method(api.object_get_class(material), "GetTexture", 1, "System.String");
        array(get(material, "GetTexturePropertyNames"), 128, [&](P name, size_t) {
            P textureArgs[] = {name};
            P texture = invoke(getTexture, material, textureArgs);
            log("TEXTURE_SLOT %s => %s", string(name).c_str(), describe(texture).c_str());
            if (texture) {
                log("TEXTURE_SIZE width=%d height=%d dimension=%d",
                    number(get(texture, "get_width")),
                    number(get(texture, "get_height")),
                    number(get(texture, "get_dimension")));
            }
        });
    }
    log("END nodes=%u materials=%zu failures=%u truncations=%u",
        nodes,
        materials.size(),
        failures,
        truncations);
    log("NOTE MaterialPropertyBlock/global Shader/native texture bindings are not decoded.");
    return true;
}

using Tick = void (*)(P, bool, P);
Tick originalTick = nullptr;

void tickHook(P sky, bool flag, P methodInfo) {
    // This hook does not disable or replace the original environment update.
    originalTick(sky, flag, methodInfo);
    if (inspecting || !requested.exchange(false)) {
        return;
    }
    inspecting = true;
    try {
        if (!scan(sky)) {
            // Retry at most once per second; scene setup may not be complete yet.
            static time_t previous = 0;
            const time_t now = time(nullptr);
            if (now != previous) {
                log("WAITING Components.Atmosphere is null");
                previous = now;
            }
            requested.store(true);
        }
    } catch (const std::exception& error) {
        log("FAILED %s", error.what());
    }
    inspecting = false;
}

uintptr_t findGameBase() {
    uintptr_t base = 0;
    dl_iterate_phdr(
        [](dl_phdr_info* info, size_t, P output) {
            if (info->dlpi_name && strstr(info->dlpi_name, "libyuanshen.so")) {
                *static_cast<uintptr_t*>(output) = info->dlpi_addr;
                return 1;
            }
            return 0;
        },
        &base);
    return base;
}

void* worker(void*) {
    std::lock_guard<std::mutex> lock(setupMutex);
#ifdef SKY_REPLACER
    static int replacementLock = open(skyPath("sky_replace.lock").c_str(), O_CREAT | O_RDWR, 0600);
    if (replacementLock < 0 || flock(replacementLock, LOCK_EX | LOCK_NB) != 0) {
        log("STOP another replacement library owns the camera callback");
        return nullptr;
    }
#endif
    P handle = nullptr;
    uintptr_t gameBase = 0;
    for (int i = 0; i < 120 && !handle; ++i) {
        handle = dlopen("libil2cpp.so", RTLD_NOW | RTLD_NOLOAD);
        if (!handle) {
            handle = dlopen("libyuanshen.so", RTLD_NOW | RTLD_NOLOAD);
        }
        if (!handle) {
            gameBase = findGameBase();
            if (gameBase)
                break;
            sleep(1);
        }
    }
    if (!handle && !gameBase) {
        skyStatus("等待游戏运行库超时，请进入游戏后重新应用");
        log("FAILED libil2cpp.so not loaded after 120 seconds");
        return nullptr;
    }
    if (!handle || !dlsym(handle, "il2cpp_domain_get")) {
        // Existing on-device compatibility adapter validates the game's ELF/build identity.
        const char* adapterPath = std::getenv("SAMSARA_SKY_ADAPTER");
        if (!adapterPath || adapterPath[0] != '/') {
            skyStatus("适配库路径不可用");
            return nullptr;
        }
        P adapter = dlopen(adapterPath, RTLD_NOW | RTLD_LOCAL);
        if (!adapter) {
            log("STOP compatibility adapter unavailable: %s", dlerror());
            if (handle) {
                dlclose(handle);
            }
            return nullptr;
        }
        uintptr_t base = gameBase ? gameBase : findGameBase();
        auto initialize =
            reinterpret_cast<bool (*)(uintptr_t)>(dlsym(adapter, "il2cpp_compat_initialize"));
        auto error = reinterpret_cast<const char* (*)()>(dlsym(adapter, "il2cpp_compat_error"));
        bool validated = false;
        if (base && initialize) {
            for (int attempt = 0; attempt < 120; ++attempt) {
                if (initialize(base)) {
                    validated = true;
                    break;
                }
                const char* reason = error ? error() : "";
                if (!strstr(reason, "not initialized"))
                    break;
                if (attempt == 0)
                    log("WAIT compatibility runtime registration initializing");
                sleep(1);
            }
        }
        if (!validated) {
            skyStatus("当前游戏版本与天空适配库不匹配，原天空保持不变");
            log("STOP compatibility validation failed: %s",
                error ? error() : "no initializer/base");
            dlclose(adapter);
            if (handle) {
                dlclose(handle);
            }
            return nullptr;
        }
        log("COMPAT validated runtime base=%p", reinterpret_cast<P>(base));
        if (handle) {
            dlclose(handle);
        }
        handle = adapter;
    }
    if (!bind(handle)) {
        skyStatus("当前游戏缺少天空所需接口，原天空保持不变");
        log("STOP missing runtime APIs; no hook installed");
        if (handle) {
            dlclose(handle);
        }
        return nullptr;
    }
    P domain = nullptr;
    for (int i = 0; i < 120 && !domain; ++i) {
        domain = api.domain_get();
        if (!domain) {
            sleep(1);
        }
    }
    if (!domain) {
        log("FAILED IL2CPP domain unavailable");
        if (handle) {
            dlclose(handle);
        }
        return nullptr;
    }
    P thread = api.thread_attach(domain);
    if (!thread) {
        log("FAILED thread_attach");
        if (handle) {
            dlclose(handle);
        }
        return nullptr;
    }
    runtimeHandle = handle;
    P sky = nullptr;
    for (int i = 0; i < 120 && !sky; ++i) {
        sky = klass("MoleMole", "EnviroSky");
        if (!sky) {
            sleep(1);
        }
    }
    P tick = method(sky, "Tick", 1, "System.Boolean");
#ifdef SKY_REPLACER
    skyGetter = method(sky, "get_Instance", 0);
    tick = method(klass("UnityEngine", "Camera"), "FireOnPreCull", 1, "UnityEngine.Camera");
#endif
    uint32_t implementationFlags = 0;
    const bool signatureOk = tick &&
#ifdef SKY_REPLACER
                             (api.method_get_flags(tick, &implementationFlags) & 0x10) &&
#else
                             !(api.method_get_flags(tick, &implementationFlags) & 0x10) &&
#endif
                             typeName(api.method_get_return_type(tick)) == "System.Void";
    if (!signatureOk) {
        log("FAILED expected instance void EnviroSky.Tick(bool) not found");
    } else {
        // Standard IL2CPP MethodInfo begins with methodPointer. Validate its module first.
        P address = compatMethodPointer ? compatMethodPointer(tick) : *static_cast<P*>(tick);
        Dl_info info{};
        if (!address || !dladdr(address, &info) || !info.dli_fname ||
            (!strstr(info.dli_fname, "libil2cpp.so") &&
             !strstr(info.dli_fname, "libyuanshen.so"))) {
            log("FAILED Tick methodPointer layout/module validation");
        } else {
            const int result = DobbyHook(address,
#ifdef SKY_REPLACER
                                         reinterpret_cast<P>(frameHook),
                                         reinterpret_cast<P*>(&originalFrame));
            ready.store(result == 0 && originalFrame);
            log("REPLACE_HOOK Camera.FireOnPreCull result=%d ready=%d", result, ready.load());
#else
                                         reinterpret_cast<P>(tickHook),
                                         reinterpret_cast<P*>(&originalTick));
            ready.store(result == 0 && originalTick);
            log("HOOK EnviroSky.Tick result=%d ready=%d", result, ready.load());
#endif
        }
    }
    api.thread_detach(thread);
    // Keep the library handle for the lifetime of the installed callback.
    if (!ready.load()) {
        skyStatus("当前游戏版本不支持天空回调，原天空保持不变");
        if (handle) {
            dlclose(handle);
        }
    }
    return nullptr;
}
} // namespace

extern "C" __attribute__((visibility("default"))) void sky_inspector_request() {
    requested.store(true);
    log("REQUEST queued for next EnviroSky.Tick");
}

extern "C" __attribute__((visibility("default"))) int sky_inspector_ready() {
    return ready.load() ? 1 : 0;
}

extern "C" __attribute__((visibility("default"))) void sky_inspector_start() {
    if (initialized.exchange(true)) {
        return;
    }
    pthread_t thread;
    const int error = pthread_create(&thread, nullptr, worker, nullptr);
    if (error == 0) {
        pthread_detach(thread);
    } else {
        initialized.store(false);
        log("FAILED pthread_create=%d", error);
    }
}

__attribute__((constructor)) static void onLoad() {
    log("LOADED native ARM64 inspector; no Frida dependency");
    sky_inspector_start();
}
