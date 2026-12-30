#pragma once
void init() {
#include "features.inc"
    for (auto& p : panels) for (auto& r : p.rows) {
        if (r.name == "HUD")
            hud = &r;
        if (r.name == "Entity Glow") entityGlow = &r;
        if (r.name == "Cape") cape = &r;
        if (r.name == "Entity Drawing") entityDrawing = &r;
        if (r.name == "Watermark") watermark = &r;
        if (r.name == "ClickGui")
            gui = &r;
    }
    gui->items.push_back(mode("Style", {"Opai", "Modern", "Neverlose"}));
    gui->items.push_back(mode("Interface", {"LiquidGlass", "Normal"}));
    gui->items.push_back(num("UI Scale", 1.f, .5f, 1.5f, .05f));
    gui->items.push_back(flag("Exclude From Capture", false));
    gui->items.push_back(mode("Language", {"English", "Chinese"}));
    for (S n : {"Theme Color", "Outline", "Health Animation", "Lowercase",
                "Show suffix", "Background", "Shadow", "Right line"})
        hud->items.push_back(flag(n, n == "Lowercase" || n == "Show suffix" ||
                                         n == "Background" || n == "Shadow" || n == "Right line"));
    hud->items.push_back(flag("MusicHUD",true));
    for (auto& panel : panels) for (auto& row : panel.rows) {
        row.id = row.name;
        if(&row!=gui)row.items.push_back(flag("Screen Shortcut", false));
    }
}
