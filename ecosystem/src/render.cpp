#include "render.h"

#include <imgui.h>
#include <cstdio>

static float clamp_unit(float t) {
    if (t < 0.0f) return 0.0f;
    if (t > 1.0f) return 1.0f;
    return t;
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

static ImVec4 eta_color(float v) {
    if (v >= 0.005f && v <= 0.02f) return ImVec4(0.30f, 0.90f, 0.30f, 1.0f);
    if ((v >= 0.002f && v < 0.005f) || (v > 0.02f && v <= 0.05f)) return ImVec4(0.95f, 0.85f, 0.25f, 1.0f);
    return ImVec4(0.95f, 0.30f, 0.30f, 1.0f);
}

static ImVec4 decay_color(float v) {
    if (v >= 0.9f && v <= 0.99f) return ImVec4(0.30f, 0.90f, 0.30f, 1.0f);
    if ((v >= 0.85f && v < 0.9f) || (v > 0.99f && v <= 0.995f)) return ImVec4(0.95f, 0.85f, 0.25f, 1.0f);
    return ImVec4(0.95f, 0.30f, 0.30f, 1.0f);
}

static float g_map_zoom = 1.0f;
static float g_map_cam_x = static_cast<float>(GRID_PX) * 0.5f;
static float g_map_cam_y = static_cast<float>(GRID_PY) * 0.5f;
static const float MAP_MIN_ZOOM = 1.0f;
static const float MAP_MAX_ZOOM = 16.0f;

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

static void draw_trail(ImDrawList* dl, const float* tx, const float* ty,
                       int head, int count, ImU32 rgb, float max_alpha) {
    int oldest = (head - count + VIEW_TRAIL_LEN) % VIEW_TRAIL_LEN;
    float ps = 1.0f + (g_map_zoom - 1.0f) * 0.35f;
    if (ps > 3.0f) ps = 3.0f;
    for (int k = 0; k < count; ++k) {
        int i = (oldest + k) % VIEW_TRAIL_LEN;
        float wx = tx[i] * static_cast<float>(CELL_SIZE);
        float wy = ty[i] * static_cast<float>(CELL_SIZE);
        float sx = 0.0f, sy = 0.0f;
        map_world_px_to_screen(wx, wy, sx, sy);
        float alpha = (static_cast<float>(k + 1) / static_cast<float>(count)) * max_alpha;
        int a = static_cast<int>(alpha * 255.0f);
        ImU32 col = (rgb & 0x00FFFFFFu) | (static_cast<ImU32>(a) << 24);
        dl->AddRectFilled(ImVec2(sx - ps * 0.5f, sy - ps * 0.5f),
                          ImVec2(sx + ps * 0.5f, sy + ps * 0.5f), col);
    }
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

void render_world() {
    const RenderView& view = render_view();
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    ImVec2 win_size = ImGui::GetIO().DisplaySize;
    dl->AddRectFilled(ImVec2(0.0f, 0.0f), win_size, IM_COL32(20, 20, 20, 255));

    map_clamp_cam();
    dl->PushClipRect(ImVec2(map_view_x(), map_view_y()),
                     ImVec2(map_view_x() + map_view_w(), map_view_y() + map_view_h()), true);

    float scale = map_scale();
    float cell_px = static_cast<float>(CELL_SIZE) * scale;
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
            if (sx + cell_px < map_view_x() || sx > map_view_x() + map_view_w() ||
                sy + cell_px < map_view_y() || sy > map_view_y() + map_view_h()) {
                continue;
            }
            ImU32 col;
            if (wall) {
                col = IM_COL32(102, 102, 102, 255);
            } else {
                int res = static_cast<int>(food);
                if (res > 10) res = 10;
                float tt = static_cast<float>(res - 1) / 9.0f;
                int rr = static_cast<int>((0.1f + 0.2f * tt) * 255.0f);
                int gg = static_cast<int>((0.3f + 0.7f * tt) * 255.0f);
                int bb = static_cast<int>((0.1f + 0.2f * tt) * 255.0f);
                col = IM_COL32(rr, gg, bb, 255);
            }
            dl->AddRectFilled(ImVec2(sx, sy), ImVec2(sx + cell_px + bleed, sy + cell_px + bleed), col);
        }
    }

    if (view.selected_idx >= 0) {
        if (view.selected_idx != view.best_idx) {
            draw_trail(dl, view.trail_x, view.trail_y, view.trail_head, view.trail_count,
                       IM_COL32(255, 230, 77, 255), 0.6f);
        }
        draw_trail(dl, view.sel_trail_x, view.sel_trail_y, view.sel_trail_head,
                   view.sel_trail_count, IM_COL32(153, 255, 255, 255), 0.85f);
    } else {
        draw_trail(dl, view.trail_x, view.trail_y, view.trail_head, view.trail_count,
                   IM_COL32(255, 230, 77, 255), 0.6f);
    }

    for (int i = 0; i < VIEW_POP; ++i) {
        const RenderOrg& o = view.orgs[i];
        if (!o.alive) continue;
        float hue = organism_hue(o.hue);
        ImU32 fill = ImColor::HSV(hue, 0.9f, 0.85f);

        float wx = o.x * static_cast<float>(CELL_SIZE);
        float wy = o.y * static_cast<float>(CELL_SIZE);
        float cx = 0.0f, cy = 0.0f;
        map_world_px_to_screen(wx, wy, cx, cy);
        float half = cell_px * 0.5f;
        float x0 = cx - half;
        float y0 = cy - half;
        float x1 = cx + half;
        float y1 = cy + half;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), fill);

        if (i == view.selected_idx) {
            dl->AddRect(ImVec2(x0 - 1.0f, y0 - 1.0f), ImVec2(x1 + 1.0f, y1 + 1.0f),
                        IM_COL32(153, 255, 255, 255), 0.0f, 0, 1.5f);
        } else if (i == view.best_idx) {
            dl->AddRect(ImVec2(x0 - 1.0f, y0 - 1.0f), ImVec2(x1 + 1.0f, y1 + 1.0f),
                        IM_COL32(255, 255, 96, 255), 0.0f, 0, 1.5f);
        }
    }
    dl->PopClipRect();
}

static float panel_height() {
    float h = ImGui::GetIO().DisplaySize.y - static_cast<float>(GRID_Y) * 2.0f;
    if (h < 160.0f) h = 160.0f;
    return h;
}

static void draw_brain_window(const RenderView& view, PanelActions& actions) {
    static float threshold = 0.5f;
    static float last_display_w = -1.0f;
    float display_w = ImGui::GetIO().DisplaySize.x;
    ImGuiCond pos_cond = (display_w != last_display_w) ? ImGuiCond_Always : ImGuiCond_FirstUseEver;
    last_display_w = display_w;
    ImGui::SetNextWindowPos(ImVec2(panel_x(), 200.0f), pos_cond);
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(PANEL_W), 280.0f), pos_cond);
    ImGui::Begin("Brain");

    char label[96];
    std::snprintf(label, sizeof(label), "Brain: org #%d (best: #%d)", view.brain_id, view.best_id);
    if (view.selected_idx >= 0) {
        if (ImGui::Selectable(label, true)) actions.clear_selection = true;
    } else {
        ImGui::TextUnformatted(label);
    }
    if (view.selected_idx >= 0) {
        ImGui::Text("id #%d age %d energy %.1f food %d hue %.3f",
                    view.brain_id, view.brain_age, static_cast<double>(view.brain_energy),
                    view.brain_food, static_cast<double>(view.brain_hue));
    }
    ImGui::SliderFloat("threshold", &threshold, 0.0f, 3.0f, "%.2f");

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float avail_w = ImGui::GetContentRegionAvail().x;
    const float graph_h = 72.0f;
    ImVec2 pin[VIEW_IN];
    ImVec2 phid[VIEW_HID];
    ImVec2 pout[VIEW_OUT];
    for (int i = 0; i < VIEW_IN; ++i) {
        pin[i] = ImVec2(origin.x + 18.0f,
                        origin.y + 8.0f + (graph_h - 16.0f) * static_cast<float>(i) / static_cast<float>(VIEW_IN - 1));
    }
    for (int j = 0; j < VIEW_HID; ++j) {
        phid[j] = ImVec2(origin.x + avail_w * 0.5f,
                         origin.y + 8.0f + (graph_h - 16.0f) * static_cast<float>(j) / static_cast<float>(VIEW_HID - 1));
    }
    for (int k = 0; k < VIEW_OUT; ++k) {
        float y = (VIEW_OUT == 1) ? origin.y + graph_h * 0.5f
                                  : origin.y + 24.0f + (graph_h - 48.0f) * static_cast<float>(k) / static_cast<float>(VIEW_OUT - 1);
        pout[k] = ImVec2(origin.x + avail_w - 18.0f, y);
    }

    for (int i = 0; i < VIEW_IN; ++i) {
        for (int j = 0; j < VIEW_HID; ++j) {
            float w = view.w1[i * VIEW_HID + j];
            float aw = absf(w);
            if (aw < threshold) continue;
            ImU32 col = w >= 0.0f ? IM_COL32(51, 230, 77, 153) : IM_COL32(230, 51, 77, 153);
            float thick = 1.0f + (aw / 3.0f) * 3.0f;
            dl->AddLine(pin[i], phid[j], col, thick);
        }
    }
    for (int j = 0; j < VIEW_HID; ++j) {
        for (int k = 0; k < VIEW_OUT; ++k) {
            float w = view.w2[j * VIEW_OUT + k];
            float aw = absf(w);
            if (aw < threshold) continue;
            ImU32 col = w >= 0.0f ? IM_COL32(51, 230, 77, 153) : IM_COL32(230, 51, 77, 153);
            float thick = 1.0f + (aw / 3.0f) * 3.0f;
            dl->AddLine(phid[j], pout[k], col, thick);
        }
    }

    for (int i = 0; i < VIEW_IN; ++i) {
        float b = clamp_unit(absf(view.act_in[i]));
        ImU32 c = ImColor::HSV(0.60f, 0.80f, 0.15f + 0.85f * b);
        dl->AddCircleFilled(pin[i], 0.9f, c);
    }
    for (int j = 0; j < VIEW_HID; ++j) {
        float b = clamp_unit(absf(view.act_h[j]));
        ImU32 c = ImColor::HSV(0.33f, 0.80f, 0.15f + 0.85f * b);
        dl->AddCircleFilled(phid[j], 1.8f, c);
    }
    for (int k = 0; k < VIEW_OUT; ++k) {
        float b = clamp_unit(absf(view.act_out[k]));
        ImU32 c = ImColor::HSV(0.09f, 0.80f, 0.15f + 0.85f * b);
        dl->AddCircleFilled(pout[k], 2.5f, c);
    }

    ImGui::Dummy(ImVec2(avail_w, graph_h + 2.0f));

    auto draw_row = [&](const char* caption, const float* vals, int n, bool signed_color) {
        ImGui::TextUnformatted(caption);
        ImVec2 p = ImGui::GetCursorScreenPos();
        const float cell = 5.0f;
        for (int i = 0; i < n; ++i) {
            float v = vals[i];
            float b = clamp_unit(absf(v));
            int r, g, bl;
            if (signed_color) {
                if (v >= 0.0f) { r = 60; g = 140; bl = 255; }
                else { r = 245; g = 70; bl = 70; }
            } else {
                r = 80; g = 220; bl = 90;
            }
            float k = 0.15f + 0.85f * b;
            ImU32 c = IM_COL32(static_cast<int>(r * k), static_cast<int>(g * k), static_cast<int>(bl * k), 255);
            ImVec2 a = ImVec2(p.x + static_cast<float>(i) * (cell + 2.0f), p.y);
            ImVec2 bb = ImVec2(a.x + cell, a.y + cell);
            dl->AddRectFilled(a, bb, c);
        }
        ImGui::Dummy(ImVec2(static_cast<float>(n) * (cell + 2.0f), cell + 2.0f));
    };
    draw_row("in (45)", view.act_in, VIEW_IN, true);
    draw_row("h (32)", view.act_h, VIEW_HID, false);
    draw_row("out (5)", view.act_out, VIEW_OUT, true);

    ImGui::End();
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
    ImGui::Begin("Control", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
    ImGui::BeginChild("ControlScroll", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_None);

    ImGui::Text("Period: %d   Pop: %d/%d", view.period, view.pop, VIEW_POP);
    ImGui::Text("Births: %d   Deaths: %d", view.births, view.deaths);
    ImGui::Text("FPS: %.1f   Seed: 0x%08X", static_cast<double>(ImGui::GetIO().Framerate), seed);

    if (ImGui::Button(paused ? "Resume" : "Pause")) actions.toggle_pause = true;
    ImGui::SameLine();
    if (!paused) ImGui::BeginDisabled();
    if (ImGui::Button("Step")) actions.step_tick = true;
    if (!paused) ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Shuffle")) actions.shuffle = true;

    float speed_edit = speed_mult;
    if (ImGui::SliderFloat("Speed", &speed_edit, 0.1f, 100.0f, "%.2gx",
                           ImGuiSliderFlags_Logarithmic)) {
        actions.set_speed = true;
        actions.speed_value = speed_edit;
    }

    ImGui::Separator();
    ImGui::Text("Last 10 periods:");
    int count = view.hist_count;
    if (count > 0) {
        float sum_avg = 0.0f;
        float max_fit = 0.0f;
        for (int j = 0; j < count; ++j) {
            sum_avg += view.hist_avg[j];
            float mf = view.hist_max[j];
            if (mf > max_fit) max_fit = mf;
        }
        ImGui::Text("  avg_fit: %.3f", static_cast<double>(sum_avg / static_cast<float>(count)));
        ImGui::Text("  max_fit: %.3f", static_cast<double>(max_fit));
    } else {
        ImGui::Text("  avg_fit: (none yet)");
        ImGui::Text("  max_fit: (none yet)");
    }

    ImGui::Separator();
    ImGui::TextColored(eta_color(view.avg_eta), "avg(eta): %.5f", static_cast<double>(view.avg_eta));
    ImGui::TextColored(decay_color(view.avg_decay), "avg(decay): %.5f", static_cast<double>(view.avg_decay));
    ImGui::Text("plasticity: active (avg |dw2| %.5f)", static_cast<double>(view.plastic_delta));

    ImGui::Separator();
    ImGui::Text("World: tick %u  pop %d/%d", view.world_tick, view.pop, VIEW_POP);
    ImGui::Text("  period %d  avg_fit(last) %.3f", view.period, static_cast<double>(view.last_avg_fit));
    ImGui::Text("  avg_material %.3f  avg_builds %.3f", static_cast<double>(view.last_avg_material), static_cast<double>(view.last_avg_builds));
    ImGui::Text("  zoom %.2fx (wheel, pan RMB/MMB)", static_cast<double>(g_map_zoom));
    if (ImGui::SmallButton("Reset view")) {
        render_map_set_zoom(1.0f);
    }

    ImGui::EndChild();
    ImGui::End();

    draw_brain_window(view, actions);
}
