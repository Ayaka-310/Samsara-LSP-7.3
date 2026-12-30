"""Check the ARM64 profile against the supplied declaration dump (no game execution)."""
from pathlib import Path
import re,sys
text=Path(sys.argv[1]).read_text(encoding="utf-8")
assert "Build 6d85e3141bcd6b508f3e853bab508cc407278eac" in text[:512]
methods={
 "95779b8":"public int get_layer();",
 "80e5b50":"public UnityEngine.GameObject get_gameObject();",
 "7e8cb08":"public virtual void Tick();",
 "abac65c":"public static GCGEJOPPGAE GetPlayerEntity();",
 "9547ae8":"public virtual UnityEngine.Vector3 BKHMLGOMPDL();",
 "97f5ff8":"public static UnityEngine.Vector3 GetRelativePosition(UnityEngine.Vector3 pos);",
 "c806d20":"public static UnityEngine.Camera get_main();",
 "c805b24":"private void INTERNAL_get_rect(UnityEngine.Rect& value);",
 "c8068fc":"private static void INTERNAL_CALL_WorldToViewportPoint(UnityEngine.Camera self, UnityEngine.Vector3& position, bool isNonJittered, UnityEngine.Vector3& value);",
 "8ffe494":"public string get_name();"}
methods.update({
 '9ee6638':'private void TickInter();',
 '9eebc1c':'public MoleMole.BaseActor GetGlobalActor();',
 'abb1a20':'public static GCGEJOPPGAE GetPaimonEntity();',
 'abce594':'public void AvatarPaimonAppear(System.Action callback, bool inDirectly);',
 'abbed34':'public void AvatarPaimonDisappear(System.Action callback, bool directly);',
 '80e5bc4':'public UnityEngine.Component GetComponent(string type);',
 '9003ae4':'public int get_childCount();',
 '9003d44':'public UnityEngine.Transform GetChild(int index);',
})
methods.update({
 "9577580":"public static UnityEngine.GameObject CreatePrimitive(UnityEngine.PrimitiveType type);",
 "9577678":"public UnityEngine.Component GetComponent(string type);",
 "95777e8":"public UnityEngine.Transform get_transform();",
 "900130c":"private void INTERNAL_set_localPosition(UnityEngine.Vector3& value);",
 "900215c":"private void INTERNAL_set_localRotation(UnityEngine.Quaternion& value);",
 "900222c":"private void INTERNAL_set_localScale(UnityEngine.Vector3& value);",
 "90023bc":"public void SetParent(UnityEngine.Transform parent, bool worldPositionStays);",
 "8ffe3d0":"public static void DestroyImmediate(UnityEngine.Object obj, bool allowDestroyingAssets);",
 "9dd6348":"public static UnityEngine.Shader Find(string name);",
 "80e6734":"public virtual void set_shader(UnityEngine.Shader value);",
 "80e679c":"public virtual void set_color(UnityEngine.Color value);",
 "8f036e0":"public UnityEngine.Material get_material();",
 "8f03360":"public void set_shadowCastingMode(UnityEngine.Rendering.ShadowCastingMode value);",
 "8f033c4":"public void set_receiveShadows(bool value);"})
methods.update({
 'cf8e2f0':'public System.Collections.Generic.List`1<ulong> HLGBGJGBGGP();',
 'ce439b8':'public LOPOKBINJOP GFBBAAEOODH(ulong HLHLFIFKCKP);',
 '7e7e434':'public PECHLEKMHDF ICLMKLPEJCM(uint IBFJDMPAMOJ);',
 '9622ac0':'public float BCPGAILPDCL(MAMOCEFGLOL EAIIKNMCNOE);',
 '109dd1c8':'public bool get_isHuman();',
 '109dd1cc':'public bool get_isInitialized();',
 '109e0988':'public UnityEngine.Transform GetBoneTransform(UnityEngine.HumanBodyBones humanBoneId);',
 '9001238':'private void INTERNAL_get_position(UnityEngine.Vector3& value);',
 '90020d8':'private void INTERNAL_get_rotation(UnityEngine.Quaternion& value);',
 '9003c14':'private void INTERNAL_get_lossyScale(UnityEngine.Vector3& value);',
 '9003ae4':'public int get_childCount();',
 '9003d44':'public UnityEngine.Transform GetChild(int index);',
 '9003c58':'public bool IsChildOf(UnityEngine.Transform parent);',
 'c53807c':'public UnityEngine.Mesh get_mesh();',
 'c53adcc':'public UnityEngine.Vector3[] get_vertices();',
 'c53addc':'public void set_vertices(UnityEngine.Vector3[] value);',
 'c806b98':'private static void INTERNAL_CALL_ViewportPointToRay(UnityEngine.Camera self, UnityEngine.Vector3& position, UnityEngine.Ray& value);',
 '112f5980':'private static bool INTERNAL_CALL_Internal_Raycast(UnityEngine.Vector3& origin, UnityEngine.Vector3& direction, UnityEngine.RaycastHit& hitInfo, float maxDistance, long layerMask, UnityEngine.QueryTriggerInteraction queryTriggerInteraction, bool ignoreDynamic, bool ignoreStatic);',
 '95779d4':'public void set_layer(int value);',
})
methods.update({
 '8f03004':'private void get_bounds_Injected(UnityEngine.Bounds& ret);',
 '8f03330':'public bool get_enabled();',
 'ce0e610':'public bool LBNFNPHFKON(ulong HLHLFIFKCKP, uint BPKJMPMECBJ, bool OOIKDIKPBNM, bool NDJKBBLJLHG, bool NFJODHHAGFF, bool CNFNCKKKCGN, bool MADILIEPJJA, bool IBACHHNPKPO);',
 '7f4ff74':'protected static HBIJFOJIFAH JDEFKDABHFC();',
})
methods.update({
 '9577b28':'public UnityEngine.Component AddComponent(System.Type componentType);',
 '7d17d80':'public System.Type GetType();',
 '8f420b4':'public UnityEngine.Transform[] get_bones();',
 '8f42130':'public UnityEngine.Transform get_rootBone();',
 '8f42134':'public void set_rootBone(UnityEngine.Transform value);',
 '8f4217c':'public UnityEngine.Mesh get_sharedMesh();',
 '8f42468':'private void GetLocalAABB_Injected(UnityEngine.Bounds& ret);',
 '8f424f4':'private void SetLocalAABB_Injected(UnityEngine.Bounds& b);',
 'c53adec':'public UnityEngine.Vector3[] get_normals();',
 '8ffeb20':'public static UnityEngine.Object Instantiate(UnityEngine.Object original);',
 '80e7520':'public virtual void set_renderQueue(int value);',
 '80e7ae8':'public virtual void SetInt(string name, int value);',
 '8f0378c':'public void set_sharedMaterial(UnityEngine.Material value);',
 '80e72c8':'public virtual bool HasProperty(string propertyName);',
 'c53a98c':'public void set_isReadable(bool value);',
 'c53a9b8':'public int get_subMeshCount();',
 '8f03940':'public UnityEngine.Material[] get_sharedMaterials();',
 '8f0399c':'public void set_sharedMaterials(UnityEngine.Material[] value);',
 'c53aea8':'public UnityEngine.Color[] get_colors();',
 'c53aeb4':'public void set_colors(UnityEngine.Color[] value);',
 'c53a93c':'public int get_blendShapeCount();',
 '8f42360':'public float GetBlendShapeWeight(int index);',
 '8f423a0':'public void SetBlendShapeWeight(int index, float value);',
})
methods.update({
 'cdfb404':'private void MLCLKEHLENI(DLCDNGJFKCF CHMJMAHDAEI);',
 'bb4a72c':'public static void ShowChangeAvatarFailMessage(MoleMole.Miscs.ChangeAvatarFailType failType);',
 '9dd52c8':'public bool get_enabled();',
 '8f03330':'public bool get_enabled();',
 '84e4544':'private void CacheComponents();',
 'd6d49fc':'private void OnEnable();',
})
for rva,declaration in methods.items():
 assert re.search(r"RVA: 0x"+rva+r"\n\s*"+re.escape(declaration),text),rva
 print("PASS method",rva,declaration)
classes={}
for block in text.split("// Assembly:"):
 name=re.search(r"// FullName: (.+)",block)
 if name and name[1] in {"GCGEJOPPGAE","LFEMMJADHPE","MoleMole.MonoInLevelPlayerProfilePage","MoleMole.MonoInLevelPlayerProfilePageV3","Cloud_Switcher","Cloud_Switcher_ByHeight","DLCDNGJFKCF"}:classes[name[1]]=block.split("// MethodIndex:")[0]
for owner,offset,name in [
 ("Cloud_Switcher","48","m_MeshRenderer"),
 ("Cloud_Switcher","50","m_CloudRenderer"),
 ("Cloud_Switcher_ByHeight","60","m_MeshRenderer"),
 ("Cloud_Switcher_ByHeight","68","m_CloudRenderer"),
 ("DLCDNGJFKCF","18","LDLIEKOAFBP"),
 ("MoleMole.MonoInLevelPlayerProfilePage","68","_playerID"),
 ("MoleMole.MonoInLevelPlayerProfilePageV3","68","_playerID"),
 ("LFEMMJADHPE","180","LMIPHPOCIAI"),
 ("GCGEJOPPGAE","448","<ECFNLMIBDGM>k__BackingField"),
 ("GCGEJOPPGAE","3f4","<PJMLFAGKHEJ>k__BackingField"),
 ("GCGEJOPPGAE","404","<PDDNMJGGFNP>k__BackingField"),
 ("GCGEJOPPGAE","1e0","<NLIMFKEAJFJ>k__BackingField"),
 ("GCGEJOPPGAE","268","<IDGKOKCODJG>k__BackingField"),
 ("GCGEJOPPGAE","1f0","<PELGDGJNCMH>k__BackingField")]:
 assert re.search(r"Offset: 0x"+offset+r" Layout:[^\n]*\n[^\n]*"+re.escape(name),classes[owner]),(owner,offset,name)
 print("PASS field",owner,offset,name)
print("PASS profile matches supplied declaration dump; live ABI validation still required")

assert re.search(r"RegisteredRVA: 0x112f5fd0 AdjustorRVA: 0x[0-9a-f]+\n\s*public UnityEngine.Transform get_transform\(\);",text)
print("PASS unboxed RaycastHit.get_transform entry and custom ABI declaration")
