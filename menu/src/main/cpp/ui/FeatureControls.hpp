#pragma once
vector<int> gameAccountCommands;
S gameAccountStatus="Open the game login screen";
bool saveGameAccounts=true;
bool layoutPickerRequest=false;
S layoutPickerStatus;
const char* featureNames[GameFeatures::Count]={"Aura 1","Aura 2","Attack Element","Monster Camp","Auto Chest","Auto Pickup","Story Skip","Dialogue Camera","Free Flight","Silent Anchors","Silent Pickup","Entity Spawn","Custom Sky","UID Display","Wide Angle","Show Paimon","Remove Fog","Instant Character Switch","Remove Particles"};
void syncGameFeatures(){
    bool any=false;
    for(auto& panel:panels)for(auto& row:panel.rows){
        if(row.id=="Save Game Accounts"){
            saveGameAccounts=row.on;
            for(auto& setting:row.items){
                if(setting.type==5)setting.text=gameAccountStatus;
                if(setting.type==3&&setting.v){if(gameAccountCommands.size()<8)gameAccountCommands.push_back(setting.name=="Game QR Login"?1:2);setting.v=0;}
            }
            continue;
        }
        int feature=-1;
        for(int i=0;i<GameFeatures::Count;i++)if(row.id==featureNames[i]){feature=i;break;}
        if(feature<0)continue;
        if(feature==GameFeatures::Aura1||feature==GameFeatures::Aura2){
            row.items[2].visible=row.items[3].v!=0;
            row.items[5].visible=row.items[6].visible=row.items[4].v!=0;
            for(int i=8;i<16;i++)row.items[i].visible=row.items[7].v!=0;
        }
        if(feature==GameFeatures::Spawn)
            for(auto& setting:row.items)if(setting.v&&setting.type==3&&
                (setting.name=="Generate Built-in Layout"||setting.name=="Load Layout"||setting.name=="Spawn Once"||
                 setting.name=="Preview Built-in Layout"||setting.name=="Generate Preview")){
                row.on=true;row.items[5].v=0;configurationDirty=true;
                if(setting.name=="Preview Built-in Layout"||setting.name=="Generate Preview")row.items[7].v=1;
            }
        GameFeatures::Config config;config.enabled=row.on&&!demoScene;
        auto state=GameFeatures::state(feature);
        for(auto& setting:row.items){
            if(row.id=="Entity Spawn"&&setting.name=="Layout File")setting.visible=false;
            if(row.id=="Entity Spawn"&&setting.name=="Choose Layout File"&&setting.v){
                layoutPickerRequest=true;layoutPickerStatus="Choose a JSON layout file";setting.v=0;
            }
            if(setting.name=="Screen Shortcut")continue;
            if(setting.type==5){setting.text=demoScene?"Available inside game":(feature==GameFeatures::Spawn&&!layoutPickerStatus.empty()?layoutPickerStatus:(feature==GameFeatures::StoryCamera&&row.on&&!GameFeatures::state(GameFeatures::StorySkip).active?S("Requires Story Skip"):state.message)+"  ·  "+to_string(state.calls));continue;}
            if(setting.type==4){if(setting.name=="Layout File")config.layoutFile=setting.text;else config.text=setting.text;continue;}
            if(setting.type==3){
                if(setting.v){
                    if(feature==GameFeatures::Spawn)layoutPickerStatus.clear();
                    int action=setting.name=="Recenter Preview"?GameFeatures::EditorReset:setting.name=="Preview Built-in Layout"?GameFeatures::EditorBuiltin:setting.name=="Generate Preview"?GameFeatures::EditorGenerate:setting.name=="Generate Built-in Layout"?GameFeatures::BuiltinLayout:setting.name=="Spawn Once"?GameFeatures::Generate:setting.name=="Load Layout"?GameFeatures::LoadLayout:setting.name=="Stop Layout"?GameFeatures::StopLayout:setting.name=="Restore Camera"?GameFeatures::Restore:setting.name=="Scan Targets"?GameFeatures::Scan:setting.name=="Clear Spawned"?GameFeatures::Clear:GameFeatures::Preview;
                    if(!demoScene)GameFeatures::command(feature,action);
                    setting.v=0;
                }
                continue;
            }
            config.values.push_back(setting.v);
        }
        any|=config.enabled;GameFeatures::configure(feature,config);
    }
    if(any||GameFeatures::wanted())EntityDrawing::start();
}
