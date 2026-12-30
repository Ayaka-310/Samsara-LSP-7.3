add(3, "Cape", true, {mode("Cape", {"Cryptix", "Cat", "Pushy", "Sky"}),
    num("Cape Length", 1, .4f, 1.5f, .05f), num("Cape Width", .65f, .3f, 1.2f, .05f), flag("Cape Motion", true)});

add(3, "HUD", true,
    {flag("Dynamic Island", true), flag("ArrayList", true),
     flag("PartyHUD", true), flag("EnemyHUD", true),
     mode("ArrayList mode", {"Default", "Opai"}), mode("Bar mode", {"Left", "Right", "None"})});

add(4, "ClickGui", false, {mode("Opai Color", {"Lavender", "Light Pink"})});

add(4, "Watermark", true, {statusText()});

add(3, "Entity Drawing", true,
    {num("Draw Distance", 200, 1, 5000, 10), flag("Entity Lines", true),
     flag("Entity Labels", true), flag("Entity Counts", true),
     flag("Characters", true), flag("Other Entities", true),
     num("Label Size", 12, 8, 22, 1)});

add(3, "Entity Glow", true,
    {flag("Glow Characters", true), flag("Glow Monsters", true), flag("Glow Self", true),
     mode("Glow Color", {"Pink", "Purple", "Cyan", "Gold", "White"}),
     num("Outline Width", 1.2f, .4f, 3.5f, .1f), num("Glow Radius", 7, 2, 14, .5f),
     num("Glow Strength", 1, .2f, 2, .1f), num("Glow Distance", 45, 5, 150, 5),
     num("Max Glow Entities", 6, 1, 12, 1)});

for(S name:{"Aura 1","Aura 2"}) {
    vector<Setting> settings={num("Damage",100,1,2147483647,1),num("Radius",10,.5f,1000,.5f),num("Frequency",1,.01f,120,.01f),flag("Loop",true),flag("Random Damage",false),num("Minimum Damage",1,1,20000000,1),num("Maximum Damage",100,1,20000000,1),flag("Random Element",false)};
    for(S element:{"Physical","Pyro","Hydro","Dendro","Electro","Cryo","Anemo","Geo"})settings.push_back(flag(element,true));
    settings.push_back(mode("Primary Element",{"Physical","Pyro","Hydro","Dendro","Electro","Cryo","Anemo","Geo"}));
    settings.push_back(mode("Secondary Element",{"None","Pyro","Hydro","Dendro","Electro","Cryo","Anemo","Geo"}));
    settings.push_back(num("Target Limit (0 = All)",0,0,65536,1));
    settings.push_back(input("Custom Frequency Hz",""));
    settings.push_back(statusText());add(0,name,false,settings);
}
add(0,"Attack Element",false,{mode("Element",{"Off","Pyro","Hydro","Dendro","Electro","Cryo","Frozen","Anemo","Geo"}),flag("Random Element",false),statusText()});
add(2,"Monster Camp",false,{statusText()});
add(2,"Auto Chest",false,{statusText()});
add(2,"Auto Pickup",false,{statusText()});
add(4,"Story Skip",false,{mode("Dialogue Choice",{"First","Second"}),statusText()});
add(4,"Dialogue Camera",false,{action("Restore Camera"),statusText()});
add(1,"Free Flight",false,{num("Horizontal Speed",50,.1f,100,.1f),num("Vertical Speed",50,.1f,100,.1f),statusText()});
add(2,"Silent Anchors",false,{num("Wait Seconds",5,1,60,.5f),input("Coordinate File",""),action("Scan Targets"),statusText()});
add(2,"Silent Pickup",false,{num("Wait Seconds",5,1,60,.5f),num("Radius",30,1,300,1),input("Coordinate File",""),action("Scan Targets"),statusText()});
add(2,"Entity Spawn",false,{mode("Entity Kind",{"Gadget","Monster"}),num("Offset X",0,-10000,10000,.1f),num("Offset Y",0,-10000,10000,.1f),num("Offset Z",3,-10000,10000,.1f),num("Yaw",0,-360,360,1),flag("Loop",false),num("Per Second",1,.2f,10,.2f),flag("Position Editor",false),num("Layout Scale",1,.01f,10,.01f),action("Preview Built-in Layout"),action("Recenter Preview"),action("Generate Preview"),input("Config ID",""),action("Spawn Once"),action("Generate Built-in Layout"),input("Layout File",""),action("Choose Layout File"),action("Load Layout"),action("Stop Layout"),action("Clear Spawned"),statusText()});
add(3,"Custom Sky",false,{mode("Sky Preset",{"Clouds","Columbina"}),flag("Rotate Sky",true),flag("Day Night Fade",true),action("Preview Sky"),statusText()});

add(4,"Music Player",true,{input("Music Search",""),action("Search Songs"),input("Playlist ID",""),action("Load Playlist"),action("Open Music"),action("NetEase Login"),action("Music Logout"),num("Music Volume",.7f,0,1,.05f),num("Lyric Offset",0,-5000,5000,100),mode("Playback Mode",{"Sequence","Repeat One","Shuffle"})});

add(3,"UID Display",false,{mode("UID Mode",{"Hide","Custom Text"}),input("UID Text","zako"),flag("Profile UID",true),statusText()});
add(3,"Wide Angle",false,{num("Field of View",75,30,120,1),statusText()});

add(3,"Show Paimon",false,{statusText()});

add(4,"Save Game Accounts",true,{action("Game QR Login"),action("Saved Game Accounts"),statusText()});

add(3,"Remove Fog",false,{statusText()});
add(2,"Instant Character Switch",false,{statusText()});

add(3,"Remove Particles",false,{statusText()});
