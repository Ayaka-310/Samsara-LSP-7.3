#pragma once
constexpr float watermarkOpacity=.18f,watermarkSize=14.f,watermarkSpeed=18.f;
constexpr const char* watermarkText = u8"zako 不售卖 卖的均为圈钱";
int watermarkTileCount = 0;
float watermarkLaneAngle(int row) {
    return (row % 2 == 0 ? -18.f : 18.f) * PI / 180.f;
}
float watermarkTravel(double seconds, float speed, float spacing) {
    if (spacing <= 0 || !isfinite(spacing) || !isfinite(seconds)) return 0;
    return float(fmod(max(0.0, seconds) * max(0.f, speed), double(spacing)));
}
ImVec2 watermarkAnchor(int row, int column, float spacing, float rowGap,
                       float phase, ImVec2 center) {
    float angle = watermarkLaneAngle(row), c = cosf(angle), s = sinf(angle);
    float along = column * spacing + phase + (row % 2 != 0 ? spacing * .5f : 0);
    float across = row * rowGap;
    return V(center.x + along * c - across * s, center.y + along * s + across * c);
}
void drawWatermark() {
    watermarkTileCount = 0;
    if(watermark){
        watermark->on=!captureExcluded();watermark->key=0;
        for(auto& setting:watermark->items)if(setting.name=="Screen Shortcut"){setting.v=0;setting.visible=false;}
        for(auto& setting:watermark->items)if(setting.type==5)setting.text=watermark->on?"Required while capture exclusion is off":"Hidden while capture exclusion is on";
    }
    if (!watermark || captureExcluded() || !zhFace) return;
    const auto viewport = ImGui::GetIO().DisplaySize;
    if (viewport.x <= 0 || viewport.y <= 0) return;
    float density = max(.5f, screenDensity);
    float textSize = watermarkSize * density;
    float strength = watermarkOpacity;
    float speed = watermarkSpeed * density;
    float textWidth = zhFace->CalcTextSizeA(textSize, 100000, 0, watermarkText).x;
    float spacing = textWidth + 100 * density, rowGap = 125 * density;
    float diagonal = hypotf(viewport.x, viewport.y) + textWidth;
    int columns = int(ceilf(diagonal / spacing)) + 1;
    int rows = int(ceilf(diagonal / rowGap)) + 1;
    float phase = watermarkTravel(T, speed, spacing);
    ImVec2 center = V(viewport.x * .5f, viewport.y * .5f);
    auto* overlay = ImGui::GetForegroundDrawList();
    ImVec4 cpuClip(-diagonal, -diagonal, viewport.x + diagonal, viewport.y + diagonal);
    ImU32 tint = IM_COL32(205, 211, 240, int(strength * 255));
    for (int row = -rows; row <= rows; ++row) {
        float angle = watermarkLaneAngle(row), c = cosf(angle), s = sinf(angle);
        for (int column = -columns; column <= columns; ++column) {
            ImVec2 origin = watermarkAnchor(row, column, spacing, rowGap, phase, center);
            float minX = origin.x, maxX = origin.x, minY = origin.y, maxY = origin.y;
            for (ImVec2 corner : {V(textWidth, 0), V(0, textSize), V(textWidth, textSize)}) {
                float x = origin.x + corner.x * c - corner.y * s;
                float y = origin.y + corner.x * s + corner.y * c;
                minX = min(minX, x); maxX = max(maxX, x);
                minY = min(minY, y); maxY = max(maxY, y);
            }
            if (maxX < -textSize || minX > viewport.x + textSize ||
                maxY < -textSize || minY > viewport.y + textSize) continue;
            int firstVertex = overlay->VtxBuffer.Size;
            // CPU clipping is expanded before rotation; the GPU still clips to the viewport.
            zhFace->RenderText(overlay, textSize, origin, tint, cpuClip, watermarkText, nullptr,
                               0, ImDrawFlags_TextNoPixelSnap);
            for (int i = firstVertex; i < overlay->VtxBuffer.Size; ++i) {
                auto& position = overlay->VtxBuffer[i].pos;
                float x = position.x - origin.x, y = position.y - origin.y;
                position = V(origin.x + x * c - y * s, origin.y + x * s + y * c);
            }
            ++watermarkTileCount;
        }
    }
}
