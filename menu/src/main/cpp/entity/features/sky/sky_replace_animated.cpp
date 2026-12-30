#include "sky_replace_helpers.inc"

namespace {
struct V3 {
    float x, y, z;
};

struct V2 {
    float x, y;
};

struct Quat {
    float x, y, z, w;
};

struct Color {
    float r, g, b, a;
};

struct UserSettings {
    unsigned long long revision = 0;
    float width = 20, elevation = 15, yaw = 0;
    int figure = 1, rotate = 1, fade = 1;
} settings;

void readSettings() {
    selectSkyAssets();
    std::ifstream input(skyAssetPath("sky_settings.txt"));
    UserSettings value;
    if (!(input >> value.revision >> value.width >> value.elevation >> value.yaw >> value.figure >>
          value.rotate >> value.fade))
        throw std::runtime_error("Selected image settings unavailable");
    if (!std::isfinite(value.width) || !std::isfinite(value.elevation) ||
        !std::isfinite(value.yaw) || value.width < 5 || value.width > 60 || value.elevation < 0 ||
        value.elevation > 60 || value.yaw < 0 || value.yaw > 359)
        throw std::runtime_error("Selected image settings out of range");
    settings = value;
}

std::atomic<int> previewSeconds{0};
double previewStart = 0;
int previewDuration = 0;
float previewBaseHour = 0;
P getHourMethod = nullptr;
P setColorMethod = nullptr;
P setRotationMethod = nullptr;
P colorProperty = nullptr;
P forceScaleGetter = nullptr;

double clockSeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

float scalar(P boxed, float fallback = 0) {
    return boxed ? *static_cast<float*>(api.object_unbox(boxed)) : fallback;
}

void setInt(P object, const char* name, int value) {
    P args[] = {&value};
    checkedInvoke(method(api.object_get_class(object), name, 1), object, args);
}

void setVector(P object, const char* name, V3 value) {
    P args[] = {&value};
    checkedInvoke(method(api.object_get_class(object), name, 1), object, args);
}

void restore() {
    if (alive(state.overlayObject))
        setBool(state.overlayObject, "SetActive", false);
    if (alive(state.figureObject))
        setBool(state.figureObject, "SetActive", false);
    if (alive(state.gameObject))
        setInt(state.gameObject, "set_layer", state.originalLayer);
    if (alive(state.originalMaterial))
        setInt(state.originalMaterial, "set_renderQueue", state.originalQueue);
    for (const auto& layer : state.layers) {
        if (alive(layer.object))
            setBool(layer.object, "set_enabled", layer.enabled);
    }
    replacementEnabled = false;
    previewDuration = 0;
    bool intact = !alive(state.renderer) ||
                  (get(state.renderer, "get_sharedMaterial") == state.originalMaterial &&
                   get(state.filter, "get_sharedMesh") == state.originalMesh);
    log("ANIMATED_OFF originalMaterialMeshIntact=%d renderQualityUnchanged=1", intact);
}

void stopSkyAfterFailure() {
    restore();
    replacementCommand.store(-1);
}

V3 rotateX(V3 p, float angle) {
    float c = std::cos(angle), s = std::sin(angle);
    return {p.x, c * p.y - s * p.z, s * p.y + c * p.z};
}

V3 rotateZ(V3 p, float angle) {
    float c = std::cos(angle), s = std::sin(angle);
    return {c * p.x - s * p.y, s * p.x + c * p.y, p.z};
}

P addComponent(P go, const char* name) {
    P cls = klass("UnityEngine", name);
    P type = api.type_get_object(api.class_get_type(cls));
    roots->add(type);
    P args[] = {type};
    P result = invoke(method(api.object_get_class(go), "AddComponent", 1, "System.Type"), go, args);
    if (!result)
        throw std::runtime_error("Cannot create overlay component");
    return result;
}

void prepare(P sky) {
    P components = field(sky, "Components");
    P atmosphere = field(components, "Atmosphere");
    if (!atmosphere)
        throw std::runtime_error("Atmosphere unavailable");
    if (state.renderer && state.gameObject == atmosphere && alive(state.overlayObject))
        return;
    if (state.renderer) {
        restore();
        discardState();
        log("ANIMATED_REBIND new scene");
    }
    P renderer = component(atmosphere, "MeshRenderer");
    P filter = component(atmosphere, "MeshFilter");
    P originalMaterial = get(renderer, "get_sharedMaterial");
    P originalMesh = get(filter, "get_sharedMesh");
    P camera = field(sky, "PlayerCamera");
    if (!renderer || !filter || !originalMaterial || !originalMesh || !camera)
        throw std::runtime_error("Sky/camera components missing");
    P forceClass = klass("UnityEngine", "ScalableBufferManager");
    forceScaleGetter = method(forceClass, "get_forceScaleFactor", 0);
    float originalScale = scalar(invoke(forceScaleGetter, nullptr));
    bool originalDynamic = readBool(get(camera, "get_allowDynamicResolution"));
    P screen = klass("UnityEngine", "Screen");
    log("QUALITY_BEFORE screen=%dx%d camera=%dx%d allowDynamic=%d forceScale=%g",
        number(invoke(method(screen, "get_width", 0), nullptr)),
        number(invoke(method(screen, "get_height", 0), nullptr)),
        number(get(camera, "get_pixelWidth")),
        number(get(camera, "get_pixelHeight")),
        originalDynamic,
        originalScale);

    std::ifstream file(skyAssetPath("sky_test.png"), std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(file)), {});
    if (bytes.empty() || bytes.size() > 32 * 1024 * 1024)
        throw std::runtime_error("Atlas absent/oversized");
    P textureClass = klass("UnityEngine", "Texture2D");
    P texture = allocate(textureClass);
    int w = 2, h = 2, format = 4; // Unity TextureFormat.RGBA32.
    bool mipmaps = false;
    P ctorArgs[] = {&w, &h, &format, &mipmaps};
    checkedInvoke(method(textureClass, ".ctor", 4, "System.Int32"), texture, ctorArgs);
    P byteArray = newArray("System", "Byte", bytes.size());
    memcpy(data(byteArray), bytes.data(), bytes.size());
    bool discard = false;
    P loadArgs[] = {texture, byteArray, &discard};
    if (!readBool(invoke(
            method(klass("UnityEngine", "ImageConversion"), "LoadImage", 3), nullptr, loadArgs)))
        throw std::runtime_error("Atlas decode failed");
    setInt(texture, "set_filterMode", 1);
    setInt(texture, "set_anisoLevel", 8);
    setInt(texture, "set_wrapMode", 1); // Clamp, atlas edges are not panoramic wrap edges.

    P shaderName = makeString("UI/Default");
    P shaderArgs[] = {shaderName};
    P shader = invoke(method(klass("UnityEngine", "Shader"), "Find", 1), nullptr, shaderArgs);
    if (!shader)
        throw std::runtime_error("Transparent overlay shader unavailable");
    P materialClass = klass("UnityEngine", "Material");
    P material = allocate(materialClass);
    P materialArgs[] = {shader};
    checkedInvoke(method(materialClass, ".ctor", 1, "UnityEngine.Shader"), material, materialArgs);
    setObject(material, "set_mainTexture", texture);
    setInt(material, "set_renderQueue", 1001);

    P transform = get(atmosphere, "get_transform");
    V3 scale = *static_cast<V3*>(api.object_unbox(get(transform, "get_lossyScale")));
    float farPlane = scalar(get(camera, "get_farClipPlane"));
    if (farPlane < 10 || std::fabs(scale.x) < 1e-5 || std::fabs(scale.y) < 1e-5 ||
        std::fabs(scale.z) < 1e-5)
        throw std::runtime_error("Invalid sky transform");
    constexpr int count = 36;
    P vertices = newArray("UnityEngine", "Vector3", count);
    P uvs = newArray("UnityEngine", "Vector2", count);
    P triangles = newArray("System", "Int32", count);
    P colors = newArray("UnityEngine", "Color", count);
    auto dst = static_cast<V3*>(data(vertices));
    auto uv = static_cast<V2*>(data(uvs));
    auto tris = static_cast<int32_t*>(data(triangles));
    auto col = static_cast<Color*>(data(colors));
    const float pi = 3.14159265358979323846f;
    const float quarter = pi / 2;
    const int corners[] = {0, 1, 2, 0, 2, 3};
    const V2 square[] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
    float radius = farPlane * .52f;
    int width = number(get(texture, "get_width"));
    int height = number(get(texture, "get_height"));
    for (int face = 0; face < 6; ++face) {
        for (int corner = 0; corner < 6; ++corner) {
            V2 t = square[corners[corner]];
            V3 p{2 * t.x - 1, -1, 2 * t.y - 1};
            if (face == 0)
                p = rotateX(p, -quarter);
            if (face == 1)
                p = rotateX(p, quarter);
            if (face == 5)
                p = rotateZ(p, quarter);
            if (face == 2)
                p = rotateZ(p, 2 * quarter);
            if (face == 3)
                p = rotateZ(p, 3 * quarter);
            p = rotateX(rotateZ(p, -quarter), quarter);
            // Same fixed yaw as the verified panorama, without resampling its pixels.
            p = {p.z, p.y, -p.x};
            int i = face * 6 + corner;
            dst[i] = {p.x * radius / scale.x, p.y * radius / scale.y, p.z * radius / scale.z};
            float tx = (face % 3 + t.x) / 3;
            float ty = (face / 3 + t.y) / 2;
            float minX = float(face % 3) / 3 + .5f / width,
                  maxX = float(face % 3 + 1) / 3 - .5f / width;
            float minY = float(face / 3) / 2 + .5f / height,
                  maxY = float(face / 3 + 1) / 2 - .5f / height;
            tx = std::fmax(minX, std::fmin(maxX, tx));
            ty = std::fmax(minY, std::fmin(maxY, ty));
            uv[i] = {tx, 1 - ty};
            tris[i] = i;
            col[i] = {1, 1, 1, 1};
        }
    }
    P meshClass = klass("UnityEngine", "Mesh");
    P mesh = allocate(meshClass);
    checkedInvoke(method(meshClass, ".ctor", 0), mesh);
    setObject(mesh, "set_vertices", vertices);
    setObject(mesh, "set_uv", uvs);
    setObject(mesh, "set_colors", colors);
    setObject(mesh, "set_triangles", triangles);

    P goClass = klass("UnityEngine", "GameObject");
    P overlay = allocate(goClass);
    P name = makeString("ColumbinaAnimatedSky");
    P goArgs[] = {name};
    checkedInvoke(method(goClass, ".ctor", 1, "System.String"), overlay, goArgs);
    setBool(overlay, "SetActive", false);
    P overlayFilter = addComponent(overlay, "MeshFilter");
    P overlayRenderer = addComponent(overlay, "MeshRenderer");
    P overlayTransform = get(overlay, "get_transform");
    bool worldPositionStays = false;
    P parentArgs[] = {transform, &worldPositionStays};
    checkedInvoke(
        method(api.object_get_class(overlayTransform), "SetParent", 2, "UnityEngine.Transform"),
        overlayTransform,
        parentArgs);
    setVector(overlayTransform, "set_localPosition", {0, 0, 0});
    setVector(overlayTransform, "set_localScale", {1, 1, 1});
    setInt(overlay, "set_layer", 0);
    setObject(overlayFilter, "set_sharedMesh", mesh);
    setObject(overlayRenderer, "set_sharedMaterial", material);

    // Independent, fixed foreground. Its original RGB pixels are never rotated with clouds.
    std::ifstream portraitFile(skyAssetPath("sky_figure.png"), std::ios::binary);
    std::vector<char> portraitBytes((std::istreambuf_iterator<char>(portraitFile)), {});
    if (portraitBytes.empty() || portraitBytes.size() > 16 * 1024 * 1024)
        throw std::runtime_error("Foreground PNG absent/oversized");
    P portrait = allocate(textureClass);
    checkedInvoke(method(textureClass, ".ctor", 4, "System.Int32"), portrait, ctorArgs);
    P portraitArray = newArray("System", "Byte", portraitBytes.size());
    memcpy(data(portraitArray), portraitBytes.data(), portraitBytes.size());
    P portraitLoad[] = {portrait, portraitArray, &discard};
    if (!readBool(invoke(method(klass("UnityEngine", "ImageConversion"), "LoadImage", 3),
                         nullptr,
                         portraitLoad)))
        throw std::runtime_error("Foreground decode failed");
    setInt(portrait, "set_filterMode", 1);
    setInt(portrait, "set_wrapMode", 1);
    setInt(portrait, "set_anisoLevel", 8);
    P portraitMaterial = allocate(materialClass);
    checkedInvoke(
        method(materialClass, ".ctor", 1, "UnityEngine.Shader"), portraitMaterial, materialArgs);
    setObject(portraitMaterial, "set_mainTexture", portrait);
    setInt(portraitMaterial, "set_renderQueue", 1002);
    float halfWidth = radius * std::tan(settings.width * .5f * pi /
                                        180.f); // 20 degrees wide, rather than a 90-degree face.
    float halfHeight =
        halfWidth * number(get(portrait, "get_height")) / number(get(portrait, "get_width"));
    float centerHeight = radius * std::tan(settings.elevation * pi / 180.f);
    const V3 quad[] = {{-halfWidth, centerHeight - halfHeight, radius},
                       {-halfWidth, centerHeight + halfHeight, radius},
                       {halfWidth, centerHeight + halfHeight, radius},
                       {halfWidth, centerHeight - halfHeight, radius}};
    const V2 quadUv[] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};
    P pv = newArray("UnityEngine", "Vector3", 6);
    P pu = newArray("UnityEngine", "Vector2", 6);
    P pt = newArray("System", "Int32", 6);
    P pc = newArray("UnityEngine", "Color", 6);
    for (int i = 0; i < 6; ++i) {
        V3 p = quad[corners[i]];
        static_cast<V3*>(data(pv))[i] = {p.x / scale.x, p.y / scale.y, p.z / scale.z};
        static_cast<V2*>(data(pu))[i] = quadUv[corners[i]];
        static_cast<int32_t*>(data(pt))[i] = i;
        static_cast<Color*>(data(pc))[i] = {1, 1, 1, 1};
    }
    P portraitMesh = allocate(meshClass);
    checkedInvoke(method(meshClass, ".ctor", 0), portraitMesh);
    setObject(portraitMesh, "set_vertices", pv);
    setObject(portraitMesh, "set_uv", pu);
    setObject(portraitMesh, "set_colors", pc);
    setObject(portraitMesh, "set_triangles", pt);
    P portraitObject = allocate(goClass);
    P portraitName = makeString("ColumbinaFixedForeground");
    P portraitGoArgs[] = {portraitName};
    checkedInvoke(method(goClass, ".ctor", 1, "System.String"), portraitObject, portraitGoArgs);
    setBool(portraitObject, "SetActive", false);
    P portraitFilter = addComponent(portraitObject, "MeshFilter");
    P portraitRenderer = addComponent(portraitObject, "MeshRenderer");
    P portraitTransform = get(portraitObject, "get_transform");
    checkedInvoke(
        method(api.object_get_class(portraitTransform), "SetParent", 2, "UnityEngine.Transform"),
        portraitTransform,
        parentArgs);
    setVector(portraitTransform, "set_localPosition", {0, 0, 0});
    setVector(portraitTransform, "set_localScale", {1, 1, 1});
    float fixedYaw = settings.yaw * pi / 180.f;
    Quat fixedRotation{0, std::sin(fixedYaw / 2), 0, std::cos(fixedYaw / 2)};
    P fixedArgs[] = {&fixedRotation};
    checkedInvoke(method(api.object_get_class(portraitTransform), "set_localRotation", 1),
                  portraitTransform,
                  fixedArgs);
    setInt(portraitObject, "set_layer", 0);
    setObject(portraitFilter, "set_sharedMesh", portraitMesh);
    setObject(portraitRenderer, "set_sharedMaterial", portraitMaterial);

    for (P object : {atmosphere,
                     renderer,
                     filter,
                     originalMaterial,
                     originalMesh,
                     camera,
                     texture,
                     material,
                     mesh,
                     overlay,
                     overlayRenderer,
                     overlayTransform})
        keep(object);
    state.gameObject = atmosphere;
    state.renderer = renderer;
    state.filter = filter;
    state.originalMaterial = originalMaterial;
    state.originalMesh = originalMesh;
    state.originalLayer = number(get(atmosphere, "get_layer"));
    state.originalQueue = number(get(originalMaterial, "get_renderQueue"));
    state.camera = camera;
    state.texture = texture;
    state.material = material;
    state.mesh = mesh;
    state.overlayObject = overlay;
    state.overlayRenderer = overlayRenderer;
    state.overlayTransform = overlayTransform;
    for (P object : {portrait, portraitMaterial, portraitMesh, portraitObject, portraitTransform})
        keep(object);
    state.figureObject = portraitObject;
    state.figureTransform = portraitTransform;
    state.figureMaterial = portraitMaterial;
    state.figureTexture = portrait;
    state.figureMesh = portraitMesh;
    const char* layers[] = {"Sun",
                            "Moon",
                            "Clouds",
                            "CloudsEmitter",
                            "CloudsEmitter1",
                            "CloudsEmitter2",
                            "Galaxy",
                            "Aurora"};
    for (const char* layer : layers) {
        P go = field(components, layer);
        if (!go)
            continue;
        P type = api.type_get_object(api.class_get_type(klass("UnityEngine", "Renderer")));
        roots->add(type);
        bool includeInactive = true;
        P args[] = {type, &includeInactive};
        array(invoke(method(api.object_get_class(go), "GetComponentsInChildren", 2, "System.Type"),
                     go,
                     args),
              64,
              [&](P object, size_t) {
                  if (!object)
                      return;
                  keep(object);
                  state.layers.push_back({object, readBool(get(object, "get_enabled"))});
              });
    }
    getHourMethod = method(api.object_get_class(sky), "get_curTimeOfDay24", 0);
    setColorMethod = method(materialClass, "SetColor", 2, "System.String");
    setRotationMethod = method(api.object_get_class(overlayTransform), "set_localRotation", 1);
    colorProperty = makeString("_Color");
    keep(colorProperty);
    log("QUALITY_TEXTURE directAtlas=%dx%d mipmaps=%d filter=bilinear aniso=8",
        width,
        height,
        number(get(texture, "get_mipmapCount")));
    log("QUALITY_FIGURE source=%dx%d mipmaps=%d independentForeground=1",
        number(get(portrait, "get_width")),
        number(get(portrait, "get_height")),
        number(get(portrait, "get_mipmapCount")));
}

void apply() {
    setInt(state.gameObject, "set_layer", 0);
    setInt(state.originalMaterial, "set_renderQueue", 1000);
    setBool(state.overlayObject, "SetActive", true);
    setBool(state.figureObject, "SetActive", settings.figure != 0);
    for (const auto& layer : state.layers)
        if (alive(layer.object))
            setBool(layer.object, "set_enabled", false);
    // Custom sky does not change global rendering resolution or quality settings.
    replacementEnabled = true;
}

void animate(P sky) {
    if (!state.overlayTransform || !alive(state.overlayTransform))
        return;
    float hour = scalar(invoke(getHourMethod, sky));
    int seconds = previewSeconds.exchange(0);
    if (seconds > 0) {
        previewStart = clockSeconds();
        previewDuration = seconds;
        previewBaseHour = hour;
        log("ANIMATION_PREVIEW seconds=%d gameTimeUnchanged=1", seconds);
    }
    bool preview = previewDuration > 0;
    if (preview) {
        double elapsed = clockSeconds() - previewStart;
        if (elapsed < previewDuration)
            hour = SkyAnimation::wrap(previewBaseHour + float(elapsed / previewDuration * 24));
        else {
            previewDuration = 0;
            preview = false;
            log("ANIMATION_PREVIEW ended; using game clock");
        }
    }
    float opacity = settings.fade ? SkyAnimation::opacity(hour) : 1.f;
    float radians =
        (settings.rotate ? SkyAnimation::angle(hour) : 0.f) * 3.14159265358979323846f / 180;
    Quat rotation{0, std::sin(radians / 2), 0, std::cos(radians / 2)};
    P rotationArgs[] = {&rotation};
    checkedInvoke(setRotationMethod, state.overlayTransform, rotationArgs);
    Color color{1, 1, 1, opacity};
    P colorArgs[] = {colorProperty, &color};
    checkedInvoke(setColorMethod, state.material, colorArgs);
    checkedInvoke(setColorMethod, state.figureMaterial, colorArgs);
    static long lastLog = -1;
    long now = long(clockSeconds());
    if (now != lastLog && (preview || now % 5 == 0)) {
        P fixedBox = get(state.figureTransform, "get_localRotation");
        Quat fixed = fixedBox ? *static_cast<Quat*>(api.object_unbox(fixedBox)) : Quat{};
        P screen = klass("UnityEngine", "Screen");
        log("ANIMATION hour=%.4f cloudAngle=%.3f opacity=%.4f preview=%d figureQuat=%.3f,%.3f,%.3f,%.3f camera=%dx%d screen=%dx%d forceScale=%.3f",
            hour,
            SkyAnimation::angle(hour),
            opacity,
            preview,
            fixed.x,
            fixed.y,
            fixed.z,
            fixed.w,
            number(get(state.camera, "get_pixelWidth")),
            number(get(state.camera, "get_pixelHeight")),
            number(invoke(method(screen, "get_width", 0), nullptr)),
            number(invoke(method(screen, "get_height", 0), nullptr)),
            scalar(invoke(forceScaleGetter, nullptr)));
        lastLog = now;
    }
}

void processSkyCommand(P) {
    static double lastPoll = 0;
    static unsigned long long lastSequence = 0;
    double current = clockSeconds();
    if (current - lastPoll > .1) {
        lastPoll = current;
        std::ifstream control(skyPath("sky_control.txt"));
        unsigned long long sequence = 0;
        int enabled = 0, preview = 0, hour = -1;
        if ((control >> sequence >> enabled >> preview >> hour) && sequence != lastSequence) {
            lastSequence = sequence;
            replacementCommand.store(enabled ? 1 : 0);
            if (preview >= 10 && preview <= 120)
                previewSeconds.store(preview);
            log("CONTROL sequence=%llu enabled=%d preview=%d hour=%d",
                sequence,
                enabled,
                preview,
                hour);
        }
    }
    int command = replacementCommand.exchange(-1);
    if (command < 0 && !replacementEnabled)
        return;
    Roots local;

    struct Reset {
        ~Reset() {
            roots = nullptr;
        }
    } reset;

    roots = &local;
    if (command == 0) {
        restore();
        skyStatus("已关闭并恢复原天空");
        return;
    }
    P sky = invoke(skyGetter, nullptr);
    if (!sky) {
        if (command >= 0)
            replacementCommand.store(command);
        return;
    }
    if (command == 2)
        command = -1; // Loading alone does not enable the feature.
    if (command == 1) {
        try {
            readSettings();
            if (state.renderer) {
                restore();
                discardState();
            }
            prepare(sky);
            apply();
            skyStatus("自定义天空已应用");
            log("ANIMATED_ON directAtlas=1 originalMaterialMeshPreserved=1");
        } catch (...) {
            restore();
            throw;
        }
    }
    if (!replacementEnabled)
        return;
    static long lastCheck = -1;
    long now = long(clockSeconds());
    if (now != lastCheck || !alive(state.overlayTransform)) {
        lastCheck = now;
        P atmosphere = field(field(sky, "Components"), "Atmosphere");
        if (!atmosphere)
            return;
        if (atmosphere != state.gameObject || !alive(state.overlayTransform)) {
            prepare(sky);
            apply();
        }
        if (number(get(state.gameObject, "get_layer")) != 0)
            apply();
    }
    animate(sky);
}
} // namespace
