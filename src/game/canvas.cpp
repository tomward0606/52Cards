#include "canvas.hpp"

#include <algorithm>

#include "rlgl.h"

void Canvas::update() {
    const int sw = std::max(1, GetScreenWidth());
    const int sh = std::max(1, GetScreenHeight());
    // The window never gets smaller than 640x360 (SetWindowMinSize), so the
    // canvas is always at least that big.
    scale = std::max(1, std::min(sw / kBaseW, sh / kBaseH));
    w = std::clamp(sw / scale, kBaseW, kMaxW);
    h = std::clamp(sh / scale, kBaseH, kMaxH);
    offX = (sw - w * scale) / 2;
    offY = (sh - h * scale) / 2;
    if (rt.id == 0 || rt.texture.width != w || rt.texture.height != h) {
        if (rt.id) UnloadRenderTexture(rt);
        rt = LoadRenderTexture(w, h);
        SetTextureFilter(rt.texture, TEXTURE_FILTER_POINT);
    }
}

void Canvas::begin() { BeginTextureMode(rt); }

void Canvas::end() { EndTextureMode(); }

void Canvas::present(Color border) const {
    ClearBackground(border);
    const Rectangle src{0, 0, static_cast<float>(w), static_cast<float>(-h)};
    const Rectangle dst{static_cast<float>(offX), static_cast<float>(offY), static_cast<float>(w * scale),
                        static_cast<float>(h * scale)};
    // Copy the canvas as it is. Its colours are already blended, but
    // translucent drawing (the dim behind menus) leaves its alpha below 1,
    // which must not let the border colour show through.
    rlSetBlendFactors(RL_ONE, RL_ZERO, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM);
    DrawTexturePro(rt.texture, src, dst, Vector2{0, 0}, 0, WHITE);
    EndBlendMode();
}

Vector2 Canvas::toCanvas(Vector2 p) const {
    return Vector2{(p.x - offX) / static_cast<float>(scale), (p.y - offY) / static_cast<float>(scale)};
}

Image Canvas::capture() const {
    Image img = LoadImageFromTexture(rt.texture);
    ImageFlipVertical(&img);
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8);  // opaque, as on screen
    return img;
}

void Canvas::unload() {
    if (rt.id) UnloadRenderTexture(rt);
    rt = RenderTexture2D{};
}
