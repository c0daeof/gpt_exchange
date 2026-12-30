#include "test_runner.h"
#include "../src/world.h"
#include "../src/organism.h"
#include "../src/genome.h"
#include "../src/brain.h"

#include <cstring>

static void clear_world(World& w) {
    for (int i = 0; i < GRID_W * GRID_H; ++i) {
        w.food[i] = 0; w.walls[i] = 0; w.buried[i] = 0;
    }
    std::memset(w.plants, 0, sizeof(w.plants));
    w.food_count = 0; w.food_units = 0; w.wall_count = 0;
    w.tick = 0; w.pop_count = 0; w.next_id = 1;
    w.plant_reseeds = 0; w.food_cells_grown = 0; w.food_units_consumed = 0;
}
static Organism make_org(int cx, int cy) {
    Organism o{};
    o.x = add(from_int(cx), FIXED_ONE / 2);
    o.y = add(from_int(cy), FIXED_ONE / 2);
    o.alive = true;
    o.energy = from_int(100);
    o.heading = 0;
    o.id = 1;
    return o;
}

int main() {
    init_trig_table();
    CHECK(sizeof(Genome) == 11836);
    CHECK(IN == 78);
    CHECK(IN_LEGACY_END == 46);

    // ---- Food under / nearest food resource and stage ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_FOOD_UNDER], 0);
        CHECK_EQ(in[IN_FOOD_UNDER_RESOURCE], 0);
        CHECK_EQ(in[IN_FOOD_UNDER_STAGE], 0);
        CHECK_EQ(in[IN_FOOD_NEAR_RESOURCE], 0);
        CHECK_EQ(in[IN_FOOD_NEAR_STAGE], 0);

        Plant& p = w.plants[0];
        p.center_x = 5; p.center_y = 5; p.max_radius = 3; p.state = PLANT_MATURE;
        w.food[5 * GRID_W + 5] = 7;
        w.food_count = 1; w.food_units = 7;
        o = make_org(5, 5);
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_FOOD_UNDER], FIXED_ONE);
        CHECK_EQ(in[IN_FOOD_UNDER_RESOURCE], div(from_int(7), from_int(RESOURCE_MAX)));
        CHECK_EQ(in[IN_FOOD_UNDER_STAGE], STAGE_NORM[PLANT_MATURE]);
        CHECK_EQ(in[IN_FOOD_NEAR_RESOURCE], div(from_int(7), from_int(RESOURCE_MAX)));
        CHECK_EQ(in[IN_FOOD_NEAR_STAGE], STAGE_NORM[PLANT_MATURE]);

        p.state = PLANT_GROWING;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_FOOD_UNDER_STAGE], STAGE_NORM[PLANT_GROWING]);
        CHECK_EQ(in[IN_FOOD_NEAR_STAGE], STAGE_NORM[PLANT_GROWING]);

        // Empty cell inside growing disk is NOT reported as food stage.
        w.food[5 * GRID_W + 5] = 0; w.food_count = 0; w.food_units = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_FOOD_UNDER], 0);
        CHECK_EQ(in[IN_FOOD_UNDER_RESOURCE], 0);
        CHECK_EQ(in[IN_FOOD_UNDER_STAGE], 0);

        // Depleted plant disk with no food: depleted stage is visible.
        p.state = PLANT_DEPLETED;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_FOOD_UNDER], 0);
        CHECK_EQ(in[IN_FOOD_UNDER_STAGE], STAGE_NORM[PLANT_DEPLETED]);

        // Nearest visible food in another cell gets its stage/resource.
        w.plants[0].max_radius = 0; // avoid overlapping disk in this sub-case
        w.plants[1].center_x = 6; w.plants[1].center_y = 5;
        w.plants[1].max_radius = 2; w.plants[1].state = PLANT_MATURE;
        w.food[5 * GRID_W + 6] = 3;
        w.food_count = 1; w.food_units = 3;
        o = make_org(5, 5);
        o.heading = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_FOOD_UNDER], 0);
        CHECK_EQ(in[IN_FOOD_NEAR_RESOURCE], div(from_int(3), from_int(RESOURCE_MAX)));
        CHECK_EQ(in[IN_FOOD_NEAR_STAGE], STAGE_NORM[PLANT_MATURE]);
    }

    // ---- Energy normalization, material legacy, timers bounds ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        fixed in[IN];
        o.energy = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_ENERGY_NORM], 0);
        o.energy = div(REPRO_THRESHOLD, from_int(2));
        organism_sense(o, w, in);
        CHECK(abs_fixed(sub(in[IN_ENERGY_NORM], FIXED_ONE / 2)) <= 2);
        o.energy = REPRO_THRESHOLD;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_ENERGY_NORM], FIXED_ONE);
        o.energy = add(REPRO_THRESHOLD, REPRO_THRESHOLD); // > threshold clamps to 1
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_ENERGY_NORM], FIXED_ONE);
        // Legacy energy input remains energy / ENERGY_START and unbounded.
        CHECK_EQ(in[2], div(add(REPRO_THRESHOLD, REPRO_THRESHOLD), ENERGY_START));
        o.material = from_int(MAX_MATERIAL);
        organism_sense(o, w, in);
        CHECK_EQ(in[39], FIXED_ONE); // legacy material input preserved

        o.recent_food_timer = 32; o.recent_fail_timer = 16;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_RECENT_FOOD], FIXED_ONE);
        CHECK_EQ(in[IN_RECENT_FAIL], FIXED_ONE / 2);
        o.recent_food_timer = 255;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_RECENT_FOOD], FIXED_ONE);
    }

    // ---- Ahead passability, affordances, bounds ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0; // east
        fixed in[IN];
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_AHEAD_FREE], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], 0);
        CHECK_EQ(in[IN_CAN_DIG], 0);
        CHECK_EQ(in[IN_CAN_BUILD], 0); // no material

        w.walls[5 * GRID_W + 6] = 1;
        w.wall_count = 1;
        o.material = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_AHEAD_FREE], 0);
        CHECK_EQ(in[IN_AHEAD_WALL], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], 0);
        CHECK_EQ(in[IN_CAN_DIG], FIXED_ONE); // material < MAX_MATERIAL
        CHECK_EQ(in[IN_CAN_BUILD], 0);
        o.material = from_int(MAX_MATERIAL);
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_CAN_DIG], 0);

        w.walls[5 * GRID_W + 6] = 0;
        w.wall_count = 0;
        o.material = from_int(1);
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_CAN_BUILD], FIXED_ONE);
        o.material = 0;
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_CAN_BUILD], 0);
        o.material = from_int(1);
        w.wall_count = max_walls();
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_CAN_BUILD], 0);
        w.wall_count = 0;

        // Bounds: outside the grid is reported as wall for ahead.
        o = make_org(0, 5);
        o.x = 0; // exact left border
        o.heading = FIXED_ONE / 2; // west
        organism_sense(o, w, in);
        CHECK_EQ(in[IN_AHEAD_FREE], 0);
        CHECK_EQ(in[IN_AHEAD_WALL], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], 0);
        CHECK_EQ(in[IN_CAN_DIG], 0);
    }

    // ---- Other organisms: local presence + relative bearing ----
    {
        static World w;
        clear_world(w);
        static Organism orgs[2];
        orgs[0] = make_org(5, 5);
        orgs[0].heading = 0;
        orgs[1] = make_org(6, 5);
        fixed in[IN];
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_OTHER_NEARBY], FIXED_ONE);
        CHECK(abs_fixed(in[IN_OTHER_BEARING_SIN]) <= 2);
        CHECK(abs_fixed(sub(in[IN_OTHER_BEARING_COS], FIXED_ONE)) <= 2);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_FREE], 0);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);

        // Self is not counted; empty / null org list gives no other sensors.
        Organism solitary = make_org(5, 5);
        organism_sense(solitary, w, in);
        CHECK_EQ(in[IN_OTHER_NEARBY], 0);
        CHECK_EQ(in[IN_OTHER_BEARING_SIN], 0);
        CHECK_EQ(in[IN_OTHER_BEARING_COS], 0);

        // Outside local 5x5 window no other-organism info leaks.
        orgs[1] = make_org(8, 5); // dx=3 > WINDOW_HALF=2
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_OTHER_NEARBY], 0);
        CHECK_EQ(in[IN_OTHER_BEARING_SIN], 0);
        CHECK_EQ(in[IN_OTHER_BEARING_COS], 0);

        // South of organism, heading east -> sin=+1, cos=0.
        orgs[1] = make_org(5, 7);
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_OTHER_NEARBY], FIXED_ONE);
        CHECK(abs_fixed(sub(in[IN_OTHER_BEARING_SIN], FIXED_ONE)) <= 2);
        CHECK(abs_fixed(in[IN_OTHER_BEARING_COS]) <= 2);
    }

    // ---- Action feedback: none, move success/fail with reasons ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0; o.recent_food_timer = 5; o.recent_fail_timer = 5;
        fixed no_act[OUT] = {0, -FIXED_ONE, 0, 0, 0};
        organism_act(o, w, no_act, nullptr, 0);
        for (int a = 0; a < ACTION_COUNT; ++a) {
            CHECK_EQ(o.last_action_result[a], 0);
            CHECK_EQ(o.last_action_reason[a], 0);
        }
        CHECK_EQ(o.recent_food_timer, 4);
        CHECK_EQ(o.recent_fail_timer, 4);

        // Move success east.
        o = make_org(5, 5); o.heading = 0;
        fixed move_out[OUT] = {0, FIXED_ONE, 0, 0, 0};
        organism_act(o, w, move_out, nullptr, 0);
        CHECK_EQ(to_int(o.x), 6);
        CHECK_EQ(o.last_action_result[ACTION_MOVE], 1);
        CHECK_EQ(o.last_action_reason[ACTION_MOVE], 0);
        CHECK_EQ(o.last_action_result[ACTION_EAT], 0);
        CHECK_EQ(o.last_action_result[ACTION_DIG], 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], 0);

        // Move blocked by wall.
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1; w.wall_count = 1;
        o = make_org(5, 5); o.heading = 0;
        organism_act(o, w, move_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_MOVE], -1);
        CHECK_EQ(o.last_action_reason[ACTION_MOVE], MOVE_FAIL_WALL);
        CHECK_EQ(o.recent_fail_timer, RECENT_EVENT_WINDOW);
        fixed in[IN];
        Organism tmp = o;
        organism_sense(tmp, w, in);
        CHECK_EQ(in[IN_ACTION_MOVE_RESULT], ACTION_RESULT_FAIL);
        CHECK_EQ(in[IN_ACTION_MOVE_REASON], ACTION_REASON_NORM[MOVE_FAIL_WALL]);

        // Move blocked by another organism.
        clear_world(w);
        static Organism pair[2];
        pair[0] = make_org(5, 5); pair[0].heading = 0;
        pair[1] = make_org(6, 5);
        organism_act(pair[0], w, move_out, pair, 2);
        CHECK_EQ(to_int(pair[0].x), 5);
        CHECK_EQ(pair[0].last_action_result[ACTION_MOVE], -1);
        CHECK_EQ(pair[0].last_action_reason[ACTION_MOVE], MOVE_FAIL_ORGANISM);

        // Move blocked by bounds (exact border, heading west).
        clear_world(w);
        o = make_org(0, 5); o.x = 0; o.heading = FIXED_ONE / 2;
        organism_act(o, w, move_out, nullptr, 0);
        CHECK_EQ(o.x, 0);
        CHECK_EQ(o.last_action_result[ACTION_MOVE], -1);
        CHECK_EQ(o.last_action_reason[ACTION_MOVE], MOVE_FAIL_BOUNDS);
    }

    // ---- Action feedback: eat and dig success/fail ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        fixed eat_out[OUT] = {0, -FIXED_ONE, FIXED_ONE, 0, 0};
        fixed energy_before = o.energy;
        organism_act(o, w, eat_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_EAT], -1);
        CHECK_EQ(o.last_action_reason[ACTION_EAT], EAT_FAIL_NO_FOOD);
        CHECK_EQ(o.recent_fail_timer, RECENT_EVENT_WINDOW);
        CHECK_EQ(o.energy, sub(energy_before, ENERGY_PER_TICK));

        clear_world(w);
        w.food[5 * GRID_W + 5] = 2; w.food_count = 1; w.food_units = 2;
        o = make_org(5, 5); o.heading = 0;
        organism_act(o, w, eat_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_EAT], 1);
        CHECK_EQ(o.last_action_reason[ACTION_EAT], 0);
        CHECK_EQ(o.recent_food_timer, RECENT_EVENT_WINDOW);
        CHECK_EQ(w.food[5 * GRID_W + 5], 1);
        CHECK_EQ(o.food_eaten, 1);
        fixed in[IN];
        Organism tmp = o;
        organism_sense(tmp, w, in);
        CHECK_EQ(in[IN_ACTION_EAT_RESULT], ACTION_RESULT_SUCCESS);
        CHECK_EQ(in[IN_ACTION_EAT_REASON], 0);
        CHECK_EQ(in[IN_RECENT_FOOD], FIXED_ONE);

        // Dig success.
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1; w.wall_count = 1;
        o = make_org(5, 5); o.heading = 0; o.material = 0;
        fixed dig_out[OUT] = {0, -FIXED_ONE, 0, FIXED_ONE, 0};
        organism_act(o, w, dig_out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(o.material, FIXED_ONE);
        CHECK_EQ(o.last_action_result[ACTION_DIG], 1);
        CHECK_EQ(o.last_action_reason[ACTION_DIG], 0);

        // Dig buried food also counts as recent food gain.
        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1; w.buried[5 * GRID_W + 6] = 1; w.wall_count = 1;
        o = make_org(5, 5); o.heading = 0; o.material = 0;
        organism_act(o, w, dig_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_DIG], 1);
        CHECK_EQ(o.recent_food_timer, RECENT_EVENT_WINDOW);
        CHECK_EQ(o.food_eaten, 1);

        // Dig failure reasons.
        clear_world(w);
        o = make_org(5, 5); o.heading = 0;
        organism_act(o, w, dig_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_DIG], -1);
        CHECK_EQ(o.last_action_reason[ACTION_DIG], DIG_FAIL_NO_WALL);
        CHECK_EQ(o.recent_fail_timer, RECENT_EVENT_WINDOW);

        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1; w.wall_count = 1;
        o = make_org(5, 5); o.heading = 0; o.material = from_int(MAX_MATERIAL);
        organism_act(o, w, dig_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_DIG], -1);
        CHECK_EQ(o.last_action_reason[ACTION_DIG], DIG_FAIL_MATERIAL_FULL);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 1);

        clear_world(w);
        o = make_org(0, 5); o.x = 0; o.heading = FIXED_ONE / 2;
        organism_act(o, w, dig_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_DIG], -1);
        CHECK_EQ(o.last_action_reason[ACTION_DIG], DIG_FAIL_BOUNDS);
    }

    // ---- Action feedback: build success/fail ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0; o.material = FIXED_ONE;
        fixed build_out[OUT] = {0, -FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(o, w, build_out, nullptr, 0);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 1);
        CHECK_EQ(w.wall_count, 1);
        CHECK_EQ(o.material, 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], 1);
        CHECK_EQ(o.last_action_reason[ACTION_BUILD], 0);

        clear_world(w);
        w.walls[5 * GRID_W + 6] = 1; w.wall_count = 1;
        o = make_org(5, 5); o.heading = 0; o.material = FIXED_ONE;
        organism_act(o, w, build_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], -1);
        CHECK_EQ(o.last_action_reason[ACTION_BUILD], BUILD_FAIL_TARGET_WALL);

        clear_world(w);
        w.food[5 * GRID_W + 6] = 1; w.food_count = 1; w.food_units = 1;
        o = make_org(5, 5); o.heading = 0; o.material = FIXED_ONE;
        organism_act(o, w, build_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], -1);
        CHECK_EQ(o.last_action_reason[ACTION_BUILD], BUILD_FAIL_TARGET_FOOD);

        clear_world(w);
        static Organism pair[2];
        pair[0] = make_org(5, 5); pair[0].heading = 0; pair[0].material = FIXED_ONE;
        pair[1] = make_org(6, 5);
        organism_act(pair[0], w, build_out, pair, 2);
        CHECK_EQ(pair[0].last_action_result[ACTION_BUILD], -1);
        CHECK_EQ(pair[0].last_action_reason[ACTION_BUILD], BUILD_FAIL_TARGET_ORGANISM);

        clear_world(w);
        o = make_org(5, 5); o.heading = 0; o.material = 0;
        organism_act(o, w, build_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], -1);
        CHECK_EQ(o.last_action_reason[ACTION_BUILD], BUILD_FAIL_NO_MATERIAL);

        clear_world(w);
        o = make_org(5, 5); o.heading = 0; o.material = FIXED_ONE;
        w.wall_count = max_walls();
        organism_act(o, w, build_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], -1);
        CHECK_EQ(o.last_action_reason[ACTION_BUILD], BUILD_FAIL_WALL_LIMIT);

        clear_world(w);
        o = make_org(0, 5); o.x = 0; o.heading = FIXED_ONE / 2; o.material = FIXED_ONE;
        organism_act(o, w, build_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_BUILD], -1);
        CHECK_EQ(o.last_action_reason[ACTION_BUILD], BUILD_FAIL_BOUNDS);
    }

    // ---- Action feedback lifecycle: overwrite, decay, no stale events ----
    {
        static World w;
        clear_world(w);
        Organism o = make_org(5, 5);
        o.heading = 0;
        o.energy = from_int(1000);
        fixed eat_out[OUT] = {0, -FIXED_ONE, FIXED_ONE, 0, 0};
        w.food[5 * GRID_W + 5] = 1; w.food_count = 1; w.food_units = 1;
        organism_act(o, w, eat_out, nullptr, 0);
        CHECK_EQ(o.last_action_result[ACTION_EAT], 1);
        CHECK_EQ(o.recent_food_timer, RECENT_EVENT_WINDOW);

        fixed in[IN];
        for (int t = 1; t <= RECENT_EVENT_WINDOW; ++t) {
            fixed no_act[OUT] = {0, -FIXED_ONE, 0, 0, 0};
            organism_act(o, w, no_act, nullptr, 0);
            for (int a = 0; a < ACTION_COUNT; ++a) {
                CHECK_EQ(o.last_action_result[a], 0);
                CHECK_EQ(o.last_action_reason[a], 0);
            }
            CHECK_EQ(o.recent_food_timer, RECENT_EVENT_WINDOW - t);
            CHECK_EQ(o.recent_fail_timer, 0);
            Organism tmp2 = o;
            organism_sense(tmp2, w, in);
            CHECK_EQ(in[IN_ACTION_EAT_RESULT], ACTION_RESULT_NONE);
            CHECK_EQ(in[IN_ACTION_EAT_REASON], ACTION_REASON_NORM[0]);
        }
        CHECK_EQ(o.recent_food_timer, 0);
        Organism tmp3 = o;
        organism_sense(tmp3, w, in);
        CHECK_EQ(in[IN_RECENT_FOOD], 0);

        // Failed attempt sets recent_fail; next clean tick clears last-action
        // result/reason and starts decay, previous failure not accumulated.
        clear_world(w);
        Organism f = make_org(5, 5);
        f.heading = 0; f.energy = from_int(100);
        fixed dig_out[OUT] = {0, -FIXED_ONE, 0, FIXED_ONE, 0};
        organism_act(f, w, dig_out, nullptr, 0);
        CHECK_EQ(f.last_action_result[ACTION_DIG], -1);
        CHECK_EQ(f.recent_fail_timer, RECENT_EVENT_WINDOW);
        fixed no_act[OUT] = {0, -FIXED_ONE, 0, 0, 0};
        organism_act(f, w, no_act, nullptr, 0);
        CHECK_EQ(f.last_action_result[ACTION_DIG], 0);
        CHECK_EQ(f.last_action_reason[ACTION_DIG], 0);
        CHECK_EQ(f.recent_fail_timer, RECENT_EVENT_WINDOW - 1);
        Organism tf = f;
        organism_sense(tf, w, in);
        CHECK_EQ(in[IN_ACTION_DIG_RESULT], ACTION_RESULT_NONE);
        CHECK_EQ(in[IN_RECENT_FAIL], div(from_int(RECENT_EVENT_WINDOW - 1), from_int(RECENT_EVENT_WINDOW)));
    }

    // ---- Occupancy detection: organisms regardless of food ----
    {
        static World w;
        static Organism orgs[2];
        fixed in[IN];
        fixed move_out[OUT] = {0, FIXED_ONE, 0, 0, 0};

        // 1) Other organism in target cell without food.
        clear_world(w);
        orgs[0] = make_org(5, 5); orgs[0].heading = 0; orgs[0].material = FIXED_ONE;
        orgs[1] = make_org(6, 5);
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_FREE], 0);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);
        CHECK_EQ(in[IN_CAN_BUILD], 0); // occupied target is not target_empty
        organism_act(orgs[0], w, move_out, orgs, 2);
        CHECK_EQ(to_int(orgs[0].x), 5);
        CHECK_EQ(to_int(orgs[0].y), 5);
        CHECK_EQ(orgs[0].last_action_result[ACTION_MOVE], -1);
        CHECK_EQ(orgs[0].last_action_reason[ACTION_MOVE], MOVE_FAIL_ORGANISM);

        // 2) Other organism stands on a food cell: must still be detected/blocked.
        clear_world(w);
        w.food[5 * GRID_W + 6] = 3; w.food_count = 1; w.food_units = 3;
        orgs[0] = make_org(5, 5); orgs[0].heading = 0; orgs[0].material = FIXED_ONE;
        orgs[1] = make_org(6, 5);
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_FREE], 0);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);
        CHECK_EQ(in[IN_CAN_BUILD], 0);
        organism_act(orgs[0], w, move_out, orgs, 2);
        CHECK_EQ(to_int(orgs[0].x), 5);
        CHECK_EQ(to_int(orgs[0].y), 5);
        CHECK_EQ(orgs[0].last_action_result[ACTION_MOVE], -1);
        CHECK_EQ(orgs[0].last_action_reason[ACTION_MOVE], MOVE_FAIL_ORGANISM);
        CHECK_EQ(w.food[5 * GRID_W + 6], 3); // food untouched, no eat requested

        // Build must not place a wall into occupied food target.
        clear_world(w);
        w.food[5 * GRID_W + 6] = 3; w.food_count = 1; w.food_units = 3;
        orgs[0] = make_org(5, 5); orgs[0].heading = 0; orgs[0].material = FIXED_ONE;
        orgs[1] = make_org(6, 5);
        fixed build_out[OUT] = {0, -FIXED_ONE, 0, 0, FIXED_ONE};
        organism_act(orgs[0], w, build_out, orgs, 2);
        CHECK_EQ(w.walls[5 * GRID_W + 6], 0);
        CHECK_EQ(orgs[0].last_action_result[ACTION_BUILD], -1);

        // 3) Other organism diagonally in the target cell (heading 45 deg).
        clear_world(w);
        orgs[0] = make_org(5, 5); orgs[0].heading = FIXED_ONE / 8;
        orgs[1] = make_org(6, 6);
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_FREE], 0);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);
        organism_act(orgs[0], w, move_out, orgs, 2);
        CHECK_EQ(to_int(orgs[0].x), 5);
        CHECK_EQ(to_int(orgs[0].y), 5);
        CHECK_EQ(orgs[0].last_action_result[ACTION_MOVE], -1);
        CHECK_EQ(orgs[0].last_action_reason[ACTION_MOVE], MOVE_FAIL_ORGANISM);

        // 4) Food in target cell, but no organism there: free, no false detection.
        clear_world(w);
        w.food[5 * GRID_W + 6] = 2; w.food_count = 1; w.food_units = 2;
        orgs[0] = make_org(5, 5); orgs[0].heading = 0;
        orgs[1] = make_org(20, 20); // far away
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], 0);
        CHECK_EQ(in[IN_AHEAD_FREE], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);
        organism_act(orgs[0], w, move_out, orgs, 2);
        CHECK_EQ(to_int(orgs[0].x), 6);
        CHECK_EQ(to_int(orgs[0].y), 5);
        CHECK_EQ(orgs[0].last_action_result[ACTION_MOVE], 1);

        // 5) Completely free target cell.
        clear_world(w);
        orgs[0] = make_org(5, 5); orgs[0].heading = 0;
        orgs[1] = make_org(20, 20);
        organism_sense(orgs[0], w, in, orgs, 2);
        CHECK_EQ(in[IN_AHEAD_OTHER_ORG], 0);
        CHECK_EQ(in[IN_AHEAD_FREE], FIXED_ONE);
        CHECK_EQ(in[IN_AHEAD_WALL], 0);
        organism_act(orgs[0], w, move_out, orgs, 2);
        CHECK_EQ(to_int(orgs[0].x), 6);
        CHECK_EQ(to_int(orgs[0].y), 5);
        CHECK_EQ(orgs[0].last_action_result[ACTION_MOVE], 1);
    }

    // ---- Bounds / normalization of all new inputs ----
    {
        static World w;
        clear_world(w);
        Plant& p = w.plants[0];
        p.center_x = 5; p.center_y = 5; p.max_radius = 3; p.state = PLANT_MATURE;
        w.food[5 * GRID_W + 5] = 10; w.food_count = 1; w.food_units = 10;
        w.walls[5 * GRID_W + 6] = 1; w.wall_count = 1;
        static Organism orgs[2];
        orgs[0] = make_org(5, 5); orgs[0].heading = 0;
        orgs[0].energy = from_int(1000);
        orgs[0].material = from_int(MAX_MATERIAL);
        orgs[0].last_action_result[ACTION_MOVE] = -1;
        orgs[0].last_action_reason[ACTION_MOVE] = MOVE_FAIL_WALL;
        orgs[0].recent_food_timer = 32;
        orgs[0].recent_fail_timer = 32;
        orgs[1] = make_org(6, 5);
        fixed in[IN];
        organism_sense(orgs[0], w, in, orgs, 2);
        bool bounds_ok = true;
        for (int i = IN_LEGACY_END; i < IN; ++i) {
            if (in[i] < -FIXED_ONE || in[i] > FIXED_ONE) bounds_ok = false;
        }
        CHECK(bounds_ok);
        // Boolean flags are exactly 0 or 1 fixed.
        const int bool_inputs[] = {IN_FOOD_UNDER, IN_AHEAD_FREE, IN_AHEAD_WALL,
            IN_AHEAD_OTHER_ORG, IN_CAN_DIG, IN_CAN_BUILD, IN_OTHER_NEARBY};
        for (int idx : bool_inputs) CHECK(in[idx] == 0 || in[idx] == FIXED_ONE);
        CHECK(in[IN_FOOD_UNDER_STAGE] >= 0 && in[IN_FOOD_UNDER_STAGE] <= FIXED_ONE);
        CHECK(in[IN_FOOD_NEAR_STAGE] >= 0 && in[IN_FOOD_NEAR_STAGE] <= FIXED_ONE);
        CHECK(in[IN_ENERGY_NORM] == FIXED_ONE);
        CHECK(in[IN_RECENT_FOOD] == FIXED_ONE);
        CHECK(in[IN_RECENT_FAIL] == FIXED_ONE);
        CHECK_EQ(in[IN_ACTION_MOVE_RESULT], ACTION_RESULT_FAIL);
        CHECK_EQ(in[IN_ACTION_MOVE_REASON], ACTION_REASON_NORM[MOVE_FAIL_WALL]);
    }

    TEST_SUMMARY();
}
