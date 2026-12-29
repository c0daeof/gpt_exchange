#include "render.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_opengl3.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <vector>

int main(int argc, char** argv) {
    int max_frames = 0;
    const char* shot_path = nullptr;
    int shot_frame = 30;
    uint32_t seed_override = 0;
    bool has_seed_override = false;
    int sel_cx = -1, sel_cy = -1;
    float zoom_override = 0.0f;
    int tab_override = -1;
    int window_w = WINDOW_W;
    int window_h = WINDOW_H;
    for (int i = 1; i < argc; ++i) {
        int n = 0;
        int s = 0;
        if (std::sscanf(argv[i], "--frames=%d", &n) == 1 && n > 0) {
            max_frames = n;
        } else if (std::sscanf(argv[i], "--shot-frame=%d", &n) == 1) {
            shot_frame = n;
        } else if (std::strncmp(argv[i], "--shot=", 7) == 0) {
            shot_path = argv[i] + 7;
        } else if (std::sscanf(argv[i], "--seed=%i", &s) == 1) {
            seed_override = static_cast<uint32_t>(s);
            has_seed_override = true;
        } else if (std::sscanf(argv[i], "--select=%d,%d", &sel_cx, &sel_cy) == 2) {
            // optional debug: preselect cell (cx,cy)
        } else if (std::strncmp(argv[i], "--tab=", 6) == 0) {
            if (std::strcmp(argv[i] + 6, "brain") == 0) tab_override = 1;
            else if (std::strcmp(argv[i] + 6, "overview") == 0) tab_override = 0;
        } else if (std::sscanf(argv[i], "--size=%dx%d", &window_w, &window_h) == 2) {
            if (window_w < 320) window_w = 320;
            if (window_h < 240) window_h = 240;
        } else {
            float z = 0.0f;
            if (std::sscanf(argv[i], "--zoom=%f", &z) == 1 && z > 0.0f) zoom_override = z;
        }
    }

    uint32_t current_seed = has_seed_override ? seed_override
                                              : static_cast<uint32_t>(std::time(nullptr));
    std::printf("ecosystem_vis seed: %u (0x%08X)\n", current_seed, current_seed);
    sim_init(current_seed);
    if (sel_cx >= 0 && sel_cy >= 0) sim_select_cell(sel_cx, sel_cy);
    if (zoom_override > 0.0f) render_map_set_zoom(zoom_override);
    if (tab_override >= 0) render_set_initial_tab(tab_override);

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_Window* window = SDL_CreateWindow("Ecosystem - Phase 1 visualization",
        window_w, window_h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        std::fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_MakeCurrent(window, gl_context);
    SDL_GL_SetSwapInterval(1);
    SDL_SetWindowMinimumSize(window, 1000, 520);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui_ImplSDL3_InitForOpenGL(window, gl_context);
    ImGui_ImplOpenGL3_Init("#version 130");

    bool paused = false;
    float sim_speed = 1.0f;
    float sim_accum = 0.0f;
    bool running = true;
    int frame = 0;

    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT ||
                event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                running = false;
            }
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        render_map_update_input();
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::GetIO().WantCaptureMouse) {
            ImVec2 mp = ImGui::GetMousePos();
            int cx = 0, cy = 0;
            if (render_map_screen_to_cell(mp.x, mp.y, cx, cy)) {
                sim_select_cell(cx, cy);
            }
        }

        if (!paused) {
            sim_accum += sim_speed;
            while (sim_accum >= 1.0f) {
                sim_advance_tick();
                sim_accum -= 1.0f;
            }
        }

        render_world();
        PanelActions actions;
        render_panel(paused, sim_speed, current_seed, actions);

        if (actions.toggle_pause) paused = !paused;
        if (actions.step_tick && paused) sim_advance_tick();
        if (actions.set_speed) {
            sim_speed = actions.speed_value;
            if (sim_speed < 0.1f) sim_speed = 0.1f;
            if (sim_speed > 100.0f) sim_speed = 100.0f;
        }
        if (actions.shuffle) {
            current_seed = static_cast<uint32_t>(std::time(nullptr)) ^ static_cast<uint32_t>(sim_generation());
            std::printf("ecosystem_vis shuffle seed: %u (0x%08X)\n", current_seed, current_seed);
            sim_shuffle(current_seed);
        }
        if (actions.clear_selection) sim_select_clear();

        ImGui::Render();
        int w = 0, h = 0;
        SDL_GetWindowSizeInPixels(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.08f, 0.08f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (shot_path && frame == shot_frame) {
            int sw = 0, sh = 0;
            SDL_GetWindowSizeInPixels(window, &sw, &sh);
            if (sw > 0 && sh > 0) {
                std::vector<unsigned char> pixels(static_cast<size_t>(sw) * static_cast<size_t>(sh) * 3);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, sw, sh, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
                FILE* f = std::fopen(shot_path, "wb");
                if (f) {
                    std::fprintf(f, "P6\n%d %d\n255\n", sw, sh);
                    for (int yy = sh - 1; yy >= 0; --yy) {
                        std::fwrite(pixels.data() + static_cast<size_t>(yy) * static_cast<size_t>(sw) * 3,
                                    1, static_cast<size_t>(sw) * 3, f);
                    }
                    std::fclose(f);
                }
            }
        }
        SDL_GL_SwapWindow(window);

        frame++;
        if (max_frames > 0 && frame >= max_frames) running = false;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
