#pragma once
void persist(int slot, bool write);
void save(int slot) { persist(slot, true); }

// Stable row/setting names make newly added settings independent of legacy ordering.
S lastConfiguration;
bool configurationDirty = true;
S configurationSnapshot() {
    ostringstream out;
    out << "SAMSARA_CONFIG 2\n" << setprecision(6);
    for (auto& panel : panels) {
        out << "P " << quoted(panel.name) << ' ' << panel.x << ' ' << panel.y << ' ' << panel.open << '\n';
        for (auto& row : panel.rows) {
            out << "R " << quoted(row.id) << ' ' << row.on << ' ' << row.key << ' ' << row.quickX << ' ' << row.quickY << '\n';
            for (auto& setting : row.items) {
                if(setting.type==3||setting.type==5)continue;
                if(setting.type==4){out<<"X "<<quoted(row.id)<<' '<<quoted(setting.name)<<' '<<quoted(setting.text)<<'\n';continue;}
                out << "S " << quoted(row.id) << ' ' << quoted(setting.name) << ' ' << setting.v << '\n';
            }
        }
    }
    out << "I " << islandAnchorX << ' ' << islandAnchorY << '\n';
    for (int i = 0; i < 6; ++i) out << "H " << i << ' ' << widgets[i].x << ' ' << widgets[i].y << '\n';
    for (int i = 0; i < 3; ++i) out << "O " << i << ' ' << offsetX[i] << ' ' << offsetY[i] << '\n';
    return out.str();
}
bool saveConfiguration() {
    S snapshot = configurationSnapshot();
    if (snapshot == lastConfiguration) { configurationDirty = false; return true; }
    auto path = root / "configuration-v1.txt", temporary = root / "configuration-v1.tmp";
    ofstream out(temporary, ios::binary | ios::trunc);
    out << snapshot;
    out.close();
    if (out.fail()) return false;
#ifdef _WIN32
    filesystem::remove(path); // Android rename replaces atomically; Windows CRT does not.
#endif
    if (rename(temporary.string().c_str(), path.string().c_str()) != 0) return false;
    lastConfiguration = snapshot;
    configurationDirty = false;
    return true;
}
void loadConfiguration(filesystem::path path = {}) {
    ifstream file(path.empty() ? root / "configuration-v1.txt" : path);
    S header;
    if (!getline(file, header) || (header != "SAMSARA_CONFIG 1" && header != "SAMSARA_CONFIG 2")) return;
    bool oldShortcutUnits = header == "SAMSARA_CONFIG 1";
    S line;
    while (getline(file, line)) {
        istringstream input(line);
        char type = 0; S name, settingName; float a, b, v; int index, enabled, key;
        input >> type;
        if(type=='X'){
            S value;
            if(input>>quoted(name)>>quoted(settingName)>>quoted(value)&&value.size()<=4096)
                for(auto& panel:panels)for(auto& row:panel.rows)if(row.id==name)
                    for(auto& setting:row.items)if(setting.type==4&&setting.name==settingName)setting.text=value;
        } else if (type == 'P' && input >> quoted(name) >> a >> b >> enabled && isfinite(a) && isfinite(b)) {
            for (auto& panel : panels) if (panel.name == name) { panel.x = a; panel.y = b; panel.open = enabled != 0; }
        } else if (type == 'R' && input >> quoted(name) >> enabled >> key >> a >> b && isfinite(a) && isfinite(b)) {
            for (auto& panel : panels) for (auto& row : panel.rows) if (row.id == name) {
                row.on = enabled != 0; row.key = key >= ImGuiKey_NamedKey_BEGIN && key < ImGuiKey_NamedKey_END ? key : 0;
                if (oldShortcutUnits && a >= 0 && b >= 0) {
                    auto display = ImGui::GetIO().DisplaySize;
                    float previousUnit = min(display.x / 852, display.y / 432) / screenDensity;
                    a *= previousUnit; b *= previousUnit;
                }
                row.quickX = a; row.quickY = b;
            }
        } else if ((type == 'S' || type == 'T') && input >> quoted(name) >> quoted(settingName) >> v && isfinite(v)) {
            auto apply = [&](Row& row) {
                for (auto& setting : row.items) if (setting.name == (settingName=="InventoryHUD"?"PartyHUD":settingName=="TargetHUD"?"EnemyHUD":settingName)) setting.v = clamp(v, setting.l, setting.h);
            };
            if (type == 'S') { for (auto& panel : panels) for (auto& row : panel.rows) if (row.id == name) apply(row); }

        } else if (type == 'I' && input >> a >> b && isfinite(a) && isfinite(b) && a>=0 && a<=1 && b>=0) {
            islandAnchorX=a;islandAnchorY=b;
        } else if ((type == 'H' || type == 'O') && input >> index >> a >> b && isfinite(a) && isfinite(b)) {
            if (type == 'H' && index >= 0 && index < 6) { widgets[index].x = a; widgets[index].y = b; }
            if (type == 'O' && index >= 0 && index < 3) { offsetX[index] = a; offsetY[index] = b; }
        }
    }
    lastConfiguration = configurationSnapshot();
}
void autosaveConfiguration() {
    if (!configurationDirty) return;
    static float checked = -1;
    if (T - checked < .5f && T >= checked) return;
    checked = T;
    saveConfiguration();
}

void persist(int slot, bool write) {
    if(!slot)return;
    auto path=root/("preset"+to_string(slot)+".txt");
    if(write){ofstream out(path,ios::binary|ios::trunc);out<<configurationSnapshot();}
    else loadConfiguration(path);
}
