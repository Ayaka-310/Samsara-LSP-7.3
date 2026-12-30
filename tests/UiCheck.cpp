// Backend-independent checks. GLES textures and blur require a real Android surface.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>
#include "imgui.h"

constexpr float PI = 3.141592653589793f;
ImVec2 V(float x, float y) {
    return ImVec2(x, y);
}
bool demoScene = true;
bool portraitUI(const std::string&,bool,unsigned,float,float,float,float){return false;}
ImFont *font, *google, *product, *rock, *rockM, *rockB, *regular, *bold;
void snapshotScene() {
}
void frost(float, float, float, float, float, float = 1) {
}
void potion(float, float, int) {
}
void imageUI(std::string, float, float, float, float, unsigned = 0xffffff, float = 1, float = 0,
             float = 1) {
}
#define SAMSARA_HEADLESS
#include <set>
#include "ui/MenuRenderer.hpp"

void require(bool result, const char* label) {
    if (!result) {
        fprintf(stderr, "FAIL %s\n", label);
        exit(1);
    }
    printf("PASS %s\n", label);
}
void frame(int count = 1) {
    for (int i = 0; i < count; ++i) {
        ImGui::NewFrame();
        render();
        ImGui::Render();
    }
}
void tap(float x, float y, int button = 0) {
    auto& io = ImGui::GetIO();
    io.AddMousePosEvent(x * scale, y * scale);
    io.AddMouseButtonEvent(button, true);
    io.AddMouseButtonEvent(button, false);
    frame(5);
}
int main(int argc, char** argv) {
    setvbuf(stdout,nullptr,_IONBF,0);
    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = V(1610, 810);
    io.DeltaTime = 1.f / 60;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    font = google = product = rock = rockM = rockB = regular = bold = zhFace = io.Fonts->AddFontDefault();
    root = filesystem::temp_directory_path() /
           ("samsara-check-" + to_string(chrono::steady_clock::now().time_since_epoch().count()));
    filesystem::create_directory(root);
    init();
    setMenuVisible(false);
    require(start < 0, "initial hide preserves first-frame initialization");
    frame(32);
    require(!menu && widgets[0].w > 0, "hidden startup still initializes layout");
    setMenuVisible(true);
    frame(32);
    require(style() == 0 && opacity > .99f, "Opai opens");
    require(!chinese, "English is the default language");
    Setting* languageSetting = nullptr;
    for (auto& setting : gui->items) if (setting.name == "Language") languageSetting = &setting;
    require(languageSetting != nullptr, "language selection lives inside interface settings");
    languageSetting->v = 1;
    frame(2);
    require(chinese, "language selection switches to Chinese");
    require(saveConfiguration(), "language preference saves with configuration");
    languageSetting->v = 0; loadConfiguration(); frame(2);
    require(chinese, "language preference restores");
    panels[3].rows[0].on=false;
    frame(2);
    tap(panels[3].x+30, panels[3].y + 31, 1);
    require(panels[3].rows[0].open && !panels[3].rows[0].on, "hold opens settings without switching");
    tap(panels[3].x+30, panels[3].y + 31);
    require(panels[3].rows[0].on, "tap toggles row");
    save(1);
    panels[3].rows[0].on = false;
    persist(1, false);
    require(panels[3].rows[0].on, "preset round trip");
    switchTo(1);
    frame(34);
    float previousSections=0;for(int i:{0,1})previousSections+=panels[i].rows.empty()?66:42+34*((panels[i].rows.size()+1)/2);
    tap(W / 2 - 90, H / 2 - 171.5f + previousSections + 45, 1);
    frame(25);
    require(windows.size() == 1 && windows[0].h > 100, "Modern window");
    query = "披风";
    require(match(panels[3].rows[0]), "Chinese search");
    query = "Cape";
    require(match(panels[3].rows[0]), "English search");
    switchTo(2);
    frame(30);
    require(style() == 2 && ImGui::GetDrawData()->TotalVtxCount > 1000, "Neverlose layout");
    change(false);
    frame(32);
    require(opacity < .01f, "close transition");
    edit = true;
    frame(12);
    require(ImGui::GetDrawData()->TotalVtxCount > 500, "HUD editor");
    require(gui && any_of(panels[4].rows.begin(), panels[4].rows.end(),
                         [](Row& row) { return &row == gui; }), "UI selector is in Misc");
    for (int selected : {0, 1, 2}) {
        gui->items[1].v = selected;
        frame(32);
        require(style() == selected && menu && !edit, "in-menu style selection opens requested UI");
        require(ImGui::GetDrawData()->TotalVtxCount > 1000, "selected style renders");
    }
    setMenuVisible(false);
    frame(32);
    require(!menu && !edit && !focusSearch, "volume-down state hides menu and editor");
    require(ImGui::GetDrawData()->TotalVtxCount > 500, "HUD keeps rendering while menu is hidden");
    setMenuVisible(true);
    frame(32);
    require(menu, "volume-up state shows menu");
    setMenuVisible(true);
    frame(32);
    require(menu, "repeated show is idempotent");
    setMenuVisible(false);
    setMenuVisible(false);
    require(!menu, "repeated hide stays hidden");
    if (argc > 1 && string(argv[1]) == "--clock-repro") {
        gui->items[1].v = 0;
        setMenuVisible(true);
        frame(32);
        ImGui::DestroyContext();
        ImGui::CreateContext();
        auto& fresh = ImGui::GetIO();
        fresh.IniFilename = nullptr;
        fresh.DisplaySize = V(1610, 810);
        fresh.DeltaTime = 1.f / 60;
        fresh.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        font = google = product = rock = rockM = rockB = regular = bold = zhFace = fresh.Fonts->AddFontDefault();
        T = 120; start = 0; opacity = 1; zoom = closeZ = 1;
        gui->items[1].v = 0;
        setMenuVisible(false);
        require(start <= uiNow(), "animation uses current context time, not stale frame time");
        frame(1);
        require(isfinite(z) && z > 0 && isfinite(opacity) && isfinite(zoom),
                "context recreation never produces invalid font scale");
        for (int cycle = 0; cycle < 20; ++cycle) {
            float previousTime = T;
            ImGui::DestroyContext();
            ImGui::CreateContext();
            auto& next = ImGui::GetIO();
            next.IniFilename = nullptr;
            next.DisplaySize = V(1610, 810);
            next.DeltaTime = 1.f / 60;
            next.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
            font = google = product = rock = rockM = rockB = regular = bold = zhFace = next.Fonts->AddFontDefault();
            resetUiContextClock();
            setMenuVisible(false);
            frame(1);
            require(T >= previousTime && isfinite(z) && z > 0, "repeated context rebuild has monotonic time");
            setMenuVisible(true);
            gui->items[1].v = cycle % 3;
            frame(3);
            require(isfinite(zoom) && zoom > 0 && isfinite(opacity), "recreated UI animates all styles safely");
        }
    }
    setMenuVisible(true);
    for (int selected : {1, 2, 0}) {
        frame(32);
        gui->items[1].v = selected;
        frame(32);
        require(style() == selected, "in-menu setting switches requested UI");
        setMenuVisible(false);
        frame(1);
        require(opacity > 0 && opacity < 1 && isfinite(zoom), "closing animation renders intermediate frames");
        frame(31);
        require(!menu && hud->on && ImGui::GetDrawData()->TotalVtxCount > 500,
                "all styles preserve HUD when menu is hidden");
        setMenuVisible(true);
        frame(1);
        require(opacity > 0 && opacity < 1 && isfinite(zoom), "opening animation renders intermediate frames");
    }
    require(panels[0].name=="Combat"&&panels[1].name=="Movement"&&panels[2].name=="Player"&&panels[3].name=="Visual"&&panels[4].name=="Misc","all original categories remain");
    for(auto& panel:panels)for(auto& row:panel.rows)
        require(row.id=="Save Game Accounts"||row.id=="Music Player"||row.id=="HUD"||row.id=="Cape"||row.id=="ClickGui"||row.id=="Watermark"||row.id=="Entity Drawing"||row.id=="Entity Glow"||any_of(begin(featureNames),end(featureNames),[&](const char* name){return row.id==name;}),"only implemented or imported features remain");
    // New per-feature setting is present even on rows that previously had no settings.
    for (auto& panel : panels) for (auto& row : panel.rows)
        require(!row.id.empty() && (&row==gui || row.items.back().name == "Screen Shortcut"), "every feature offers a shortcut");
    setMenuVisible(false);frame(40);
    require(!musicRegions.empty(),"music HUD captures controls while the main menu is hidden");
    musicCommands.clear();musicState.duration=120000;
    auto playRegion=*find_if(musicRegions.begin(),musicRegions.end(),[](auto& r){return r.action==4;});
    shortcutTouch(0,playRegion.x+2,playRegion.y+2,0,0);shortcutTouch(2,0,0,0,0);
    require(musicCommands.size()==1&&musicCommands.back().first==4,"music play button routes a real playback command without opening the menu");
    musicCommands.clear();
    auto seekRegion=*find_if(musicRegions.begin(),musicRegions.end(),[](auto& r){return r.action==6;});
    shortcutTouch(0,seekRegion.x+seekRegion.w*.75f,seekRegion.y+2,0,0);shortcutTouch(2,0,0,0,0);
    require(musicCommands.size()==1&&musicCommands.back().first==6&&abs(musicCommands.back().second-750000)<2,"music progress touches seek to the correct fraction");
    musicCommands.clear();
    auto& overlap=panels[3].rows[0];bool oldOverlap=overlap.on;
    quickRegions.push_back({&overlap,playRegion.x,playRegion.y,playRegion.w,playRegion.h});
    shortcutTouch(0,playRegion.x+2,playRegion.y+2,0,0);shortcutTouch(2,0,0,0,0);
    require(overlap.on!=oldOverlap&&musicCommands.empty(),"foreground shortcuts keep priority when overlapping the music card");
    quickRegions.clear();overlap.on=oldOverlap;
    musicCommands.clear();float musicX=widgets[5].x,musicY=widgets[5].y;
    shortcutTouch(0,(musicX+3)*scale,(musicY+125)*scale,0,0);shortcutTouch(1,0,0,-40*scale,-30*scale);shortcutTouch(2,0,0,-40*scale,-30*scale);
    require(musicCommands.empty()&&widgets[5].x<musicX&&widgets[5].y<musicY,"dragging the music card moves it without skipping or playing");
    saveConfiguration();float savedMusicX=widgets[5].x;widgets[5].x=0;loadConfiguration();
    require(abs(widgets[5].x-savedMusicX)<.01f,"music HUD position restores automatically");
    widgets[5].x=musicX;widgets[5].y=musicY;
    hud->items[14].v=0;frame(40);require(musicRegions.empty(),"disabling MusicHUD removes its touch regions");hud->items[14].v=1;frame(40);
    Row *uidRow=nullptr,*wideRow=nullptr;
    for(auto& row:panels[3].rows){if(row.id=="UID Display")uidRow=&row;if(row.id=="Wide Angle")wideRow=&row;}
    require(uidRow&&wideRow&&!uidRow->on&&!wideRow->on,"UID and wide angle default off in Visual");
    require(uidRow->items[1].type==4&&wideRow->items[0].l==30&&wideRow->items[0].h==120,"UID custom input and FOV range are exposed");
    uidRow->on=true;uidRow->items[0].v=1;uidRow->items[1].text=u8"zako 自定义 \"UID\"";uidRow->items[2].v=0;
    wideRow->on=true;wideRow->items[0].v=103;saveConfiguration();
    uidRow->on=false;uidRow->items[1].text="";wideRow->items[0].v=75;loadConfiguration();
    require(uidRow->on&&uidRow->items[0].v==1&&uidRow->items[1].text==u8"zako 自定义 \"UID\""&&uidRow->items[2].v==0,"UID mode, Unicode text and profile choice restore");
    require(wideRow->on&&wideRow->items[0].v==103,"wide angle value and enabled state restore");
    uidRow->on=wideRow->on=false;uidRow->items[1].text="zako";uidRow->items[0].v=0;uidRow->items[2].v=1;wideRow->items[0].v=75;
    auto paimonRow=find_if(panels[3].rows.begin(),panels[3].rows.end(),[](const Row& row){return row.id=="Show Paimon";});
    require(paimonRow!=panels[3].rows.end()&&!paimonRow->on&&paimonRow->items.back().name=="Screen Shortcut","Paimon uses Visual settings and shortcuts, default off");
    paimonRow->on=true;saveConfiguration();paimonRow->on=false;loadConfiguration();require(paimonRow->on,"Paimon enabled state restores");paimonRow->on=false;
    auto accountsRow=find_if(panels[4].rows.begin(),panels[4].rows.end(),[](const Row& row){return row.id=="Save Game Accounts";});
    require(accountsRow!=panels[4].rows.end()&&accountsRow->on,"game account auto-save defaults on in Misc");
    gameAccountCommands.clear();accountsRow->items[0].v=1;accountsRow->items[1].v=1;frame(2);
    require(gameAccountCommands==vector<int>({1,2})&&accountsRow->items[0].v==0&&accountsRow->items[1].v==0,"game QR and account-manager actions dispatch once");
    gameAccountCommands.clear();accountsRow->on=false;saveConfiguration();accountsRow->on=true;loadConfiguration();frame(2);require(!saveGameAccounts,"game account autosave preference restores");accountsRow->on=true;
    GameFeatures::CameraStateBuffer cameraState;
    for(size_t i=0;i<cameraState.bytes.size();++i)cameraState.bytes[i]=static_cast<unsigned char>(i);
    double originalFov=62;memcpy(cameraState.bytes.data(),&originalFov,8);auto unchanged=cameraState.bytes;
    require(cameraState.overrideFov(105),"camera state accepts finite FOV");
    double fov=0;memcpy(&fov,cameraState.bytes.data(),8);
    require(fov==105&&equal(cameraState.bytes.begin()+8,cameraState.bytes.end(),unchanged.begin()+8),"wide angle preserves all other camera state bytes");
    require(cameraState.overrideFov(999),"wide angle clamps requested FOV");memcpy(&fov,cameraState.bytes.data(),8);require(fov==120,"wide angle upper limit");
    double invalidFov=std::numeric_limits<double>::quiet_NaN();memcpy(cameraState.bytes.data(),&invalidFov,8);auto invalidState=cameraState.bytes;
    require(!cameraState.overrideFov(90)&&cameraState.bytes==invalidState,"invalid camera state stays untouched");
    uint32_t parsedId=0;
    require(GameFeatures::parseId("4294967295",parsedId)&&parsedId==UINT32_MAX&&!GameFeatures::parseId("4294967296",parsedId)&&!GameFeatures::parseId("1e7",parsedId),"spawn IDs preserve full uint32 precision and reject overflow/exponents");
    for(int action=GameFeatures::Start;action<GameFeatures::ActionCount;++action)
        require(GameFeatures::validAction(GameFeatures::Spawn,action),"all registered spawn actions pass production dispatch guard");
    require(!GameFeatures::validAction(-1,GameFeatures::Generate)&&!GameFeatures::validAction(GameFeatures::Count,GameFeatures::Generate)&&!GameFeatures::validAction(GameFeatures::Spawn,GameFeatures::ActionCount),"invalid actions and features rejected");
    Row* spawnRow=nullptr;
    for(auto& row:panels[2].rows)if(row.id=="Entity Spawn")spawnRow=&row;
    require(spawnRow!=nullptr,"entity spawn uses an integrated Player settings row");
    auto& idSetting=*find_if(spawnRow->items.begin(),spawnRow->items.end(),[](auto& s){return s.name=="Config ID";});
    idSetting.text="4294967295";saveConfiguration();idSetting.text="1";loadConfiguration();
    require(idSetting.text=="4294967295","text configuration IDs round trip without float conversion");
    auto& layoutSetting=*find_if(spawnRow->items.begin(),spawnRow->items.end(),[](auto& s){return s.name=="Layout File";});
    layoutSetting.text="/sdcard/Download/layout.json";saveConfiguration();layoutSetting.text.clear();loadConfiguration();
    require(layoutSetting.text=="/sdcard/Download/layout.json","layout file path auto configuration round trip");
    auto picker=find_if(spawnRow->items.begin(),spawnRow->items.end(),[](auto& s){return s.name=="Choose Layout File";});
    require(picker!=spawnRow->items.end(),"file chooser action exists");
    picker->v=1;frame();
    require(layoutPickerRequest&&picker->v==0&&!layoutSetting.visible,"chooser request consumed and manual path hidden");
    layoutPickerRequest=false;layoutPickerStatus.clear();
    require(any_of(spawnRow->items.begin(),spawnRow->items.end(),[](auto& s){return s.name=="Spawn Once"&&s.type==3;}),"repeat spawn action exists");
    require(any_of(spawnRow->items.begin(),spawnRow->items.end(),[](auto& s){return s.name=="Generate Built-in Layout"&&s.type==3;}),"built-in layout action exists");
    require(none_of(spawnRow->items.begin(),spawnRow->items.end(),[](auto& s){return s.name=="Try Network Sync";}),"network sync has no user switch");
    Row *auraRow=nullptr,*anchorRow=nullptr,*pickupRow=nullptr;
    for(auto& row:panels[0].rows)if(row.id=="Aura 1")auraRow=&row;
    for(auto& row:panels[2].rows){if(row.id=="Silent Anchors")anchorRow=&row;if(row.id=="Silent Pickup")pickupRow=&row;}
    require(auraRow&&anchorRow&&pickupRow,"combat and route controls use the original categories");
    frame(2);
    require(!auraRow->items[5].visible&&!auraRow->items[8].visible,"advanced random damage and element pool controls collapse by default");
    auraRow->items[4].v=auraRow->items[7].v=1;frame(2);
    require(auraRow->items[5].visible&&auraRow->items[8].visible,"enabling random options reveals their matching controls");
    auraRow->items[4].v=auraRow->items[7].v=0;
    anchorRow->on=true;pickupRow->on=false;toggle(*pickupRow);
    require(!anchorRow->on&&pickupRow->on,"silent workflows cannot run over each other");
    pickupRow->on=false;
    for(auto& setting:spawnRow->items)if(setting.type==3)setting.v=1;
    auto saved=configurationSnapshot();
    require(saved.find("Clear Spawned")==S::npos&&saved.find("Load Layout")==S::npos&&saved.find("Stop Layout")==S::npos&&saved.find("Status")==S::npos,"actions and live status never persist as pending commands");
    for(auto& setting:spawnRow->items)if(setting.type==3)setting.v=0;
    Row& quick = panels[3].rows[0];
    openWindow(entityGlow,0,0);
    windows.back().visible=false;
    openWindow(entityGlow,0,0);
    require(windows.back().visible,"closed glow settings can be reopened");
    windows.clear();
    quick.items.back().v = 1;
    quick.on = false;
    setMenuVisible(false);
    frame(40);
    require(quickRegions.size() == 1, "shortcut remains visible with main menu hidden");
    auto region = quickRegions[0];
    quickTouch(0, region.x + 4, region.y + 4, 0, 0);
    quickTouch(2, 0, 0, 0, 0);
    require(quick.on && !menu, "shortcut toggles feature without opening menu");
    float oldX = quick.quickX, oldY = quick.quickY;
    quickTouch(0, region.x + 4, region.y + 4, 0, 0);
    quickTouch(1, 0, 0, -30 * scale, 40 * scale);
    quickTouch(2, 0, 0, 0, 0);
    require(quick.on && quick.quickX != oldX && quick.quickY != oldY, "drag moves shortcut without toggling");
    frame(2);
    region = quickRegions[0];
    quickTouch(0, region.x - 10, region.y - 10, 0, 0);
    quickTouch(2, 0, 0, 0, 0);
    require(quick.on, "outside touch does not toggle shortcut");
    for (int selected : {0, 1, 2}) {
        gui->items[1].v = selected;
        frame(40);
        setMenuVisible(false);
        frame(40);
        require(quickRegions.size() == 1 && ImGui::GetDrawData()->TotalVtxCount > 500,
                "shortcut renders in each theme alongside HUD");
    }
    for (float density : {1.f, 2.f, 3.f, 4.f}) {
        screenDensity = density;
        for (ImVec2 viewport : {V(1080, 2400), V(2400, 1080), V(3392, 2400)}) {
            ImGui::GetIO().DisplaySize = viewport;
            setMenuVisible(false);
            frame(40);
            require(quickRegions.size() == 1 && quickRegions[0].w / density >= 44 && quickRegions[0].w / density <= 96
                    && abs(quickRegions[0].h / density - 24) < .01f,
                    "compact shortcut keeps density-independent size on phone and tablet");
            require(scale > 0 && scale <= min(viewport.x / 852, viewport.y / 432),
                    "UI automatically fits phone and tablet viewport");
        }
    }
    auto& viewportIo=ImGui::GetIO();
    for(auto dimensions:vector<array<int,4>>{{3200,1440,1600,1200},{1000,750,2000,1500},{2400,1080,1920,1080},{1080,2400,2400,1080}}){
        viewportIo.DisplaySize=V(dimensions[0],dimensions[1]);viewportIo.DisplayFramebufferScale=V(float(dimensions[2])/dimensions[0],float(dimensions[3])/dimensions[1]);
        screenDensity=3;gui->items[1].v=0;setMenuVisible(true);frame(40);
        panels[0].scroll=panels[0].dest=0;for(auto& row:panels[0].rows)row.open=false;panels[0].open=true;frame(40);
        bool before=panels[0].rows[0].on;tap(panels[0].x+12,panels[0].y+30);
        require(panels[0].rows[0].on!=before,"view-local taps hit the drawn row independently of framebuffer size/aspect ratio");
        require(abs(viewportIo.DisplaySize.x*viewportIo.DisplayFramebufferScale.x-dimensions[2])<1&&abs(viewportIo.DisplaySize.y*viewportIo.DisplayFramebufferScale.y-dimensions[3])<1,"framebuffer scale preserves the actual EGL buffer dimensions");
        setMenuVisible(false);frame(40);require(quickRegions.size()==1,"window resize recreates current shortcut hit regions");
        const auto region=quickRegions[0];bool enabledBefore=region.row->on;
        shortcutTouch(0,region.x+region.w*.5f,region.y+region.h*.5f,0,0);shortcutTouch(2,0,0,0,0);
        require(region.row->on!=enabledBefore,"shortcut rectangles and taps share view coordinates after resize");
    }
    for(int theme:{0,1,2})for(float requested:{.6f,1.f,1.5f}){
        for(auto& setting:gui->items)if(setting.name=="UI Scale")setting.v=requested;
        windows.clear();nav=0;ndest=nscroll=0;query.clear();
        gui->items[1].v=theme;screenDensity=3;viewportIo.DisplaySize=V(3200,1440);viewportIo.DisplayFramebufferScale=V(.5f,1200.f/1440);
        setMenuVisible(true);frame(50);
        panels[0].x=37;panels[0].y=33;panels[0].scroll=panels[0].dest=0;for(auto& row:panels[0].rows)row.open=false;
        quick.quickX=80;quick.quickY=100;widgets[3].x=35;widgets[3].y=H-80;offsetX[theme]=11;offsetY[theme]=13;
        if(theme==1){openWindow(&panels[0].rows[0],cx-250,H/2-171.5f);windows.back().x=W-157;windows.back().y=H-windows.back().h-5;}
        frame(50);float homeX=panels[0].x,homeY=panels[0].y,homeHudX=widgets[3].x,homeHudY=widgets[3].y,homeQuickX=quick.quickX,homeQuickY=quick.quickY;
        float popupX=theme==1?windows.back().x:0,popupY=theme==1?windows.back().y:0;
        for(int round=0;round<3;++round)for(auto dims:vector<array<int,5>>{{1000,750,2000,1500,3},{1080,2400,2400,1080,3},{3392,2400,1696,1200,2},{1400,1050,1400,1050,2},{3200,1440,1600,1200,3}}){
            viewportIo.DisplaySize=V(dims[0],dims[1]);viewportIo.DisplayFramebufferScale=V(float(dims[2])/dims[0],float(dims[3])/dims[1]);screenDensity=float(dims[4]);frame(50);
            require(!menuBounds.empty()&&!menuTitleRegions.empty(),"each theme publishes actual drawn bounds and title hit areas after window switching");
            for(auto r:menuBounds)require(isfinite(r.x)&&isfinite(r.y)&&r.x>=-.5f&&r.y>=-.5f&&r.x+r.z<=dims[0]+.5f&&r.y+r.w<=dims[1]+.5f,"phone/tablet fullscreen/small-window menus and popups stay inside the View");
            auto main=menuBounds.front();float x,y;
            if(theme==0){x=(panels[0].x+12)*scale;y=(panels[0].y+30)*scale;}
            else if(theme==1){x=main.x+main.z*(289.f/500);y=main.y+main.w*(47.f/343);}
            else{x=main.x+main.z*(442.f/760);y=main.y+main.w*(126.5f/620);}
            bool wasOn=panels[0].rows[0].on;
            viewportIo.AddMousePosEvent(x,y);viewportIo.AddMouseButtonEvent(0,true);viewportIo.AddMouseButtonEvent(0,false);frame(5);
            require(panels[0].rows[0].on!=wasOn,"every theme's real feature switch receives the view-local tap across aspect ratio and density changes");
            auto title=menuTitleRegions.front(),beforeDrag=menuBounds.front();
            float pressX=title.x+min(30.f,title.z*.25f),pressY=title.y+title.w*.5f;
            float shiftX=beforeDrag.x+beforeDrag.z+16<dims[0]?8.f:-8.f,shiftY=beforeDrag.y+beforeDrag.w+16<dims[1]?8.f:-8.f;
            viewportIo.AddMousePosEvent(pressX,pressY);viewportIo.AddMouseButtonEvent(0,true);frame(2);
            viewportIo.AddMousePosEvent(pressX+shiftX,pressY+shiftY);frame(3);
            require(abs(menuBounds.front().x-beforeDrag.x)+abs(menuBounds.front().y-beforeDrag.y)>1,"every theme drags from its actual drawn title region after window changes");
            viewportIo.AddMousePosEvent(pressX,pressY);frame(3);viewportIo.AddMouseButtonEvent(0,false);frame(3);

        }
        require(abs(panels[0].x-homeX)<.01f&&abs(panels[0].y-homeY)<.01f&&abs(widgets[3].x-homeHudX)<.01f&&abs(widgets[3].y-homeHudY)<.01f,"returning to fullscreen restores panel and HUD positions without cumulative clamp drift");
        require(abs(quick.quickX-homeQuickX)<.01f&&abs(quick.quickY-homeQuickY)<.01f,"returning to fullscreen restores shortcut placement");
        if(theme==1)require(abs(windows.back().x-popupX)<.01f&&abs(windows.back().y-popupY)<.01f,"Modern popup position survives fullscreen/small-window round trips");
    }
    for(auto& setting:gui->items)if(setting.name=="UI Scale")setting.v=1;
    windows.clear();gui->items[1].v=0;setMenuVisible(false);
    drag=31;dragged=1;quickSelected=&panels[3].rows[0];partySelected=1;musicSelected=4;moving=&gui->items[0];
    cancelPointerState();require(drag==-1&&dragged==-1&&!quickSelected&&partySelected==-1&&musicSelected==-1&&!moving&&quickRegions.empty(),"resize cancels old menu/HUD/party/music drags before new coordinates are used");
    viewportIo.DisplayFramebufferScale=V(1,1);
    screenDensity = 3;
    ImGui::GetIO().DisplaySize = V(1610, 810);
    offsetX[1] = 17; offsetY[2] = 23;
    panels[1].x = 91; widgets[2].x = 42;
    require(saveConfiguration(), "configuration save succeeds");
    float savedX = quick.quickX, savedY = quick.quickY;
    quick.on = false; quick.items.back().v = 0; quick.quickX = quick.quickY = -1;
    offsetX[1] = offsetY[2] = 0; panels[1].x = widgets[2].x = 0;
    loadConfiguration();
    require(quick.on && quick.items.back().v == 1 && abs(quick.quickX - savedX) < .001f && abs(quick.quickY - savedY) < .001f,
            "configuration restores feature state, shortcut flag and position");
    require(offsetX[1] == 17 && offsetY[2] == 23 && panels[1].x == 91 && widgets[2].x == 42,
            "configuration restores menu and HUD positions");
    quick.on = false;
    require(saveConfiguration(), "configuration can atomically replace previous save");
    quick.on = true; loadConfiguration();
    require(!quick.on, "latest disabled state is restored too");
    Setting* captureSetting = nullptr;
    for (auto& setting : gui->items) if (setting.name == "Exclude From Capture") captureSetting = &setting;
    require(captureSetting && !captureExcluded(), "capture exclusion is available and opt-in");
    captureSetting->v = 1;
    require(captureExcluded(), "capture flag follows the UI setting");
    setMenuVisible(false);
    frame(40);
    require(captureExcluded() && ImGui::GetDrawData()->TotalVtxCount > 500,
            "capture preference does not disable HUD or rendering");
    require(saveConfiguration(), "capture preference saves");
    captureSetting->v = 0; loadConfiguration();
    require(captureExcluded(), "capture preference restores on restart");
    captureSetting->v = 0; saveConfiguration();
    captureSetting->v = 1; loadConfiguration();
    require(!captureExcluded(), "disabled capture preference restores too");
    gui->items[1].v = 2;
    saveConfiguration();
    coldUiStart = true;
    start = -1;
    frame(2);
    require(style() == 0 && chinese, "cold startup selects Opai while preserving chosen language");
    require(watermark && watermark->on && string(islandBrand) == "zako", "watermark defaults on and island uses zako");
    for (int row : {-1, 0, 1, 2}) {
        auto a = watermarkAnchor(row, 0, 500, 125, 0, V(0, 0));
        auto b = watermarkAnchor(row, 0, 500, 125, 10, V(0, 0));
        float angle = watermarkLaneAngle(row);
        require(abs((b.x-a.x)*sinf(angle)-(b.y-a.y)*cosf(angle)) < .001f,
                "watermark moves along its tilted text direction");
        auto end = watermarkAnchor(row, 0, 500, 125, 500, V(0, 0));
        auto next = watermarkAnchor(row, 1, 500, 125, 0, V(0, 0));
        require(abs(end.x-next.x) + abs(end.y-next.y) < .001f, "watermark repeat wraps seamlessly");
    }
    require(watermarkLaneAngle(0) * watermarkLaneAngle(1) < 0 && watermarkTravel(30, 0, 500) == 0,
            "watermark alternates slopes and supports stationary speed");
    setMenuVisible(false);
    hud->on = false;
    frame(40);
    require(watermarkTileCount > 0, "watermark stays visible independently of menu and HUD");
    require(watermarkOpacity==.18f&&watermarkSize==14&&watermarkSpeed==18,"watermark appearance uses fixed constants");
    require(none_of(watermark->items.begin(),watermark->items.end(),[](const Setting& s){return s.name=="Opacity"||s.name=="Text Size"||s.name=="Speed";}),"watermark exposes no appearance controls");
    watermark->on = false;

    saveConfiguration();
    watermark->on = true;

    loadConfiguration();
    frame(2);
    require(watermark->on&&watermarkTileCount>0,"watermark is forced on without capture exclusion regardless of saved toggle");
    captureSetting->v=1;frame(2);require(!watermark->on&&watermarkTileCount==0,"capture exclusion hides mandatory watermark");
    captureSetting->v=0;frame(2);require(watermark->on&&watermarkTileCount>0,"disabling capture exclusion restores watermark immediately");
    toggle(*watermark);frame();require(watermark->on&&watermarkTileCount>0,"manual toggles cannot disable mandatory watermark");
    watermark->items.back().v=1;watermark->key=99;frame(2);require(!watermark->items.back().visible&&watermark->items.back().v==0&&watermark->key==0,"watermark shortcut and hotkey cannot bypass automatic policy");
    require(entityDrawing && entityDrawing->on, "live entity drawing is present and enabled by default");
    EntityDrawing::Point projected;
    require(EntityDrawing::toScreen({.25f,.75f,10},{.1f,.2f,.8f,.6f},projected) &&
            abs(projected.x-.3f)<.001f && abs(projected.y-.35f)<.001f,
            "entity projection applies camera viewport and flips Unity Y axis");
    require(!EntityDrawing::toScreen({.5f,.5f,-1},{},projected) &&
            !EntityDrawing::toScreen({2,.5f,1},{},projected), "behind-camera and offscreen entities are rejected");
    EntityDrawing::Entity entity;
    entity.name="SceneObj_GodGate"; entity.config=73210002;entity.type=18;
    entity.runtime=77; entity.screen={.5f,.6f,12.6f};entity.distance=12.6f;
    require(EntityDrawing::label(entity)=="SceneObj_GodGate [73210002 et=18] [12.6m]",
            "entity labels retain actual name, config ID, entity type and distance");
    demoScene=false;
    EntityDrawing::testSnapshot={};
    EntityDrawing::testSnapshot.ready=true;
    EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now();
    EntityDrawing::testSnapshot.entities={entity};
    EntityDrawing::testSnapshot.characters=2;EntityDrawing::testSnapshot.others=4;
    for(int theme:{0,1,2}){
        gui->items[1].v=theme;
        frame(2);
        setMenuVisible(false);
        EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now();
        frame(2);
        require(drawnEntityTheme==theme&&abs(drawnEntityTextSize/scale-8.3f)<.01f,"entity typography follows the selected menu theme and UI scale");
        require(drawnEntityLabels==1&&drawnEntityLines==1&&!menu,
                "entity label and line remain visible with menu hidden in each theme");
    }
    entityDrawing->items[5].v=0;frame();
    require(drawnEntityLabels==0&&drawnEntityLines==0,"other-entity filter stops both labels and lines");
    entityDrawing->items[5].v=1;
    EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now()-2;frame();
    require(drawnEntityLabels==0,"stale samples disappear instead of freezing in the world");
    entityDrawing->items[0].v=350;entityDrawing->on=false;saveConfiguration();
    entityDrawing->items[0].v=20;entityDrawing->on=true;loadConfiguration();
    require(!entityDrawing->on&&entityDrawing->items[0].v==350,"entity switch and drawing distance persist");
    hud->on=true;hud->items[0].v=1;
    islandAnchorX=.5f;islandAnchorY=30;
    entityDrawing->on=true;
    EntityDrawing::testSnapshot.ready=true;
    EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now();
    for(int theme:{0,1,2}){
        gui->items[1].v=theme;frame(2);setMenuVisible(false);
        EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now();
        message("Many other characters and a long module notification");
        widgets[1].x=widgets[0].x;widgets[1].y=widgets[0].y;
        frame(3);
        require(abs((widgets[0].x+widgets[0].w*.5f)/W-.5f)<.0001f &&
                abs(widgets[0].y*scale/screenDensity-30)<.001f,
                "island stays at chosen anchor despite entity labels, other widgets and notices");
        require(islandFinalVertex==ImGui::GetForegroundDrawList()->VtxBuffer.Size && islandFinalVertex>0,
                "island is the final foreground pass after every other control");
    }
    saveConfiguration();islandAnchorX=.2f;islandAnchorY=90;loadConfiguration();
    require(abs(islandAnchorX-.5f)<.0001f && islandAnchorY==30,"chosen island anchor survives configuration reload");
    require(cape&&cape->items.size()==5,"cape exposes real-scene style, dimensions and animation controls");
    for(const auto& setting:hud->items)
        require(setting.name!="Potion Status"&&setting.name!="SessionHUD"&&setting.name!="Show Armor"&&setting.name!="Show Win or Loss",
                "unrelated potion, timer, armor and win/loss HUD controls are removed");
    require(findPortrait("Avatar_Girl_Sword_Ayaka(Clone)",true)->character &&
            string(findPortrait("Avatar_Girl_Sword_Ayaka(Clone)",true)->key)=="Ayaka",
            "provided character icon is selected from actual model name");
    require(findPortrait("unknown_scene_object",true)==nullptr,"unknown characters never borrow an unrelated portrait");
    EntityDrawing::testSnapshot.ready=true;EntityDrawing::testSnapshot.teamReady=true;
    EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now();
    for(int slot=0;slot<4;slot++)EntityDrawing::testSnapshot.team[slot]={unsigned(10000002+slot),unsigned(400+slot),"Ayaka",slot==2};
    EntityDrawing::testSnapshot.target={entity,240,1000,true,true};
    auto makeAura=[](uint32_t id,float health=240){AuraTarget::View value;value.runtime=id;value.config=20010101;value.health=health;value.maximum=1000;value.distance=5;value.resource="Slime";value.selectedAt=AuraTarget::Clock::now();return value;};
    auraRow->on=true;AuraTarget::publish(0,{makeAura(501),makeAura(502),makeAura(503),makeAura(504),makeAura(505)});
    hud->items[2].v=1;hud->items[3].v=1;entityDrawing->on=false;setMenuVisible(false);frame(3);
    require(visibleTeamSlots==4&&visibleEnemyCount==3,"party and up to three real aura targets remain visible with ESP and menu hidden");
    for(int theme:{0,1,2}){gui->items[1].v=theme;frame(3);require(visibleEnemyCount==3,"three aura cards render in every menu theme");}
    gui->items[1].v=0;
    EntityDrawing::testSnapshot.target.valid=false;frame();require(visibleEnemyCount==3,"reticle does not select or clear aura HUD targets");
    auto auraValues=AuraTarget::snapshot(true,false);
    auto firstPage=AuraTarget::page(auraValues,0),nextPage=AuraTarget::page(auraValues,2.6);
    require(firstPage.size()==3&&nextPage.size()==3&&firstPage[0].runtime!=nextPage[0].runtime,"more than three targets rotate every 2.5 seconds");
    set<uint32_t> seen;for(int page=0;page<5;page++)for(auto& value:AuraTarget::page(auraValues,page*2.5))seen.insert(value.runtime);
    require(seen.size()==5,"rotation eventually shows every aura target");
    AuraTarget::publish(1,{makeAura(501,180)});
    require(AuraTarget::snapshot(true,true).size()==5,"two auras attacking the same enemy do not duplicate cards");
    require(AuraTarget::snapshot(true,true,AuraTarget::Clock::now()+chrono::seconds(2)).empty(),"stale aura snapshots cannot leave target cards visible");
    AuraTarget::AttackSelection selection;selection.context(1,2);
    vector<AuraTarget::Candidate> liveCandidates{{100,501,20010101,5},{200,502,20010101,6},{300,503,20010101,7}};
    auto readAura=[&](const AuraTarget::Candidate& c,const AuraTarget::View*){return makeAura(c.runtime);};
    require(selection.refresh(liveCandidates,readAura).empty(),"nearby enemies are not aura targets until an attack succeeds");
    selection.submitted(liveCandidates[0]);selection.submitted(liveCandidates[1]);
    require(selection.refresh(liveCandidates,readAura).size()==2,"multiple successful attacks retain multiple targets");
    liveCandidates.erase(liveCandidates.begin());require(selection.refresh(liveCandidates,readAura).size()==1,"out of range or despawned targets are removed");
    selection.beginBatch();selection.submitted(liveCandidates.back());require(selection.refresh(liveCandidates,readAura)[0].runtime==503,"new attack batch replaces previous targets");
    require(selection.refresh(liveCandidates,[&](const auto& c,const auto*){return makeAura(c.runtime,0);}).empty(),"dead targets are removed");
    selection.submitted(liveCandidates[0]);selection.context(9,2);require(selection.refresh(liveCandidates,readAura).empty(),"scene changes clear aura selection");
    auraRow->on=false;frame();require(!visibleEnemyInfo,"turning off aura removes its target cards immediately");
    AuraTarget::clear(0);AuraTarget::clear(1);
    EntityDrawing::testSnapshot.sampledAt=EntityDrawing::now()-2;frame();
    require(visibleTeamSlots==0&&!visibleEnemyInfo,"stale party and inactive aura have no visible data");
    hud->items[2].v=0;hud->items[3].v=0;saveConfiguration();
    {
        auto path=root/"configuration-v1.txt";
        ifstream input(path);string text((istreambuf_iterator<char>(input)),istreambuf_iterator<char>());input.close();
        for(auto names:{pair<string,string>{"PartyHUD","InventoryHUD"},{"EnemyHUD","TargetHUD"}}){
            size_t found=0;while((found=text.find(names.first,found))!=string::npos){text.replace(found,names.first.size(),names.second);found+=names.second.size();}
        }
        ofstream output(path);output<<text;
    }
    hud->items[2].v=1;hud->items[3].v=1;loadConfiguration();
    require(hud->items[2].v==0&&hud->items[3].v==0,"existing inventory and target settings migrate to party and enemy HUD");
    float intersection=0;
    EntityDrawing::Ray look{{0,1,0},{0,0,1}};
    require(EntityDrawing::rayBounds(look,{{0,1,100},{.6f,1,.4f}},intersection)&&abs(intersection-99.6f)<.01f,
            "aim recognizes rendered model volume at long distance without a close collision trigger");
    require(EntityDrawing::rayBounds(look,{{.55f,1,30},{.6f,1,.4f}},intersection),"aim includes model shoulder edges");
    require(!EntityDrawing::rayBounds(look,{{2,1,30},{.6f,1,.4f}},intersection)&&
            !EntityDrawing::rayBounds(look,{{0,1,-30},{.6f,1,.4f}},intersection),"aim excludes models beside or behind the reticle");
    auto& party=EntityDrawing::testSnapshot;
    party.ready=true;party.teamReady=true;party.world=123;party.sampledAt=EntityDrawing::now();
    for(int i=0;i<4;i++){party.team[i].guid=100+i;party.team[i].active=i==2;}
    require(EntityDrawing::canRequestSwitch(party,1,101,party.team[1].config,EntityDrawing::now())&&
            !EntityDrawing::canRequestSwitch(party,2,102,party.team[2].config,EntityDrawing::now()),"party requests accept real inactive members and reject active slot");
    require(!EntityDrawing::canRequestSwitch(party,1,999,party.team[1].config,EntityDrawing::now()),"reordered or replaced party members cannot receive a stale tap");
    hud->items[2].v=1;setMenuVisible(false);frame(40);
    party.sampledAt=EntityDrawing::now();frame();
    require(partyRegions.size()==4,"all live portraits capture taps with menu hidden");
    auto portrait=partyRegions[0];int before=EntityDrawing::testSwitchCount;
    shortcutTouch(0,portrait.x+4,portrait.y+4,0,0);shortcutTouch(2,0,0,0,0);
    require(EntityDrawing::testSwitchCount==before+1&&EntityDrawing::testSwitchGuid==portrait.guid,"portrait tap queues the displayed GUID exactly once");
    shortcutTouch(0,portrait.x+4,portrait.y+4,0,0);shortcutTouch(1,0,0,30,0);shortcutTouch(2,0,0,30,0);
    require(EntityDrawing::testSwitchCount==before+1,"portrait drag cannot switch characters");
    shortcutTouch(0,portrait.x+4,portrait.y+4,0,0);shortcutTouch(3,0,0,0,0);
    require(EntityDrawing::testSwitchCount==before+1,"cancelled portrait gesture cannot switch characters");
    auto currentPortrait=partyRegions[2];
    shortcutTouch(0,currentPortrait.x+4,currentPortrait.y+4,0,0);shortcutTouch(2,0,0,0,0);
    require(EntityDrawing::testSwitchCount==before+1,"active portrait consumes the tap without sending another switch");
    party.sampledAt=EntityDrawing::now()-2;frame();
    require(partyRegions.empty(),"stale party HUD removes portrait input regions");
    require(entityGlow&&entityGlow->on,"model glow is available independently of ESP labels");
    EntityDrawing::GlowOptions glow;
    glow.enabled=true;glow.width=std::numeric_limits<float>::quiet_NaN();glow.radius=100;glow.limit=100;glow.strength=-2;
    glow=EntityDrawing::sanitizeGlow(glow);
    require(glow.width==1.2f&&glow.radius==14&&glow.limit==12&&glow.strength==.2f,"glow rejects invalid width and bounds strength/range budgets");
    glow=EntityDrawing::GlowOptions{};
    auto inner=EntityDrawing::glowBand(glow,.003f,1.8f,0),middle=EntityDrawing::glowBand(glow,.003f,1.8f,1),outer=EntityDrawing::glowBand(glow,.003f,1.8f,2);
    require(inner.width<middle.width&&middle.width<outer.width&&inner.alpha>middle.alpha&&middle.alpha>outer.alpha,
            "glow uses a narrow bright contour and increasingly soft outer bands");
    auto distant=EntityDrawing::glowBand(glow,.2f,1.8f,2);
    require(distant.width<=1.8f*.18f+.001f,"far-away glow width remains bounded by model height");
    auto invalid=EntityDrawing::glowBand(glow,std::numeric_limits<float>::infinity(),1.8f,1);
    require(invalid.width==0&&invalid.alpha==0,"invalid model projection cannot produce an unbounded glow shell");
    entityGlow->on=false;entityGlow->items[5].v=9;saveConfiguration();
    entityGlow->on=true;entityGlow->items[5].v=4;loadConfiguration();
    require(!entityGlow->on&&entityGlow->items[5].v==9,"glow switch and halo width save automatically with configuration");
    spawnRow->on=true;spawnRow->items[7].v=1;spawnRow->items[1].v=0;
    SpawnLayout::Layout editorLayout;editorLayout.id=73046005;editorLayout.points={{0,0,0},{1,2,3}};
    PositionEditor::select(editorLayout,"fixture.json");PositionEditor::configure(true,{});
    for(int theme=0;theme<3;++theme){
        gui->items[1].v=theme;frame(30);setMenuVisible(false);frame(30);
        PositionEditor::sample(1,1,{0,0,0},[](PositionEditor::Point p,PositionEditor::Point& screen){screen={.5f+p.x*.05f,.5f-p.y*.05f,1};return true;});
        frame();
        require(editorRegions.size()==5,"three world axes and two editor buttons render in every theme");
        auto region=*find_if(editorRegions.begin(),editorRegions.end(),[](auto& r){return r.action==0;});
        float initial=spawnRow->items[1].v;
        require(editorTouch(0,region.x+region.w*.5f,region.y+region.h*.5f,0,0),"axis drag captures touch");
        editorTouch(1,0,0,ImGui::GetIO().DisplaySize.x*.025f,0);
        require(abs(spawnRow->items[1].v-initial-.5f)<.001f,"axis drag updates menu position in world units");
        cancelPointerState();require(spawnRow->items[1].v==initial&&editorSelected==-1,"window/input cancellation restores uncommitted axis drag");
    }
    PositionEditor::configure(false,{});spawnRow->items[7].v=0;
    Row* flightRow=nullptr;
    for(auto& panel:panels)for(auto& row:panel.rows)if(row.id=="Free Flight")flightRow=&row;
    require(flightRow!=nullptr,"free flight remains in its original category");
    flightRow->on=true;entityDrawing->on=true;
    for(int theme=0;theme<3;++theme){
        gui->items[1].v=theme;frame(2);
        flightRow->on=true;entityDrawing->on=true;
        for(const char* name:{"Show Paimon","UID Display","Remove Fog","Remove Particles","Wide Angle","Instant Character Switch"}){
            Row* control=nullptr;
            for(auto& panel:panels)for(auto& row:panel.rows)if(row.id==name)control=&row;
            require(control!=nullptr,"display feature remains in the integrated menu");
            bool before=control->on;
            for(bool enabled:{true,false}){
                control->on=enabled;setMenuVisible(enabled);frame(2);
                require(GameFeatures::testConfigs[GameFeatures::Flight].enabled&&EntityDrawing::testDrawingWanted,
                        "display toggles and menu visibility preserve flight and entity drawing in every theme");
            }
            control->on=before;
        }
    }
    filesystem::remove(root / "configuration-v1.txt");
    filesystem::remove(root / "configuration-v1.tmp");
    filesystem::remove(root / "layout0.ini");
    ImGui::DestroyContext();
    filesystem::remove(root / "language.ini");
    filesystem::remove(root / "layout1.ini");
    filesystem::remove(root / "preset1.txt");
    filesystem::remove(root);
}
