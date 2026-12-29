#pragma once

constexpr int GRID_W = 320;
constexpr int GRID_H = 172;
constexpr int CELL_SIZE = 2;
constexpr int GRID_PX = GRID_W * CELL_SIZE;   // 640
constexpr int GRID_PY = GRID_H * CELL_SIZE;   // 344

constexpr int WINDOW_W = 1010;
constexpr int WINDOW_H = 364;
constexpr int GRID_X = 10;
constexpr int GRID_Y = 10;
constexpr int PANEL_X = GRID_X + GRID_PX + 10;
constexpr int PANEL_W = WINDOW_W - PANEL_X - 10;
