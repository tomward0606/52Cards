#include "ui.hpp"

#include <algorithm>
#include <climits>
#include <cstdlib>

#include "art.hpp"
#include "font.hpp"
#include "input.hpp"
#include "palette.hpp"

namespace ui {

namespace {

struct Item {
    int id;
    Rect r;
    int layer;
    bool focusable;
};

std::vector<Item> g_items, g_prev;
int g_layer = 0, g_topThis = 0, g_topPrev = 0;
int g_active = 0, g_focus = 0, g_defaultFocus = 0;
bool g_keyboard = false;
float g_hold = 0, g_repeatTimer = 0;
bool g_repeatFire = false;

bool g_tipSet = false;
std::vector<TipLine> g_tip;
Rect g_tipAnchor;
bool g_tipAtMouse = true;

const Item* findPrev(int id) {
    for (const Item& it : g_prev)
        if (it.id == id && it.layer == g_topPrev && it.focusable) return &it;
    return nullptr;
}

void navigate(int dir) {
    std::vector<const Item*> cands;
    for (const Item& it : g_prev)
        if (it.layer == g_topPrev && it.focusable) cands.push_back(&it);
    if (cands.empty()) return;
    const Item* cur = findPrev(g_focus);
    if (!cur || !g_keyboard) {
        // First key press: land on the default item (or the first one).
        const Item* def = findPrev(g_defaultFocus);
        if (cur && !g_keyboard) def = cur;
        g_focus = def ? def->id : cands.front()->id;
        return;
    }
    if (dir == 4) {  // Tab: next in drawing order
        for (size_t i = 0; i < cands.size(); ++i)
            if (cands[i]->id == g_focus) {
                g_focus = cands[(i + 1) % cands.size()]->id;
                return;
            }
        return;
    }
    const int fx = cur->r.cx(), fy = cur->r.cy();
    int best = INT_MAX;
    const Item* pick = nullptr;
    for (const Item* c : cands) {
        if (c->id == g_focus) continue;
        const int dx = c->r.cx() - fx, dy = c->r.cy() - fy;
        int primary = 0, secondary = 0;
        switch (dir) {
        case 0: if (dy >= -2) continue; primary = -dy; secondary = std::abs(dx); break;
        case 1: if (dy <= 2) continue; primary = dy; secondary = std::abs(dx); break;
        case 2: if (dx >= -2) continue; primary = -dx; secondary = std::abs(dy); break;
        default: if (dx <= 2) continue; primary = dx; secondary = std::abs(dy); break;
        }
        const int score = primary + secondary * 3;
        if (score < best) {
            best = score;
            pick = c;
        }
    }
    if (pick) g_focus = pick->id;
}

} // namespace

void beginFrame(float dt) {
    g_prev.swap(g_items);
    g_items.clear();
    g_topPrev = g_topThis;
    g_topThis = 0;
    g_layer = 0;
    g_tipSet = false;

    if (g_in.mouseMoved && g_in.mouseInside) g_keyboard = false;
    if (g_in.mousePressed) g_keyboard = false;

    int dir = -1;
    if (g_in.up) dir = 0;
    else if (g_in.down) dir = 1;
    else if (g_in.left) dir = 2;
    else if (g_in.right) dir = 3;
    else if (g_in.tab) dir = 4;
    if (dir >= 0) {
        navigate(dir);
        g_keyboard = true;
    } else if (g_in.confirm && !g_keyboard) {
        // Enter/A with nothing focused yet activates the default item (e.g.
        // Play on the title screen, Shuffle in the game).
        const Item* def = findPrev(g_defaultFocus);
        if (def) {
            g_focus = def->id;
            g_keyboard = true;
        }
    }
    if (g_keyboard && !findPrev(g_focus)) {
        // The focused item vanished (e.g. a menu closed): fall back.
        const Item* def = findPrev(g_defaultFocus);
        g_focus = def ? def->id : 0;
        if (!def)
            for (const Item& it : g_prev)
                if (it.layer == g_topPrev && it.focusable) {
                    g_focus = it.id;
                    break;
                }
    }

    if (g_active && g_in.mouseDown) {
        g_hold += dt;
        g_repeatFire = false;
        if (g_hold > 0.42f) {
            g_repeatTimer -= dt;
            if (g_repeatTimer <= 0) {
                g_repeatFire = true;
                g_repeatTimer = 0.085f;
            }
        }
    } else {
        g_hold = 0;
        g_repeatTimer = 0;
        g_repeatFire = false;
        if (!g_in.mouseReleased) g_active = 0;
    }
}

void endFrame() {
    if (g_in.mouseReleased) g_active = 0;
}

void setLayer(int layer) { g_layer = layer; }
int layer() { return g_layer; }

State item(int id, Rect r, bool enabled, bool focusable) {
    g_items.push_back(Item{id, r, g_layer, focusable && enabled});
    g_topThis = std::max(g_topThis, g_layer);
    State s;
    if (g_layer < g_topPrev) return s;  // something is open above this layer
    s.focused = g_keyboard && g_focus == id;
    s.hover = g_in.mouseInside && r.contains(g_in.mouse);
    if (!enabled) return s;
    if (s.hover && g_in.mousePressed) {
        g_active = id;
        g_hold = 0;
    }
    s.down = g_active == id && g_in.mouseDown && s.hover;
    if (g_active == id && g_in.mouseReleased && s.hover) s.clicked = true;
    if (g_active == id && s.hover && g_repeatFire) s.repeat = true;
    if (s.focused && g_in.confirm) s.clicked = true;
    return s;
}

bool mouseOver(Rect r) { return g_layer >= g_topPrev && g_in.mouseInside && r.contains(g_in.mouse) && !g_keyboard; }

void setFocus(int id) {
    g_focus = id;
    g_keyboard = true;
}
int focused() { return g_keyboard ? g_focus : 0; }
bool keyboardMode() { return g_keyboard; }
void setDefaultFocus(int id) { g_defaultFocus = id; }

void tip(int id, const std::vector<TipLine>& lines) {
    if (g_layer < g_topPrev) return;
    const Item* it = nullptr;
    for (const Item& i : g_items)
        if (i.id == id) it = &i;
    if (!it) return;
    const bool show = g_keyboard ? g_focus == id : (g_in.mouseInside && it->r.contains(g_in.mouse));
    if (!show) return;
    g_tipSet = true;
    g_tip = lines;
    g_tipAnchor = it->r;
    g_tipAtMouse = !g_keyboard;
}

void tipArea(Rect anchor, const std::vector<TipLine>& lines) {
    if (!mouseOver(anchor)) return;
    g_tipSet = true;
    g_tip = lines;
    g_tipAnchor = anchor;
    g_tipAtMouse = true;
}

void drawTooltip(int W, int H) {
    if (!g_tipSet || g_tip.empty()) return;
    const int maxW = 196, padX = 6, padY = 5;
    struct L {
        std::string text;
        Color c;
    };
    std::vector<L> lines;
    int w = 0;
    for (const TipLine& t : g_tip) {
        if (t.text.empty()) {
            lines.push_back({"", t.color});
            continue;
        }
        for (const std::string& part : font::wrap(t.text, maxW, font::Body)) {
            lines.push_back({part, t.color});
            w = std::max(w, font::width(part));
        }
    }
    int h = 0;
    for (const L& l : lines) h += l.text.empty() ? 4 : 10;
    const int bw = w + padX * 2, bh = h + padY * 2 - 1;
    int x, y;
    if (g_tipAtMouse) {
        x = static_cast<int>(g_in.mouse.x) + 10;
        y = static_cast<int>(g_in.mouse.y) + 12;
        if (x + bw > W - 4) x = static_cast<int>(g_in.mouse.x) - bw - 6;
        if (y + bh > H - 4) y = static_cast<int>(g_in.mouse.y) - bh - 6;
    } else {
        x = g_tipAnchor.x;
        y = g_tipAnchor.y + g_tipAnchor.h + 4;
        if (y + bh > H - 4) y = g_tipAnchor.y - bh - 4;
        if (x + bw > W - 4) x = W - 4 - bw;
    }
    x = std::clamp(x, 4, std::max(4, W - 4 - bw));
    y = std::clamp(y, 4, std::max(4, H - 4 - bh));
    art::rect(x + 2, y + 2, bw, bh, pal::shadow);
    art::box(x, y, bw, bh, pal::paper, pal::ink);
    int ty = y + padY;
    for (const L& l : lines) {
        if (l.text.empty()) {
            ty += 4;
            continue;
        }
        font::draw(l.text, x + padX, ty, l.c);
        ty += 10;
    }
}

} // namespace ui
