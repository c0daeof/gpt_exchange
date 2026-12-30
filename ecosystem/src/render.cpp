#include "render.h"

#include <imgui.h>
#include <cstdio>
#include <cstring>

static float clamp_unit(float t) {
    if (t < 0.0f) return 0.0f;
    if (t > 1.0f) return 1.0f;
    return t;
}

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float absf(float v) {
    return v < 0.0f ? -v : v;
}

// Map lineage hue to a palette that never uses green (food color):
// keep [0, 0.18) yellow/orange/red and [0.58, 1.0) blue/purple/magenta/red.
static float organism_hue(float hue) {
    float u = clamp_unit(hue);
    float m = u * 0.60f;
    if (m < 0.18f) return m;
    return 0.58f + (m - 0.18f);
}

static float g_map_zoom = 1.0f;
static float g_map_cam_x = static_cast<float>(GRID_PX) * 0.5f;
static float g_map_cam_y = static_cast<float>(GRID_PY) * 0.5f;
static const float MAP_MIN_ZOOM = 1.0f;
static const float MAP_MAX_ZOOM = 16.0f;
constexpr float kTurnScale = 0.1f;
constexpr float kMaxTurn = 0.05f;
constexpr float kSpeedBias = 0.5f;
constexpr float kEatThreshold = 0.3f;
constexpr int kResourceMax = 10;
constexpr int kWindHalf = 2;
constexpr int kWindSize = 5;
static bool g_show_trails = true;
static bool g_show_food_memory = true;
static bool g_show_plants = true;
static bool g_show_genome_w2 = true;
static float g_min_weight = 0.20f;
static int g_initial_tab = -1;
static bool g_initial_tab_applied = false;

void render_set_initial_tab(int tab) {
    g_initial_tab = tab;
    g_initial_tab_applied = false;
}

static float panel_x() {
    float x = ImGui::GetIO().DisplaySize.x - static_cast<float>(PANEL_W) - static_cast<float>(GRID_X);
    if (x < static_cast<float>(GRID_X)) x = static_cast<float>(GRID_X);
    return x;
}

static float map_view_x() { return static_cast<float>(GRID_X); }
static float map_view_y() { return static_cast<float>(GRID_Y); }
static float map_view_w() {
    float w = panel_x() - static_cast<float>(GRID_X) * 2.0f;
    if (w < 1.0f) w = 1.0f;
    return w;
}
static float map_view_h() {
    float h = ImGui::GetIO().DisplaySize.y - static_cast<float>(GRID_Y) * 2.0f;
    if (h < 1.0f) h = 1.0f;
    return h;
}
static float map_fit_scale() {
    float sx = map_view_w() / static_cast<float>(GRID_PX);
    float sy = map_view_h() / static_cast<float>(GRID_PY);
    float s = sx < sy ? sx : sy;
    return s > 0.0f ? s : 1.0f;
}
static float map_scale() { return map_fit_scale() * g_map_zoom; }
static float map_view_cx() { return map_view_x() + map_view_w() * 0.5f; }
static float map_view_cy() { return map_view_y() + map_view_h() * 0.5f; }

static void map_clamp_cam() {
    float scale = map_scale();
    if (scale <= 0.0f) return;
    float half_w = map_view_w() * 0.5f / scale;
    float half_h = map_view_h() * 0.5f / scale;
    float world_w = static_cast<float>(GRID_PX);
    float world_h = static_cast<float>(GRID_PY);
    if (world_w <= half_w * 2.0f) {
        float lo = world_w - half_w;
        float hi = half_w;
        if (g_map_cam_x < lo) g_map_cam_x = lo;
        if (g_map_cam_x > hi) g_map_cam_x = hi;
    } else {
        if (g_map_cam_x < half_w) g_map_cam_x = half_w;
        if (g_map_cam_x > world_w - half_w) g_map_cam_x = world_w - half_w;
    }
    if (world_h <= half_h * 2.0f) {
        float lo = world_h - half_h;
        float hi = half_h;
        if (g_map_cam_y < lo) g_map_cam_y = lo;
        if (g_map_cam_y > hi) g_map_cam_y = hi;
    } else {
        if (g_map_cam_y < half_h) g_map_cam_y = half_h;
        if (g_map_cam_y > world_h - half_h) g_map_cam_y = world_h - half_h;
    }
}

static void map_world_px_to_screen(float wx, float wy, float& sx, float& sy) {
    float scale = map_scale();
    sx = map_view_cx() + (wx - g_map_cam_x) * scale;
    sy = map_view_cy() + (wy - g_map_cam_y) * scale;
}

void render_map_update_input() {
    ImVec2 mp = ImGui::GetMousePos();
    bool inside = mp.x >= map_view_x() &&
                  mp.x < map_view_x() + map_view_w() &&
                  mp.y >= map_view_y() &&
                  mp.y < map_view_y() + map_view_h();
    bool want = ImGui::GetIO().WantCaptureMouse;
    if (inside && !want) {
        float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f) {
            float scale = map_scale();
            float wx = (mp.x - map_view_cx()) / scale + g_map_cam_x;
            float wy = (mp.y - map_view_cy()) / scale + g_map_cam_y;
            if (wheel > 0.0f) {
                g_map_zoom *= 1.25f;
                if (g_map_zoom > MAP_MAX_ZOOM) g_map_zoom = MAP_MAX_ZOOM;
            } else {
                g_map_zoom /= 1.25f;
                if (g_map_zoom < MAP_MIN_ZOOM) g_map_zoom = MAP_MIN_ZOOM;
            }
            float new_scale = map_scale();
            g_map_cam_x = wx - (mp.x - map_view_cx()) / new_scale;
            g_map_cam_y = wy - (mp.y - map_view_cy()) / new_scale;
            map_clamp_cam();
        }
    }
    static bool panning = false;
    if (!panning && inside && !want &&
        (ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
         ImGui::IsMouseClicked(ImGuiMouseButton_Middle))) {
        panning = true;
    }
    if (panning) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Right) &&
            !ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {
            panning = false;
        } else {
            ImVec2 d = ImGui::GetIO().MouseDelta;
            float scale = map_scale();
            g_map_cam_x -= d.x / scale;
            g_map_cam_y -= d.y / scale;
            map_clamp_cam();
        }
    }
}

void render_map_set_zoom(float zoom) {
    if (zoom < MAP_MIN_ZOOM) zoom = MAP_MIN_ZOOM;
    if (zoom > MAP_MAX_ZOOM) zoom = MAP_MAX_ZOOM;
    g_map_zoom = zoom;
    g_map_cam_x = static_cast<float>(GRID_PX) * 0.5f;
    g_map_cam_y = static_cast<float>(GRID_PY) * 0.5f;
}

bool render_map_screen_to_cell(float mx, float my, int& cx, int& cy) {
    if (mx < map_view_x() || mx >= map_view_x() + map_view_w() ||
        my < map_view_y() || my >= map_view_y() + map_view_h()) {
        return false;
    }
    float scale = map_scale();
    float wx = (mx - map_view_cx()) / scale + g_map_cam_x;
    float wy = (my - map_view_cy()) / scale + g_map_cam_y;
    int ix = static_cast<int>(wx / static_cast<float>(CELL_SIZE));
    int iy = static_cast<int>(wy / static_cast<float>(CELL_SIZE));
    if (ix < 0) ix = 0;
    if (ix >= VIEW_GRID_W) ix = VIEW_GRID_W - 1;
    if (iy < 0) iy = 0;
    if (iy >= VIEW_GRID_H) iy = VIEW_GRID_H - 1;
    if (wx < 0.0f || wx >= static_cast<float>(GRID_PX) ||
        wy < 0.0f || wy >= static_cast<float>(GRID_PY)) {
        return false;
    }
    cx = ix;
    cy = iy;
    return true;
}

static void draw_selected_trail(ImDrawList* dl, const RenderView& view, float cell_px) {
    if (!g_show_trails || view.selected_idx < 0) return;

    // Recently explored cells from the selected organism's ring history.
    int hc = view.sel_hist_count;
    if (hc > VIEW_VISITED) hc = VIEW_VISITED;
    int hhead = view.sel_hist_head;
    for (int k = 0; k < hc; ++k) {
        int i = (hhead - hc + k + VIEW_VISITED) % VIEW_VISITED;
        float wx = view.sel_hist_x[i] * static_cast<float>(CELL_SIZE);
        float wy = view.sel_hist_y[i] * static_cast<float>(CELL_SIZE);
        float sx = 0.0f, sy = 0.0f;
        map_world_px_to_screen(wx, wy, sx, sy);
        float r = cell_px * (0.85f + 0.35f * (static_cast<float>(k + 1) / static_cast<float>(hc)));
        if (r < 2.8f) r = 2.8f;
        int a = 80 + (k * 110) / (hc > 0 ? hc : 1);
        // Cool blue for active exploration, amber when stagnating.
        int rr = static_cast<int>(90.0f + 165.0f * view.brain_stagnation);
        int gg = static_cast<int>(210.0f - 75.0f * view.brain_stagnation);
        int bb = static_cast<int>(255.0f - 190.0f * view.brain_stagnation);
        dl->AddRectFilled(ImVec2(sx - r, sy - r), ImVec2(sx + r, sy + r),
                          IM_COL32(rr, gg, bb, a), r * 0.35f);
        dl->AddRect(ImVec2(sx - r, sy - r), ImVec2(sx + r, sy + r),
                    IM_COL32(rr, gg, bb, a + 45), r * 0.35f, 0, 1.0f);
    }

    // Movement trail of selected organism.
    int tc = view.sel_trail_count;
    if (tc > VIEW_SEL_TRAIL_LEN) tc = VIEW_SEL_TRAIL_LEN;
    if (tc > 1) {
        int head = view.sel_trail_head;
        int oldest = (head - tc + VIEW_SEL_TRAIL_LEN) % VIEW_SEL_TRAIL_LEN;
        ImVec2 prev = ImVec2(0, 0);
        bool has_prev = false;
        for (int k = 0; k < tc; ++k) {
            int i = (oldest + k) % VIEW_SEL_TRAIL_LEN;
            float wx = view.sel_trail_x[i] * static_cast<float>(CELL_SIZE);
            float wy = view.sel_trail_y[i] * static_cast<float>(CELL_SIZE);
            ImVec2 p;
            map_world_px_to_screen(wx, wy, p.x, p.y);
            float t = static_cast<float>(k + 1) / static_cast<float>(tc);
            if (has_prev) {
                int a = static_cast<int>(60.0f + 180.0f * t);
                float lw = (cell_px >= 4.0f ? 2.4f : 1.8f);
                dl->AddLine(prev, p, IM_COL32(20, 35, 50, 150), lw + 1.6f);
                dl->AddLine(prev, p, IM_COL32(125, 232, 255, a), lw);
            }
            float dot = 1.8f + (cell_px >= 4.0f ? 1.4f : 0.8f);
            dl->AddCircleFilled(p, dot * (0.65f + 0.45f * t), IM_COL32(200, 246, 255, static_cast<int>(100 + 145 * t)));
            dl->AddCircle(p, dot * (0.65f + 0.45f * t), IM_COL32(20, 35, 50, 190), 0, 1.0f);
            prev = p;
            has_prev = true;
        }
    }
}

void render_world() {
    const RenderView& view = render_view();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    ImVec2 win_size = ImGui::GetIO().DisplaySize;
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), win_size, IM_COL32(11, 15, 21, 255));

    map_clamp_cam();
    float vx = map_view_x(), vy = map_view_y();
    float vw = map_view_w(), vh = map_view_h();
    dl->AddRectFilled(ImVec2(vx, vy), ImVec2(vx + vw, vy + vh), IM_COL32(15, 20, 28, 255));
    dl->AddRect(ImVec2(vx, vy), ImVec2(vx + vw, vy + vh), IM_COL32(44, 56, 74, 255), 0.0f, 0, 1.0f);
    dl->PushClipRect(ImVec2(vx, vy), ImVec2(vx + vw, vy + vh), true);

    float scale = map_scale();
    float cell_px = static_cast<float>(CELL_SIZE) * scale;

    // Soft plant-area glows behind cells (never obscures food/walls/organisms).
    if (g_show_plants) {
        for (int i = 0; i < VIEW_PLANTS; ++i) {
            const RenderPlant& pl = view.plants[i];
            if (!pl.active) continue;
            if (pl.state != 1 && pl.state != 2) continue; // GROWING / MATURE
            float wx = (pl.cx + 0.5f) * static_cast<float>(CELL_SIZE);
            float wy = (pl.cy + 0.5f) * static_cast<float>(CELL_SIZE);
            float sx = 0.0f, sy = 0.0f;
            map_world_px_to_screen(wx, wy, sx, sy);
            float rr = pl.max_radius * static_cast<float>(CELL_SIZE) * scale;
            if (rr < 3.0f) rr = 3.0f;
            if (pl.state == 1) {
                dl->AddCircleFilled(ImVec2(sx, sy), rr, IM_COL32(70, 165, 90, 20));
            } else {
                dl->AddCircleFilled(ImVec2(sx, sy), rr, IM_COL32(55, 125, 70, 11));
            }
        }
    }
    float bleed = 0.0f;
    if (static_cast<float>(static_cast<int>(cell_px)) != cell_px) bleed = 0.5f;

    for (int y = 0; y < VIEW_GRID_H; ++y) {
        for (int x = 0; x < VIEW_GRID_W; ++x) {
            int idx = y * VIEW_GRID_W + x;
            uint8_t wall = view.walls[idx];
            uint8_t food = view.food[idx];
            if (!wall && food == 0) continue;
            float sx = 0.0f, sy = 0.0f;
            map_world_px_to_screen(static_cast<float>(x * CELL_SIZE),
                                   static_cast<float>(y * CELL_SIZE), sx, sy);
            if (sx + cell_px < vx || sx > vx + vw ||
                sy + cell_px < vy || sy > vy + vh) {
                continue;
            }
            if (wall) {
                dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + cell_px + bleed, sy + cell_px + bleed),
                                  IM_COL32(88, 94, 104, 255));
            } else {
                int res = static_cast<int>(food);
                if (res > kResourceMax) res = kResourceMax;
                float t = static_cast<float>(res - 1) / static_cast<float>(kResourceMax - 1);
                // Food is the only green entity in the world view.
                int rr = static_cast<int>((0.08f + 0.16f * t) * 255.0f);
                int gg = static_cast<int>((0.42f + 0.53f * t) * 255.0f);
                int bb = static_cast<int>((0.15f + 0.15f * t) * 255.0f);
                dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + cell_px + bleed, sy + cell_px + bleed),
                                  IM_COL32(rr, gg, bb, 255));
                if (cell_px >= 3.2f) {
                    float inset = cell_px * 0.22f;
                    dl->AddRectFilled(ImVec2(sx + inset, sy + inset),
                                      ImVec2(sx + cell_px - inset, sy + cell_px - inset),
                                      IM_COL32(190, 255, 145, 235));
                }
            }
        }
    }

    draw_selected_trail(dl, view, cell_px);

    // Remembered food location (local perception memory, not actual food).
    if (g_show_food_memory && view.selected_idx >= 0 && view.brain_food_mem_valid) {
        float mwx = (static_cast<float>(view.brain_food_mem_x) + 0.5f) * static_cast<float>(CELL_SIZE);
        float mwy = (static_cast<float>(view.brain_food_mem_y) + 0.5f) * static_cast<float>(CELL_SIZE);
        float mx = 0.0f, my = 0.0f;
        map_world_px_to_screen(mwx, mwy, mx, my);
        float r = cell_px * 2.1f;
        if (r < 5.0f) r = 5.0f;
        ImU32 mc = IM_COL32(215, 155, 255, 235);
        ImVec2 pts[4] = {ImVec2(mx, my - r), ImVec2(mx + r, my), ImVec2(mx, my + r), ImVec2(mx - r, my)};
        for (int q = 0; q < 4; ++q) {
            dl->AddLine(pts[q], pts[(q + 1) & 3], mc, 1.8f);
        }
        dl->AddLine(ImVec2(mx - r * 0.45f, my), ImVec2(mx + r * 0.45f, my), mc, 1.2f);
        dl->AddLine(ImVec2(mx, my - r * 0.45f), ImVec2(mx, my + r * 0.45f), mc, 1.2f);
    }

    if (g_show_plants) {
        for (int i = 0; i < VIEW_PLANTS; ++i) {
            const RenderPlant& pl = view.plants[i];
            if (!pl.active) continue;
            float wx = (pl.cx + 0.5f) * static_cast<float>(CELL_SIZE);
            float wy = (pl.cy + 0.5f) * static_cast<float>(CELL_SIZE);
            float sx = 0.0f, sy = 0.0f;
            map_world_px_to_screen(wx, wy, sx, sy);
            if (sx < vx - 30.0f || sx > vx + vw + 30.0f || sy < vy - 30.0f || sy > vy + vh + 30.0f) continue;
            if (pl.state == 0) { // SEED: small subtle point
                dl->AddCircleFilled(ImVec2(sx, sy), 2.4f, IM_COL32(235, 230, 150, 230));
                dl->AddCircle(ImVec2(sx, sy), 4.2f, IM_COL32(210, 220, 140, 120), 0, 1.0f);
            } else if (pl.state == 1) { // GROWING: soft green ring + center marker
                float shown_r = pl.radius > 0.5f ? pl.radius : 1.0f;
                float rr = shown_r * static_cast<float>(CELL_SIZE) * scale;
                if (rr < 3.0f) rr = 3.0f;
                dl->AddCircle(ImVec2(sx, sy), rr, IM_COL32(125, 225, 145, 115), 0, 1.2f);
                dl->AddCircle(ImVec2(sx, sy), 1.8f, IM_COL32(160, 240, 170, 180), 0, 1.2f);
            } else if (pl.state == 2) { // MATURE: subtle boundary
                float rr = pl.max_radius * static_cast<float>(CELL_SIZE) * scale;
                dl->AddCircle(ImVec2(sx, sy), rr, IM_COL32(75, 125, 88, 55), 0, 1.0f);
                dl->AddCircleFilled(ImVec2(sx, sy), 1.3f, IM_COL32(85, 140, 95, 80));
            } else { // DEPLETED: temporary unobtrusive cross marker
                float r = 3.2f;
                ImU32 dc = IM_COL32(165, 150, 130, 150);
                dl->AddLine(ImVec2(sx - r, sy - r), ImVec2(sx + r, sy + r), dc, 1.3f);
                dl->AddLine(ImVec2(sx - r, sy + r), ImVec2(sx + r, sy - r), dc, 1.3f);
            }
        }
    }

    for (int i = 0; i < VIEW_POP; ++i) {
        const RenderOrg& o = view.orgs[i];
        if (!o.alive) continue;
        float wx = o.x * static_cast<float>(CELL_SIZE);
        float wy = o.y * static_cast<float>(CELL_SIZE);
        float cx = 0.0f, cy = 0.0f;
        map_world_px_to_screen(wx, wy, cx, cy);
        if (cx < vx - 8.0f || cx > vx + vw + 8.0f || cy < vy - 8.0f || cy > vy + vh + 8.0f) continue;

        float hue = organism_hue(o.hue);
        ImU32 fill = ImColor::HSV(hue, 0.92f, 0.86f);
        float radius = cell_px * 0.46f;
        if (radius < 1.6f) radius = 1.6f;
        bool selected = (i == view.selected_idx);
        if (selected) radius += 0.5f;

        float ang = o.heading * 6.28318530718f;
        float dx = __builtin_cosf(ang);
        float dy = __builtin_sinf(ang);
        float arrow_len = cell_px * (selected ? 2.0f : 1.55f);
        if (arrow_len < 4.0f) arrow_len = 4.0f;
        float tx = cx + dx * arrow_len;
        float ty = cy + dy * arrow_len;
        ImU32 arrow_col = selected ? IM_COL32(185, 245, 255, 245) : IM_COL32(225, 235, 245, 190);
        dl->AddLine(ImVec2(cx + dx * radius * 0.75f, cy + dy * radius * 0.75f),
                    ImVec2(tx, ty), arrow_col, selected ? 1.8f : 1.15f);
        float ah = 2.4f + (selected ? 1.0f : 0.0f);
        float px = -dy, py = dx;
        dl->AddTriangleFilled(ImVec2(tx, ty),
                              ImVec2(tx - dx * ah + px * ah * 0.55f, ty - dy * ah + py * ah * 0.55f),
                              ImVec2(tx - dx * ah - px * ah * 0.55f, ty - dy * ah - py * ah * 0.55f),
                              arrow_col);

        dl->AddCircleFilled(ImVec2(cx, cy), radius + 0.9f, IM_COL32(10, 14, 20, 210));
        dl->AddCircleFilled(ImVec2(cx, cy), radius, fill);
        dl->AddCircle(ImVec2(cx, cy), radius, IM_COL32(255, 255, 255, 90), 0, 1.0f);

        if (i == view.best_idx && !selected) {
            dl->AddCircle(ImVec2(cx, cy), radius + 2.0f, IM_COL32(255, 215, 90, 180), 0, 1.2f);
        }
        if (selected) {
            int rr = static_cast<int>(110.0f + 145.0f * view.brain_stagnation);
            int gg = static_cast<int>(225.0f - 55.0f * view.brain_stagnation);
            int bb = static_cast<int>(255.0f - 185.0f * view.brain_stagnation);
            dl->AddCircle(ImVec2(cx, cy), radius + 3.3f, IM_COL32(rr, gg, bb, 240), 0, 1.7f);
            char tag[32];
            std::snprintf(tag, sizeof(tag), "#%d", view.brain_id);
            ImVec2 ts = ImGui::CalcTextSize(tag);
            ImVec2 tp(cx - ts.x * 0.5f, cy - radius - 16.0f);
            dl->AddRectFilled(ImVec2(tp.x - 3.0f, tp.y - 1.0f),
                              ImVec2(tp.x + ts.x + 3.0f, tp.y + ts.y + 1.0f),
                              IM_COL32(12, 18, 26, 210), 3.0f);
            dl->AddText(tp, IM_COL32(170, 238, 255, 255), tag);
        }
    }
    dl->PopClipRect();
}

static float panel_height() {
    float h = ImGui::GetIO().DisplaySize.y - static_cast<float>(GRID_Y) * 2.0f;
    if (h < 160.0f) h = 160.0f;
    return h;
}

static ImVec4 col_text_main() { return ImVec4(0.88f, 0.92f, 0.97f, 1.0f); }
static ImVec4 col_text_dim() { return ImVec4(0.50f, 0.57f, 0.66f, 1.0f); }
static ImVec4 col_accent() { return ImVec4(0.38f, 0.80f, 1.00f, 1.0f); }
static ImVec4 col_warn() { return ImVec4(1.00f, 0.76f, 0.32f, 1.0f); }
static ImVec4 col_food() { return ImVec4(0.42f, 0.90f, 0.48f, 1.0f); }
static ImVec4 col_neg() { return ImVec4(1.00f, 0.40f, 0.37f, 1.0f); }
static ImVec4 col_wall() { return ImVec4(0.62f, 0.66f, 0.72f, 1.0f); }

static void section_title(const char* title) {
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(col_accent(), "%s", title);
}

static void draw_fit_chart(const RenderView& view) {
    const float h = 58.0f;
    float w = ImGui::GetContentRegionAvail().x;
    if (w < 80.0f) w = 80.0f;
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##fit_chart", ImVec2(w, h));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), IM_COL32(20, 27, 37, 255), 4.0f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), IM_COL32(48, 62, 82, 255), 4.0f);

    int n = view.hist_count;
    if (n <= 0) {
        dl->AddText(ImVec2(p.x + 8.0f, p.y + 20.0f), IM_COL32(130, 145, 165, 255), "No history yet");
        return;
    }
    float maxv = 1.0f;
    for (int i = 0; i < n; ++i) {
        if (view.hist_avg[i] > maxv) maxv = view.hist_avg[i];
        if (view.hist_max[i] > maxv) maxv = view.hist_max[i];
    }
    float pad = 6.0f;
    float plot_w = w - pad * 2.0f;
    float plot_h = h - pad * 2.0f;
    ImVec2 prev_avg(0, 0), prev_max(0, 0);
    for (int i = 0; i < n; ++i) {
        float x = p.x + pad + (n == 1 ? plot_w * 0.5f : plot_w * static_cast<float>(i) / static_cast<float>(n - 1));
        ImVec2 pa(x, p.y + pad + plot_h * (1.0f - clamp_unit(view.hist_avg[i] / maxv)));
        ImVec2 pm(x, p.y + pad + plot_h * (1.0f - clamp_unit(view.hist_max[i] / maxv)));
        if (i > 0) {
            dl->AddLine(prev_max, pm, IM_COL32(255, 190, 90, 110), 1.2f);
            dl->AddLine(prev_avg, pa, IM_COL32(95, 200, 255, 230), 1.8f);
        }
        dl->AddCircleFilled(pm, 1.6f, IM_COL32(255, 205, 110, 220));
        dl->AddCircleFilled(pa, 2.0f, IM_COL32(125, 225, 255, 255));
        prev_avg = pa;
        prev_max = pm;
    }
}

static const char* move_fail_name(uint8_t c) {
    switch (c) {
        case MOVE_FAIL_WALL: return "wall";
        case MOVE_FAIL_BOUNDS: return "bounds";
        case MOVE_FAIL_ORGANISM: return "organism";
        case MOVE_FAIL_OTHER: return "other";
        default: return "";
    }
}
static const char* eat_fail_name(uint8_t c) {
    switch (c) {
        case EAT_FAIL_NO_FOOD: return "no food";
        default: return "";
    }
}
static const char* dig_fail_name(uint8_t c) {
    switch (c) {
        case DIG_FAIL_NO_WALL: return "no wall";
        case DIG_FAIL_BOUNDS: return "bounds";
        case DIG_FAIL_MATERIAL_FULL: return "material full";
        case DIG_FAIL_OTHER: return "other";
        default: return "";
    }
}
static const char* build_fail_name(uint8_t c) {
    switch (c) {
        case BUILD_FAIL_TARGET_WALL: return "target wall";
        case BUILD_FAIL_TARGET_FOOD: return "target food";
        case BUILD_FAIL_TARGET_ORGANISM: return "target organism";
        case BUILD_FAIL_BOUNDS: return "bounds";
        case BUILD_FAIL_NO_MATERIAL: return "no material";
        case BUILD_FAIL_WALL_LIMIT: return "wall limit";
        default: return "";
    }
}
static void draw_action_feedback_summary(const RenderView& view) {
    static const char* names[ACTION_COUNT] = {"move", "eat", "dig", "build"};
    const char* (*reason_fns[ACTION_COUNT])(uint8_t) = {
        move_fail_name, eat_fail_name, dig_fail_name, build_fail_name
    };
    ImGui::TextColored(col_text_dim(), "Action feedback (last tick):");
    for (int a = 0; a < ACTION_COUNT; ++a) {
        if (a > 0) ImGui::SameLine();
        int8_t r = view.last_action_result[a];
        if (r > 0) {
            ImGui::TextColored(col_food(), " %s OK", names[a]);
        } else if (r < 0) {
            const char* rn = reason_fns[a](view.last_action_reason[a]);
            if (rn[0] != 0) ImGui::TextColored(col_neg(), " %s FAIL(%s)", names[a], rn);
            else ImGui::TextColored(col_neg(), " %s FAIL", names[a]);
        } else {
            ImGui::TextColored(col_text_dim(), " %s none", names[a]);
        }
    }
    ImGui::TextColored(col_text_dim(), "Recent food %u/%d ticks   recent fail %u/%d ticks",
                       static_cast<unsigned>(view.recent_food_timer), RECENT_EVENT_WINDOW,
                       static_cast<unsigned>(view.recent_fail_timer), RECENT_EVENT_WINDOW);
}
static void draw_working_memory_summary(const RenderView& view) {
    ImGui::TextColored(col_accent(), "Neural net: %d -> %d -> %d  (actions 0..4, memory writes 5..%d)",
                       VIEW_IN, VIEW_HID, VIEW_OUT, VIEW_OUT - 1);
    ImGui::TextColored(col_text_dim(), "Working memory state (read next tick):");
    for (int row = 0; row < VIEW_MEMORY; row += 4) {
        for (int m = row; m < row + 4 && m < VIEW_MEMORY; ++m) {
            if (m > row) ImGui::SameLine();
            ImGui::Text("m%d %+.3f", m, static_cast<double>(view.memory[m]));
        }
    }
    ImGui::TextColored(col_text_dim(), "Memory write outputs out[5..12] (last decision):");
    for (int row = 0; row < VIEW_MEMORY; row += 4) {
        for (int m = row; m < row + 4 && m < VIEW_MEMORY; ++m) {
            if (m > row) ImGui::SameLine();
            float v = view.brain_snapshot_valid ? view.act_out[OUT_MEMORY_BASE + m] : 0.0f;
            ImGui::Text("w%d %+.3f", m, static_cast<double>(v));
        }
    }
    if (!view.brain_snapshot_valid) {
        ImGui::TextColored(col_text_dim(), "(no brain snapshot yet)");
    }
}
static void draw_brain_tab(const RenderView& view) {
    if (view.brain_idx < 0) {
        ImGui::TextColored(col_text_dim(), "No living organism to inspect.");
        return;
    }

    static int sel_type = 0;   // 0 none, 1 input, 2 hidden, 3 output
    static int sel_idx = -1;
    static int last_brain_id = -1;
    if (view.brain_id != last_brain_id) {
        last_brain_id = view.brain_id;
        sel_type = 0;
        sel_idx = -1;
    }

    if (view.selected_idx < 0) {
        ImGui::TextColored(col_warn(), "Best organism (no selection) - click one on map");
    }
    ImGui::Text("Org #%d   age %d   energy %.1f   food %d", view.brain_id, view.brain_age,
                static_cast<double>(view.brain_energy), view.brain_food);
    if (!view.brain_snapshot_valid) {
        ImGui::TextColored(col_warn(), "No brain snapshot available for this organism yet.");
        ImGui::TextDisabled("Snapshot is captured after sense+forward before the next decision.");
        return;
    }
    ImGui::TextColored(col_text_dim(), "Brain snapshot: tick %u  (read-only, last decision)",
                       view.brain_snapshot_tick);
    draw_action_feedback_summary(view);
    draw_working_memory_summary(view);
    ImGui::Text("eta %.4f   decay %.4f   plastic |dw2| %.4f",
                static_cast<double>(view.brain_eta), static_cast<double>(view.brain_decay),
                static_cast<double>(view.plastic_delta));
    ImGui::TextColored(view.brain_stagnation > 0.65f ? col_warn() : col_accent(),
                       "Exploration: stagnation %.2f | ticks_since_new %d | events %d",
                       static_cast<double>(view.brain_stagnation),
                       view.brain_ticks_since_new_cell, view.brain_exploration_events);
    if (view.brain_food_mem_valid) {
        ImGui::TextColored(ImVec4(0.84f, 0.62f, 1.0f, 1.0f), "Food memory: (%d, %d)",
                           view.brain_food_mem_x, view.brain_food_mem_y);
    } else {
        ImGui::TextColored(col_text_dim(), "Food memory: none");
    }

    if (ImGui::Button("Clear focus")) {
        sel_type = 0; sel_idx = -1;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(140.0f);
    ImGui::SliderFloat("Min |w|", &g_min_weight, 0.05f, 2.0f, "%.2f");
    ImGui::SameLine();
    ImGui::Checkbox("Genome w2", &g_show_genome_w2);

    // Legend
    ImGui::TextColored(col_accent(), "positive");
    ImGui::SameLine(); ImGui::TextDisabled("|");
    ImGui::SameLine(); ImGui::TextColored(col_neg(), "negative");
    ImGui::SameLine(); ImGui::TextDisabled("|");
    ImGui::SameLine(); ImGui::TextColored(col_text_dim(), "thickness = |w|");
    ImGui::SameLine(); ImGui::TextDisabled("|");
    ImGui::SameLine(); ImGui::TextColored(col_text_dim(), "dotted = genome w2");

    const char* sel_text = "Click an input, hidden neuron or action to focus its links";
    char sel_buf[160];
    if (sel_type == 1 && sel_idx >= 0 && sel_idx < VIEW_IN) {
        std::snprintf(sel_buf, sizeof(sel_buf),
                      "Focus: input[%d] = %.3f (click again to clear)", sel_idx,
                      static_cast<double>(view.act_in[sel_idx]));
        sel_text = sel_buf;
    } else if (sel_type == 2 && sel_idx >= 0 && sel_idx < VIEW_HID) {
        std::snprintf(sel_buf, sizeof(sel_buf),
                      "Focus: hidden #%d = %.3f (click again to clear)", sel_idx,
                      static_cast<double>(view.act_h[sel_idx]));
        sel_text = sel_buf;
    } else if (sel_type == 3 && sel_idx >= 0 && sel_idx < VIEW_ACTION_OUT) {
        static const char* out_names[VIEW_ACTION_OUT] = {"Turn", "Speed", "Eat", "Dig", "Build"};
        const char* nm = out_names[sel_idx];
        std::snprintf(sel_buf, sizeof(sel_buf),
                      "Focus: action %s raw=%.3f (click again to clear)", nm,
                      static_cast<double>(view.act_out[sel_idx]));
        sel_text = sel_buf;
    }
    ImGui::TextColored(sel_type ? col_warn() : col_text_dim(), "%s", sel_text);

    ImGui::BeginChild("BrainCanvas", ImVec2(0.0f, 0.0f), false,
                      ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_AlwaysVerticalScrollbar);
    ImVec2 origin = ImGui::GetCursorScreenPos();
    ImVec2 avail = ImGui::GetContentRegionAvail();
    float cw = avail.x;
    if (cw < 440.0f) cw = 440.0f;

    const int GROUP_COUNT = 12;
    static const char* group_names[GROUP_COUNT] = {
        "EXPLORATION", "STATE", "FOOD & MEMORY", "VISION 5x5", "INTERNAL", "ORIENTATION",
        "FOOD EXTRA", "AFFORDANCE", "OTHER ORGANS", "INTERNAL EXTRA", "ACTION FEEDBACK",
        "WORKING MEMORY"
    };
    static const ImU32 group_cols[GROUP_COUNT] = {
        IM_COL32(255, 196, 92, 255), IM_COL32(118, 205, 255, 255),
        IM_COL32(135, 230, 180, 255), IM_COL32(170, 190, 235, 255),
        IM_COL32(190, 160, 245, 255), IM_COL32(120, 220, 225, 255),
        IM_COL32(135, 235, 150, 255), IM_COL32(255, 205, 120, 255),
        IM_COL32(235, 150, 190, 255), IM_COL32(180, 170, 245, 255),
        IM_COL32(255, 155, 110, 255)
    };

    int row_sensor[VIEW_IN];
    char row_label[VIEW_IN][32];
    int row_group[VIEW_IN];
    int nrows = 0;
    auto add_row = [&](int idx, const char* nm, int g) {
        if (nrows >= VIEW_IN) return;
        row_sensor[nrows] = idx;
        std::snprintf(row_label[nrows], sizeof(row_label[nrows]), "%s", nm);
        row_group[nrows] = g;
        nrows++;
    };
    add_row(44, "stuck", 0);
    add_row(45, "stagnation", 0);
    add_row(0, "pos X", 1);
    add_row(1, "pos Y", 1);
    add_row(2, "energy", 1);
    add_row(6, "age", 1);
    add_row(3, "local food dx", 2);
    add_row(4, "local food dy", 2);
    add_row(5, "local food prox", 2);
    add_row(7, "memory food dx", 2);
    add_row(8, "memory food dy", 2);
    for (int dy = -kWindHalf; dy <= kWindHalf; ++dy) {
        for (int dx = -kWindHalf; dx <= kWindHalf; ++dx) {
            char nm[24];
            std::snprintf(nm, sizeof(nm), "vis(%d,%d)", dx, dy);
            int idx = 9 + (dy + kWindHalf) * kWindSize + (dx + kWindHalf);
            add_row(idx, nm, 3);
        }
    }
    add_row(34, "prev turn", 4);
    add_row(35, "prev speed", 4);
    add_row(36, "prev eat", 4);
    add_row(37, "prev dig", 4);
    add_row(38, "prev build", 4);
    add_row(39, "material", 4);
    add_row(40, "sin heading", 5);
    add_row(41, "cos heading", 5);
    add_row(42, "local brg sin", 5);
    add_row(43, "local brg cos", 5);
    add_row(IN_FOOD_UNDER, "food under", 6);
    add_row(IN_FOOD_UNDER_RESOURCE, "under res", 6);
    add_row(IN_FOOD_UNDER_STAGE, "under stage", 6);
    add_row(IN_FOOD_NEAR_RESOURCE, "near res", 6);
    add_row(IN_FOOD_NEAR_STAGE, "near stage", 6);
    add_row(IN_AHEAD_FREE, "ahead free", 7);
    add_row(IN_AHEAD_WALL, "ahead wall", 7);
    add_row(IN_AHEAD_OTHER_ORG, "ahead org", 7);
    add_row(IN_CAN_DIG, "can dig", 7);
    add_row(IN_CAN_BUILD, "can build", 7);
    add_row(IN_OTHER_NEARBY, "other nearby", 8);
    add_row(IN_OTHER_BEARING_SIN, "other brg sin", 8);
    add_row(IN_OTHER_BEARING_COS, "other brg cos", 8);
    add_row(IN_ENERGY_NORM, "energy norm", 9);
    add_row(IN_RECENT_FOOD, "recent food", 9);
    add_row(IN_RECENT_FAIL, "recent fail", 9);
    add_row(IN_ACTION_MOVE_RESULT, "move result", 10);
    add_row(IN_ACTION_EAT_RESULT, "eat result", 10);
    add_row(IN_ACTION_DIG_RESULT, "dig result", 10);
    add_row(IN_ACTION_BUILD_RESULT, "build result", 10);
    add_row(IN_ACTION_MOVE_REASON, "move reason", 10);
    add_row(IN_ACTION_EAT_REASON, "eat reason", 10);
    add_row(IN_ACTION_DIG_REASON, "dig reason", 10);
    add_row(IN_ACTION_BUILD_REASON, "build reason", 10);
    for (int m = 0; m < MEMORY_CHANNELS; ++m) {
        char nm[16];
        std::snprintf(nm, sizeof(nm), "mem%d", m);
        add_row(IN_MEMORY_BASE + m, nm, 11);
    }

    const float row_h = 14.0f;
    const float header_h = 17.0f;
    const float top_y = 10.0f;
    float row_y[VIEW_IN];
    float group_y[GROUP_COUNT];
    for (int g = 0; g < GROUP_COUNT; ++g) group_y[g] = -1.0f;
    float ycur = top_y;
    int active_g = -1;
    for (int r = 0; r < nrows; ++r) {
        int g = row_group[r];
        if (g != active_g) {
            group_y[g] = ycur;
            ycur += header_h;
            active_g = g;
        }
        row_y[r] = ycur;
        ycur += row_h;
    }
    float canvas_h = ycur + 8.0f;

    const float card_w = clampf(cw * 0.28f, 126.0f, 164.0f);
    const float card_h = 62.0f;
    float card_x = cw - card_w - 4.0f;
    float hidden_x = card_x - 72.0f;
    if (hidden_x < 245.0f) hidden_x = 245.0f;
    float input_node_x = 172.0f;

    ImVec2 in_pos[VIEW_IN];
    for (int r = 0; r < nrows; ++r) {
        int idx = row_sensor[r];
        in_pos[idx] = ImVec2(origin.x + input_node_x, origin.y + row_y[r] + row_h * 0.5f);
    }
    ImVec2 hid_pos[VIEW_HID];
    float h_top = origin.y + top_y + 10.0f;
    float h_bot = origin.y + canvas_h - 10.0f;
    for (int j = 0; j < VIEW_HID; ++j) {
        float y = h_top + (h_bot - h_top) * static_cast<float>(j) / static_cast<float>(VIEW_HID - 1);
        hid_pos[j] = ImVec2(origin.x + hidden_x, y);
    }
    ImVec2 out_pos[VIEW_ACTION_OUT];
    float out_top = origin.y + top_y + 12.0f;
    float out_bot = origin.y + canvas_h - card_h - 12.0f;
    for (int k = 0; k < VIEW_ACTION_OUT; ++k) {
        float y = out_top + (out_bot - out_top) * static_cast<float>(k) / static_cast<float>(VIEW_ACTION_OUT - 1);
        out_pos[k] = ImVec2(origin.x + card_x, y);
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImU32 col_pos = IM_COL32(84, 170, 255, 255);
    const ImU32 col_negc = IM_COL32(255, 100, 88, 255);
    const ImU32 col_genome = IM_COL32(235, 215, 155, 255);
    const ImU32 col_muted = IM_COL32(115, 132, 155, 255);

    auto weight_col = [&](float w, float alpha) -> ImU32 {
        ImU32 base = (w >= 0.0f) ? col_pos : col_negc;
        int a = static_cast<int>(clampf(alpha, 0.0f, 1.0f) * 255.0f);
        return (base & 0x00FFFFFFu) | (static_cast<ImU32>(a) << 24);
    };
    auto draw_arrow = [&](ImVec2 a, ImVec2 b, ImU32 col, float thick, float arrow_at) {
        dl->AddLine(a, b, col, thick);
        float dx = b.x - a.x, dy = b.y - a.y;
        float len = __builtin_sqrtf(dx * dx + dy * dy);
        if (len < 8.0f) return;
        float ux = dx / len, uy = dy / len;
        float px = -uy, py = ux;
        float t = arrow_at;
        ImVec2 m(a.x + dx * t, a.y + dy * t);
        float ah = 2.6f + thick * 0.65f;
        dl->AddTriangleFilled(ImVec2(m.x + ux * ah, m.y + uy * ah),
                              ImVec2(m.x - ux * ah + px * ah * 0.55f, m.y - uy * ah + py * ah * 0.55f),
                              ImVec2(m.x - ux * ah - px * ah * 0.55f, m.y - uy * ah - py * ah * 0.55f),
                              col);
    };
    auto draw_dashed_ghost = [&](ImVec2 a, ImVec2 b, ImU32 col) {
        float dx = b.x - a.x, dy = b.y - a.y;
        float len = __builtin_sqrtf(dx * dx + dy * dy);
        if (len < 4.0f) return;
        float ux = dx / len, uy = dy / len;
        float px = -uy * 2.0f, py = ux * 2.0f;
        for (float s = 2.0f; s < len - 2.0f; s += 6.0f) {
            float e = s + 3.0f < len ? s + 3.0f : len;
            dl->AddLine(ImVec2(a.x + ux * s + px, a.y + uy * s + py),
                        ImVec2(a.x + ux * e + px, a.y + uy * e + py),
                        col, 1.0f);
        }
    };

    auto draw_w1 = [&](int i, int j, float alpha) {
        float w = view.w1[i * VIEW_HID + j];
        float aw = absf(w);
        float norm = clamp_unit(aw / 3.0f);
        float thick = 0.55f + 2.4f * norm;
        draw_arrow(in_pos[i], hid_pos[j], weight_col(w, alpha * (0.42f + 0.58f * norm)), thick, 0.80f);
    };
    auto draw_w2 = [&](int j, int k, float alpha) {
        float w = view.w2[j * VIEW_OUT + k];
        float aw = absf(w);
        float norm = clamp_unit(aw / 3.0f);
        float thick = 0.65f + 2.6f * norm;
        ImVec2 a = hid_pos[j];
        ImVec2 b = out_pos[k];
        b.x -= 1.0f;
        b.y += card_h * 0.5f;
        draw_arrow(a, b, weight_col(w, alpha * (0.48f + 0.52f * norm)), thick, 0.72f);
        if (g_show_genome_w2) {
            float wg = view.w2_genome[j * VIEW_OUT + k];
            if (absf(wg - w) > 0.04f) {
                ImU32 gc = (col_genome & 0x00FFFFFFu) |
                           (static_cast<ImU32>(clampf(alpha * 0.62f, 0.0f, 1.0f) * 255.0f) << 24);
                draw_dashed_ghost(a, b, gc);
            }
        }
    };

    bool focus = (sel_type != 0 && sel_idx >= 0);
    if (focus) {
        if (sel_type == 1) {
            for (int j = 0; j < VIEW_HID; ++j) {
                if (absf(view.w1[sel_idx * VIEW_HID + j]) >= g_min_weight) {
                    draw_w1(sel_idx, j, 0.95f);
                }
            }
        } else if (sel_type == 2) {
            for (int i = 0; i < VIEW_IN; ++i) {
                if (absf(view.w1[i * VIEW_HID + sel_idx]) >= g_min_weight) {
                    draw_w1(i, sel_idx, 0.78f);
                }
            }
            for (int k = 0; k < VIEW_ACTION_OUT; ++k) {
                if (absf(view.w2[sel_idx * VIEW_OUT + k]) >= g_min_weight) {
                    draw_w2(sel_idx, k, 0.95f);
                }
            }
        } else if (sel_type == 3) {
            for (int j = 0; j < VIEW_HID; ++j) {
                if (absf(view.w2[j * VIEW_OUT + sel_idx]) >= g_min_weight) {
                    draw_w2(j, sel_idx, 0.95f);
                }
            }
        }
    } else {
        // Readable default: strongest links only.
        const int K_IN = 4;
        for (int j = 0; j < VIEW_HID; ++j) {
            int best_i[K_IN];
            float best_aw[K_IN];
            for (int k = 0; k < K_IN; ++k) { best_i[k] = -1; best_aw[k] = -1.0f; }
            for (int i = 0; i < VIEW_IN; ++i) {
                float aw = absf(view.w1[i * VIEW_HID + j]);
                if (aw < g_min_weight) continue;
                for (int k = 0; k < K_IN; ++k) {
                    if (aw > best_aw[k]) {
                        for (int q = K_IN - 1; q > k; --q) {
                            best_aw[q] = best_aw[q - 1];
                            best_i[q] = best_i[q - 1];
                        }
                        best_aw[k] = aw;
                        best_i[k] = i;
                        break;
                    }
                }
            }
            for (int k = 0; k < K_IN; ++k) if (best_i[k] >= 0) draw_w1(best_i[k], j, 0.78f);
        }
        const int K_OUT = 3;
        for (int k = 0; k < VIEW_ACTION_OUT; ++k) {
            int best_j[K_OUT];
            float best_aw[K_OUT];
            for (int q = 0; q < K_OUT; ++q) { best_j[q] = -1; best_aw[q] = -1.0f; }
            for (int j = 0; j < VIEW_HID; ++j) {
                float aw = absf(view.w2[j * VIEW_OUT + k]);
                if (aw < g_min_weight) continue;
                for (int q = 0; q < K_OUT; ++q) {
                    if (aw > best_aw[q]) {
                        for (int z = K_OUT - 1; z > q; --z) {
                            best_aw[z] = best_aw[z - 1];
                            best_j[z] = best_j[z - 1];
                        }
                        best_aw[q] = aw;
                        best_j[q] = j;
                        break;
                    }
                }
            }
            for (int q = 0; q < K_OUT; ++q) if (best_j[q] >= 0) draw_w2(best_j[q], k, 0.88f);
        }
    }

    // Column headers
    dl->AddText(ImVec2(origin.x + 8.0f, origin.y - 2.0f), IM_COL32(150, 170, 195, 255), "SENSORS");
    dl->AddText(ImVec2(origin.x + hidden_x - 48.0f, origin.y - 2.0f), IM_COL32(150, 170, 195, 255), "HIDDEN 32");
    dl->AddText(ImVec2(origin.x + card_x, origin.y - 2.0f), IM_COL32(150, 170, 195, 255), "ACTIONS");

    ImVec2 mouse = ImGui::GetMousePos();
    bool mouse_in_child = ImGui::IsWindowHovered();
    bool clicked = mouse_in_child && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
    bool any_click = false;

    // Input rows, labels, values and nodes.
    active_g = -1;
    for (int r = 0; r < nrows; ++r) {
        int idx = row_sensor[r];
        int g = row_group[r];
        float ry = origin.y + row_y[r];
        if (g != active_g) {
            active_g = g;
            dl->AddText(ImVec2(origin.x + 6.0f, origin.y + group_y[g] + 1.0f),
                        group_cols[g], group_names[g]);
            dl->AddLine(ImVec2(origin.x + 6.0f, origin.y + group_y[g] + header_h - 2.0f),
                        ImVec2(origin.x + cw - 6.0f, origin.y + group_y[g] + header_h - 2.0f),
                        IM_COL32(40, 52, 68, 160), 1.0f);
        }
        float v = view.act_in[idx];
        bool is_explore = (idx == 45);
        bool sel = (sel_type == 1 && sel_idx == idx);
        bool hov = mouse_in_child && mouse.y >= ry && mouse.y < ry + row_h &&
                   mouse.x >= origin.x && mouse.x < origin.x + cw;
        ImVec2 row_a(origin.x + 3.0f, ry);
        ImVec2 row_b(origin.x + cw - 3.0f, ry + row_h);
        if (is_explore) {
            dl->AddRectFilled(row_a, row_b, IM_COL32(76, 52, 15, 140), 2.0f);
            dl->AddRectFilled(ImVec2(row_a.x, row_a.y), ImVec2(row_a.x + 2.0f, row_b.y),
                              IM_COL32(255, 190, 75, 255));
        } else if (sel) {
            dl->AddRectFilled(row_a, row_b, IM_COL32(30, 58, 82, 190), 2.0f);
        } else if (hov) {
            dl->AddRectFilled(row_a, row_b, IM_COL32(25, 35, 48, 190), 2.0f);
        }
        ImU32 label_col = is_explore ? IM_COL32(255, 208, 105, 255) : IM_COL32(202, 215, 230, 255);
        dl->AddText(ImVec2(origin.x + 8.0f, ry + 1.0f), label_col, row_label[r]);

        char vbuf[24];
        std::snprintf(vbuf, sizeof(vbuf), "% .2f", static_cast<double>(v));
        ImVec2 vts = ImGui::CalcTextSize(vbuf);
        ImU32 vcol = (absf(v) < 0.005f) ? col_muted :
                     (v >= 0.0f ? IM_COL32(126, 205, 255, 255) : IM_COL32(255, 132, 120, 255));
        dl->AddText(ImVec2(origin.x + input_node_x - 8.0f - vts.x, ry + 1.0f), vcol, vbuf);

        float b = clamp_unit(absf(v));
        float rnode = 2.1f + b * 0.7f;
        ImU32 ncol = (v >= 0.0f)
            ? IM_COL32(static_cast<int>(55 + 105 * b), static_cast<int>(115 + 100 * b), 235, 255)
            : IM_COL32(240, static_cast<int>(95 + 40 * b), 85, 255);
        dl->AddCircleFilled(in_pos[idx], rnode, ncol);
        if (sel) dl->AddCircle(in_pos[idx], rnode + 2.2f, IM_COL32(255, 214, 90, 255), 0, 1.4f);
        else if (hov) dl->AddCircle(in_pos[idx], rnode + 1.6f, IM_COL32(150, 210, 255, 200), 0, 1.0f);

        if (clicked && !any_click && mouse.y >= ry && mouse.y < ry + row_h &&
            mouse.x >= origin.x && mouse.x < origin.x + cw) {
            if (sel_type == 1 && sel_idx == idx) { sel_type = 0; sel_idx = -1; }
            else { sel_type = 1; sel_idx = idx; }
            any_click = true;
        }
    }

    // Hidden layer nodes.
    for (int j = 0; j < VIEW_HID; ++j) {
        float v = view.act_h[j];
        float b = clamp_unit(v / (1.0f + absf(v)));
        ImVec2 p = hid_pos[j];
        float dx = mouse.x - p.x, dy = mouse.y - p.y;
        bool hov = mouse_in_child && (dx * dx + dy * dy) <= 8.0f * 8.0f;
        bool sel = (sel_type == 2 && sel_idx == j);
        float rad = 4.2f + b * 1.5f;
        ImU32 nc = (v > 0.0f)
            ? static_cast<ImU32>(ImColor::HSV(0.57f, 0.78f, 0.32f + 0.68f * b))
            : IM_COL32(42, 51, 66, 255);
        dl->AddCircleFilled(p, rad, nc);
        dl->AddCircle(p, rad + 0.8f, IM_COL32(20, 28, 40, 255), 0, 1.0f);
        if (sel) dl->AddCircle(p, rad + 2.6f, IM_COL32(255, 214, 90, 255), 0, 1.6f);
        else if (hov) dl->AddCircle(p, rad + 2.0f, IM_COL32(150, 210, 255, 210), 0, 1.0f);
        if (sel || hov) {
            char hbuf[24];
            std::snprintf(hbuf, sizeof(hbuf), "%d: %.2f", j, static_cast<double>(v));
            dl->AddText(ImVec2(p.x - 54.0f, p.y - 6.0f), IM_COL32(220, 235, 250, 240), hbuf);
        }
        if (clicked && !any_click && hov) {
            if (sel_type == 2 && sel_idx == j) { sel_type = 0; sel_idx = -1; }
            else { sel_type = 2; sel_idx = j; }
            any_click = true;
        }
    }

    // Output action cards.
    static const char* out_names[VIEW_ACTION_OUT] = {"Turn", "Speed", "Eat", "Dig", "Build"};
    uint8_t flags = view.brain_action_flags;
    for (int k = 0; k < VIEW_ACTION_OUT; ++k) {
        ImVec2 p0 = out_pos[k];
        ImVec2 p1(p0.x + card_w, p0.y + card_h);
        bool sel = (sel_type == 3 && sel_idx == k);
        bool hov = mouse_in_child && mouse.x >= p0.x && mouse.x <= p1.x &&
                   mouse.y >= p0.y && mouse.y <= p1.y;
        ImU32 bg = sel ? IM_COL32(24, 48, 68, 245) : IM_COL32(20, 28, 39, 235);
        ImU32 border = sel ? IM_COL32(120, 225, 255, 235)
                           : (hov ? IM_COL32(90, 125, 160, 220) : IM_COL32(48, 64, 84, 220));
        dl->AddRectFilled(p0, p1, bg, 5.0f);
        dl->AddRect(p0, p1, border, 5.0f, 0, sel ? 1.6f : 1.0f);

        float raw = view.act_out[k];
        dl->AddText(ImVec2(p0.x + 6.0f, p0.y + 4.0f), IM_COL32(225, 236, 248, 255), out_names[k]);
        char rawbuf[24];
        std::snprintf(rawbuf, sizeof(rawbuf), "%.2f", static_cast<double>(raw));
        ImVec2 rts = ImGui::CalcTextSize(rawbuf);
        dl->AddText(ImVec2(p1.x - 6.0f - rts.x, p0.y + 4.0f), IM_COL32(160, 210, 255, 255), rawbuf);

        // activation bar
        float bx0 = p0.x + 6.0f, bx1 = p1.x - 6.0f;
        float by = p0.y + 22.0f, bh = 5.0f;
        dl->AddRectFilled(ImVec2(bx0, by), ImVec2(bx1, by + bh), IM_COL32(32, 42, 56, 255), 2.0f);
        char line2[48];
        char status[48];
        status[0] = 0;
        bool mismatch = false;
        float norm = clamp_unit(raw / 2.0f);
        float fill_x0 = bx0 + 2.0f, fill_x1 = bx0 + 2.0f;
        ImU32 bar_col = IM_COL32(90, 180, 255, 255);
        if (k == 0) { // Turn
            float kScale = kTurnScale;
            float kMax = kMaxTurn;
            float want = raw * kScale;
            float applied = clampf(want, -kMax, kMax);
            bool clamped = absf(want) > kMax + 0.0001f;
            norm = clampf(raw / 2.0f, -1.0f, 1.0f);
            float mid = (bx0 + bx1) * 0.5f;
            if (norm >= 0.0f) { fill_x0 = mid; fill_x1 = mid + (bx1 - mid) * norm; bar_col = IM_COL32(100, 185, 255, 255); }
            else { fill_x0 = mid + (mid - bx0) * norm; fill_x1 = mid; bar_col = IM_COL32(255, 135, 105, 255); }
            std::snprintf(line2, sizeof(line2), "turn %+.3f rad", static_cast<double>(applied));
            if (clamped) { std::snprintf(status, sizeof(status), "clamped"); mismatch = true; }
            else if (flags & ACT_BLOCKED) { std::snprintf(status, sizeof(status), "blocked"); mismatch = true; }
            else if (flags & ACT_MOVED) { std::snprintf(status, sizeof(status), "moving"); }
            else { std::snprintf(status, sizeof(status), "idle"); }
        } else if (k == 1) { // Speed
            float speed = clampf(raw + kSpeedBias, 0.0f, 1.0f);
            bool clamped = (raw + kSpeedBias) < 0.0f || (raw + kSpeedBias) > 1.0f;
            norm = speed;
            fill_x0 = bx0 + 2.0f;
            fill_x1 = bx0 + 2.0f + (bx1 - bx0 - 4.0f) * norm;
            bar_col = IM_COL32(95, 190, 255, 255);
            std::snprintf(line2, sizeof(line2), "speed %.2f", static_cast<double>(speed));
            if ((flags & ACT_BLOCKED) && speed > 0.05f) { std::snprintf(status, sizeof(status), "blocked"); mismatch = true; }
            else if (clamped) { std::snprintf(status, sizeof(status), "clamped"); mismatch = true; }
            else if (speed <= 0.05f) { std::snprintf(status, sizeof(status), "stopped"); }
            else if (flags & ACT_MOVED) { std::snprintf(status, sizeof(status), "moving"); }
            else { std::snprintf(status, sizeof(status), "no move"); mismatch = true; }
        } else if (k == 2) { // Eat
            bool sig = raw > kEatThreshold;
            bool acted = (flags & ACT_ATE) != 0;
            norm = clamp_unit((raw + 1.0f) / 2.0f);
            fill_x0 = bx0 + 2.0f; fill_x1 = bx0 + 2.0f + (bx1 - bx0 - 4.0f) * norm;
            bar_col = sig ? IM_COL32(110, 225, 140, 255) : IM_COL32(90, 120, 160, 255);
            std::snprintf(line2, sizeof(line2), "signal %s (>=0.30)", sig ? "ON" : "off");
            if (acted) std::snprintf(status, sizeof(status), "ATE");
            else if (sig) { std::snprintf(status, sizeof(status), "no food"); mismatch = true; }
            else std::snprintf(status, sizeof(status), "idle");
        } else if (k == 3) { // Dig
            bool sig = raw > 0.5f;
            bool acted = (flags & ACT_DUG) != 0;
            norm = clamp_unit((raw + 1.0f) / 2.0f);
            fill_x0 = bx0 + 2.0f; fill_x1 = bx0 + 2.0f + (bx1 - bx0 - 4.0f) * norm;
            bar_col = sig ? IM_COL32(255, 190, 90, 255) : IM_COL32(90, 120, 160, 255);
            std::snprintf(line2, sizeof(line2), "signal %s (>=0.50)", sig ? "ON" : "off");
            if (acted) std::snprintf(status, sizeof(status), "DUG");
            else if (sig) { std::snprintf(status, sizeof(status), "no target"); mismatch = true; }
            else std::snprintf(status, sizeof(status), "idle");
        } else { // Build
            bool sig = raw > 0.5f;
            bool acted = (flags & ACT_BUILT) != 0;
            norm = clamp_unit((raw + 1.0f) / 2.0f);
            fill_x0 = bx0 + 2.0f; fill_x1 = bx0 + 2.0f + (bx1 - bx0 - 4.0f) * norm;
            bar_col = sig ? IM_COL32(205, 155, 255, 255) : IM_COL32(90, 120, 160, 255);
            std::snprintf(line2, sizeof(line2), "signal %s (>=0.50)", sig ? "ON" : "off");
            if (acted) std::snprintf(status, sizeof(status), "BUILT");
            else if (sig) { std::snprintf(status, sizeof(status), "blocked"); mismatch = true; }
            else std::snprintf(status, sizeof(status), "idle");
        }
        if (fill_x1 > fill_x0) {
            dl->AddRectFilled(ImVec2(fill_x0, by + 1.0f), ImVec2(fill_x1, by + bh - 1.0f), bar_col, 1.0f);
        }
        if (k == 0) {
            float mid = (bx0 + bx1) * 0.5f;
            dl->AddLine(ImVec2(mid, by), ImVec2(mid, by + bh), IM_COL32(170, 195, 220, 160), 1.0f);
        }
        dl->AddText(ImVec2(p0.x + 6.0f, p0.y + 31.0f), IM_COL32(165, 185, 208, 255), line2);
        ImU32 stcol = mismatch ? IM_COL32(255, 185, 85, 255)
                               : ((status[0] != 0 && (flags & ACT_MOVED || flags & ACT_ATE || flags & ACT_DUG || flags & ACT_BUILT))
                                      ? IM_COL32(140, 225, 255, 255)
                                      : IM_COL32(125, 140, 158, 255));
        if (status[0]) dl->AddText(ImVec2(p0.x + 6.0f, p0.y + 45.0f), stcol, status);

        if (clicked && !any_click && hov) {
            if (sel_type == 3 && sel_idx == k) { sel_type = 0; sel_idx = -1; }
            else { sel_type = 3; sel_idx = k; }
            any_click = true;
        }
    }

    ImGui::Dummy(ImVec2(cw, canvas_h + 6.0f));
    ImGui::EndChild();
}

static void draw_overview_tab(const RenderView& view, bool paused, float speed_mult,
                              uint32_t seed, PanelActions& actions) {
    if (ImGui::Button(paused ? "Resume" : "Pause", ImVec2(88.0f, 0.0f))) actions.toggle_pause = true;
    ImGui::SameLine();
    if (paused) {
        if (ImGui::Button("Step")) actions.step_tick = true;
    } else {
        ImGui::BeginDisabled();
        ImGui::Button("Step");
        ImGui::EndDisabled();
    }
    ImGui::SameLine();
    if (ImGui::Button("Shuffle")) actions.shuffle = true;
    ImGui::SameLine();
    ImGui::TextColored(col_text_dim(), "FPS %.0f", static_cast<double>(ImGui::GetIO().Framerate));

    float speed_edit = speed_mult;
    ImGui::SetNextItemWidth(-84.0f);
    if (ImGui::SliderFloat("Speed", &speed_edit, 0.1f, 100.0f, "%.2gx",
                           ImGuiSliderFlags_Logarithmic)) {
        actions.set_speed = true;
        actions.speed_value = speed_edit;
    }

    section_title("WORLD");
    ImGui::Text("Tick %u   Period %d   Seed 0x%08X", view.world_tick, view.period, seed);
    ImGui::Text("Population %d / %d", view.pop, VIEW_POP);
    float pop_frac = static_cast<float>(view.pop) / static_cast<float>(VIEW_POP);
    ImGui::ProgressBar(clamp_unit(pop_frac), ImVec2(-1.0f, 11.0f), "");
    ImGui::Text("Births %d   Deaths %d", view.births, view.deaths);
    ImGui::Text("Food cells %d   Food units %d", view.food_count, view.food_total);
    ImGui::Text("Plants active %d   seed %d  grow %d  mature %d  depleted %d",
                view.plant_seedlings + view.plant_growing + view.plant_mature,
                view.plant_seedlings, view.plant_growing, view.plant_mature, view.plant_depleted);
    ImGui::Text("Walls %.1f%%   Zoom %.2fx", static_cast<double>(view.wall_pct),
                static_cast<double>(g_map_zoom));
    if (ImGui::Checkbox("Show trail & explored cells", &g_show_trails)) {}
    ImGui::SameLine();
    if (ImGui::Checkbox("Food memory marker", &g_show_food_memory)) {}
    if (ImGui::Checkbox("Show plants", &g_show_plants)) {}
    ImGui::SameLine();
    if (ImGui::SmallButton("Reset view")) render_map_set_zoom(1.0f);
    ImGui::TextColored(col_text_dim(), "Wheel zoom | RMB/MMB pan | click organism select");

    section_title("POPULATION");
    ImGui::Text("avg_fit %.3f   avg_material %.3f", static_cast<double>(view.last_avg_fit),
                static_cast<double>(view.last_avg_material));
    ImGui::Text("avg_builds %.2f   eta %.4f   decay %.4f", static_cast<double>(view.last_avg_builds),
                static_cast<double>(view.avg_eta), static_cast<double>(view.avg_decay));
    ImGui::Text("plasticity |dw2| %.5f", static_cast<double>(view.plastic_delta));
    draw_fit_chart(view);
    ImGui::TextColored(col_text_dim(), "last periods: avg_fit (cyan) / max_fit (amber)");

    section_title("SELECTED ORGANISM");
    if (view.selected_idx < 0) {
        ImGui::TextWrapped("Click an organism on the map to inspect its brain, recent trajectory and explored cells.");
        ImGui::TextColored(col_text_dim(), "Brain tab shows best organism as fallback.");
    } else {
        ImGui::TextColored(col_accent(), "Organism #%d", view.brain_id);
        ImGui::SameLine();
        if (ImGui::SmallButton("Clear selection")) actions.clear_selection = true;
        ImGui::Text("Age %d   Energy %.1f   Food eaten %d", view.brain_age,
                    static_cast<double>(view.brain_energy), view.brain_food);
        ImGui::ProgressBar(clamp_unit(view.brain_energy / 150.0f), ImVec2(-1.0f, 11.0f), "energy");
        ImGui::Text("Ticks since new cell: %d", view.brain_ticks_since_new_cell);
        char stag_label[48];
        std::snprintf(stag_label, sizeof(stag_label), "stagnation %.2f",
                      static_cast<double>(view.brain_stagnation));
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram,
                              view.brain_stagnation > 0.65f ? ImVec4(0.95f, 0.65f, 0.25f, 1.0f)
                                                            : ImVec4(0.35f, 0.72f, 0.95f, 1.0f));
        ImGui::ProgressBar(clamp_unit(view.brain_stagnation), ImVec2(-1.0f, 11.0f), stag_label);
        ImGui::PopStyleColor();
        ImGui::Text("Ring exploration events %d", view.brain_exploration_events);
        ImGui::TextColored(col_text_dim(), "events count new cells vs 16-cell ring, not lifetime unique cells");
        if (view.brain_food_mem_valid) {
            ImGui::TextColored(ImVec4(0.84f, 0.62f, 1.0f, 1.0f), "Food memory: (%d, %d)",
                               view.brain_food_mem_x, view.brain_food_mem_y);
        } else {
            ImGui::TextColored(col_text_dim(), "Food memory: none");
        }
        ImGui::Text("Local food: dx %.2f  dy %.2f  prox %.2f",
                    static_cast<double>(view.act_in[3]), static_cast<double>(view.act_in[4]),
                    static_cast<double>(view.act_in[5]));

        uint8_t f = view.brain_action_flags;
        ImGui::Text("Last tick:");
        ImGui::SameLine();
        bool any = false;
        auto badge = [&](bool on, const char* label, ImVec4 col) {
            if (!on) return;
            if (any) ImGui::SameLine();
            ImGui::TextColored(col, "%s", label);
            any = true;
        };
        badge((f & ACT_MOVED) != 0, "moved", col_text_main());
        badge((f & ACT_BLOCKED) != 0, "blocked", col_neg());
        badge((f & ACT_ATE) != 0, "ate", col_food());
        badge((f & ACT_DUG) != 0, "dug", col_warn());
        badge((f & ACT_BUILT) != 0, "built", col_accent());
        if (!any) ImGui::TextColored(col_text_dim(), "idle");
        draw_action_feedback_summary(view);
        draw_working_memory_summary(view);
        ImGui::Text("Brain eta %.4f   decay %.4f", static_cast<double>(view.brain_eta),
                    static_cast<double>(view.brain_decay));
    }

    section_title("LEGEND");
    ImGui::TextColored(col_wall(), "Walls gray");
    ImGui::SameLine(); ImGui::TextDisabled("|");
    ImGui::SameLine(); ImGui::TextColored(col_food(), "Food green");
    ImGui::SameLine(); ImGui::TextDisabled("|");
    ImGui::SameLine(); ImGui::TextColored(col_accent(), "Trail/explored cyan->amber");
}

void render_panel(bool paused, float speed_mult, uint32_t seed,
                  PanelActions& actions) {
    const RenderView& view = render_view();
    actions.toggle_pause = false;
    actions.step_tick = false;
    actions.set_speed = false;
    actions.speed_value = speed_mult;
    actions.shuffle = false;
    actions.clear_selection = false;

    ImGui::SetNextWindowPos(ImVec2(panel_x(), static_cast<float>(GRID_Y)));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(PANEL_W), panel_height()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10.0f, 8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.075f, 0.095f, 0.125f, 0.97f));
    ImGui::Begin("Ecosystem", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                       ImGuiWindowFlags_NoCollapse);

    if (ImGui::BeginTabBar("MainTabs", ImGuiTabBarFlags_None)) {
        ImGuiTabItemFlags overview_flags =
            (!g_initial_tab_applied && g_initial_tab == 0) ? ImGuiTabItemFlags_SetSelected : 0;
        ImGuiTabItemFlags brain_flags =
            (!g_initial_tab_applied && g_initial_tab == 1) ? ImGuiTabItemFlags_SetSelected : 0;
        if (ImGui::BeginTabItem("Overview", nullptr, overview_flags)) {
            ImGui::BeginChild("OverviewScroll", ImVec2(0.0f, 0.0f), false);
            draw_overview_tab(view, paused, speed_mult, seed, actions);
            ImGui::EndChild();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Brain", nullptr, brain_flags)) {
            draw_brain_tab(view);
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
        g_initial_tab_applied = true;
    }
    ImGui::End();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
}
