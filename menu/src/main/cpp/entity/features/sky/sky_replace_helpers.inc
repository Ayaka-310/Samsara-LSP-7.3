#define SKY_REPLACER
#include "sky_inspector.cpp"
#include <cmath>
#include <fstream>
#include "sky_animation.h"
#include <chrono>

namespace {
std::atomic<int> replacementCommand{2};
bool replacementEnabled = false;

struct SavedLayer {
    P object;
    bool enabled;
};

struct Replacement {
    P gameObject = nullptr;
    int originalLayer = 0;
    P renderer = nullptr;
    P filter = nullptr;
    P originalMaterials = nullptr;
    P originalMesh = nullptr;
    P material = nullptr;
    P mesh = nullptr;
    P texture = nullptr;
    P overlayObject = nullptr;
    P overlayRenderer = nullptr;
    P overlayTransform = nullptr;
    P figureObject = nullptr;
    P figureTransform = nullptr;
    P figureMaterial = nullptr;
    P figureTexture = nullptr;
    P figureMesh = nullptr;
    P originalMaterial = nullptr;
    int originalQueue = 2200;
    P camera = nullptr;
    std::vector<SavedLayer> layers;
    std::vector<uint32_t> pins;
} state;

void keep(P object) {
    if (!object)
        throw std::runtime_error("Cannot preserve null object");
    uint32_t pin = api.gchandle_new(object, true);
    if (!pin)
        throw std::runtime_error("GC preservation failed");
    state.pins.push_back(pin);
}

P makeString(const char* value) {
    auto fn = reinterpret_cast<P (*)(const char*)>(dlsym(runtimeHandle, "il2cpp_string_new"));
    P result = fn(value);
    roots->add(result);
    return result;
}

void checkedInvoke(P mi, P object, P* args = nullptr) {
    unsigned before = failures;
    invoke(mi, object, args);
    if (failures != before)
        throw std::runtime_error("Managed setter/constructor failed");
}

void setObject(P object, const char* name, P value) {
    P args[] = {value};
    checkedInvoke(method(api.object_get_class(object), name, 1), object, args);
}

void setBool(P object, const char* name, bool value) {
    P args[] = {&value};
    checkedInvoke(method(api.object_get_class(object), name, 1), object, args);
}

P component(P go, const char* name) {
    P str = makeString(name);
    P args[] = {str};
    return invoke(method(api.object_get_class(go), "GetComponent", 1, "System.String"), go, args);
}

P allocate(P cls) {
    auto fn = reinterpret_cast<P (*)(P)>(dlsym(runtimeHandle, "il2cpp_object_new"));
    if (!fn || !cls)
        throw std::runtime_error("Cannot allocate managed object");
    P result = fn(cls);
    roots->add(result);
    if (!result)
        throw std::runtime_error("Managed allocation returned null");
    return result;
}

P newArray(const char* space, const char* name, size_t count) {
    auto fn = reinterpret_cast<P (*)(P, uintptr_t)>(dlsym(runtimeHandle, "il2cpp_array_new"));
    P cls = klass(space, name);
    if (!fn || !cls)
        throw std::runtime_error("array allocator/type unavailable");
    P result = fn(cls, count);
    roots->add(result);
    return result;
}

P data(P array) {
    if (!arrayHeaderSize)
        throw std::runtime_error("Array header API unavailable");
    return static_cast<char*>(array) + arrayHeaderSize();
}

bool readBool(P object) {
    return object && *static_cast<uint8_t*>(api.object_unbox(object)) != 0;
}

bool alive(P object) {
    if (!object)
        return false;
    P args[] = {object};
    return readBool(
        invoke(method(klass("UnityEngine", "Object"), "op_Implicit", 1), nullptr, args));
}

void discardState() {
    // Only call after restoring a live renderer, or when its native object has been destroyed.
    P destroy = method(klass("UnityEngine", "Object"), "Destroy", 1, "UnityEngine.Object");
    for (P object : {state.overlayObject,
                     state.figureObject,
                     state.material,
                     state.mesh,
                     state.texture,
                     state.figureMaterial,
                     state.figureMesh,
                     state.figureTexture}) {
        if (alive(object)) {
            P args[] = {object};
            checkedInvoke(destroy, nullptr, args);
        }
    }
    for (uint32_t pin : state.pins)
        api.gchandle_free(pin);
    state = Replacement{};
}

} // namespace
