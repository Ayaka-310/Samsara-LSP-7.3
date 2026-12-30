"""Generate or verify the isolated 7.3 profile against the supplied SDK and ELF."""
from pathlib import Path
import argparse
import re
import struct
from collections import defaultdict

BUILD = "4747e8f0e2caf1134bc77e435e18a0580ca09b51"
ROOT = Path(__file__).resolve().parents[1]
PROFILE = ROOT / "menu/src/main/cpp/entity/Version73Profile.hpp"
METHODS = {
    'SkillCreate': ('KDPHPMDPFJD', 'void LEIOEFCLEAM(NINDPMPKGBN BHCGGGPDCOI);'),
    'CampDecode': ('DAIPKKADBLL', 'uint PPJHJEPPLFH(DAIPKKADBLL PJOPLLKCMAD);'),
    'CampSet': ('PFFMKHBGKEA', 'void FDBIHFECAFH(uint FIKIHHPLDCP);'),
    'ResumeCamera': ('MoleMole.InteractionManager', 'void ResumeCameraDisplacement();'),
    'CameraType': ('miHoYoCamera.BaseCameraState', 'int get_Type();'),
    'CameraCanSpawn': ('miHoYoCamera.BaseCameraState', 'bool CanSpawn(miHoYoCamera.ICameraState topState);'),
    'CanSwitch': ('MoleMole.Miscs', 'bool CanChangeAvatarEntity(ABNINHDJNFG entity, ABNINHDJNFG targetEntity, JEEJEJFBFMK targetData, MoleMole.Miscs.ChangeAvatarFailType& failType, MoleMole.Miscs.ChangeAvatarContextType& contextType, bool ignoreStateLayer, bool ignoreChangeCD, bool isSpecialChange, int nyxChangeType, LAECFHFELHI specialChangeTypeEnum);'),
    'DynamicRemove': ('PDMGJIGBDAG', 'bool FJEFACNLLFA(LOAHHAKFNBL ENIMLDHNCJL);'),
    'DynamicGet': ('PDMGJIGBDAG', 'bool LEEJBLHIMHP(LOAHHAKFNBL ENIMLDHNCJL, float& LEBKGEGLFLN);'),
    'ParameterMap': ('PKFFBAMDCOM', 'PDMGJIGBDAG IAPCPAJKOCF();'),
    'ParameterHash': ('LOAHHAKFNBL', 'LOAHHAKFNBL PPJHJEPPLFH(string DJBGNLKELDE);'),
    'Health': ('DLDNGLAGPCG', 'float AHCCGIFEIMB(CLCFKGOFGLM NGHNJNOLFBC);'),
    'EntityById': ('IGCKGGHDHKB', 'PFFMKHBGKEA JKJLACJDLFG(uint PNBIEECMLDI, bool IOCBHCEIGKD);'),
    'CombatSubmit': ('DLDNGLAGPCG', 'void IIOCNBAENKE(DDMDDBBMEBB KJHGLFGOAND, MLIEAOAODEJ PGLHFNMHBFG, string JGHBLOEENFL, System.Nullable`1<JAAAADBAPOP> IOCDGGDNKCA, System.Nullable`1<uint> AGJJJHCHIGA, UnityEngine.Vector3 LNDOGANLGAD, UnityEngine.Vector3 BFAHJBCKDLJ, UnityEngine.Collider HOCHOMMPOME, bool JELDJFHDJPF, System.Nullable`1<MoleMole.Config.TargetType> NKFKNNDJCCF, uint JPEEKKPONII, bool CIPMNECOJEE, uint KBMAAICIHKG, System.Nullable`1<OGDJFIPEPIO.OHBJEDJDPOM> GKEDKBHMJNA);'),
    'EntityType': ('PFFMKHBGKEA', 'BKGKIKAHLFD IKCJFCKDLIM();'),
    'AbilityComponent': ('PFFMKHBGKEA', 'MCPCFNFMFEN PFBOOKHGDGP();'),
    'AbilityDefault': ('MCPCFNFMFEN', 'PKFFBAMDCOM AAHDNOLEDDO(string JPPJPMHIHOH, bool LCPKNEJNEPB);'),
    'AbilityConfig': ('PKFFBAMDCOM', 'FIOPLDNFIAI NPDMPPJNFII();'),
    'AbilityOwner': ('PKFFBAMDCOM', 'MCPCFNFMFEN CHNAKNCKILA();'),
    'ParameterSet': ('CCDOKJKFLLG', 'bool HGBGANEIJBA(string ENIMLDHNCJL, float JEOKKJBLINE, bool FGKKCMHPFEE);'),
    'AttackFactory': ('PLKBFMPADIJ', 'PLKBFMPADIJ MKJDLFPAGLH(PFFMKHBGKEA GDHPEIHHGCN, DDMDDBBMEBB DBDJIHNDJKM, MLIEAOAODEJ PGLHFNMHBFG, string JGHBLOEENFL, System.Nullable`1<JAAAADBAPOP> IOCDGGDNKCA, System.Nullable`1<uint> AGJJJHCHIGA, UnityEngine.Vector3 LNDOGANLGAD, UnityEngine.Vector3 BFAHJBCKDLJ, uint KBMAAICIHKG, UnityEngine.Collider HOCHOMMPOME, System.Nullable`1<MoleMole.Config.TargetType> NKFKNNDJCCF, uint JPEEKKPONII, System.Nullable`1<OGDJFIPEPIO.OHBJEDJDPOM> GKEDKBHMJNA);'),
    'AttackElementSet': ('PLKBFMPADIJ', 'void JMLGOIABKMO(HIOPMFELOON LEBKGEGLFLN);'),
    'Interact': ('GHNGCJANHNG', 'void HBODOHAAMFD(uint ILIMJGOLEDN, uint IDOCAFDAOEB, BMBCNJDIDCI KNIBMBBAPNH, HBPFECFMEOL BHBJBMCANJA, uint CIIOAMOMBEJ, bool HNPHPCJLELB, bool MKHNAIBIMPG, bool NHEMKLMNAKB, uint MPBMNAMCJIO, bool IDIDHBFONCE, bool JNKKOPANGNF);'),
    'CreateGadget': ('MoleMole.ActorManager', 'void CreateLocalGadget(string alias, uint configID, UnityEngine.Vector3 bornPos, UnityEngine.Vector3 bornEuler);'),
    'CreateMonster': ('MoleMole.ActorManager', 'void CreateLocalMonster(string alias, uint configID, uint level, UnityEngine.Vector3 bornPos, float yaw, uint dropID, float scale, bool isElite, System.Collections.Generic.List`1<uint> affixList);'),
    'AliasId': ('MoleMole.ActorManager', 'uint GetEntityHandler(string alias);'),
    'DestroyAlias': ('MoleMole.ActorManager', 'void DestroyByAlias(string alias, bool isActorOnly);'),
    'QuickSkip': ('MoleMole.InteractionManager', 'bool DispatchQuickSkipCurrentGroup();'),
    'TalkSkip': ('MoleMole.InteractionManager', 'void DoTalkSkip();'),
    'InteractionLoading': ('MoleMole.InteractionManager', 'bool get_IsInteractionStartloading();'),
    "Tick": ("IGCKGGHDHKB", "void Tick();"),
    "Player": ("MoleMole.ActorUtils", "PFFMKHBGKEA GetPlayerEntity();"),
    "AvatarPosition": ("MoleMole.ActorUtils", "UnityEngine.Vector3 GetAvatarPos();"),
    "SetAvatarPosition": ("MoleMole.ActorUtils", "void SetAvatarPos(UnityEngine.Vector3 pos);"),
    "MainCamera": ("UnityEngine.Camera", "UnityEngine.Camera get_main();"),
    "Viewport": ("UnityEngine.Camera", "void INTERNAL_get_rect(UnityEngine.Rect& value);"),
    "Project": ("UnityEngine.Camera", "void INTERNAL_CALL_WorldToViewportPoint(UnityEngine.Camera self, UnityEngine.Vector3& position, bool isNonJittered, UnityEngine.Vector3& value);"),
    "TransformPosition": ("UnityEngine.Transform", "UnityEngine.Vector3 get_position();"),
    "TransformForward": ("UnityEngine.Transform", "UnityEngine.Vector3 get_forward();"),
    "ComponentTransform": ("UnityEngine.Component", "UnityEngine.Transform get_transform();"),
    "ObjectName": ("UnityEngine.Object", "string get_name();"),
    "Find": ("UnityEngine.GameObject", "UnityEngine.GameObject Find(string name);"),
    "Component": ("UnityEngine.GameObject", "UnityEngine.Component GetComponent(string type);"),
    "FindObjects": ("UnityEngine.Object", "UnityEngine.Object[] FindObjectsOfType(System.Type type);"),
    "FindObject": ("UnityEngine.Object", "UnityEngine.Object FindObjectOfType(System.Type type);"),
    "ReflectionType": ("System.Type", "System.Type (string typeName, bool throwOnError, bool ignoreCase);"),
    "ComponentObject": ("UnityEngine.Component", "UnityEngine.GameObject get_gameObject();"),
    "ObjectActive": ("UnityEngine.GameObject", "bool get_activeInHierarchy();"),
    "CreateString": ("System.String", "string CreateString(sbyte* value);"),
    "Pin": ("System.Runtime.InteropServices.GCHandle", "System.Runtime.InteropServices.GCHandle Alloc(object value, System.Runtime.InteropServices.GCHandleType type);"),
    "Unpin": ("System.Runtime.InteropServices.GCHandle", "void FreeHandle(int handle);"),
    "TextGet": ("UnityEngine.UI.Text", "string get_text();"),
    "TextSet": ("UnityEngine.UI.Text", "void set_text(string value);"),
    "FovGet": ("UnityEngine.Camera", "float get_fieldOfView();"),
    "FovSet": ("UnityEngine.Camera", "void set_fieldOfView(float value);"),
    "GravityGet": ("UnityEngine.Rigidbody", "bool get_useGravity();"),
    "GravitySet": ("UnityEngine.Rigidbody", "void set_useGravity(bool value);"),
    "VelocitySet": ("UnityEngine.Rigidbody", "void INTERNAL_set_velocity(UnityEngine.Vector3& value);"),
    "Stick": ("MoleMole.MonoJoyStick_H4", "void UpdateView();"),
    "JumpDown": ("MoleMole.MonoJumpButton", "bool OnRealPointerDown(UnityEngine.EventSystems.PointerEventData HCKEEECLLKF);"),
    "JumpUp": ("MoleMole.MonoJumpButton", "void OnPointerUp(UnityEngine.EventSystems.PointerEventData HCKEEECLLKF);"),
    "SprintDown": ("MoleMole.MonoSprintButton", "bool OnRealPointerDown(UnityEngine.EventSystems.PointerEventData HCKEEECLLKF);"),
    "SprintUp": ("MoleMole.MonoSprintButton", "void OnPointerUp(UnityEngine.EventSystems.PointerEventData HCKEEECLLKF);"),
    "TeamList": ("OBFOLMCNOPH", "System.Collections.Generic.List`1<ulong> JMKGFKLJBDN();"),
    "Role": ("DDGDLBNCBEO", "JEEJEJFBFMK ACDHJMGJGGO(ulong PIDKEDPIFLA);"),
    "AvatarById": ("IGCKGGHDHKB", "ABNINHDJNFG DILJEHFOIAN(uint PNBIEECMLDI);"),
    "Switch": ("EHHKFENGJFD", "bool AKDEKEFKFKH(ulong PIDKEDPIFLA, uint KMEFGCCANKI, bool PLMDIIFDFJA, bool GMCCDPAFCNM, bool LDFEFCLINNO, bool NBAGCENLINM, bool BOJFJIHFJGJ, bool OCNFCNBMNPE);"),
    "Actor": ("MoleMole.ActorManager", "MoleMole.BaseActor GetGlobalActor();"),
    "Paimon": ("MoleMole.ActorUtils", "PFFMKHBGKEA GetPaimonEntity();"),
    "PaimonShow": ("MoleMole.BaseActor", "void AvatarPaimonAppear(System.Action callback, bool inDirectly);"),
    "PaimonHide": ("MoleMole.BaseActor", "void AvatarPaimonDisappear(System.Action callback, bool directly);"),
    "FogGet": ("UnityEngine.RenderSettings", "bool get_fog();"),
    "FogSet": ("UnityEngine.RenderSettings", "void set_fog(bool value);"),
    "HeightFogGet": ("UnityEngine.RenderSettings", "bool get_heightFog2ndEnable();"),
    "HeightFogSet": ("UnityEngine.RenderSettings", "void set_heightFog2ndEnable(bool value);"),
    "VolumeFogGet": ("UnityEngine.QualitySettings", "bool get_volumetricFogEnabled();"),
    "VolumeFogSet": ("UnityEngine.QualitySettings", "void set_volumetricFogEnabled(bool value);"),
    "BehaviourGet": ("UnityEngine.Behaviour", "bool get_enabled();"),
    "BehaviourSet": ("UnityEngine.Behaviour", "void set_enabled(bool value);"),
    "RendererGet": ("UnityEngine.Renderer", "bool get_enabled();"),
    "RendererSet": ("UnityEngine.Renderer", "void set_enabled(bool value);"),
    "ParticlePlaying": ("UnityEngine.ParticleSystem", "bool get_isPlaying();"),
    "ParticleStop": ("UnityEngine.ParticleSystem", "void Stop(bool withChildren, UnityEngine.ParticleSystemStopBehavior stopBehavior);"),
    "ParticlePlay": ("UnityEngine.ParticleSystem", "void Play(bool withChildren);"),
    "ActivatorCreate": ("System.Activator", "object CreateInstance(System.Type type, bool nonPublic);"),
    "EventTarget": ("HOFAKLGEMBO", "void KMBCKNCKFEB(uint KIDOBKBNEDJ);"),
    "EventDispatch": ("ILEDLMBJPKA", "void LGJALBKGFKD(ONPMLGKCHIK NILLJDEKMIM, bool PNANKIAMKLP = false);"),
}
FIELDS = {
    "EntityRuntime": ("PFFMKHBGKEA", "<DKDOBKFONFF>k__BackingField", 0x4d8),
    "EntityConfig": ("PFFMKHBGKEA", "<KDMIMABDHHJ>k__BackingField", 0x368),
    "EntityTransform": ("PFFMKHBGKEA", "<KGDMPLIBADB>k__BackingField", 0x2a8),
    "EntityBody": ("PFFMKHBGKEA", "PEPHACAINEJ", 0x260),
    "EntityGuid": ("ABNINHDJNFG", "PIDKEDPIFLA", 0x578),
    "EntityDictionary": ("IGCKGGHDHKB", "OGIFJDPFNCD", 0x118),
    "ProfileUid": ("MoleMole.MonoInLevelPlayerProfilePageV3", "_playerID", 0x68),
    "RoleRuntime": ("JEEJEJFBFMK", "ENOAMCCOHMC", 0x248),
    "SwitchReason": ("EHHKFENGJFD", "EBAGGCNPPFB", 0x1fc),
    "CloudMesh": ("Cloud_Switcher", "m_MeshRenderer", 0x48),
    "CloudRenderer": ("Cloud_Switcher", "m_CloudRenderer", 0x50),
    "HeightCloudMesh": ("Cloud_Switcher_ByHeight", "m_MeshRenderer", 0x60),
    "HeightCloudRenderer": ("Cloud_Switcher_ByHeight", "m_CloudRenderer", 0x68),
}

def config_routes(blocks):
    fields, parents, children = {}, {}, defaultdict(list)
    for owner, block in blocks.items():
        if owner.startswith(("IFix.", "System.", "UnityEngine.")):
            continue
        parent = re.search(r"\bclass \w+ : ([\w.]+)", block[:600])
        parents[owner] = parent[1] if parent else ""
        children[parents[owner]].append(owner)
        rows = []
        for header, declaration in re.findall(r"(// FieldIndex:[^\n]*Offset: 0x[\da-f]+ Layout: definition-instance-layout)\n([^\n]+);", block):
            if "(" in declaration or " static " in declaration:
                continue
            offset = int(re.search(r"Offset: (0x[\da-f]+)", header)[1], 16)
            target = declaration.strip().split(" ", 1)[1].rsplit(" ", 1)[0]
            kind = 0
            if target.endswith("[]"):
                target, kind = target[:-2], 1
            elif target.startswith("System.Collections.Generic.List`1<"):
                target, kind = target[len("System.Collections.Generic.List`1<"):-1], 2
            elif target.startswith("System.Collections.Generic.Dictionary`2<"):
                target, kind = target[target.find("<")+1:-1].split(", ", 1)[-1], 3
            if target in blocks and target != "object":
                rows.append((offset, kind, target))
        fields[owner] = rows
    useful = {"MLIEAOAODEJ"}
    while True:
        before = len(useful)
        for owner, rows in fields.items():
            if any(target in useful for _, _, target in rows) or parents[owner] in useful:
                useful.add(owner)
        useful.update(parents[x] for x in tuple(useful) if parents.get(x) in fields)
        if len(useful) == before:
            break
    selected, queue = set(), ["FIOPLDNFIAI"]
    while queue:
        owner = queue.pop()
        if owner in selected:
            continue
        selected.add(owner)
        queue.extend(children[owner])
        queue.extend(target for _, _, target in fields.get(owner, []) if target in useful)
    output = []
    for owner in sorted(selected):
        rows, current, seen = [], owner, set()
        while current and current not in seen:
            seen.add(current)
            rows.extend((offset, kind) for offset, kind, target in fields.get(current, []) if target in useful)
            current = parents.get(current)
        if rows:
            output.append((owner, sorted(set(rows))))
    return output

def classes(text):
    return {m[1]: m[0] for b in text.split("// Assembly:") if (n := re.search(r"// FullName: (.+)", b)) for m in [(b,n[1])]}

def build(sdk, elf):
    text = sdk.read_text(encoding="utf-8-sig")
    assert f"Build {BUILD}" in text[:300]
    blocks = classes(text)
    data = elf.read_bytes()
    assert data[:6] == b"\x7fELF\x02\x01"
    phoff = struct.unpack_from("<Q", data, 32)[0]
    stride, count = struct.unpack_from("<HH", data, 54)
    segments = [struct.unpack_from("<IIQQQQQQ",data,phoff+i*stride) for i in range(count)]
    notes = [data[s[2]:s[2]+s[5]] for s in segments if s[0] == 4]
    assert any(bytes.fromhex(BUILD) in n for n in notes), "wrong ELF build"
    def words(address):
        seg = next(s for s in segments if s[0]==1 and s[1]&1 and s[3]<=address and address+16<=s[3]+s[5])
        return struct.unpack_from("<4I",data,seg[2]+address-seg[3])
    layout=words(0x97d62b4)
    assert layout[0] == 0xf9400815, "dictionary entries moved again"
    assert words(0x97d62f8)[0] == 0x5280030c, "dictionary entry stride moved again"
    out = ["#pragma once", "#include <cstdint>", "namespace Version73::Profile {",
           f'inline constexpr char buildId[]="{BUILD}";',
           "struct Entry {uintptr_t rva;uint32_t words[4];};", "enum Method {"]
    out += [f"    {name}," for name in METHODS]
    out += ["    MethodCount", "};", "inline constexpr Entry entries[]={"]
    for name,(owner,signature) in METHODS.items():
        block=blocks[owner]
        pattern=r"RVA: (0x[0-9a-f]+)\n(?:\s*//[^\n]*\n)*\s*[^\n;]*?"+re.escape(signature)
        matches=re.findall(pattern,block)
        assert len(matches)==1,(name,matches)
        address=int(matches[0],16)
        out.append("    {"+hex(address)+",{"+",".join(hex(w) for w in words(address))+"}},")
    out += ["};", "inline constexpr Entry dictionaryLayout={0x97d62b4,{"+",".join(hex(w) for w in layout)+"}};",
            "inline constexpr uintptr_t globals=0x15cce5e8;", "inline constexpr uintptr_t world=0x9200;",
            "inline constexpr uintptr_t actorManager=0x9b00;", "inline constexpr uintptr_t teamManager=0x94f0;",
            "inline constexpr uintptr_t itemManager=0x9480;", "inline constexpr uintptr_t controller=0x9390;",
            "inline constexpr uintptr_t dictionaryEntries=0x10;",
            "inline constexpr uintptr_t className=0x78;"]
    for alias,(owner,name,offset) in FIELDS.items():
        assert re.search(r"Offset: "+hex(offset)+r" Layout: definition-instance-layout\n[^\n]* "+re.escape(name)+r";",blocks[owner]),alias
        out.append(f"inline constexpr uintptr_t {alias}={hex(offset)};")
    routes = config_routes(blocks)
    out += ["struct RouteField {uint16_t offset;uint8_t kind;};", "struct RouteClass {const char* name;uint16_t start,count;};", "inline constexpr RouteField routeFields[]={"]
    for _, rows in routes:
        out.extend("{"+str(offset)+","+str(kind)+"}," for offset, kind in rows)
    out += ["};", "inline constexpr RouteClass routeClasses[]={"]
    start = 0
    for owner, rows in routes:
        out.append('{"'+owner+'",'+str(start)+','+str(len(rows))+'},')
        start += len(rows)
    out += ["};", "}", ""]
    return "\n".join(out)

if __name__ == "__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("sdk",type=Path)
    parser.add_argument("elf",type=Path)
    parser.add_argument("--generate",action="store_true")
    args=parser.parse_args()
    expected=build(args.sdk,args.elf)
    if args.generate: PROFILE.write_text(expected,encoding="utf-8")
    assert PROFILE.read_text(encoding="utf-8")==expected,"profile differs from SDK/ELF"
    print(f"PASS 7.3 Build ID, {len(METHODS)} method signatures and executable entries, {len(FIELDS)} fields")
