#pragma once
#include <cstdint>

// Single source of truth for neural input/output layout indices.
// Inputs: 0..45 legacy sensors (frozen), 46..69 Task 11.1 extended sensors /
// explicit action feedback, 70..77 Task 11.2 working memory read channels.
// Outputs: 0..4 action outputs (frozen semantics), 5..12 memory write channels.
constexpr int ACTION_OUT = 5;
constexpr int MEMORY_CHANNELS = 8;
constexpr int OUT = ACTION_OUT + MEMORY_CHANNELS;
static_assert(ACTION_OUT == 5, "action outputs must be 5");
static_assert(OUT == 13, "OUT must be 13");
constexpr int IN_LEGACY_END = 46;
constexpr int IN_FOOD_UNDER = 46;
constexpr int IN_FOOD_UNDER_RESOURCE = 47;
constexpr int IN_FOOD_UNDER_STAGE = 48;
constexpr int IN_FOOD_NEAR_RESOURCE = 49;
constexpr int IN_FOOD_NEAR_STAGE = 50;
constexpr int IN_AHEAD_FREE = 51;
constexpr int IN_AHEAD_WALL = 52;
constexpr int IN_AHEAD_OTHER_ORG = 53;
constexpr int IN_CAN_DIG = 54;
constexpr int IN_CAN_BUILD = 55;
constexpr int IN_OTHER_NEARBY = 56;
constexpr int IN_OTHER_BEARING_SIN = 57;
constexpr int IN_OTHER_BEARING_COS = 58;
constexpr int IN_ENERGY_NORM = 59;
constexpr int IN_RECENT_FOOD = 60;
constexpr int IN_RECENT_FAIL = 61;
constexpr int IN_ACTION_MOVE_RESULT = 62;
constexpr int IN_ACTION_EAT_RESULT = 63;
constexpr int IN_ACTION_DIG_RESULT = 64;
constexpr int IN_ACTION_BUILD_RESULT = 65;
constexpr int IN_ACTION_MOVE_REASON = 66;
constexpr int IN_ACTION_EAT_REASON = 67;
constexpr int IN_ACTION_DIG_REASON = 68;
constexpr int IN_ACTION_BUILD_REASON = 69;
// Working memory read channels (organism.memory[0..7]) and memory write outputs.
constexpr int IN_MEMORY_BASE = IN_ACTION_BUILD_REASON + 1;
constexpr int IN_MEMORY_LAST = IN_MEMORY_BASE + MEMORY_CHANNELS - 1;
constexpr int IN = IN_MEMORY_LAST + 1;
static_assert(IN_MEMORY_BASE == 70, "memory inputs start at 70");
static_assert(IN == 78, "IN must be 78");
constexpr int OUT_MEMORY_BASE = ACTION_OUT;
static_assert(OUT_MEMORY_BASE == 5, "memory outputs start at 5");

constexpr int ACTION_COUNT = 4;
constexpr int ACTION_MOVE = 0;
constexpr int ACTION_EAT = 1;
constexpr int ACTION_DIG = 2;
constexpr int ACTION_BUILD = 3;
constexpr int RECENT_EVENT_WINDOW = 32;
constexpr int ACTION_REASON_MAX = 6;

enum MoveFailCode : uint8_t {
    MOVE_FAIL_NONE = 0, MOVE_FAIL_WALL = 1, MOVE_FAIL_BOUNDS = 2,
    MOVE_FAIL_ORGANISM = 3, MOVE_FAIL_OTHER = 4
};
enum EatFailCode : uint8_t {
    EAT_FAIL_NONE = 0, EAT_FAIL_NO_FOOD = 1
};
enum DigFailCode : uint8_t {
    DIG_FAIL_NONE = 0, DIG_FAIL_NO_WALL = 1, DIG_FAIL_BOUNDS = 2,
    DIG_FAIL_MATERIAL_FULL = 3, DIG_FAIL_OTHER = 4
};
enum BuildFailCode : uint8_t {
    BUILD_FAIL_NONE = 0, BUILD_FAIL_TARGET_WALL = 1, BUILD_FAIL_TARGET_FOOD = 2,
    BUILD_FAIL_TARGET_ORGANISM = 3, BUILD_FAIL_BOUNDS = 4,
    BUILD_FAIL_NO_MATERIAL = 5, BUILD_FAIL_WALL_LIMIT = 6
};
