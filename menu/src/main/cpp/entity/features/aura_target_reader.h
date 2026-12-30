#pragma once
#include "aura_target.h"
#include "current_components.h"

namespace AuraTarget {
// The current supported domestic profile already validates this property getter.
// No managed pointers are retained by the renderer or used outside the game tick.
template <class Memory>
View read(Memory& m,
          uintptr_t base,
          uintptr_t entity,
          uint32_t runtime,
          uint32_t config,
          float distance,
          uintptr_t objectName,
          uintptr_t gameObject,
          const View* identity = nullptr) {
    View view;
    if (!entity || !runtime || !std::isfinite(distance) || distance < 0 ||
        m.template value<uint32_t>(base + 0x9622ac0) != 0xd10083ff)
        return view;
    auto manager = m.template value<uintptr_t>(entity + 0x1c0);
    auto array = m.template value<uintptr_t>(manager + 0x78);
    auto count = m.template value<uint64_t>(array + 0x18);
    if (!array || count > 256)
        return view;
    uintptr_t combat = 0;
    for (uint64_t i = 0; i < count; ++i) {
        auto candidate = m.template value<uintptr_t>(array + 0x20 + i * 8);
        if (CurrentComponents::classIs(m, candidate, "EJKHKEGPOAJ") &&
            CurrentComponents::same(m.template value<uintptr_t>(candidate + 0x28), entity)) {
            combat = candidate;
            break;
        }
    }
    if (!combat)
        return view;
    auto property = reinterpret_cast<float (*)(void*, int, void*)>(base + 0x9622ac0);
    view.health = property(reinterpret_cast<void*>(combat), 1010, nullptr);
    view.maximum = property(reinterpret_cast<void*>(combat), 2000, nullptr);
    view.runtime = runtime;
    view.config = config;
    view.distance = distance;
    if (!view.valid())
        return {};
    if (identity && !identity->resource.empty() && identity->runtime == runtime &&
        identity->config == config) {
        view.resource = identity->resource;
        view.fallback = identity->fallback;
        return view;
    }
    auto object = m.template value<uintptr_t>(entity + gameObject);
    if (CurrentComponents::classIs(m, object, "GameObject") &&
        m.template value<uintptr_t>(object + 0x10)) {
        auto getter = reinterpret_cast<uintptr_t (*)(void*, void*)>(base + objectName);
        auto text = getter(reinterpret_cast<void*>(object), nullptr);
        int length = m.template value<int>(text + 0x10);
        if (text && length > 0 && length <= 256) {
            std::u16string wide(length, 0);
            if (m.read(text + 0x14, wide.data(), wide.size() * 2)) {
                for (auto c : wide)
                    view.resource += c < 128 ? char(c) : '?';
            }
        }
    }
    return view;
}
} // namespace AuraTarget
