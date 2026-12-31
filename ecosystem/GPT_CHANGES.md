# GPT_CHANGES — хронология изменений проекта

Формат записей: дата; задача; изменённые файлы; что конкретно изменено;
результат проверки. Новые записи добавляются в конец файла; старые записи
не переписываются и не удаляются. Здесь хранится хронология фактически
внесённых изменений; архитектура, требования, текущее состояние и планы —
в MASTER_PROMPT.md.

## 2026-12-29 — Seed fix, удаление stub-executable, актуализация документации

**Изменённые файлы:**
- `src/sim_visual.cpp` — `sim_init()` теперь вызывает `world_reset(g_sim.world, seed)` вместо жёсткого `1000u`.
- `CMakeLists.txt` — удалена цель `ecosystem` (stub), удалены её зависимости из `dist_populate`/`dist_check`, `DIST_EXES`/`EXE_NAMES` оставлены только для `ecosystem_sim` и `ecosystem_vis`.
- `src/main.cpp` — удалён (неиспользуемый код stub-заглушки).
- `dist/ecosystem.exe` — удалён устаревший артефакт из `dist/` (сам `dist/` генерируется сборкой).
- `MASTER_PROMPT.md` — актуализированы цель, текущее состояние, константы, сенсоры, действия, структура файлов, команды сборки/запуска, ограничения и следующая задача; удалены упоминания удалённого stub-executable; история предыдущих этапов сохранена.
- `GPT_CHANGES.md` — создан этот файл.

**Что конкретно изменено:**
1. Исправлен seed визуальной симуляции: переданный `seed` используется и для генерации мира (`world_reset(seed)`), и для RNG начальной популяции (как и раньше); `Shuffle` через `sim_shuffle()`/`sim_init()` пересоздаёт и мир, и популяцию.
2. Удалён ненужный stub-executable: цель сборки, `src/main.cpp` и старый файл в `dist/`. Оставлены `ecosystem_sim` и `ecosystem_vis`, остальные имена не менялись.
3. Документация приведена к фактическому состоянию v1.0-rc (HID=32, CA 45/15, IN=45, модель C, команды сборки/запуска, ограничения). Алгоритмы мира, RNG, эволюции, collision/turn/speed и визуализация не менялись.

**Результат проверки:**
- Чистая конфигурация и сборка `linux-debug` (`rm -rf build/linux-debug`, `cmake --preset linux-debug`, `cmake --build --preset linux-debug`) — успешно, 0 предупреждений; в сборке только `ecosystem_sim`, `ecosystem_vis` и тестовые бинарники.
- `ctest --test-dir build/linux-debug --output-on-failure` — 7/7 passed.
- Чистая конфигурация и сборка `windows-cross` — успешно; `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- `ecosystem_vis` запущен (`--frames=900 --shot-frame=600 --shot=/tmp/vis_v1rc_seedfix.ppm`) — работает, скриншот создан.
- Seed/Shuffle проверены временным harness на `sim_visual.cpp`:
  - одинаковый seed (123): мир, еда, организмы и геномы идентичны (`same_seed_equal=yes`);
  - разные seed (123 vs 456): мир и популяция различаются (`different_seed_world_diff=yes population_diff=yes`);
  - `Shuffle` (789): мир и популяция изменились (`shuffle_world_diff=yes population_diff=yes`) и совпадают со свежим `sim_init(789)` (`shuffle_matches_fresh_seed=yes`);
  - пиксельное сравнение области карты в скриншотах: одинаковый seed — 0 отличий, разные seed — 98689 отличий.
- Ограничения: ESP32-S3 порт не выполнялся; Windows-exe проверены cross-сборкой/`file`/`objdump`/`dist_check`, не запускались на реальной Windows (wine запрещён). Коммит не создавался (по условию задачи).

## 2026-12-29 — Exploration Memory v1 + Visualization Redesign

**Изменённые файлы:**
- `src/config.h` — `IN = 46` (`static_assert(IN == 46)`), добавлен сенсор exploration_stagnation.
- `src/organism.h`, `src/organism.cpp` — поля `ticks_since_new_cell` (uint8, насыщение 255) и `exploration_events` (uint16); инициализация при reset/рождении; обновление в `step_reward`; `in[45] = min(ticks_since_new_cell, 64) / 64`; счётчик событий инкрементируется при новой для кольцевой истории клетке.
- `src/sim_visual.h`, `src/sim_visual.cpp` — `last_action_flags` (moved/blocked/ate/dug/built), расширенный `RenderView` (heading, food_total, wall_pct, ticks_since_new_cell, stagnation, exploration_events, action flags, selected history ring, brain eta/decay, `w2_genome`).
- `src/render.h`, `src/render.cpp` — полная переработка визуализации: layout по умолчанию 1400×620 / боковая панель 500px, вкладки Overview/Brain, карта с читаемыми стенами/едой/организмами и направлением, выбранный организм с кольцом/ID, трейл и explored-клетки только выбранного (переключатель Show trail, cyan→amber по stagnation), карточка организма (ID/age/energy/food/ticks_since_new/stagnation/events/last actions/brain eta/decay), график avg/max_fit; Brain-схема 46→32→5 с группами входов и значениями, выделением stagnation, hidden-активациями, output-карточками (raw/сигнал/фактическое действие/расхождение), focus по клику на вход/нейрон/выход, +/− связями с толщиной по |w|, top-K для читаемости, dotted genome w2 отдельно от plastic w2, прокруткой; CLI `--tab=brain|overview`; `render_set_initial_tab`.
- `src/layout.h` — `WINDOW_W=1400`, `WINDOW_H=620`, `PANEL_W=500`.
- `src/main_visual.cpp` — минимальный размер окна 1000×520, разбор `--tab=`.
- `tests/test_brain.cpp` — `sizeof(Genome) == 6684`.
- `tests/test_evolution.cpp` — добавлены проверки exploration memory (reset/increment/saturation/events), сенсора stagnation (0/32/64/65/255, диапазон [0,1]), детерминированности одинакового seed; 208/208.
- `MASTER_PROMPT.md` — обновлены IN/Genome, сенсоры, память исследования, описание визуализации, layout, команды, ограничения, история.
- `GPT_CHANGES.md` — эта запись.

**Что конкретно изменено:**
1. Добавлена exploration-память и один сенсор `exploration_stagnation` (IN=46); механика движения, целью dig/build, collision, turn/speed, RNG и правила размножения не менялись. Специальных реакций на stagnation в коде движения нет — только вход MLP.
2. В панели выбранного организма и Brain-вкладке отображаются `ticks_since_new_cell`, `exploration_stagnation` и `exploration_events` (с подписью, что это события по 16-клеточному кольцу, а не уникальные клетки за жизнь).
3. Визуализация мира и мозга переработана согласно требованиям; используются реальные данные `RenderView`, рендер не изменяет состояние симуляции.
4. Обновлены тесты и документация.

**Результат проверки:**
- `cmake --build --preset linux-debug` — успешно, 0 ошибок/предупреждений; `ctest --test-dir build/linux-debug --output-on-failure` — **7/7 passed** (`test_evolution` 208/208, `test_model_c` 54/54, `test_brain` 14/14, `test_world` 21/21).
- `cmake --build --preset windows-cross` — успешно; `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- Скриншоты: `/tmp/vis_explore_final_overview.png` (мир+Overview, выбран организм #3, видны stagnation и действия), `/tmp/vis_explore_final_brain.png` (Brain 46→32→5, группы входов, значения, выходные карточки, связи).
- Harness: `sensor_checked=5 sensor_ok=yes max_events=99` (in[45] совпадает с формулой), `render_readonly=yes` (многократный `render_view()` не меняет состояние симуляции).
- Ограничения: ESP32-S3 порт не выполнялся; Windows-бинарники проверены cross-сборкой/`dist_check`, не запускались на реальной Windows; Brain-схема имеет вертикальную прокрутку при стандартном размере окна. Коммит не создавался.

## 2026-12-29 — Task 9: Local Perception and Food Memory

**Изменённые файлы:**
- `src/organism.h` — `last_food_dx/last_food_dy` заменены на `food_mem_x`, `food_mem_y` (int16) и `food_mem_valid` (uint8).
- `src/organism.cpp` — удалён глобальный поиск ближайшей еды по карте; локальная еда ищется только во время заполнения окна 5×5; `in[3,4]` нормируются на `WINDOW_SIZE`, `in[5]=1/(1+dist)`, `in[42,43]` — пеленг только локальной еды (0 вне окна); обновление/сохранение/очистка памяти в `organism_sense`; `in[7,8]` — пересчитываемый вектор к центру запомненной клетки / GRID_W,GRID_H; поля памяти очищаются в `organism_reset` и при рождении (reproduce/seed founder).
- `src/render.h`, `src/sim_visual.cpp` — в `RenderView` добавлены `brain_food_mem_x/y/valid` (только память организма).
- `src/render.cpp` — обновлены подписи Brain (`local food dx/dy/prox`, `memory food dx/dy`, `local brg sin/cos`), добавлены строка Food memory и локальные сенсоры в карточку организма, фиолетовый diamond/crosshair на карте для запомненной клетки с переключателем `Food memory marker`.
- `tests/test_evolution.cpp` — обновлены относительные пеленги под локальное окно; добавлены тесты локального обнаружения, невидимости еды вне 5×5, направления/расстояния, сохранения памяти, пересчёта вектора при движении, очистки при возврате в пустую клетку, обновления новой едой, очистки при рождении/сбросе, отсутствия глобальной утечки (far food не меняет ни один сенсор), детерминированности.
- `MASTER_PROMPT.md` — обновлены описания сенсоров 3,4,5,7,8,42,43, памяти о еде, визуализации, тестов и статуса.
- `GPT_CHANGES.md` — эта запись.

**Что конкретно изменено:**
1. Глобальный поиск/компас еды удалён полностью; обнаружение еды ограничено существующим окном 5×5; никаких новых входов/нейронов/генома/физики/размножения/визуализации мира, кроме отображения памяти.
2. Память о еде: хранится последняя локально обнаруженная клетка (предпочтительно ближайшая); вне окна сохраняется; при попадании запомненной клетки в окно без еды — очищается; обновляется новой локальной едой; очищается при создании/рождении.
3. `IN=46`, `HID=32`, `OUT=5`, `sizeof(Genome)=6684` не изменились; механика движения/награды/энергии/размножения не менялась.

**Результат проверки:**
- `cmake --build --preset linux-debug` — успешно, 0 ошибок/предупреждений.
- `ctest --test-dir build/linux-debug --output-on-failure` — **7/7 passed**; `test_evolution` **283/283** (включая 12 новых групп проверок локального восприятия/памяти/утечки), `test_model_c` 54/54, `test_brain` 14/14, `test_world` 21/21.
- Headless `ecosystem_sim` 1M тиков (те же исходники, оптимизированная сборка для скорости): avg_fit 29.375→27.224, avg_lifetime_fit 29.797→33.793, pop last20 127.95 (min121 max128), seed_adds 0, stuck 31.82→18.85%, at_food 1.593→1.759%, avg_builds 199.85→303.61, avg_material 1.216→1.149.
- `cmake --build --preset windows-cross` — успешно, `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- Визуальная проверка: `/tmp/vis_local_overview.png` (Food memory: (145,84), локальные сенсоры 0 при отсутствии еды в 5×5, фиолетовый diamond-маркер памяти), `/tmp/vis_local_brain.png` (раздельные подписи local food/memory food/local brg, значения сенсоров, Brain 46→32→5).
- Ограничения: ESP32-S3 не портирован; Windows exe не запускались на реальной Windows (только cross/dist_check); Debug 1M медленный. Коммит не создавался.

## 2026-12-29 — Task 10: Living Plant Ecology

**Изменённые файлы:**
- `src/config.h` — параметры растений: `MAX_PLANTS=40`, `PLANT_MAX_CELLS=64`, `PLANT_MAX_RADIUS=6`, интервалы роста/прорастания/респауна, дистанция reseed, попытки размещения; `FOOD_SPAWN_PERIOD` помечен UNUSED.
- `src/world.h` — `PlantState`, компактная структура `Plant`, массив `plants[MAX_PLANTS]` в `World`, `food_units`, периодические счётчики; объявления `world_update_plants`, `world_food_cell_depleted`; удалены `world_spawn_food`/`world_find_free_cell`.
- `src/world.cpp` — стратифицированное размещение 40 растений по секторам 8×5, непересекающиеся рабочие области, индивидуальные параметры, начальные связные кластеры; рост соседними клетками 8-dir с ограничением радиуса/клеток/стен/FOOD_MAX; состояния SEED/GROWING/MATURE/DEPLETED; очистка памяти клетки при поедании, переход в DEPLETED, задержка, reseed вдали от старого центра, прорастание, детерминированный RNG мира; удалён мгновенный respawn.
- `src/organism.cpp` — при поедании удалены вызовы `world_spawn_food`; обновляются `food_units`/`food_units_consumed`; при обнулении клетки сообщается `world_food_cell_depleted`.
- `src/sim_visual.cpp` — `world_update_plants` вызывается после `tick++` до действий организмов; в `RenderView` переданы состояния/статистика растений и их параметры.
- `src/render.h`, `src/render.cpp` — отображение растений (SEED точка, GROWING подсветка/кольцо, MATURE граница, DEPLETED X), переключатель `Show plants`, компактная статистика растений/food в Overview, легенда; существующая еда/стены/организмы/память не перекрываются.
- `src/main_host.cpp` — вызов `world_update_plants` в едином порядке; CSV-колонки `plant_seedlings, plant_growing, plant_mature, plant_depleted, food_cells, food_units, plant_reseeds, food_cells_grown, food_units_consumed`; периодные счётчики сбрасываются после строки.
- `tests/test_world.cpp` — новые/обновлённые проверки растений (детерминизм размещения, разные seed, сектора, непересечение, кластеры/связность, отсутствие еды в стенах, рост/MATURE/лимиты, поедание/очистка клетки, food_count/food_units, DEPLETED, задержка, reseed в новом месте, прорастание, рост нового кластера, FOOD_MAX/RESOURCE_MAX, одинаковая последовательность роста).
- `tests/test_evolution.cpp`, `tests/test_model_c.cpp`, `tests/test_plasticity.cpp` — обновлены под отсутствие instant respawn и вызов `world_update_plants`; ожидание food_count после съедания последней клетки = 0.
- `CMakeLists.txt` — `test_world` линкует `organism.cpp`, `genome.cpp`, `plasticity.cpp` (для проверки поедания).
- `MASTER_PROMPT.md` — описана растительная экология, состояния, параметры, распространение, обновлённые метрики/визуализация/статус; старые записи истории сохранены.
- `GPT_CHANGES.md` — эта запись.

**Результат проверки:**
- `cmake --build --preset linux-debug` — успешно, 0 ошибок/предупреждений.
- `ctest --test-dir build/linux-debug --output-on-failure` — **7/7 passed**: `test_world` 100/100, `test_evolution` 285/285, `test_model_c` 54/54, `test_brain` 14/14.
- `cmake --build --preset windows-cross` — успешно; `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- Headless 1M (оптимизированная сборка тех же исходников `/tmp/ecosystem_sim_plants_o2`): 500 периодов; avg_fit 24.05→8.93, avg_lifetime_fit 18.64→6.13, pop last20=115.90 (min 8, max 128; births 70772, deaths 71577, seed_adds 748); растения 39–40 активных; `plant_reseeds` суммарно 1561; `food_cells_grown` 85698; `food_units_consumed` 464921; `food_cells` 1946→~875 (без бесконтрольного накопления); финальные строки показывают истощение/рост/появление новых растений; мгновенного возрождения нет.
- Визуальная проверка: `/tmp/vis_plants_early2.png` (40 растений в разных районах, 22 GROWING / 18 MATURE, зелёные кластеры, кольца растущих), `/tmp/vis_plants_late.png` (зрелые кластеры, рост/смена), `/tmp/vis_plants_brain.png` (Brain и карта с растениями). Переключатель Show plants отображается в Overview.
- Ограничения: пищевой баланс в 1M даёт падение avg_fit/снижение food_cells к ~45% старта при сохранении популяции и размножения; параметры не тюнились без отдельной необходимости; ESP32-S3 не портирован; Windows exe не запускались на реальной Windows. Коммит не создавался.

## 2026-12-29 — Task 10.1: Brain Snapshot & Read-Only Visualization

**Изменённые файлы:**
- `src/sim_visual.h` — добавлены `struct BrainSnapshot` (`input[IN]`, `hidden[HID]`, `output[OUT]`, `organism_id`, `tick`, `valid`) и `BrainSnapshot brain_snaps[POP_MAX]` в `SimState` (визуальный runtime; Organism/Genome не изменялись), `last_act_tick`, `last_act_valid`.
- `src/sim_visual.cpp` — сохранение snapshot для каждого организма сразу после `organism_sense()` + `forward_plastic()` и до `organism_act()`; `update_activations()` переписана на чтение snapshot с проверкой индекса, `valid` и совпадения `organism_id` (reused slot защищён); полное удаление `organism_sense()`/`forward_plastic()` из `update_activations()`; очистка Brain-массивов при отсутствии/несовпадении снимка; `sim_select_cell`/`sim_select_clear` сразу загружают снимок выбранного/best без ожидания тика.
- `src/render.h` — в `RenderView` добавлены `brain_snapshot_valid`, `brain_snapshot_tick`.
- `src/render.cpp` — в Brain отображается «Brain snapshot: tick N (read-only, last decision)»; при отсутствии корректного снимка показывается сообщение и старые активации не показываются.
- `tests/test_brain_snapshot.cpp` — новый тест-набор (570 проверок): создание snapshot, совпадение с независимо вычисленными input/hidden/output, id/tick, загрузка при выборе/переключении организма, отсутствие использования старого snapshot в reused slot, очистка при отсутствии снимка, побайтовая неизменность SimState при повторных чтениях RenderView, неизменность мира/организмов/генома/RNG/snapshot при смене выбора (отсутствие повторного sense/forward), детерминизм одинакового seed.
- `CMakeLists.txt` — новая цель/тест `test_brain_snapshot`.
- `MASTER_PROMPT.md`, `GPT_CHANGES.md` — обновлены.

**Результат проверки:**
- `cmake --build --preset linux-debug` — успешно, 0 ошибок/предупреждений.
- `ctest --test-dir build/linux-debug --output-on-failure` — **8/8 passed** (`test_brain_snapshot` 570/570, `test_evolution` 285/285, `test_world` 100/100, `test_model_c` 54/54, остальные без регрессий).
- `grep` по `src/sim_visual.cpp`: `organism_sense`/`forward_plastic` вызываются только в `sim_advance_tick()` (194–195), не в `update_activations()`/визуальном коде.
- Headless-результат 1M тиков (оптимизированная сборка) побайтно совпал с результатом до изменения: sha256 `/tmp/sim_plants.csv` == `/tmp/sim_snapshot_headless.csv` (`590666...f4cf`).
- `cmake --build --preset windows-cross` — успешно; `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- Визуально: `/tmp/vis_snapshot_brain.png` — Brain показывает `Brain snapshot: tick 201 (read-only, last decision)` и реальные сохранённые активации; снимок синхронизирован с симуляцией.
- Ограничения: ESP32-S3 не портирован; Windows exe не запускались на реальной Windows; коммит не создавался.

## 2026-12-29 — Task 10.1/10.2: Brain Snapshot Consistency & Lifecycle Safety

**Изменённые файлы:**
- `src/sim_visual.h` — `BrainSnapshot` расширен `w2_plastic[HID * OUT]`; снимки остаются в визуальном `SimState`, `Organism`/`Genome` не менялись.
- `src/sim_visual.cpp` — сохранение `w2_plastic` сразу после `forward_plastic()` одновременно с input/hidden/output (до `organism_act()`/`update_plasticity()`); `clear_brain_snapshot()` очищает снимок при смерти от энергии/возраста, при успешном размножении в reused slot, для dead-слотов перед `world_seed_minimum` и после `world_reap_dead`; `organism_id` оставлен как дополнительная проверка; `render_view()` берёт `w2_plastic` из валидного snapshot (иначе 0), genome w2/w1 — из Genome.
- `src/render.h`, `src/render.cpp` — Brain snapshot caption/weights работают через сохранённые значения; при отсутствии валидного снимка Brain ничего не показывает.
- `tests/test_brain_snapshot.cpp` — 589/589 проверок: w2_plastic snapshot совпадает с весами до plasticity и отличается от текущих после обновления, смерть (energy/age) инвалидирует snapshot, reproduction в reused slot после старого snapshot не показывает его новому организму (до первого решения снимка нет), read-only повторное чтение, отсутствие sense/forward в выборе.
- `MASTER_PROMPT.md`, `GPT_CHANGES.md` — обновлены.

**Результат проверки:**
- `cmake --build --preset linux-debug` — успешно, 0 ошибок/предупреждений.
- `ctest --test-dir build/linux-debug --output-on-failure` — **8/8 passed** (`test_brain_snapshot` 589/589, остальные без регрессий).
- `grep`: `organism_sense`/`forward_plastic` в `src/sim_visual.cpp` только в `sim_advance_tick()` (199–200), в `update_activations()`/render_view отсутствуют.
- Headless 1M O2 CSV до/после: sha256 совпал побайтно (`5906662386209e46b08141273e1107dcf7c0ec61bfdcef6d39ecbe4ff223f4cf`).
- `cmake --build --preset windows-cross` — успешно; `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- Визуально проверено (`/tmp/vis_snapshot_weights.png`): Brain показывает «Brain snapshot: tick 201 (read-only, last decision)» и сохранённые веса/активации.
- Ограничения: ESP32-S3 не портирован; Windows exe не запускались на реальной Windows; коммит не создавался.

## 2026-12-29 — Task 10.3: Energy-Only Mortality Experiment

**Изменённые файлы:**
- `src/config.h` — добавлен быстрый переключатель эксперимента `ENABLE_AGE_DEATH = false` (true возвращает смерть от MAX_AGE).
- `src/organism.h` — `Organism.age` расширен с `uint16_t` до `uint32_t` (возраст продолжает расти без переполнения; Genome/поведение не менялись).
- `src/main_host.cpp`, `src/sim_visual.cpp` — ветка смерти `age >= MAX_AGE` выполнена под `if (ENABLE_AGE_DEATH && ...)`; смерть от энергии не изменена.
- `tests/test_model_c.cpp` — ручной цикл интеграции также использует `ENABLE_AGE_DEATH`; исправлен warning sign-compare `CHECK_EQ(child.age, 0u)`.
- `tests/test_brain_snapshot.cpp` — проверка смерти по возрасту заменена на проверку: организм с достаточной энергией переживает `MAX_AGE`, возраст растёт, Brain Snapshot остаётся valid; energy death по-прежнему инвалидирует snapshot (593/593).
- `MASTER_PROMPT.md`, `GPT_CHANGES.md` — обновлены.

**Результат проверки:**
- `cmake --build --preset linux-debug` — успешно, 0 ошибок/предупреждений.
- `ctest --test-dir build/linux-debug --output-on-failure` — **8/8 passed** (`test_brain_snapshot` 593/593; `test_model_c` 54/54; `test_evolution` 285/285; `test_world` 100/100; `test_brain` 14/14).
- `cmake --build --preset windows-cross` — успешно; `dist_check: OK (6 files, ecosystem_sim.exe;ecosystem_vis.exe imports verified)`.
- Viewer запущен: `/tmp/vis_energyonly.png` (Brain snapshot отображается корректно).
- Headless 1M O2 до/после (ожидаемо различается):
  - до: sha256 `5906662386209e46b08141273e1107dcf7c0ec61bfdcef6d39ecbe4ff223f4cf`
  - после: sha256 `a6a6876a4b6d23f676b41946fcb5051211800e3e6ba271b7a37ef8c7a408ee38`
  - avg_age L20 1062.67→1949.36 (max avg_age 2717.5→11581.0 — возраст превышает MAX_AGE=5000);
  - avg_fit L20 11.08→22.49; avg_lifetime_fit 6.456→7.430; pop L20 115.9→127.9;
  - seed_adds total 748→191; births 70772→77339; deaths 71577→77467.
- Ограничения: ESP32-S3 не портирован; Windows exe не запускались на реальной Windows; коммит не создавался.

## 2026-12-29 — Task 10.4: Genetic Diversity Comparison (ENABLE_AGE_DEATH true vs false)

**Условия эксперимента:**
- Одинаковый seed/начальные условия/параметры/1,000,000 тиков; отличие только `ENABLE_AGE_DEATH` (ON=true, OFF=false, текущее значение).
- Временный harness `/tmp/diversity_exp.cpp` (не в репозитории) с копией цикла main_host и подсчётом геномного разнообразия по FNV-хэшу ВСЕХ наследуемых полей Genome (w1, b1, w2, b2, eta, decay); для последних 20,000 тиков и финального состояния; параллельно сняты headless CSV для обоих реальных режимов.
- Файлы результатов: `/tmp/headless_age_death_off.csv`, `/tmp/headless_age_death_on.csv`, `/tmp/diversity_off.txt`, `/tmp/diversity_on.txt`.

**Результаты (последние 20,000 тиков / итоговое состояние):**

| Показатель | ENABLE_AGE_DEATH=true (ON) | ENABLE_AGE_DEATH=false (OFF) |
|---|---:|---:|
| Живых организмов (avg last20k / final) | 114.41 / 7 | 126.92 / 127 |
| Уникальных геномов (avg last20k / final) | 107.90 / 7 | 127.00 / 127 |
| Доля самого частого генома (avg / final) | 0.0224 / 0.1429 | 0.0079 / 0.0079 |
| Генотипов с >1 организмом (avg / final) | 0.00 / 0 | 0.00 / 0 |
| Генотипов, давших потомство (last20k / full) | 260 / 10803 | 187 / 9685 |
| Средний возраст (last20k / final) | 996.19 / 1146.57 | 1959.81 / 3065.46 |
| Средний fitness (last20k / final) | 9.903 / 0.143 | 24.195 / 35.780 |
| Рождений / смертей (last20k) | 1619 / 1746 | 1539 / 1539 |
| Рождений / смертей (full) | 70772 / 71577 | 77339 / 77467 |
| seed_adds (full) | 748 | 191 |

- Динамика (каждые 50k тиков): оба режима большую часть времени держат 127–128 уникальных геномов; ON: 123@350k, 92@400k, 8@750k, 7@1M; OFF: 8@150k, 8@500k, 8@650k, 127@1M. При обвалах популяции доля самого частого генома растёт обратно пропорционально числу выживших (напр. 0.125 при 8, 0.1429 при 7).
- Вывод: в последних 20k тиков и в финальном состоянии при отключённой возрастной смерти разнообразие ниже (avg unique 107.9 vs 127.0, top share 2.24% vs 0.79%, финал 7 vs 127). При этом почти на всей траектории уникальность близка к 1 геном на организм; генотипов, представленных >1 организмом, не наблюдалось (высокая скорость мутаций), т.е. снижение связано с поздними обвалами популяции, а не с доминированием одного клона.
- Примечание: финальное число реально живых организмов по массиву organics — 7 (OFF 127); CSV-колонка `pop` в последней строке показывает 8/128 из-за существующего счётчика `w.pop_count`.

**Проверки:**
- CSV обоих режимов воспроизводимы побайтно при повторном запуске:
  - OFF sha256 `a6a687...ee38` (x2 совпал); ON sha256 `590666...f4cf` (x2 совпал).
- `/tmp/diversity_exp off` повторный запуск побайтно совпал (`diversity_off_reproducible=yes`).
- Существующие тесты: 8/8 passed (из текущей сборки после Task 10.3; механика в 10.4 не менялась).
- Коммит не создавался.

## 2026-12-29 — Task 10.5: Population Stability & Age Mortality Experiment

**Часть 1 — причина и исправление pop_count:**
- Причина: `World.next_id` (`uint16_t`) переполнялся через 65535 рождений и присваивал новому организму `id=0`; `0` используется как sentinel пустого/уже обработанного слота (`world_reap_dead` уменьшает `pop_count` только при `id != 0`), поэтому живые организмы с `id=0` не уменьшали счётчик при смерти — появлялось расхождение `pop_count` на +1.
- Исправление: `world_alloc_organism_id(World&)` в `src/world.h` (не допускает выдачу id=0 при uint16-переполнении); используется в `organism_reset`, `organism_try_reproduce`, `seed_one_founder`. Механика рождения/смерти/размножения не изменялась.
- Тест: в `tests/test_model_c.cpp` добавлены проверки на wrap `next_id=65535/0` для seed_minimum и reproduction + death/reap, `pop_count == world_count_pop`; в 100k интеграции добавлена проверка соответствия. `test_model_c` 69/69.
- В трёх прогонах по 1M тиков `mismatch_ticks=0`.

**Часть 2 — AGE_DEATH_MODE:**
- `src/config.h`: `AGE_DEATH_MODE` (default 1): `0` → `MAX_AGE=5000`, age death ON; `1` → age death OFF (energy-only); `2` → `MAX_AGE=20000`, age death ON. `MAX_AGE = (AGE_DEATH_MODE==2)?20000:5000`; `ENABLE_AGE_DEATH = (AGE_DEATH_MODE != 1)`.
- `src/main_host.cpp`, `src/sim_visual.cpp`, `tests/test_model_c.cpp` используют `ENABLE_AGE_DEATH && age >= MAX_AGE`; `Organism.age` uint32 (из Task 10.3).

**Эксперимент (seed мира 1000, RNG 12345, 1M тиков; O2; только режим отличается):**

| Показатель | mode 1 (energy-only) | mode 0 (age death 5000) | mode 2 (age death 20000) |
|---|---:|---:|---:|
| final alive / pop_count | 128 / 128 | 128 / 128 | 127 / 127 |
| avg_age all ticks | 2546.33 | 1037.90 | 1725.40 |
| max age seen | 114407 | 4999 | 19999 |
| final avg_fit | 19.109 | 15.000 | 15.402 |
| avg_lifetime_fit | 7.259 | 6.655 | 7.079 |
| avg death age | 1565.68 | 1438.53 | 1543.54 |
| births / deaths total | 77795 / 77922 | 71432 / 72092 | 72335 / 72759 |
| energy deaths / age deaths | 77922 / 0 | 70134 / 1958 | 72569 / 190 |
| seed_adds total | 191 | 724 | 487 |
| final unique genomes | 128 | 128 | 127 |
| final top genome fraction | 0.00781 | 0.00781 | 0.00787 |
| genotypes with >1 organism (final) | 0 | 0 | 0 |
| min population / tick | 8 @ 53178 | 8 @ 55863 | 8 @ 31235 |
| raw crash intervals (>50% drop vs prev period max, 2000-tick interval) | 13 | 92 | 52 |
| coalesced crash episodes (gap ≤10k) | 4 | 27 | 12 |

- Полные таблицы обвалов: `/tmp/crashes_mode{0,1,2}.csv` (каждый интервал: tick, before, after, births, deaths, energy_deaths, age_deaths, avg_age_dead) и сгруппированные эпизоды `/tmp/crash_episodes_mode{0,1,2}.csv` (27/4/12 эпизодов). В каждом обвале подавляющее большинство смертей — энергетические; например mode0 за весь прогон 70134 energy vs 1958 age deaths, mode2 72569 vs190; mode1 77922 energy/0 age.
- Динамика: `/tmp/periods_mode{0,1,2}.csv` (500 периодов: alive, pop_count, births, deaths, energy_deaths, age_deaths, avg_age, avg_fit, avg_lifetime_fit, seed_adds, unique_genomes, top_frac, ...); графики 4 панели (population, births/deaths, avg age, unique genomes) — `/tmp/task105_dynamics.svg`.
- Воспроизводимость: каждый режим дважды дал идентичный SHA-256:
  - mode0 `91ecd32c2b95858c3b209c49e2d6abafd8b728599b1dcc1e05956e87ed599da5`
  - mode1 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2`
  - mode2 `b5d64a947860f4c3477004744552210654d776b7a2c03ea387844fa08603bf9e`
- Вывод: наиболее устойчив режим **1 (energy-only)**: средняя численность 122.4/128 против 103.1 (mode0) и 112.4 (mode2), меньше всего обвалов (13 raw / 4 эпизода). Обвалы связаны в первую очередь с недостатком энергии, а не с возрастом (доля age deaths 2.7% в mode0 и 0.26% в mode2). Увеличение MAX_AGE до 20000 помогает частично (52 raw /12 эпизодов, avg alive 112.4), но хуже отключения возрастной смерти. Признаков генетического вырождения нет: почти всегда 1 уникальный геном на организм, multi=0, top fraction ~0.78% в норме и растёт только при обвалах из-за малого числа выживших.
- Тесты: ctest 8/8 passed; Linux build 0 warnings; Windows cross-build + dist_check OK (6 files).

**Изменённые файлы:** `src/config.h`, `src/world.h`, `src/organism.cpp`, `tests/test_model_c.cpp`, `MASTER_PROMPT.md`, `GPT_CHANGES.md`; временные harness/графики/CSV в `/tmp` (не в репозитории). Коммит не создавался.

## 2026-12-29 — Task 10.6: Energy Economy & Population Crash Diagnostics

Диагностическая задача без изменения механики симуляции. Временный harness `/tmp/task106_diag.cpp` (та же логика main_host, AGE_DEATH_MODE=1, seed мира 1000, RNG 12345, 1M тиков) собирал статистику каждые 1000 тиков и детализацию вокруг обвалов (±10 000 тиков); файлы в `/tmp`:
- `/tmp/task106_energy_stats_1000.csv` — 1000 строк агрегатов (SHA-256 `7dc29dcde690d87536f0fe59b56b7023569bc243f7d5edaba74f5b1e1bc031c4`);
- `/tmp/task106_crashes.csv` — 13 обвалов (SHA-256 `688f8ba2c54a91e4b0ebab61285ee0e38483e90f196769ddad48f4336ac05f51`);
- `/tmp/task106_crash_details.csv` — объединённые окна ±10k (SHA-256 `5a1b218f409dd91cb16e552f532292416cd85e99f54a7e34aedd5c2ec642a093`) и отдельные `/tmp/task106_crash_01..13.csv`;
- `/tmp/task106_dynamics.svg` — 4 панели на общей шкале: population, energy (mean/median), food (mature/total units), mortality/births.

Проверки: mismatch_ticks=0 (pop_count==alive на всех тиках); headless `ecosystem_sim` O2 SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` совпал с эталоном TASK 10.5; повторный запуск harness дал побайтно идентичные SHA всех трёх CSV; `ctest` 8/8 passed; механика/энергетика/растения/etc не менялись; коммит не создавался.

Основные выводы:
- Энергия падает до/вместе с обвалом: у 10/13 обвалов mean_energy ниже, чем за 10k тиков до; в показательном эпизоде #7 (tick149987) meanE 121.3 на144k → 65.7 на148k → 36.5 на149k → обвал до 8 на150k; доля <10%max выросла до94%, <50%max 99%.
- Обвалы не связаны с глобальным истощением зрелой еды: mature_food_units обычно 2952–5756 (mean за прогон 3544), но orgs_near_mature_food у обвалов 0–1, среднее расстояние до ближайшей зрелой еды 15–36 клеток; корреляция deaths с mature_food_units слабая (-0.14).
- Смерти почти полностью энергетические: mode1 age deaths=0; средняя энергия перед смертью в интервалах 0.000–0.064 (mean ~0.046), т.е. организмы гибнут на нулевой энергии; средний возраст погибших ~1000–5300.
- Без еды интервал ≥1000 тиков были в среднем 27.1 из ~122 живых (98.6% интервалов >0); но рядом со зрелой едой среди них лишь 0.48 в среднем (max 6; 36.9% интервалов >0). Главная проблема — пространственная недоступность/локальное поведение/поиск, а не отсутствие еды в мире.
- Растения: в среднем mature 37.1/40, growing 2.24, seedlings 0.11, depleted 0.51; новый рост клеток 101/1000 тиков против потребления 555 единиц/1000; общий запас зрелой еды снизился с 10570 до 2292 units, но в моменты обвалов оставался высоким; локально рядом с организмами еды не было.
- После обвала энергия выживших восстанавливается (в эпизоде #7 средняя энергия 8 выживших 19.8→59.6→42.5→51.2…, популяция восстанавливается к159k до128 при появлении еды рядом: orgs_near 0→28→19, avg_dist 36→4.3→9.1).
- Наиболее показательный эпизод #7: /tmp/task106_crash_07.csv (140000–160000).

## 2026-12-29 — Task 10.7: Food Search Behavior Diagnostics

Диагностика без изменения Simulation Core/нейросети/генетики/экологии/энергетики. Временный harness `/tmp/task107_diag.cpp` (AGE_DEATH_MODE=1, seed мира 1000, RNG 12345, 1M тиков; вызывает sense/forward ровно один раз на организм-тик в основном цикле; использует те же фактические in/out для диагностики, без повторных вызовов и без изменения весов).

**Результаты (файлы в /tmp):**
- `/tmp/task107_behavior_stats_1000.csv` — агрегаты каждые 1000 тиков (interactions, movement, starvation, situations, mean sensors/actions); SHA-256 `86c622b48511baa957168b3bb1b21a26ccf564d7f5468287b4b9f9a3a66f871d`.
- `/tmp/task107_groups.csv` — группы `died_energy` / `survived` / `reproduced`; SHA `806945f3e32dddb6434149343fb8b5668153bc64b984b8da024f47b02b74d38b`.
- `/tmp/task107_situations.csv` — ситуации A (mature food в 5×5) / B (≤10 клеток) / C (>10) для all и crash7_140k_160k; SHA `b9fdd4ccdec92a118d79c538486d866fb32f3d29f99475e6713b96cc146ba2e3`.
- `/tmp/task107_crashes.csv` — 13 обвалов; `/tmp/task107_crash_behavior.csv` + `/tmp/task107_crash_01..13_behavior.csv` — окна ±10k с поведением/нейро-агрегатами; `/tmp/task107_crash_behavior_summary.csv` — сводка по обвалам.
- `/tmp/task107_crash7_neural_100.csv` — 200 строк (140100–160000, шаг 100) со средними всех 46 входов и 5 выходов для crash7; `/tmp/task107_crash7_samples_100.csv` — 15464 строк individual samples (все живые на каждом 100-м тике в окне crash7); `/tmp/task107_sequences_crash7.csv` — 4 показательные последовательности (long_visible_no_eat, eater_pre_crash, survivor_post_crash, long_survivor_pre_crash).
- `/tmp/task107_dynamics.svg` (6 панелей: population, attempts, interactions, movement, starvation, situations) и `/tmp/task107_crash7_detail.svg` (4 панели по crash7).

**Ключевые числа:** 122,274,316 alive-ticks; eat attempts 59,580,662 (487.27/1000 ticks, 48.7%); successes 554,964 (4.54/1000, 0.454%); success/attempt 0.93%; видимая еда в 5×5 — 9,693,495 ticks (7.93%); контакт с едой на клетке — 1,055,446 (0.863%); near mature food — 9,180,376 (7.51%), из них без поедания 8,670,659 (94.45% near ticks); success/food-contact = 52.6%, success/visible = 5.7%; движение: distance 145.04 клеток/1000, turns 999.24/1000, turns-without-movement 826.42/1000, moving-without-eating 171.26/1000, repeat entries 37.25/1000; mature-food distance mean 15.11 клеток (median 14.02); ситуации A/B/C — 7.42%/29.66%/62.92% organism-samples.
**Группы:** died_energy (77922 организмов): success_rate 0.93%, 4.53 successes/1000, distance 145.0/1000, mean max no-eat 1162.6; survived (128): 2.49%, 12.51/1000, distance 163.2, max no-eat 856.8; reproduced (9708): 1.87%, 9.31/1000, distance147.0, max no-eat1801.2 (overlap with died/survived). Доля тиков с видимой едой: 79.3/1000 (7.9%).
**Поведение:** в crash7 samples (15464): visible food 9.28%, near mature 8.25%; из 1370 пар 100-тик шагов с видимой едой только 85 (6.2%) приблизились к ней, 1129 (82.4%) удалились; знак turn (out0) совпал со знаком sin θ_food-heading (in42) в 48.7% (случайность), corr(out0,in42) ~ -0.008; speed0 43.2% сэмплов, moved>0 17.8%, turns 99.7%; в ситуациях A/B/C success_rate 3.89%/1.96%/0.85%, distance 85/98/105 клеток за интервал, turns 543/633/730.
**Выводы:** локальные сенсоры видят еду (proximity/visible, success rate выше в A в ~4.5× чем C), но организмы не рулят к ней (turn vs bearing ~50/50, только 6% шагов к еде), много вращения на месте (83% смен направления без движения, 43% speed=0) и низкая конверсия попыток есть (0.93%). Наиболее вероятные ограничения — пространственное распределение еды (62.9% samples C, среднее расстояние ~15 клеток при зрении 5×5) и управление движением; сенсоры не слепы локально, а память/поворот не обеспечивают наведение. Показательный факт: последовательность `long_visible_no_eat` (slot1/id10298, 157300–159700, 25 samples): еда видна и рядом с mature-растением все 25 сэмплов, но 0 поеданий, 2 попытки, суммарное перемещение 0.11 клетки, энергия 97.1→2.8.

**Проверки:** `mismatch_ticks=0`; `births=77795 deaths=77922 energy_deaths=77922 age_deaths=0 seed_adds=191 final_alive=128 final_pop_count=128`; headless CSV `/tmp/headless_task107.csv` SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` совпал с эталоном TASK 10.5 `/tmp/headless_mode1.csv`; повторный запуск harness дал побайтно идентичные SHA всех диагностических CSV; `ctest` 8/8 passed; код проекта не менялся (только этот файл). Коммит не создавался.

## 2026-12-29 — Task 10.8: Locomotion Control Investigation

Диагностика без изменения основного кода симуляции; экспериментальный вариант собран из временной копии `/tmp/task108_exp_src`; в репозитории изменён только `GPT_CHANGES.md`. Временный harness `/tmp/task108_diag.cpp` (AGE_DEATH_MODE=1, seed мира 1000, RNG 12345, 1M тиков) собирал out[0..4], heading до/после, speed, перемещение, причины отсутствия движения, состояние, сенсоры/пеленг и расстояния; 122 176 сэмплов по1000 тиков. Файлы:
- `/tmp/task108_base_summary.txt`, `/tmp/task108_base_reasons_1000.csv`, `/tmp/task108_base_output_samples_1000.csv`, `/tmp/task108_base_output_stats.csv`, `/tmp/task108_base_correlations.csv`;
- `/tmp/headless_task108_base.csv` — SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` (совпал с эталоном TASK 10.5).

**Найденные причины (механика organism_act):**
1. Heading обновляется безусловно до проверки speed/действий: `turn=clamp(out0*0.1,±0.05); heading+=turn`; даже если `speed=0` (33.98% тиков), выполняется dig/build (28.84% тиков, эти ветки идут раньше движения и отменяют его) или движение заблокировано стеной/организмом (19.90%). Итого `turned=99.924%`, `turned_no_move=82.642%` = no_request 33.971% + other_action 28.840% + blocked 19.830%. `moved` только17.283% тиков; `speed0=48.332%`, `speed1=48.371%`, промежуточная скорость3.30%.
2. Выходы сети почти полностью насыщены: для out0..out4 |out|>10 в 94.34–94.36% организм-тиков, |out|>0.5 в 96–97%; min/max ±32768, median≈0, mean≈0, std≈18350; знаки примерно 50/50. Из-за порогов turn насыщается в 96.11% тиков (средний |turn|=0.04853 при max0.05), speed — в 0/1 (96.70%); dig/build положительны ~50% и при подходящей клетке перехватывают движение (dig_and_turn 14.45%, build_and_turn 14.39% тиков).
3. Связи с движением/едой: corr(out1,moved)=0.375; corr(out2,ate_visible)=0.056; corr(out3,dug)=0.363; corr(out4,built)=0.363; corr(out0,turned)=0 (turned почти всегда1); corr(in42,out0)=−0.00011 (−0.00039 при видимой еде), совпадение знака поворота с пеленгом 50.04% — руление отсутствует. Еда и движение совместимы: eat_and_move=192250 тиков (0.157%), eat_attempt_and_move=10.31M (8.43%); eat-ветка не блокирует движение. `mean_ticks_since_meal=820.075`.

**Минимальная экспериментальная модификация (ровно одна):** не менять heading, если `speed<=0`:
```cpp
fixed speed = clamp_fixed(add(out[1], SPEED_BIAS), 0, FIXED_ONE);
if (speed > 0) {
    fixed turn = clamp_fixed(mul(out[0], TURN_SCALE), -MAX_TURN_PER_TICK, MAX_TURN_PER_TICK);
    o.heading = (uint32_t(o.heading) + uint32_t(turn)) & 0xFFFFu;
}
```
Собрано в `/tmp/task108_exp_src` (Organism/Genome/сеть/сенсоры/экология не менялись). Результаты сравнения (seed/RNG/1M одинаковые):

| Показатель | BASE | EXP (turn only if speed>0) |
|---|---:|---:|
| Средняя численность (avg_pop, headless) | **122.40** | 47.11 |
| Обвалов (raw, >50% от prev period max) | **13** | 114 |
| Среднее перемещение (клеток/1000 organism-ticks) | **145.04** | 100.29 |
| Доля смен направления без перемещения (от всех тиков / от turns) | 82.642% / **82.70%** | 42.508% / 73.57% |
| Успешность поедания (eats/attempts) | **0.931%** | 0.792% |
| Успешных поеданий на 1000 organism-ticks | **4.539** | 3.22 |
| Среднее время без еды (ticks since meal) | 820.08 | 634.73 |
| Средний fitness (avg по 500 периодам) | **26.843** | 6.072 |
| Lifetime fitness (avg по 500 периодам) | **7.358** | 2.905 |
| final_alive / pop_count | 128 / 128 | 8 / 8 |
| births / deaths / seed_adds | 77795 / 77922 / 191 | 29097 / 31891 / 2738 |

- EXP: `/tmp/task108_exp_summary.txt`, `/tmp/task108_exp_reasons_1000.csv`, `/tmp/task108_exp_output_samples_1000.csv`, `/tmp/task108_exp_output_stats.csv`, `/tmp/task108_exp_correlations.csv`, `/tmp/headless_task108_exp.csv` (SHA-256 `3b3304293745123d4178e84e971ad4bb9e9b05785011142ec9f5e5ace3db857c`, повторный запуск совпал).
- EXP уменьшил число смен направления без перемещения, но ухудшил перемещение, поедание, fitness и устойчивость популяции (114 обвалов, средняя популяция 47.1, финал 8). Гипотеза «вреден сам поворот при speed=0» не подтвердилась как улучшение; модификация **не принята**.
- Проверки: base diagnostic totals совпадают с headless (`births=77795 deaths=77922 seed_adds=191 final_alive=128 pop_count=128 mismatch_ticks=0`); base/exp headless CSV побайтно воспроизводимы; `ctest` 8/8 passed (код репозитория не изменялся); коммит не создавался.

## 2026-12-29 — Task 10.9A.1: Neural Forward & Plasticity Numeric Diagnostics

Диагностика без изменения механики/кода репозитория: временная копия `/tmp/task109_src` (добавлены `neural_diag.h/.cpp` и хуки в `brain.cpp`, `plasticity.cpp`, `main_host.cpp`; бинарник `/tmp/task109_diag`), прогон AGE_DEATH_MODE=1, seed мира 1000, RNG 12345, 1M тиков. Результат: `/workspaces/the_colony/ecosystem/neural_numeric_diagnostics.csv` (500 строк + заголовок, 288 колонок) — SHA-256 `7e3c4903e423dea506499d5390101342ca94dde195594d606e0cd439b804cf93`, два запуска побайтно совпали (`/tmp/neural_numeric_diagnostics_run1.csv`, `run2.csv`); итоговый файл также `/tmp/neural_numeric_diagnostics_final.csv`. Основной headless CSV `/tmp/task109_diag_main.csv` — SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` совпал с эталоном TASK 10.5 `/tmp/task109_baseline.csv`; время diagnostic-прогона ~7m34s. Важно: в первой версии диагностики была ошибка двойного деления mean_abs (`*/65536` в аккумуляторе + в `crawlq`); исправлено в `/tmp/task109_src/neural_diag.h/.cpp`, после чего raw-колонки mean_abs содержат средние в raw Q16.16, q16-колонки — через `to_float`. `ctest --test-dir build/linux-debug --output-on-failure` — 8/8 passed (82.09 с). Код проекта не менялся; коммит не создавался.

**Объёмы:** organism-ticks 122,274,316; hidden evaluations 3,912,778,112 (≈180.0 млрд умножений/сложений на скрытом слое); plasticity/weight updates 19,563,890,560 (160 на организм-тик).

**Hidden-слой:** pre-activation raw min/max `-2,147,483,646 … +2,147,483,647` (Q16 `-32768.0 … +32768.0`), т.е. прямое насыщение Int32; mean abs raw 794,423,265.92 (Q16 **12121.94**); отрицательных 49.94%, положительных 50.06%; |pre|>1 95.99%, >10 94.25%, >100 93.68%, >1000 **89.32%**. После ReLU: min 0, max `+2,147,483,647` (Q16 `0 … +32768.0`); >1 48.01%, >10 47.13%, >100 46.84%, >1000 **44.66%**.

**Выходной слой (5 выходов, по 122,274,316 evaluations):** значения у всех выходов практически в тех же экстремумах — raw min около `-2,147,483,562…-2,147,483,634`, max около `+2,147,483,565…+2,147,483,635` (Q16 около `-32768.0 … +32768.0`); mean abs raw 1.0105–1.0106 млрд (Q16 **15418.2–15420.7**); |out|>0.5 96.1–96.7%, >1 95.2–95.5%, >10 ~94.34–94.36%, >100 ~93.94%, >1000 **91.28–91.29%**; счётчики near INT_MIN/INT_MAX суммарно за 500 интервалов: 1,724–1,781 у каждого края для каждого выхода.

**Plasticity/eligibility:** eligibility max raw `-2,147,483,648 … +2,147,483,647` (Q16 `-32768 … +32768`), mean abs raw 954,631,391.07 (Q16 **14566.52**); |elig|>1 **97.08%**, >10 95.16%, >100 94.02%, >1000 **91.09%**. contrib min/max raw `-2,147,483,648 … +2,147,483,647` (Q16 `-32768 … +32768`); delta min/max raw `-112,582,706 … +112,640,952` (Q16 **-1717.88 … +1718.76**) — огромные, но Int32 их не переполняет. w2_plastic before min/max Q16 `-3.4549 … +3.4119` (стартовые значения генома могут быть >3), after — строго в пределах `-3.0 … +3.0`; mean abs Q16 2.1450 (before) → 2.1461 (after); `w2_clip_count` = 9,536,861,541 (**48.747%** всех обновлений весов упираются в WEIGHT_CLIP=3.0).

**Overflow-счётчики (сумма за 500 интервалов):** hidden_mul 222,361,734 (~0.12% из ~180.0 млрд), hidden_add 632,395,749 (~0.35%); output_mul 3,324,652,242 (**17.0%** из 19.56 млрд), output_add 1,874,304,134 (**9.58%**); contrib_mul 9,207,643,859 (**47.1%** из 19.56 млрд), elig_add 2,044,617,922 (10.45%); delta overflow 0; weight_add overflow 0. Чрезмерные значения возникают уже на pre-activation скрытого слоя (сумма input×w1), затем многократно усиливаются на выходах (hidden×w2) и в eligibility/contrib; до переполнения Int32 на delta/weight_add дело не доходит из-за доминирующего клиппинга весов.

**Genome по возрастным группам (org-samples: age0 34,970; age1 19,702; age2 5,126; age3 1,401):**
| Группа | w1 maxabs / meanabs Q16 | b1 maxabs / meanabs Q16 | w2 maxabs / meanabs Q16 | b2 maxabs / meanabs Q16 | eta meanabs Q16 | decay meanabs Q16 |
|---|---:|---:|---:|---:|---:|---:|
| age0 (<1000) | 4.4215 / 0.3877 | 2.7308 / 0.4255 | 3.2785 / 0.4050 | 2.1677 / 0.4290 | 0.02539 | 0.9389 |
| age1 (1000–4999) | 4.1520 / 0.3865 | 2.7085 / 0.4258 | 3.2605 / 0.4039 | 2.0604 / 0.4345 | 0.02501 | 0.9383 |
| age2 (5000–19999) | 3.8174 / 0.3481 | 2.5413 / 0.3849 | 3.0055 / 0.3660 | 1.8582 / 0.3923 | 0.02365 | 0.9437 |
| age3 (≥20000) | 2.9970 / 0.2944 | 2.1425 / 0.3338 | 2.5440 / 0.3121 | 1.5917 / 0.3261 | 0.02350 | 0.9497 |

Наибольшие экстремумы весов/смещений — у самой молодой группы age0 (w1 maxabs 4.42, b1 2.73, w2 3.28, b2 2.17 Q16; eta meanabs 0.02539 там же); meanabs b1/b2 чуть выше в age1 (0.4258/0.4345), но в целом с возрастом разброс и средние |веса| снижаются; decay meanabs максимален у age3 (0.9497) — старые геномы имеют более высокий decay. Глобальные диапазоны eta (`0.002 … 0.05`) и decay (`0.85001 … 0.99499`) одинаковы во всех возрастных группах.

**Вывод:** численная картина показывает, что сеть работает далеко за пределами линейного диапазона Q16.16: уже скрытые pre-activation почти всегда (89% >1000 Q16) огромны и часто переполняют Int32 (hidden_add/mul сотни миллионов), выходы насыщены (~91% >1000 Q16) с переполнениями output_mul 17%/output_add 9.6%, eligibility (91% >1000 Q16) и contrib переполняются в 47% умножений; при этом delta/weight_add не переполняются, а вес почти в половине обновлений (48.75%) клиппится к ±3.0. Это главный численный кандидат на объяснение насыщенных выходов и отсутствия управляемого поведения; диагностика воспроизводима, baseline поведения не изменён.

## 2026-12-29 — Task 10.9A.2: Neural Input Contribution Diagnostics

Диагностика без изменения основного кода/механики: временная копия `/tmp/task1010_src` (добавлены `input_diag.h/.cpp`, хук только в `main_host.cpp` после `forward_plastic`; `brain.cpp`, `genome.cpp`, `plasticity.cpp` не изменялись), бинарник `/tmp/task1010_diag`. Прогон AGE_DEATH_MODE=1, world seed 1000, RNG 12345, 1M тиков, интервал CSV 2000 тиков (500 строк + заголовок, 574 колонки). Результат: `/workspaces/the_colony/ecosystem/neural_input_contribution_diagnostics.csv` — SHA-256 `54c7339439b0bd89ddd16b7c01a603ef5edf22b0f40e927f033b4ca9bfe6ead6`; два прогона побайтно совпали (`/tmp/neural_input_contribution_diagnostics_run1.csv`, `run2.csv`). Время прогонов ~7m12s и ~7m11s. Baseline headless CSV `/tmp/task1010_diag_main_run1.csv` и `run2.csv` — оба SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` (эталон TASK 10.5 сохранён). `ctest --test-dir build/linux-debug --output-on-failure` — 8/8 passed (82.17 с). Код проекта не менялся; в репозитории только новый CSV и этот файл; коммит не создавался.

**Определения:** для каждого hidden j считался `contribution = mul(in[i], genome.w1[i*HID+j])`; G0 `in[0..33]`, G1 `in[34..38]` (prev_out), G2 `in[39..45]`. Overflow умножения — если `(int64(in)*int64(w1))>>16` вне Int32. Победитель hidden pre-activation — группа с максимальной суммой `|contribution|` для этого j (при равенстве — более ранняя группа). Возрастные группы — как в коде Task 10.9A.1: age0 <1000, age1 1000–4999, age2 5000–19999, age3 ≥20000. `prev_out` взят из фактических входов `in[34..38]`; «вне [-1,+1]» — строго `< -1` или `> +1`; считалась доля organism-ticks (org_ticks), у которых хотя бы один из 5 prev_out вне диапазона. Корреляции — Pearson по organism-ticks между `max_k |prev_out[k]|` и `max_j |pre_j|`, а также между `mean_k |prev_out[k]|` и `mean_j |pre_j|` (взвешенные по org_ticks средние по 500 интервалам).

**Контроль полноты:** organism-ticks `122 274 316`, hidden evaluations `3 912 778 112` — совпадают с Task 10.9A.1; сумма wins по G0/G1/G2 = hidden evaluations; сумма overflow умножения = `222 361 734` — ровно `ov_hidden_mul` из Task 10.9A.1.

**Вклады групп за весь прогон (raw Q16.16; q16 = raw/65536):**
| Группа | sum_abs_raw | sum_abs (Q16) | Доля sum_abs | max_abs_raw / Q16 | signed_sum_raw | overflow_mul | wins / % hidden |
|---|---:|---:|---:|---:|---:|---:|---:|
| G0 (in0..33) | 1 096 986 387 398 159 | 16 738 683 889.74 | **0.015007%** | 3 721 934 / 56.7922 | −19 147 439 849 565 | 0 | 195 783 770 / **5.0037%** |
| G1 (prev_out 34..38) | 7 308 587 815 558 757 386 | 111 520 199 822 368.73 | **99.982021%** | 2 147 483 648 / **32768.0** | +168 925 587 302 630 | **222 361 734** | 3 710 376 443 / **94.8272%** |
| G2 (in39..45) | 217 269 464 653 709 | 3 315 268 930.87 | **0.002972%** | 221 959 / 3.3868 | −1 630 675 482 553 | 0 | 6 617 899 / **0.1691%** |

Итог: абсолютный вклад почти полностью определяется G1 (`prev_out` feedback): 99.982% суммы |contribution|, 94.83% побед по hidden pre-activation и все 222 361 734 переполнения умножения. G0 даёт лишь 0.015%, G2 — 0.003%; у G1 max |contribution| достигает 2^31 (Q16 32768.0).

**Возрастные группы:**
| Группа | org_ticks | G0 / G1 / G2 share_abs % | G0 / G1 / G2 wins % | G1 overflow_mul | G1 max_abs Q16 |
|---|---:|---|---|---:|---:|
| age0 (<1000) | 69 922 184 | 0.013694 / 99.983316 / 0.002990 | 7.5027 / 92.2552 / 0.2421 | 132 179 292 | 32768.0 |
| age1 (1000–4999) | 39 262 174 | 0.014873 / 99.982208 / 0.002919 | 2.2134 / 97.6910 / 0.0956 | 73 451 551 | 32768.0 |
| age2 (5000–19999) | 10 269 638 | 0.021084 / 99.975877 / 0.003039 | 0.0305 / 99.9695 / 0.0000 | 14 545 264 | 32767.999756 |
| age3 (≥20000) | 2 820 320 | 0.031433 / 99.965470 / 0.003097 | 0.0000 / 100.0000 / 0.0000 | 2 185 627 | 32767.993622 |

Во всех возрастах G1 даёт >99.96% абсолютного вклада; у G0/G2 overflow_mul = 0 во всех возрастах. С возрастом доля G1 в sum_abs немного снижается (99.9833→99.9655%), а доля побед G1 растёт до 100% в age3.

**prev_out[] распределение (все 5 выходов, n=122 274 316 каждый):**
| Выход | outside [-1,+1] % | mean_abs Q16 | min / max Q16 | доли bin (<-1 / [-1,0) / [0,1] / >1) |
|---|---:|---:|---|---|
| turn (0) | 95.2700% | 15408.83 | −32767.9987 / 32767.9998 | 47.68 / 2.42 / 2.31 / 47.59% |
| speed (1) | 95.4037% | 15410.85 | −32767.9998 / 32767.9987 | 47.56 / 2.45 / 2.14 / 47.84% |
| eat (2) | 95.1869% | 15408.31 | −32767.9995 / 32767.9998 | 47.53 / 2.38 / 2.44 / 47.66% |
| dig (3) | 95.1173% | 15410.85 | −32767.9992 / 32767.9995 | 47.62 / 2.34 / 2.54 / 47.49% |
| build (4) | 95.3743% | 15410.34 | −32767.9995 / 32767.9988 | 47.87 / 2.43 / 2.20 / 47.50% |

Доля organism-ticks с хотя бы одним prev_out вне [-1,+1]: **96.4367%** (117 917 316 из 122 274 316); по возрастам: age0 94.8718%, age1 98.0418%, age2 99.9765%, age3 100.0000%. Распределение бимодальное: ~47.5–47.9% значений <−1 и ~47.5–47.9% >+1, внутри [-1,0) и [0,1] лишь по ~2.2–2.5%; min/max практически упираются в ±32768 Q16.

**Корреляции величина prev_out ↔ величина hidden pre-activation:** overall corr(`|prev|max`, `|pre|max`) = **0.652945** (диапазон по интервалам −0.1185…0.9929), corr(`|prev|mean`, `|pre|mean`) = **0.730943** (−0.2126…0.9945). По возрастам (взвешенные средние): age0 0.6963 / 0.7481; age1 0.5350 / 0.6903; age2 0.5161 / 0.6999; age3 0.5379 / 0.7335. Средние масштабы (Q16): `|prev|max` 25683.28, `|pre|max` 27798.84; `|prev|mean` 15409.84, `|pre|mean` 12121.94 (совпадает с Task 10.9A.1). Корреляция положительная и существенная: чем больше предыдущие выходы, тем больше текущие hidden pre-activations — положительная обратная связь через `prev_out` усиливает и удерживает насыщение сети.

**Вывод:** экстремальные hidden pre-activation и все переполнения умножения порождает G1 — рекуррентные входы `in[34..38]` (`prev_out`). Два других группы вкладов практически не дают; `prev_out` сами по себе почти всегда (95–96% значений по каждому выходу) находятся далеко за пределами [-1,+1] и упираются в ±32768 Q16, а их величина положительно коррелирует с величиной hidden pre-activation. Механика не исправлялась.

## 2026-12-29 — Task 10.9B: FEEDBACK_SCALED Experiment (prev_out normalization)

Эксперимент A/B на временной копии `/tmp/task1011_srcB` (рабочий код репозитория не менялся; после эксперимента `src/organism.cpp` остался в исходном BASELINE-виде). Единственное изменение варианта B в `organism_sense()`:
```cpp
for (int k = 0; k < OUT; ++k) {
    in[34 + k] = static_cast<fixed>(
        static_cast<int64_t>(o.prev_out[k]) / 32768
    );
}
```
(вместо `in[34+k] = o.prev_out[k]`). `brain.cpp`, `genome.cpp`, `plasticity.cpp`, веса/смещения/активации/мутации/пластичность/RNG/порядок операций и механика не менялись. AGE_DEATH_MODE=1, world seed 1000, RNG 12345, 1M тиков, диагностика с интервалом 2000 тиков. Для сбора одинаковых метрик использованы проверенные диагностические модули Task 10.9A.1/10.9A.2 (нейросеть/пластичность + вклады/feedback); в `/tmp` добавлен только хук чтения, состояние симуляции не изменяется.

**Файлы результатов в репозитории:**
- `feedback_scaling_comparison.csv` — сводная таблица A/B (58 метрик), SHA-256 `004444aa89c584e880532df33c59be1c3394f0d07f8dd965e318c57f64b6bfa2`;
- `feedback_scaled_main.csv` — headless CSV варианта B, SHA-256 `fa344964099765d0a35fe8e9137b77dc22fd5a6ff1ca91793a3d0636430b87d2`;
- `feedback_scaled_neural_numeric_diagnostics.csv` — B neural/plasticity CSV, SHA-256 `e38ce9418a55a977624c7b912f6e3a823abd87e3356813165a6084b2757b9cbc`;
- `feedback_scaled_neural_input_contribution_diagnostics.csv` — B feedback/contribution CSV, SHA-256 `e00aebfae4e3592868f48608ff15e9ad976c345f145c66928d63109a69f45fe4`;
- A baseline — `neural_numeric_diagnostics.csv` (`7e3c4903…`), `neural_input_contribution_diagnostics.csv` (`54c73394…`), чистый baseline main CSV `/tmp/task1011_A_main_check.csv` (`51cbea74…c55d2`).

**Проверки:** оба B-прогона побайтно совпали по main CSV и обоим diagnostic CSV (`fa344964…`, `e38ce941…`, `e00aebfa…`); baseline main CSV SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` (эталон сохранён); чистый B-бинарник без диагностики (только scaling) дал тот же main SHA `fa344964…`, т.е. диагностический код не меняет состояние симуляции; `ctest` 8/8 passed (81.91 с); время B-прогонов ~6m35s и ~6m32s. Коммит не создавался.

**Сравнительная таблица A/B (ключевые показатели; Q16 = через /65536, raw — Q16.16):**
| Раздел | Показатель | A BASELINE | B FEEDBACK_SCALED |
|---|---|---:|---:|
| Популяция | avg_pop | 122.398 | **66.736** |
| Популяция | final_pop | 128 | **8** |
| Популяция | births / deaths | 77 795 / 77 922 | **41 269 / 43 381** |
| Популяция | raw crash intervals / episodes (10k gap) | **13 / 4** | **159 / 31** |
| Популяция | avg age (period mean) / final | 2478.05 / 1527.57 | **1117.74 / 1152.50** |
| Популяция | avg fitness (period mean) / final | 26.843 / 19.109 | **6.090 / 0.000** |
| Популяция | avg lifetime fitness | 7.358 | **3.317** |
| Популяция | seed_adds | 191 | **2 056** |
| Поведение | sat_pct / sat_turn_pct mean | 92.878 / 93.002% | 28.404 / 28.342% |
| Поведение | speed_zero_pct / eat_trig_pct mean | 46.950 / 47.400% | 20.938 / 24.941% |
| Поведение | at_food_pct / stuck_pct mean | 0.885 / 20.597% | 1.105 / **52.420%** |
| Поведение | avg_builds / avg_material mean | 292.684 / 0.986 | **62.427 / 0.664** |
| Поведение | food_units_consumed mean | 1109.928 | **344.690** |
| Нейросеть | hidden pre mean abs (Q16) | 12121.94 | **0.7516** |
| Нейросеть | hidden pre min/max (Q16) | −32768 / +32768 | −14.0573 / +16.9689 |
| Нейросеть | pre \|x\|>1 / >10 / >100 / >1000 | 95.99 / 94.25 / 93.68 / 89.32% | **26.71 / 0.00258 / 0 / 0%** |
| Нейросеть | out mean abs Q16 (turn/speed/eat/dig/build) | 15418.7 / 15420.7 / 15418.2 / 15420.7 / 15420.2 | **1.920 / 2.092 / 2.042 / 2.020 / 2.007** |
| Нейросеть | overflow hidden_add / hidden_mul | 632 395 749 / 222 361 734 | **0 / 0** |
| Нейросеть | overflow output_add / output_mul | 1 874 304 134 / 3 324 652 242 | **0 / 0** |
| Обратная связь | mean abs in[34..38] (Q16) | 15409.84 | **0.0000555** |
| Обратная связь | values outside [-1,+1] / any organism outside | 95.27 / 96.44% | **0 / 0%** |
| Обратная связь | G0 / G1 / G2 share_abs | 0.0150 / **99.9820** / 0.0030% | **78.2341** / **0.0027** / **21.7632%** |
| Обратная связь | G1 mul_overflow / G1 max abs raw | 222 361 734 / 2 147 483 648 | **0 / 741** |
| Пластичность | elig mean abs (Q16) | 14566.52 | **35.668** |
| Пластичность | contrib overflow | 9 207 643 859 | **0** |
| Пластичность | w2 clip count / % updates | 9 536 861 541 / 48.747% | 194 582 197 / **1.843%** |

**Вывод:** нормализация `prev_out` полностью устраняет численную нестабильность: hidden pre mean abs падает с 12121.94 до 0.752 Q16 (~16100×), исчезают переполнения hidden/output/contrib, доля `|pre|>1000` падает 89.32%→0%, eligibility mean abs 14566.5→35.7, доля клиппинга весов 48.75%→1.84%. Однако способность выживать и размножаться резко ухудшается: avg_pop 122.4→66.7, final_pop 128→8, рождений 77.8k→41.3k, обвалов 13/4→159/31, avg fitness 26.84→6.09 (final 19.11→0), lifetime fitness 7.36→3.32, stuck_pct 20.6→52.4%, потребление еды 1110→345/период. Поведение в целом ухудшилось, несмотря на численную стабильность. Причина, вероятно, в масштабе делителя: `prev_out` у стабилизированной сети имеет величину ~2 Q16 (raw ~131k), поэтому `/32768` даёт вход ~`5.5e-5` Q16 — обратная связь фактически обнуляется, хотя исходный Int32-диапазон действительно сжимается в ±1 Q16. Вариант B **не принят**; рабочая ветка оставлена на BASELINE-коде, результаты сохранены.

## 2026-12-29 — Task 10.9B.2: Bounded Recurrent Feedback Experiment (B2)

Эксперимент A/B2 на временной копии `/tmp/task1012_srcB2`; исходный код репозитория не изменялся (после эксперимента `src/organism.cpp` снова проверен как BASELINE: `in[34..38] = o.prev_out[0..4]`). Единственное изменение B2 в `organism_sense()`:
```cpp
for (int k = 0; k < OUT; ++k) {
    in[34 + k] = clamp_fixed(o.prev_out[k], -FIXED_ONE, FIXED_ONE);
}
```
Использованы существующие `clamp_fixed` и `FIXED_ONE` (raw-границы ±65536); деления нет; `o.prev_out`, выходы для `organism_act`/`update_plasticity`, `brain.cpp`, `genome.cpp`, `plasticity.cpp`, веса/смещения/активации, мутации/пластичность, RNG/порядок вызовов, механика движения/еды/строительства/копания/размножения, растительная экология, параметры мира и AGE_DEATH_MODE не менялись. `diff` B2 vs BASELINE содержит только этот блок. Условия: AGE_DEATH_MODE=1, world seed 1000, RNG 12345, 1M тиков, диагностический CSV каждые 2000 тиков.

**Сохранённые результаты:**
- `feedback_bounded_comparison.csv` — сводная таблица A/B2 (61 метрика), SHA-256 `7a6102350d0fdde1305d8be2a5355d59167a062ca766bc1c1ce3b2968ab912ce`;
- `feedback_bounded_B2_main.csv` — headless CSV B2, SHA-256 `e23c100e34fa127b8ad056d901d12d9a6e7fa400997971269dc4e23b692864b5`;
- `feedback_bounded_B2_neural_numeric_diagnostics.csv` — B2 neural/plasticity CSV, SHA-256 `7545583720b722f910dc53ccf807e71e0b32c52ee6ba35e7d38122117268b37e`;
- `feedback_bounded_B2_input_contribution_diagnostics.csv` — B2 feedback/contribution/clamp/move CSV, SHA-256 `597757e2ce222ebe91beb9abf30fb6d4f3cfb7e3303962bf13965f84620d07ad`;
- `feedback_bounded_A_input_contribution_diagnostics.csv` — A с теми же новыми колонками clamp/move, SHA-256 `5c7cc79a7d4f7cf83d27a64f501eb97eaaf9f7bec7ee81c908327070c228f049`; A neural numeric совпал с `neural_numeric_diagnostics.csv` (`7e3c4903…`); A main CSV — эталон `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2`.

**Проверки:** два независимых прогона B2 побайтно совпали по всем трём CSV (`e23c100e…`, `75455837…`, `597757e2…`); чистый B2-бинарник без диагностики (`/tmp/task1012_clean_B2`, только clamp) дал тот же main SHA `e23c100e…` — диагностический код не меняет состояние симуляции; A instrumented-бинарник сохранил baseline SHA `51cbea74…c55d2`; `rng.h` и вызовы RNG не менялись, что подтверждено `diff` только одного блока `organism_sense()` и совпадением clean/diag main CSV; `ctest` 8/8 passed (83.03 с); время A ~12m40s, B2 ~7m28s и ~7m24s. Коммит не создавался.

**Сравнительная таблица A / B2 (Q16 = raw/65536; «достигли ограничения» считается по raw `o.prev_out` вне ±65536):**
| Раздел | Показатель | A BASELINE | B2 BOUNDED |
|---|---|---:|---:|
| Популяция | avg_pop / final_pop | 122.398 / 128 | **73.726 / 8** |
| Популяция | births / deaths | 77 795 / 77 922 | **46 492 / 48 366** |
| Популяция | crash raw / episodes (10k) | **13 / 4** | **144 / 26** |
| Популяция | avg_age mean / final | 2478.05 / 1527.57 | **1094.28 / 495.25** |
| Популяция | avg_fit mean / final | 26.843 / 19.109 | **6.697 / 0.000** |
| Популяция | avg_lifetime_fit mean | 7.358 | **3.792** |
| Нейросеть | hidden_pre mean_abs Q16 | 12121.94 | **1.0125** |
| Нейросеть | hidden_pre min / max Q16 | −32768 / +32768 | **−21.156 / +21.612** |
| Нейросеть | \|pre\|>1 / >10 / >100 / >1000 | 95.99 / 94.25 / 93.68 / 89.32% | **37.74 / 0.00483 / 0 / 0%** |
| Нейросеть | out mean_abs Q16 (turn/speed/eat/dig/build) | 15418.7 / 15420.7 / 15418.2 / 15420.7 / 15420.2 | **5.189 / 5.335 / 5.293 / 5.204 / 5.159** |
| Нейросеть | overflow hidden_add / hidden_mul | 632 395 749 / 222 361 734 | **0 / 0** |
| Нейросеть | overflow output_add / output_mul | 1 874 304 134 / 3 324 652 242 | **0 / 0** |
| Обратная связь | in[34..38] mean_abs Q16 | 15409.84 | **0.6725** |
| Обратная связь | сигналы, достигшие clamp | 95.27%* | **51.35%** |
| Обратная связь | организмы с ≥1 clamp-сигналом | 96.44%* | **68.21%** |
| Обратная связь | G0 / G1 / G2 share_abs | 0.0150 / 99.9820 / 0.0030% | **60.6676 / 23.1213 / 16.2110%** |
| Обратная связь | G1 mul_overflow / G1 max abs raw | 222 361 734 / 2 147 483 648 | **0 / 177 939** |
| Пластичность | elig mean_abs Q16 | 14566.52 | **130.075** |
| Пластичность | contrib overflow | 9 207 643 859 | **0** |
| Пластичность | w2 clip % updates | 48.747% | **4.445%** |
| Поведение | food_units_consumed mean / period | 1109.928 | **452.752** |
| Поведение | stuck_pct mean | 20.597% | **46.647%** |
| Поведение | distance per1000 org-ticks | 145.040 cells | **126.954 cells** |
| Поведение | distance total | 17 734 621 cells | **9 356 871 cells** |

*Для A показана доля raw `prev_out` вне ±65536 (сигналы, которые были бы ограничены); для B2 — фактически ограниченные сигналы. Дополнительно: `elig_add` overflow 2 044 617 922→3 928; sat_pct 92.88→41.91%; sat_turn_pct 93.00→43.82%; speed_zero_pct 46.95→26.84%; eat_trig_pct 47.40→29.97%; avg_builds 292.68→122.13; avg_material 0.986→0.748.

**Вывод (ответы):**
1. **Переполнения и численная нестабильность устранены:** все четыре счётчика hidden/output overflow = 0, contrib overflow 0; hidden pre mean_abs 12121.94→1.0125 Q16, диапазон сжат до [−21.16,+21.61], `|pre|>100` = 0%; выходы mean_abs ~5.2 Q16 вместо ~15420; eligibility mean_abs 14566.5→130.1; клиппинг весов 48.75→4.45%.
2. **Полезная рекуррентная обратная связь сохранена:** вход in[34..38] имеет рабочий масштаб 0.6725 Q16 (в B1 было ~5.5e-5, почти ноль), 51.35% сигналов реально упираются в ±65536, 68.21% организмов имеют хотя бы один такой сигнал; G1 даёт 23.12% суммы абсолютных вкладов (A 99.98% в перекошенном режиме, B1 0.0027%), а G0/G2 — 60.67%/16.21%.
3. **Выживаемость, размножение и потребление еды восстановились лишь частично относительно B1 и остаются далеко ниже BASELINE:** avg_pop 73.7 (A 122.4, B1 66.7), final_pop 8 (A 128), рождений 46.5k (A 77.8k, B1 41.3k), crash-эпизодов 26 (A 4, B1 31), avg_fit 6.70 (A 26.84, B1 6.09), lifetime_fit 3.79 (A 7.36), еды 452.8/период (A 1109.9, B1 344.7; 40.8% от A), stuck_pct 46.6% (A 20.6%, B1 52.4%), дистанция 127.0 клеток/1000 тиков (87.5% от A). B2 **не принят**; рабочая ветка возвращена/оставлена на BASELINE-коде, результаты сохранены.

## 2026-12-29 — Task 10.9B.3: Separate Bounded Recurrent State / Leaky Integrator (B3)

Эксперимент A/B3 на временной копии `/tmp/task1013_srcB3`; исходный код репозитория не изменялся (в BASELINE `organism.h` нет `recurrent_state`, `organism_sense()` использует `o.prev_out[0..4]`). В B3 добавлено:
- `Organism::recurrent_state[OUT]`, инициализируется нулями: массив обнуляется в `organism_reset`, в `child` при `organism_try_reproduce` (включая повторное использование мёртвого слота с `id != 0`) и в `seed_one_founder`; `prev_out` оставлен для остальных назначений;
- `organism_sense()`: `in[34 + k] = o.recurrent_state[k]` (без clamp/масштабирования `prev_out`);
- `organism_update_recurrent(o, out)` вызывается после `forward_plastic` и до `organism_act`/`update_plasticity` (сеть в текущем тике получает состояние предыдущего тика):
```cpp
fixed target = clamp_fixed(out[k], -FIXED_ONE, FIXED_ONE);
fixed diff = sub(target, o.recurrent_state[k]);
fixed step = div(diff, from_int(8));
o.recurrent_state[k] = add(o.recurrent_state[k], step);
```
`brain.cpp`, `genome.cpp`, `plasticity.cpp`, архитектура IN/HID/OUT, веса/bias/активации, мутации/пластичность, RNG/порядок вызовов, механика и экология не менялись. Ограничения raw ±65536 (`FIXED_ONE`); `diff` в ±131072 raw, `step` в ±16384 raw, состояние остаётся в [-65536,+65536] без signed overflow.

**Сохранённые результаты:**
- `recurrent_state_comparison.csv` — сводная таблица A/B3 (68 метрик), SHA-256 `684ad60224ea833c69a63e73a622a46a776cf5ab9f99d1fa672e08c37ad3825a`;
- `recurrent_state_B3_main.csv` — headless CSV B3, SHA-256 `f447b0c0126fcf9345253e08538d992f0ca67cabed3a90e6535a2f385970b69c`;
- `recurrent_state_B3_neural_numeric_diagnostics.csv` — SHA-256 `300ebe267c31315e43a781f74f14cd6b5c6f111bf549bf6366c86c6a14272c6d`;
- `recurrent_state_B3_input_contribution_diagnostics.csv` — SHA-256 `1607b494857b63570e0597689c593840c29f84fcc933a67473764e3a81d8d2b0` (включает recurrent state/clamp/move колонки).

**Проверки:** BASELINE clean O2 из текущего репозитория `/tmp/task1013_A_clean_main.csv` — SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` (эталон сохранён; A diagnostic main `/tmp/task1012_A_main.csv` тот же SHA); два независимых B3-прогона побайтно совпали по main и обоим diagnostic CSV (`f447b0c0…`, `300ebe26…`, `1607b494…`); чистый B3-бинарник без диагностики (`/tmp/task1013_clean_B3`) дал тот же main SHA `f447b0c0…` — диагностика не меняет симуляцию; `rng.h` и вызовы RNG не менялись. Reset/update тест `/tmp/task1013_reset_test.cpp`: `checks=25008 fails=0` — проверены обнуление при `organism_reset`, при создании через `world_seed_minimum` (грязный слот), при рождении в мёртвый слот с чужим `id` и ненулевым stale state, а также инвариант границ при 5000 экстремальных обновлениях и сохранность `prev_out`. `ctest --test-dir build/linux-debug` — 8/8 passed (105.01 с); время B3-прогонов ~7m26s и ~7m37s; коммит не создавался.

**Сравнительная таблица A / B3 (Q16 = raw/65536):**
| Раздел | Показатель | A BASELINE | B3 RECURRENT STATE |
|---|---|---:|---:|
| Популяция | avg_pop / final_pop | 122.398 / 128 | **64.548 / 128** |
| Популяция | births / deaths | 77 795 / 77 922 | **38 540 / 40 625** |
| Популяция | crash raw / episodes (10k) | **13 / 4** | **128 / 30** |
| Популяция | avg_age mean / final | 2478.05 / 1527.57 | **1113.65 / 740.68** |
| Популяция | avg_fit mean / final | 26.843 / 19.109 | **6.154 / 5.484** |
| Популяция | avg_lifetime_fit mean | 7.358 | **3.343** |
| Нейросеть | hidden_pre mean_abs Q16 | 12121.94 | **0.9424** |
| Нейросеть | hidden_pre min / max Q16 | −32768 / +32768 | **−30.481 / +28.984** |
| Нейросеть | \|pre\|>1 / >10 / >100 / >1000 | 95.99 / 94.25 / 93.68 / 89.32% | **34.27 / 0.0222 / 0 / 0%** |
| Нейросеть | out mean_abs Q16 (turn/speed/eat/dig/build) | 15418.7 / 15420.7 / 15418.2 / 15420.7 / 15420.2 | **2.157 / 2.200 / 2.304 / 2.148 / 2.220** |
| Нейросеть | overflow hidden_add / hidden_mul | 632 395 749 / 222 361 734 | **0 / 0** |
| Нейросеть | overflow output_add / output_mul | 1 874 304 134 / 3 324 652 242 | **0 / 0** |
| Recurrent state | mean_abs Q16 | N/A | **0.373887** |
| Recurrent state | min / max Q16 | N/A | **−0.999893 / +0.999893** (raw ±65529) |
| Recurrent state | at boundary ±FIXED_ONE | N/A | **0 values / 0.000%** |
| Recurrent state | mean abs delta Q16 | N/A | **0.041687** (max raw delta 16 383) |
| Recurrent state | mean tick max Δ Q16 | N/A | **0.067139** |
| Recurrent state | ticks changed <1% range | N/A | **19 381 475 / 64 434 663 = 30.079%** |
| Обратная связь | in[34..38]/state mean_abs Q16 | 15409.84 | **0.373887** |
| Обратная связь | G0 / G1 / G2 share_abs | 0.0150 / 99.9820 / 0.0030% | **68.7656 / 13.1489 / 18.0855%** |
| Пластичность | elig mean_abs Q16 | 14566.52 | **61.0227** |
| Пластичность | contrib overflow | 9 207 643 859 | **0** |
| Пластичность | w2 clip % updates | 48.747% | **3.023%** |
| Поведение | food_units_consumed mean / period | 1109.928 | **363.146** |
| Поведение | stuck_pct mean | 20.597% | **50.905%** |
| Поведение | distance per1000 org-ticks | 145.040 cells | **110.306 cells** |

Дополнительно: `elig_add` overflow 2 044 617 922→4 575; G1 mul_overflow 222 361 734→0; sat_pct 92.88→30.63%; sat_turn_pct 93.00→33.00%; speed_zero_pct 46.95→23.79%; eat_trig_pct 47.40→25.81%; avg_builds 292.68→75.52; avg_material 0.986→0.683; seed_adds 191→2 149.

**Ответы:**
1. **Арифметические переполнения устранены:** hidden_mul/hidden_add/output_mul/output_add = 0, contrib overflow = 0; hidden pre mean_abs 12121.94→0.9424 Q16, диапазон ±30.5, `|pre|>100` = 0%; выходы mean_abs ~2.15–2.30 Q16; eligibility 14566.5→61.0; клиппинг весов 48.75→3.02%.
2. **Динамика recurrent state сохраняется:** состояние ограничено, среднее |state| = 0.3739 Q16, min/max = ±0.999893 Q16 (raw ±65529), средняя скорость |Δ| = 0.0417 Q16 за компоненту-тик; 30.08% тиков состояние менялось менее чем на 1% диапазона; точных значений на границе ±65536 — 0 (деление на 8 усекается к нулю, состояние асимптотически достигает ±65529). Вклад G1 в абсолютные вклады 13.15% (осмысленная обратная связь сохранена, но слабее, чем 23.12% в B2).
3. **Относительно B2 выживаемость/размножение/поиск еды не улучшились, а в основном ухудшились:** avg_pop 64.5 vs B2 73.7, births 38.5k vs 46.5k, avg_fit 6.15 vs 6.70, lifetime_fit 3.34 vs 3.79, food 363.1 vs 452.8/период, stuck 50.91% vs 46.65%, distance 110.31 vs 126.95 cells/1000; crash-эпизодов 30 vs 26 (raw 128 vs 144); единственное заметное улучшение — final_pop 128 против 8 у B2 (но средняя популяция ниже).
4. **До BASELINE B3 не дотягивает:** avg_pop 64.5 = 52.7% от A, births 49.5% от A, avg_fit 22.9%, lifetime_fit 45.4%, потребление еды 32.7%, distance 76.1%, stuck в 2.47× выше; crash-эпизодов 30 против 4. Вариант B3 **не принят**; рабочая ветка оставлена на BASELINE-коде.

## 2026-12-29 — Task 10.9D.1: Neural Output to Action Diagnostics

Чисто диагностический эксперимент для A/B2/B3 на точных исходниках вариантов: A — BASELINE из репозитория, B2 — `clamp_fixed(o.prev_out[k], -FIXED_ONE, FIXED_ONE)` из Task 10.9B.2, B3 — отдельный `recurrent_state[OUT]` с leaky integrator `/8` из Task 10.9B.3. Временные копии `/tmp/task109d_src{A,B2,B3}`; в них добавлен только общий read-only модуль `action_diag.h/.cpp` и хуки в `main_host.cpp` (захват `out[0..4]`, факта/результата `organism_act`, позиций/материала/еды до и после; обновление owner-карты растений и чтение мира). `organism_act()`, `organism.cpp`-механика, `brain.cpp`, `genome.cpp`, `plasticity.cpp`, RNG, порядок вычислений, параметры мира/экологии не менялись; код репозитория остался в BASELINE.

**Сохранённые CSV (по 500 периодов × 2000 тиков, 147 колонок каждый):**
- `action_diag_baseline.csv` — SHA-256 `f63e1295a6f27c33eba3b18975064c13d90e8f44c830738ff9b5f6aaf3ba425a`;
- `action_diag_B2.csv` — SHA-256 `e1fe7af82669c6a9e4054087d8c31376a1e6931cc1400d547c9b2de5b82983d1`;
- `action_diag_B3.csv` — SHA-256 `699f5e1a862e25fa8387e82defd5ef0b7bcfbd497e3ac1cc7f47c954d6ca8051`;
- `action_diag_comparison.csv` — сводная таблица (128 метрик), SHA-256 `0079a9a84493c183e16a4aec4c7fefe43e23248bee957967a225ac1b7ef128c6`.

**Проверки:** baseline main CSV SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` (совпал с эталоном); B2 main CSV SHA-256 `e23c100e34fa127b8ad056d901d12d9a6e7fa400997971269dc4e23b692864b5` — совпал с чистым B2 `/tmp/task1012_B2_clean_main.csv`; B3 main CSV SHA-256 `f447b0c0126fcf9345253e08538d992f0ca67cabed3a90e6535a2f385970b69c` — совпал с чистым B3 `/tmp/task1013_B3_clean_main.csv`; каждый из трёх diagnostic-прогонов выполнен дважды, main и action CSV побайтно совпали (включая SHA action выше); проверены тождества `no_move_*` сумма = org_ticks и `move_successes + move_blocked = move_attempts` для всех трёх; `ctest --test-dir build/linux-debug` — 8/8 passed (82.51 с); время прогонов A ~2m16s, B2 ~1m20s, B3 ~1m10s. Коммит не создавался.

**Определения метрик:** доли диапазонов считаются по raw Q16 (`±FIXED_ONE`, `±10*FIXED_ONE`, `±100*FIXED_ONE`); `control_limit` — достижение порога/клипа управляющей логики: turn `|clamp(out0*TURN_SCALE)| >= MAX_TURN_PER_TICK`, speed `speed==0 || speed==1`, eat `out2 > EAT_THRESHOLD`, dig/build `out > FIXED_ONE/2`. Attempts = срабатывание порога; dig/build success = фактическое изменение `material` (+1/−1); eat success = `ate` из `organism_act` (включая buried-food через dig, split food_cell/buried); move attempt = `speed>0` и не было успешных dig/build; blocked = attempt без изменения позиции; причины отсутствия движения — взаимоисключающий partition (speed=0 → dig priority → build priority → blocked → moved). Для food-search `mature food` = клетки еды, принадлежащие растению в состоянии `PLANT_MATURE` (owner-карта как в Task 10.7); «в направлении еды» = скалярное произведение направления движения (heading после turn) на вектор к ближайшей видимой/зрелой еде > 0; изменение расстояния до ближайшей зрелой еды — sampling каждые 100 тиков по одному `organism.id`, `delta = dist(now) - dist(100 ticks ago)` (отрицательное = приближение).

### Контрольные показатели
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| org_ticks | 122 274 316 | 73 703 098 | 64 434 663 |
| avg_pop / final_pop | 122.398 / 128 | 73.726 / 8 | 64.548 / 128 |
| births / deaths | 77 795 / 77 922 | 46 492 / 48 366 | 38 540 / 40 625 |
| crash episodes (raw) | 4 (13) | 26 (144) | 30 (128) |
| avg_age mean / final | 2478.051 / 1527.570 | 1094.284 / 495.250 | 1113.649 / 740.680 |
| avg_fit mean / final | 26.843 / 19.109 | 6.697 / 0.000 | 6.154 / 5.484 |
| avg_lifetime_fit mean | 7.358 | 3.792 | 3.343 |
| food_units_consumed mean/period | 1109.928 | 452.752 | 363.146 |
| stuck_pct (period mean) | 20.597% | 46.647% | 50.905% |
| stuck_pct (stuck_ticks/org_ticks) | 18.785% | 34.315% | 37.174% |
| distance per 1000 org-ticks | 145.040 | 126.954 | 110.306 |

### Пять выходов нейросети (Q16; все значения pooled по organism-ticks)
| Вариант/выход | min / max Q16 | mean | mean_abs | std | in ±1 / ±10 / ±100 % | control limit % |
|---|---|---:|---:|---:|---|---:|
| A turn | −32768.0 / 32768.0 | 1.379 | 15418.661 | 18350.743 | 4.67 / 5.66 / 6.06 | 96.11 |
| A speed | −32768.0 / 32768.0 | 0.923 | 15420.690 | 18352.792 | 4.54 / 5.64 / 6.05 | 96.70 |
| A eat | −32768.0 / 32768.0 | 3.658 | 15418.166 | 18350.416 | 4.75 / 5.66 / 6.06 | 48.73 |
| A dig | −32768.0 / 32768.0 | −0.910 | 15420.693 | 18352.683 | 4.82 / 5.66 / 6.07 | 47.98 |
| A build | −32768.0 / 32768.0 | −1.815 | 15420.165 | 18352.294 | 4.57 / 5.66 / 6.06 | 48.01 |
| B2 turn | −336.07 / 346.78 | −0.119 | 5.189 | 12.212 | 49.01 / 85.48 / 99.91 | 62.14 |
| B2 speed | −335.25 / 346.39 | 0.360 | 5.335 | 12.325 | 47.37 / 85.22 / 99.90 | 67.04 |
| B2 eat | −330.52 / 346.79 | 0.345 | 5.293 | 12.299 | 47.98 / 85.31 / 99.90 | 39.66 |
| B2 dig | −347.55 / 336.09 | −0.314 | 5.204 | 12.206 | 49.06 / 85.53 / 99.90 | 30.81 |
| B2 build | −331.18 / 346.64 | −0.436 | 5.159 | 12.168 | 49.66 / 85.67 / 99.90 | 29.71 |
| B3 turn | −402.44 / 396.89 | −0.001 | 2.157 | 6.622 | 63.99 / 95.67 / 99.97 | 50.36 |
| B3 speed | −380.14 / 406.48 | 0.042 | 2.200 | 6.430 | 61.87 / 95.93 / 99.97 | 58.44 |
| B3 eat | −422.19 / 408.80 | 0.219 | 2.304 | 6.747 | 62.00 / 95.45 / 99.97 | 36.25 |
| B3 dig | −383.40 / 402.58 | −0.103 | 2.148 | 6.556 | 64.17 / 95.94 / 99.97 | 24.56 |
| B3 build | −418.64 / 449.41 | −0.074 | 2.220 | 6.541 | 63.03 / 95.68 / 99.97 | 26.52 |

(Для A фактическое std eat = 18350.416; значения в таблице округлены; точные в CSV.)

### Исполнение действий (за весь прогон)
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| eat attempts / successes (% success) | 59 580 662 / 567 977 (0.953%) | 29 232 230 / 239 229 (0.818%) | 23 354 698 / 194 382 (0.832%) |
| eat food-cell / buried | 554 964 / 13 013 | 226 376 / 12 853 | 181 573 / 12 809 |
| dig attempts / successes (% success) | 58 671 625 / 17 674 504 (30.12%) | 22 710 532 / 4 595 545 (20.24%) | 15 827 404 / 2 786 010 (17.60%) |
| build attempts / successes (% success) | 58 705 449 / 17 589 993 (29.96%) | 21 899 840 / 4 548 479 (20.77%) | 17 090 613 / 2 748 587 (16.08%) |
| move attempts / successes / blocked (% success) | 45 464 304 / 21 132 513 / 24 331 791 (46.48%) | 42 338 734 / 14 365 442 / 27 973 292 (33.93%) | 39 363 864 / 12 925 756 / 26 438 108 (32.84%) |
| priority cancel total (dig / build) | 17 712 460 (8 878 551 / 8 833 909) | 5 294 026 (2 737 988 / 2 556 038) | 3 346 355 (1 773 083 / 1 573 272) |
| no-move: speed=0 | 59 097 552 | 26 070 338 | 21 724 444 |
| no-move: dig priority | 8 878 551 | 2 737 988 | 1 773 083 |
| no-move: build priority | 8 833 909 | 2 556 038 | 1 573 272 |
| no-move: physical blocked | 24 331 791 | 27 973 292 | 26 438 108 |
| movement performed | 21 132 513 | 14 365 442 | 12 925 756 |
| attempts per 1000 org-ticks (eat / move) | 487.3 / 371.8 | 396.6 / 574.4 | 362.5 / 610.8 |
| successes per 1000 org-ticks (eat / dig / build / move) | 4.645 / 144.55 / 143.85 / 172.83 | 3.246 / 62.35 / 61.71 / 194.92 | 3.017 / 43.24 / 42.65 / 200.61 |
| distance per successful move (cells) | 0.839 | 0.651 | 0.550 |

### Питание и поиск еды
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| visible food / visible mature food ticks | 7.928% / 7.508% | 7.665% / 7.311% | 7.896% / 7.544% |
| food / mature food on organism cell | 0.863% / 0.794% | 0.796% / 0.748% | 0.902% / 0.841% |
| eat attempts on food / mature on food | 507 684 / 465 200 | 201 662 / 186 561 | 160 693 / 148 896 |
| eat attempts with visible / mature visible food | 4 732 332 / 4 476 519 | 2 385 798 / 2 265 009 | 2 035 840 / 1 941 773 |
| move attempts with visible / mature visible food | 3 711 703 / 3 513 850 | 2 968 844 / 2 835 425 | 2 663 387 / 2 546 380 |
| move attempts toward visible / mature food | 1 752 644 / 1 661 879 | 1 475 709 / 1 409 690 | 1 280 778 / 1 219 770 |
| successful move toward visible / mature food (% of toward) | 999 718 / 953 363 (57.04% / 57.37%) | 676 153 / 648 555 (45.82% / 46.01%) | 578 247 / 551 342 (45.15% / 45.20%) |
| mature-dist samples (100-tick) | 1 144 754 | 688 784 | 603 495 |
| mean change dist mature food /100 ticks (cells) | +0.600 | +0.781 | +0.705 |
| mean abs change /100 ticks (cells) | 3.902 | 2.269 | 2.059 |
| became closer / farther (per 100 ticks) | 45.14% / 53.20% | 30.17% / 41.68% | 29.71% / 40.63% |

**Вывод — где теряется эффективность:** не в сенсорах/доступности еды: доля тиков с видимой/зрелой едой и едой на клетке у B2/B3 сопоставима с BASELINE (7.7–7.9%/7.3–7.5%/0.75–0.90%), как и доля eat-попыток при видимой еде (~8–9% от eat-попыток). Потери происходят на контуре «выход → действие → перемещение»:
- у B2/B3 выходы стали в тысячи раз меньше по амплитуде (mean_abs 2–5 Q16 против 15420), исчезло насыщение; ниже доли срабатывания управляющих порогов (turn 96→62/50%, speed 97→67/58%, eat 49→40/36%, dig 48→31/25%, build 48→30/27%) и меньше eat/dig/build-попыток и успехов на организм-тик;
- движение: попыток движения на организм-тик больше (372→574/611 на 1000), но success rate падает 46.5→33.9/32.8%, доля физически заблокированных тиков растёт 19.9→38.0/41.0% (плюс выше средняя доля stuck по периодам 20.6→46.6/50.9%), а средний шаг за успешное перемещение сокращается 0.839→0.651/0.550 клетки; итоговая дистанция 145→127/110 клеток/1000;
- dig/build: success rate падает 30→20/18% и 30→21/16%, меньше успешных изменений стен/материала на организм-тик;
- поиск еды: доля move-попыток «в сторону» видимой/зрелой еды ~46–49% (как у A ~47%), но успешность таких move-попыток падает 57→46/45%; расстояние до ближайшей зрелой еды за 100 тиков в среднем растёт сильнее (+0.60→+0.78/+0.70 клетки), доля сближений падает 45.1→30.2/29.7%; потребление еды 1110→453/363 units/период (41%/33% от A), fitness 26.8→6.7/6.2.
Таким образом, B2/B3 «видят» еду и пытаются двигаться, но из-за изменённого масштаба выходов и снижения доли/успешности dig/build и эффективности движения (короче шаги, больше блокировок) резко падает добыча еды, размножение и выживаемость; B3 страдает сильнее B2 (наименьшие амплитуды выходов, shortest шаг, worst distance). Ничего не исправлялось в рамках задачи.

## 2026-12-29 — Task 10.9D.2: Neural Output Gain Experiment

Эксперимент CONTROL_GAIN на точных сохранённых базах A/B2/B3 (временные копии `/tmp/task109d2_src{A,B2,B3}`; репозиторий не менялся, `organism_act` в репозитории — BASELINE). В `organism_act()` вариантов B2/B3 непосредственно перед управляющей логикой добавлен единственный блок:
```cpp
fixed control_out[OUT];
for (int k = 0; k < OUT; ++k) {
    control_out[k] = clamp_fixed(mul(out[k], from_int(CONTROL_GAIN)), -FIXED_ONE, FIXED_ONE);
}
```
`control_out[]` использован только для turn/speed/eat/dig/build; исходный `out[]` не изменялся и продолжал использоваться для plasticity/prev_out/recurrent state. G1 (`CONTROL_GAIN=1`) проверен против сохранённых B2/B3: main CSV SHA совпал с B2 clean `e23c100e34fa127b8ad056d901d12d9a6e7fa400997971269dc4e23b692864b5` и B3 clean `f447b0c0126fcf9345253e08538d992f0ca67cabed3a90e6535a2f385970b69c`. BASELINE clean main SHA — эталон `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2`. Диагностика (`action_diag.h/.cpp` + read-only хуки main_host) расширена колонками `control_mean_abs` по выходам, `eat_success_visible_food/mature/on_food`, `control_limit` теперь считается по фактическому `control_out`. `brain.cpp`, `genome.cpp`, `plasticity.cpp`, RNG, сенсоры, механика, экология не менялись.

**Сохранённые CSV (500 периодов × 147+8 колонок):**
- `gain_baseline.csv` — SHA-256 `668a487e20ef7e6b911520cbadcc5e15baa172a253e3087fd54cd905c18a8434`;
- `gain_B2_G1.csv` — `f92ad2b1a33472e41c80c681d7069373c2abc73317f00af6bb36873410cf35c7`;
- `gain_B2_G4.csv` — `0eb2370c3a7aefa477fb4f52ff7c86e60c72d3b9e3fb89e3a50f3c3c051ae41f`;
- `gain_B2_G8.csv` — `f1e4217f7bdf76b130b339d81e680211f4af7c107ce35585e76238f5a14f4df9`;
- `gain_B3_G1.csv` — `d2b501ae71c8ffb1c3544a92f2e57992aa201e6445a092fd27e20e5c70298eeb`;
- `gain_B3_G4.csv` — `605651a63d371c36917b234567c8736b9e64bee200edfa080d8970777f7c4b11`;
- `gain_B3_G8.csv` — `19637a44ed3444ee0334e80d03a143b06ae9d9cdda0839a30817c4de55340df1`;
- `gain_comparison.csv` — сводная таблица 134 метрики × 7 вариантов, SHA-256 `5cee2557f9c477e8aa95a8ffe2d50798c39b33c8e2faab693f19dcd426ecd672`.

**Проверки:** все 7 вариантов запущены дважды; main и action CSV побайтно совпали (G1 SHA выше; основные main SHA: A `51cbea74…`, B2G1 `e23c100e…`, B2G4 `e4baa5fd…`, B2G8 `de5bfdca…`, B3G1 `f447b0c0…`, B3G4 `b2d85e15…`, B3G8 `a5626bd8…`); чистые сборки без диагностики (A, B2G1/G4/G8, B3G1/G4/G8) совпали с диагностическими main CSV; инварианты `no_move_sum==org_ticks` и `move_successes+move_blocked==move_attempts` выполнены; `ctest --test-dir build/linux-debug` — 8/8 passed (82.65 с); время прогонов: A ~136 с, B2G1 ~82 с, B2G4 ~87 с, B2G8 ~81 с, B3G1 ~71 с, B3G4 ~60 с, B3G8 ~57 с. Коммит не создавался.

### Сводка по вариантам
| Вариант | avg_pop / final | births / deaths | crash ep (raw) | avg_age | avg_fit | lifetime_fit | food/period | stuck% (period mean) | dist/1000 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| BASELINE | 122.398 / 128 | 77 795 / 77 922 | 4 (13) | 2478.1 | 26.843 | 7.358 | 1109.928 | 20.60 | 145.04 |
| B2-G1 | 73.726 / 8 | 46 492 / 48 366 | 26 (144) | 1094.3 | 6.697 | 3.792 | 452.752 | 46.65 | 126.95 |
| B2-G4 | 78.268 / 8 | 50 647 / 52 394 | 28 (135) | 1143.2 | 7.825 | 4.053 | 503.738 | 26.29 | 133.36 |
| B2-G8 | 71.466 / 128 | 48 097 / 49 969 | 25 (121) | 1099.6 | 7.105 | 3.769 | 475.252 | 19.76 | 111.72 |
| B3-G1 | 64.548 / 128 | 38 540 / 40 625 | 30 (128) | 1113.6 | 6.154 | 3.343 | 363.146 | 50.91 | 110.31 |
| B3-G4 | 53.538 / 60 | 32 876 / 35 411 | 23 (164) | 1066.7 | 4.952 | 2.952 | 294.468 | 28.70 | 119.56 |
| B3-G8 | 51.308 / 126 | 32 735 / 35 317 | 25 (171) | 1027.7 | 4.523 | 2.972 | 282.482 | 20.82 | 105.71 |

### Действия: успехи/попытки (success rate)
| Вариант | eat succ/att (%) | dig succ/att (%) | build succ/att (%) | move att/succ/blocked (succ%) | priority cancel (dig/build) | dist/move |
|---|---:|---:|---:|---:|---:|---:|
| BASELINE | 567 977 / 59 580 662 (0.953%) | 17 674 504 / 58 671 625 (30.12%) | 17 589 993 / 58 705 449 (29.96%) | 45 464 304 / 21 132 513 / 24 331 791 (46.48%) | 17 712 460 (8 878 551/8 833 909) | 0.839 |
| B2-G1 | 239 229 / 29 232 230 (0.818%) | 4 595 545 / 22 710 532 (20.24%) | 4 548 479 / 21 899 840 (20.77%) | 42 338 734 / 14 365 442 / 27 973 292 (33.93%) | 5 294 026 (2 737 988/2 556 038) | 0.651 |
| B2-G4 | 264 863 / 38 488 688 (0.688%) | 6 054 472 / 32 328 041 (18.73%) | 6 002 825 / 31 486 168 (19.06%) | 33 876 858 / 13 378 923 / 20 497 935 (39.49%) | 6 692 915 (3 402 730/3 290 185) | 0.777 |
| B2-G8 | 250 628 / 36 479 411 (0.687%) | 6 867 087 / 31 742 414 (21.63%) | 6 818 449 / 32 406 576 (21.04%) | 25 675 199 / 10 047 489 / 15 627 710 (39.13%) | 8 128 978 (3 872 274/4 256 704) | 0.799 |
| B3-G1 | 194 382 / 23 354 698 (0.832%) | 2 786 010 / 15 827 404 (17.60%) | 2 748 587 / 17 090 613 (16.08%) | 39 363 864 / 12 925 756 / 26 438 108 (32.84%) | 3 346 355 (1 773 083/1 573 272) | 0.550 |
| B3-G4 | 160 149 / 24 313 050 (0.659%) | 2 999 253 / 19 657 086 (15.26%) | 2 963 551 / 18 402 535 (16.10%) | 24 622 273 / 9 112 143 / 15 510 130 (37.01%) | 3 589 377 (1 844 997/1 744 380) | 0.704 |
| B3-G8 | 154 211 / 24 467 444 (0.630%) | 3 747 049 / 21 171 591 (17.70%) | 3 713 629 / 21 669 981 (17.14%) | 18 680 101 / 7 136 899 / 11 543 202 (38.21%) | 4 397 392 (2 216 807/2 180 585) | 0.756 |

### Выходы: mean_abs(out) / mean_abs(control_out) Q16 / доля достижения control limit
| Вариант | turn | speed | eat | dig | build |
|---|---:|---:|---:|---:|---:|
| BASELINE | 15418.661 / 15418.661 / 96.11% | 15420.690 / 15420.690 / 96.70% | 15418.166 / 15418.166 / 48.73% | 15420.693 / 15420.693 / 47.98% | 15420.165 / 15420.165 / 48.01% |
| B2-G1 | 5.189 / 0.638 / 62.14% | 5.335 / 0.695 / 67.04% | 5.293 / 0.685 / 39.66% | 5.204 / 0.673 / 30.81% | 5.159 / 0.673 / 29.71% |
| B2-G4 | 3.092 / 0.797 / 79.47% | 3.308 / 0.903 / 90.65% | 3.158 / 0.883 / 49.41% | 3.143 / 0.879 / 41.50% | 3.204 / 0.883 / 40.42% |
| B2-G8 | 3.568 / 0.868 / 86.89% | 3.688 / 0.955 / 95.73% | 3.626 / 0.937 / 50.76% | 3.578 / 0.938 / 44.17% | 3.610 / 0.939 / 45.09% |
| B3-G1 | 2.157 / 0.522 / 50.36% | 2.200 / 0.612 / 58.44% | 2.304 / 0.597 / 36.25% | 2.148 / 0.573 / 24.56% | 2.220 / 0.586 / 26.52% |
| B3-G4 | 1.328 / 0.675 / 67.00% | 1.448 / 0.853 / 85.86% | 1.360 / 0.821 / 45.32% | 1.297 / 0.807 / 36.64% | 1.404 / 0.821 / 34.30% |
| B3-G8 | 1.441 / 0.770 / 77.04% | 1.584 / 0.929 / 93.29% | 1.473 / 0.901 / 47.95% | 1.507 / 0.901 / 41.49% | 1.472 / 0.901 / 42.47% |

### Питание / поиск еды
| Вариант | visible food / mature % | on food / mature % | eat att on food / mature on food | eat att visible / succ visible (% succ) | toward visible/mature move succ % | mature dist Δ/100 | closer % |
|---|---:|---:|---:|---:|---:|---:|---:|
| BASELINE | 7.93 / 7.51 | 0.86 / 0.79 | 507 684 / 465 200 | 4 732 332 / 555 943 (11.75%) | 57.04 / 57.37 | +0.600 | 45.14 |
| B2-G1 | 7.66 / 7.31 | 0.80 / 0.75 | 201 662 / 186 561 | 2 385 798 / 227 710 (9.54%) | 45.82 / 46.01 | +0.781 | 30.17 |
| B2-G4 | 8.46 / 8.13 | 0.85 / 0.80 | 219 906 / 203 150 | 3 229 233 / 253 089 (7.84%) | 49.46 / 49.68 | +0.761 | 29.19 |
| B2-G8 | 8.23 / 7.92 | 0.90 / 0.85 | 208 390 / 196 227 | 2 896 958 / 238 802 (8.24%) | 50.77 / 50.96 | +0.786 | 28.43 |
| B3-G1 | 7.90 / 7.54 | 0.90 / 0.84 | 160 693 / 148 896 | 2 035 840 / 182 882 (8.98%) | 45.15 / 45.20 | +0.705 | 29.71 |
| B3-G4 | 7.84 / 7.51 | 0.77 / 0.72 | 129 624 / 120 043 | 1 908 210 / 148 551 (7.78%) | 46.96 / 47.05 | +0.708 | 27.25 |
| B3-G8 | 7.84 / 7.58 | 0.90 / 0.87 | 123 959 / 117 047 | 1 875 697 / 142 542 (7.60%) | 51.61 / 51.87 | +0.820 | 26.56 |

**Ответы:**
1. **Успешное выполнение действий не восстановилось:** gain повышает число успешных dig/build (B2G8 6.87M/6.82M против 4.60M/4.55M у G1; B3G8 3.75M/3.71M против 2.79M/2.75M), но success rates остаются существенно ниже BASELINE (dig 17.7–21.6% против 30.1%, build 17.1–21.0% против 30.0%); eat successes растут лишь умеренно у B2G4 (264 863 против 239 229), а success rate падает (0.688% против 0.818%); move successes и distance/move снижаются (B2G8 10.05M / 0.799; B2G4 13.38M / 0.777; B3G8 7.14M / 0.756 против 14.37M/0.651 у B2G1; во всех случаях ниже BASELINE 21.13M/0.839). Доля control limit растёт (turn 50–96→67–87% у B2G4/G8, speed 58–67→86–96%), но это увеличивает в основном попытки/неудачные действия, а не эффективность.
2. **Потребление еды:** немного выросло только у B2: G4 503.738 (+11.3% к G1 452.752), G8 475.252 (+5.0%), но всё равно 42–45% от BASELINE 1109.928; у B3 G4/G8 упало до 294.468/282.482 (ниже G1 363.146). Eat success rate у B2G4/G8 ниже G1 (0.688/0.687% vs0.818%).
3. **Fitness/выживаемость:** лучшие изменения у B2-G4: avg_pop 78.268 (G1 73.726), avg_fit 7.825 (G1 6.697), lifetime_fit 4.053 (G1 3.792), food 503.7, stuck 26.29% (G1 46.65%), distance133.36; но final_pop остаётся 8, crash-эпизодов 28 против 4. У B2-G8 avg_fit7.105, final_pop128, stuck19.76%, но avg_pop71.47 и distance111.72. У B3 gain ухудшает популяцию/fitness (B3G4 53.538/4.952/2.952; B3G8 51.308/4.523/2.972). До BASELINE (122.398/26.843/7.358/1109.9) ни один вариант не приближается.
4. **Лучший коэффициент:** B2-G4 — лучший среди экспериментальных по avg_pop, avg_fit, lifetime_fit, food consumed и distance; B2-G8 даёт больше успешных dig/build и ниже stuck, но хуже по движению/pop/fit. Ни один gain не восстанавливает BASELINE; B3 gain не помогает. Рабочий код оставлен в BASELINE, ничего не исправлялось.

## 2026-12-30 — Task 10.9E: Action Decision Quality Diagnostics

Эксперимент исключительно диагностический; поведение симуляции, нейросеть, веса/bias/пластичность, сенсоры, механика действий, RNG, экология и параметры не менялись. Рабочий код репозитория остался в BASELINE; коммит не создавался.

**Базы эксперимента:** временные копии `/tmp/task109e_src{A,B2,B3}`:
- A — точный BASELINE из репозитория.
- B2 — Bounded Recurrent Feedback: `in[34+k] = clamp_fixed(o.prev_out[k], -FIXED_ONE, FIXED_ONE)` (Task 10.9B.2).
- B3 — Independent Recurrent State: отдельный `recurrent_state[OUT]`, leaky integrator `/8`, обновление после `forward_plastic` до `act`, сброс при reset/birth (Task 10.9B.3).
Для всех: world seed 1000, RNG 12345, `AGE_DEATH_MODE=1`, `TOTAL_TICKS=1000000` (500 периодов), по 2 запуска каждого варианта. G4/G8 не использовались.

**Диагностика:** общий read-only модуль `quality_diag.h/.cpp` + хуки в копии `main_host.cpp` (захват `in/out` до `act`, факта eat/dig/build/move и позиций после `act`, owner-карта растений для `PLANT_MATURE`), 500 строк × 306 колонок (агрегаты за период, без per-tick логов; расстояние до ближайшей зрелой еды — выборка каждые 100 тиков). Ничего не записывается в мир/организмы, порядок операций не изменён.
- «Зрелая еда» = клетка с `food>0`, принадлежащая растению в состоянии `PLANT_MATURE` по owner-карте; «видимая» = в окне сенсоров 5×5 (включая текущую клетку); ситуации eat взаимоисключающие: `on_cell` (зрелая на клетке), `visible` (зрелая в окне, но не на клетке), `none` (зрелой в окне нет). Дополнительно считаются opportunity по любой еде (`any`).
- Успех eat = фактическое потребление клетки через действие eat (`w.food_units < pre.food_units`); съедание buried-еды через dig успехом eat не считается.
- Move-ситуации: `move_free` (клетка впереди не стена/организм/в границах), `move_obstacle`, `move_mature_ahead` (зрелая еда в клетке впереди), `move_mature_side_behind` (видимая зрелая еда не впереди). «В сторону еды» = скалярное произведение heading после turn на вектор к ближайшей видимой зрелой еде >0.
- Dig/build: `*_possible` — точная проверка возможности успеха (`target_wall && material<MAX_MATERIAL`; `target_empty && material>0 && wall_count<max_walls`); `useless` = попытка при `!possible`; `repeated_useless` = бесполезная попытка на следующем тике тем же организмом в той же локальной 3×3 ситуации (сигнатура стен/еды/зрелой еды).
- Action Opportunity: `opp_eat_*` (еда на клетке/в окне, mature/any), `move_free_ticks`, `dig_possible_ticks`, `build_possible_ticks`; сравнение с выбранными действиями — в таблицах ниже.
- Выходы нейросети: для 11 ситуаций (`eat_on_cell/visible/none`, `move_free/obstacle/mature_ahead/mature_side_behind`, `dig_possible/impossible`, `build_possible/impossible`) сохранены n, mean, mean_abs и std для `out[0..4]` в единицах fixed (1.0 = FIXED_ONE = 65536).

**Проверки:**
- Два запуска каждого варианта побайтно совпали (main.csv и action_quality.csv). Время: A 157/156 с, B2 95/96 с, B3 83/82 с.
- main.csv SHA-256 совпали с эталонными чистыми сборками (из Task 10.9D.2): A/BASELINE `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2`, B2 `e23c100e34fa127b8ad056d901d12d9a6e7fa400997971269dc4e23b692864b5`, B3 `f447b0c0126fcf9345253e08538d992f0ca67cabed3a90e6535a2f385970b69c`. Диагностическая сборка A дала идентичный main.csv обычной сборке; B2/B3 — эталонным чистым B2/B3.
- `action_quality` CSV SHA-256: BASELINE `5cd0ecf3a8e947239eec62ad765186fa85fcf345fd0ac4549cf0b1c4f959c968`; B2 `11684d3c2d1fffd6002ad55a0bcb7223f8ed8e11e49ffaef3d1cdf8fd05f4dac`; B3 `af5ac2879eb716b19eb8a046032b59d06ccbec635c9f5085fc13ca7af36e49ce`; comparison `4bc49c7858bf6ec1004e0b91b51ffac262b857cfd574599d2fe03893d7be4fda`.
- `ctest --test-dir build/linux-debug --output-on-failure` — 8/8 passed (81.43 с). `windows-cross` dist_check OK (6 files).
- Сохранены: `action_quality_baseline.csv`, `action_quality_B2.csv`, `action_quality_B3.csv`, `action_quality_comparison.csv` (349 метрик × 3 варианта).

### Сравнительная таблица (суммарно/взвешенно за 500 периодов)
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| Eat при доступной зрелой еде на клетке (попытки / opportunity-тики) | 47.92% | 33.86% | 27.47% |
| Eat при доступной зрелой еде в радиусе видимости (попытки / opportunity-тики) | 48.76% | 42.03% | 39.95% |
| Пропуск eat при зрелой еде на клетке | 52.08% | 66.14% | 72.53% |
| Пропуск eat при зрелой еде в радиусе | 51.24% | 57.97% | 60.05% |
| Успешность eat на клетке (успех / попытка) | 85.72% | 79.61% | 81.05% |
| Move при свободном направлении (попытка / тик) | 35.67% | 51.12% | 52.53% |
| Move при свободном направлении (попытка | speed>0) | 69.77% | 87.25% | 90.78% |
| Move в сторону зрелой еды (попытки / visible_mature-тики) | 18.10% | 26.16% | 25.09% |
| Успешность движения (успех / попытка) | 46.48% | 33.93% | 32.84% |
| Заблокированные перемещения (blocked / попытка) | 53.52% | 66.07% | 67.16% |
| Успешность движения в сторону еды (успех / попытка) | 57.37% | 46.01% | 45.20% |
| Dig при полезной возможности (попытки / possible-тики) | 47.17% | 22.07% | 14.96% |
| Dig без полезной возможности (% от dig-попыток) | 69.88% | 79.76% | 82.40% |
| Build при полезной возможности (попытки / possible-тики) | 48.52% | 26.60% | 20.57% |
| Build без полезной возможности (% от build-попыток) | 70.04% | 79.23% | 83.92% |
| Отмена движения из-за dig/build (% от move-requests) | 28.04% | 11.11% | 7.84% |
| Отмена движения из-за dig/build (события) | 17 712 460 | 5 294 026 | 3 346 355 |
| Бесполезные повторные действия (repeated_useless_total) | 22 842 012 | 14 055 790 | 14 337 107 |
| Бесполезные повторные действия на 1000 org_ticks | 186.81 | 190.71 | 222.51 |
| Повторные среди бесполезных | 27.82% | 39.63% | 52.36% |

Дополнительно: бесполезных dig/build всего 82 112 577 / 35 466 348 / 27 383 420; dig-успех при возможной попытке 100% во всех вариантах (build также 100%); move_free success 73.47% / 60.22% / 58.98%; move_obstacle attempt 38.51% / 62.92% / 68.31% (при success 24.55% / 15.43% / 15.88%); средний шаг за успешное перемещение 0.839 / 0.651 / 0.550 клетки; расстояние до ближайшей зрелой еды до/после движения (только moved-выборка): 14.193→14.211 / 16.034→16.045 / 16.314→16.321 клетки (delta +0.018 / +0.012 / +0.007).

### Контекст популяции/экологии
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| org_ticks | 122 274 316 | 73 703 098 | 64 434 663 |
| avg_pop / final_pop | 122.398 / 128 | 73.726 / 8 | 64.548 / 128 |
| births / deaths | 77 795 / 77 922 | 46 492 / 48 366 | 38 540 / 40 625 |
| avg_fit / final avg_fit | 26.843 / 19.109 | 6.697 / 0 | 6.154 / 5.484 |
| avg_lifetime_fit | 7.358 | 3.792 | 3.343 |
| food units / период | 1109.928 | 452.752 | 363.146 |
| stuck_pct | 18.785% | 34.315% | 37.174% |
| move dist / 1000 org_ticks | 145.040 | 126.954 | 110.306 |
| crash raw периодов | 13 | 144 | 128 |
| Видимая зрелая еда (% org_ticks) | 7.51% | 7.31% | 7.54% |
| Зрелая еда на клетке (% org_ticks) | 0.79% | 0.75% | 0.84% |
| Видимая любая еда (% org_ticks) | 7.93% | 7.66% | 7.90% |
| Еда на клетке (любая, % org_ticks) | 0.86% | 0.80% | 0.90% |
| dig_possible / build_possible (% org_ticks) | 30.64% / 29.65% | 28.25% / 23.20% | 28.91% / 20.74% |

### Распределения выходов по ситуациям (mean_abs, fixed units; полные mean/mean_abs/std в CSV)
| Ситуация | BASELINE (out0..out4) | B2 (out0..out4) | B3 (out0..out4) |
|---|---|---|---|
| eat_on_cell | 14660 / 14687 / 14670 / 14690 / 14663 | 15.05 / 15.25 / 15.11 / 14.94 / 14.78 | 10.29 / 9.87 / 10.40 / 9.89 / 10.17 |
| eat_visible | 15151 / 15157 / 15153 / 15150 / 15150 | 6.15 / 6.25 / 6.24 / 6.08 / 6.02 | 3.46 / 3.33 / 3.68 / 3.34 / 3.46 |
| eat_none | 15445 / 15446 / 15444 / 15447 / 15446 | 5.04 / 5.19 / 5.15 / 5.06 / 5.02 | 1.99 / 2.05 / 2.13 / 1.99 / 2.06 |
| move_free | 15498 / 15500 / 15497 / 15500 / 15499 | 6.71 / 6.82 / 6.76 / 6.66 / 6.60 | 2.81 / 2.81 / 2.90 / 2.68 / 2.82 |
| move_obstacle | 15349 / 15351 / 15349 / 15351 / 15351 | 3.87 / 4.05 / 4.02 / 3.95 / 3.91 | 1.60 / 1.68 / 1.80 / 1.70 / 1.72 |
| move_mature_ahead | 14746 / 14748 / 14743 / 14743 / 14742 | 9.88 / 9.98 / 9.98 / 9.77 / 9.68 | 7.20 / 6.80 / 7.47 / 6.89 / 7.09 |
| move_mature_side_behind | 15137 / 15145 / 15140 / 15140 / 15136 | 6.72 / 6.83 / 6.80 / 6.64 / 6.58 | 3.83 / 3.71 / 4.04 / 3.71 / 3.84 |
| dig_possible | 15285 / 15286 / 15285 / 15287 / 15287 | 4.32 / 4.49 / 4.46 / 4.39 / 4.33 | 1.61 / 1.69 / 1.80 / 1.67 / 1.72 |
| dig_impossible | 15478 / 15480 / 15477 / 15480 / 15479 | 5.53 / 5.67 / 5.62 / 5.53 / 5.49 | 2.38 / 2.40 / 2.51 / 2.34 / 2.42 |
| build_possible | 15749 / 15752 / 15747 / 15749 / 15750 | 6.65 / 6.80 / 6.72 / 6.61 / 6.63 | 2.80 / 2.86 / 2.88 / 2.70 / 2.90 |
| build_impossible | 15279 / 15281 / 15280 / 15282 / 15281 | 4.75 / 4.89 / 4.86 / 4.78 / 4.71 | 1.99 / 2.03 / 2.15 / 2.00 / 2.04 |

Ключевые срезы по eat (out[2], fixed): eat_on_cell mean/mean_abs/std — A 32.78/14670.25/17883.96, B2 2.85/15.11/29.48, B3 0.42/10.40/22.78; eat_visible mean_abs — A 15152.66, B2 6.24, B3 3.68; eat_none mean_abs — A 15443.86, B2 5.15, B3 2.13.

**Ответы на главный вопрос:**
1. **B2/B3 «видят» полезные возможности практически так же, как BASELINE:** доля тиков с видимой зрелой едой 7.31–7.54% против 7.51%, с едой на клетке 0.75–0.84% против 0.79%, с любой видимой едой 7.66–7.90% против 7.93%; доля possible-тиков dig/build также сопоставима (28–30%/21–29%). Сенсорная доступность и экология не объясняют разрыв.
2. **Главная причина — неправильный/подавленный выбор действий из-за масштаба выходов:** во всех ситуациях амплитуда out у B2/B3 в тысячи раз меньше BASELINE (mean_abs ~4–15 у B2 и ~2–10 у B3 против ~14 700–15 750), поэтому управляющие пороги и насыщение почти не достигаются: попытки eat при зрелой еде на клетке падают 47.9%→33.9%/27.5% (пропуск 52.1%→66.1%/72.5%), захват полезной dig-возможности 47.2%→22.1%/15.0%, build — 48.5%→26.6%/20.6%. При этом B2/B3 чаще запрашивают движение (speed>0 64.6%/66.3% org_ticks против 51.7%; move по свободному направлению 51.1%/52.5% против 35.7%), но движутся в сторону еды не чаще (18.1%→26.2%/25.1% от visible_mature-тиков) и успешнее от этого не становятся; доля бесполезных dig/build-попыток растёт до 79.8%/82.4% (dig) и 79.2%/83.9% (build) против ~70% у A; повторные бесполезные действия составляют уже 39.6%/52.4% бесполезных против 27.8%.
3. **Физика мира не мешает правильно выбранному действию, но сильнее блокирует движение B2/B3:** если возможность выбрана корректно, успех eat на клетке 79.6–81.1% (у A 85.7%), dig/build при possible-попытках — 100% во всех вариантах. Однако движение у B2/B3 успешно лишь в 33.9%/32.8% попыток (blocked 66.1%/67.2% против 53.5% у A), потому что они чаще пытаются двигаться в препятствие (62.9%/68.3% obstacle-тиков против 38.5%) и делают более короткий шаг (0.651/0.550 клетки против 0.839); в результате stuck 34.3%/37.2% против 18.8%, distance/1000 127/110 против 145.
4. **Итог:** B2/B3 не «слепые» и не «правильно выбирают, но физика не даёт» — они прежде всего **неправильно/недостаточно выбирают действия** из-за сжатия амплитуды выходов рекуррентной обратной связью; следствие — пропуск большинства eat/dig/build-возможностей, рост доли бесполезных и повторных действий; физика дополнительно блокирует их более частые попытки движения в неблагоприятных направлениях. B3 по всем ключевым метрикам хуже B2 (сильнее сжаты выходы, ниже захват возможностей, выше stuck/repeated, ниже food/fitness/pop). Никакие искусственные награды/fitness не вводились, рабочий код оставлен в BASELINE.

## 2026-12-30 — Task 10.9F: Neural Output and Action Threshold Analysis

Эксперимент диагностический; архитектура, веса/bias, пластичность, мутации, сенсоры, механика действий, RNG, экология и параметры симуляции не менялись. Рабочий код репозитория остался в BASELINE; коммит не создавался. В горячем цикле использованы только статические массивы/счётчики (без динамических аллокаций); на диск писались агрегаты за период и итоговые сводки.

**Базы:** временные копии `/tmp/task109f_src{A,B2,B3}`. A — точный BASELINE из репозитория. B2 — clamp `prev_out` в `in[34..38]` (`clamp_fixed(o.prev_out[k], -FIXED_ONE, FIXED_ONE)`). B3 — отдельный `recurrent_state[OUT]` с leaky-интегратором `/8` (update после `forward_plastic` до `act`, сброс при reset/birth). Условия: world seed 1000, RNG 12345, `AGE_DEATH_MODE=1`, 1 000 000 тиков (500 периодов), по 2 идентичных запуска.

**Диагностика (`neural_diag.h/.cpp` + read-only хуки в `main_host.cpp` и счётчики в `plasticity.cpp` только в диагностических копиях):**
- Все значения выходов/весов/активаций выводятся в Q16.16 (fixed): 1.0 = 65536 raw int32.
- Гистограммы: в `neural_output_*.csv` строка `hist` — 65 грубых лог2-бинов: bin0=точный 0; bin1..32 — положительные октавы raw∈[2^(b-1),2^b), bin33..64 — отрицательные зеркально. Внутри для квантилей использована гистограмма 16 бинов/октаву (≈4.4% разрешение), поэтому p5/p25/median/p75/p95 — оценки по гистограмме.
- Пороги/ограничения: out0 turn — фактический clamp при `|out0|>=0.5` (при `TURN_SCALE=0.1` даёт ±`MAX_TURN_PER_TICK`); out1 speed — clamp при `out1<=-0.5` (speed=0) или `>=0.5` (speed=1); out2 eat — порог 0.3; out3/out4 dig/build — порог 0.5.
- Ситуации: `eat_on_cell` (зрелая еда на клетке), `eat_visible` (зрелая еда в окне 5×5, но не на клетке), `eat_none` (зрелой еды в окне нет); `move_free`/`move_obstacle` (целевая клетка по направлению после turn свободна / препятствие); `dig_possible`, `build_possible` (точные условия успеха действия). Возрастные группы: 0–999, 1000–4999, 5000–19999, 20000+. Питание: `feeding_recent` — успешный eat (включая buried через dig) был ≤100 тиков назад; `feeding_long_absence` — нет успешного питания ≥500 тиков (или вообще не ел при возрасте ≥500). `died_energy` — организмы, погибшие от энергии; `reproduced` — успешно размножившиеся (группы могут пересекаться; классификация только постфактум, на симуляцию не влияет).
- Скрытый слой: выборка каждого 8-го organism-тика (активность, распределение активаций, per-unit статистика; active = h>0; low activity = h≤0.01 fixed); корреляции h→out — каждый 64-й тик.
- Пластичность: clipping всех обновлений весов посчитан точно (сравнение raw/clamped); распределения eligibility/delta/drift и суммы — выборка каждого 64-го organism-тика (≈305.7M / 184.3M / 161.1M значений для A/B2/B3); per-organism итоговый drift `|w2_plastic - w2_genetic|` посчитан точно при финализации; сравнение успешных/погибших — по per-org метрикам.
- Рекуррентность: `in[34..38]` (фактическая обратная связь A/B2/B3); delta/смена знака между последовательными тиками одного организма; корреляции 5×5 `prev_feedback(t)` → `out(t+1)`.
- Последовательности: фиксированная выборка max 8 окон по 100 последовательных тиков, старт каждые 5000 тиков (детерминированный сдвиг слота); хранятся out, in, hidden, energy, успешность действий; агрегируются autocorr1, смены знака, пересечения порогов, flat-run (|Δ|≤65 raw ≈0.001 fixed), корреляции с энергией и видимой едой. Всего окон/тиков: A 1497/149700, B2 1495/149500, B3 1489/148900.
- Генетика: скан весов всех живых геномов каждый период; отдельно когорты новых геномов (новый id: основатели + потомки) в периодах 0–9 и 490–499; «near inactive» = |w|≤0.01 fixed.

**Проверки:**
- Два запуска каждого варианта побайтно совпали по `main.csv`, `neural_output.csv`, `neural_metrics.csv` (SHA-256 ниже). Время: A 282/282 с, B2 120/120 с, B3 103/104 с.
- main.csv SHA-256 совпали с эталонами чистых сборок: A `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2`, B2 `e23c100e34fa127b8ad056d901d12d9a6e7fa400997971269dc4e23b692864b5`, B3 `f447b0c0126fcf9345253e08538d992f0ca67cabed3a90e6535a2f385970b69c`.
- `neural_output` SHA-256: baseline `ef9582d6ac1825c1e549c2cdce03d13a2cb867b178d1e6d3bbc9705372aaa7f1`; B2 `4fc343df5b003412bb1c1c9e1cf04612947da8ec540b4c094e3f74637e4f3237`; B3 `1c502f6a19ba7085b290d6fc103e85410a5cfb1443e3e3c564e8a77604f02ed4`.
- Сводные файлы SHA-256: `neural_weights_comparison.csv` `25c518dc4b6fbf165ad7bcd120e3dad32f6f9100f2845d2d3e32c66fba0094d3`; `neural_plasticity_comparison.csv` `b2b210ac202cf0d9434aa2e03a1628cfe394914b534c67e729ba97966b95607f`; `neural_activity_comparison.csv` `10c03e26745045605b009c859dccba9084532087ec9c28075b11ce85091c71e9`; `neural_output_comparison.csv` `f405172bc98b45df704ae16634d4649c0a5534ab7c492f425e39a16273820fd3`.
- `ctest --test-dir build/linux-debug --output-on-failure` — 8/8 passed (81.60 с). `windows-cross` dist_check OK (6 files).
- Сохранены: `neural_output_baseline.csv`, `neural_output_B2.csv`, `neural_output_B3.csv`, `neural_weights_comparison.csv`, `neural_plasticity_comparison.csv`, `neural_activity_comparison.csv`, `neural_output_comparison.csv`.

### 1. Распределения пяти выходов (все organism-ticks; Q16.16 fixed)

| Выход | Вариант | mean_abs | std | median | p5/p95 | above% | clamp% |
|---|---|---:|---:|---:|---:|---:|---:|
| out0 turn | BASELINE | 15418.66 | 18350.74 | -0.0003 | -29184/29184 | 47.98 | 96.11 |
| out0 turn | B2 | 5.19 | 12.21 | -0.0003 | -15.25/14.75 | 29.86 | 62.14 |
| out0 turn | B3 | 2.16 | 6.62 | -0.0002 | -4.375/4.625 | 23.68 | 50.35 |
| out1 speed | BASELINE | 15420.69 | 18352.79 | -0.0077 | -29184/29184 | 48.37 | 96.70 |
| out1 speed | B2 | 5.33 | 12.32 | -0.0400 | -13.75/16.50 | 31.67 | 67.04 |
| out1 speed | B3 | 2.20 | 6.43 | -0.0840 | -4.625/4.375 | 24.72 | 58.44 |
| out2 eat | BASELINE | 15418.17 | 18350.42 | 0.0105 | -29184/29184 | 48.73 | 48.73 |
| out2 eat | B2 | 5.29 | 12.30 | 0.0400 | -14.25/15.75 | 39.66 | 39.66 |
| out2 eat | B3 | 2.30 | 6.75 | 0.0342 | -4.375/5.125 | 36.25 | 36.25 |
| out3 dig | BASELINE | 15420.69 | 18352.68 | 0.0013 | -29184/29184 | 47.98 | 47.98 |
| out3 dig | B2 | 5.20 | 12.21 | -0.0220 | -15.75/14.25 | 30.81 | 30.81 |
| out3 dig | B3 | 2.15 | 6.56 | -0.0342 | -4.625/4.125 | 24.56 | 24.56 |
| out4 build | BASELINE | 15420.17 | 18352.29 | -0.0615 | -29184/29184 | 48.01 | 48.01 |
| out4 build | B2 | 5.16 | 12.17 | -0.0439 | -15.75/13.25 | 29.71 | 29.71 |
| out4 build | B3 | 2.22 | 6.54 | -0.0115 | -4.875/4.375 | 26.52 | 26.52 |

Полные min/max/mean/ниже-порога/p25/p75/hist — в `neural_output_comparison.csv` и `neural_output_*.csv`. Min/max: A ±32768, B2 ≈−347..+347, B3 ≈−422..+449. Средние (signed) близки к 0 во всех вариантах; p5/p95 A ±29184, B2 ≈±15, B3 ≈±4.6 (fixed).

### 2. Изменение амплитуды по периодам и возрасту
| Выход | mean_abs early10→late10 BASELINE | B2 | B3 |
|---|---:|---:|---:|
| out0 | 13011.74→16348.61 | 2.879→0.803 | 1.195→0.878 |
| out1 | 13020.29→16350.45 | 2.770→1.137 | 1.293→1.011 |
| out2 | 13027.48→16346.11 | 2.780→0.967 | 1.161→1.094 |
| out3 | 13022.94→16338.09 | 2.584→0.993 | 1.092→0.937 |
| out4 | 13028.93→16364.58 | 2.599→0.952 | 1.231→0.958 |

Первый период (0–2000 тиков), mean_abs out2: A 5452.54, B2 1.2717, B3 0.8270. Каждый начальный тик сети A/B2/B3 стартуют одинаково (`prev_out=0`, одинаковые геномы/RNG), затем расходятся из-за обратной связи. По возрастам mean_abs out2 (A/B2/B3): age0–999 14913.5/4.94/2.30; 1000–4999 15998.2/5.75/2.22; 5000–19999 16371.1/8.09/3.33; 20000+ 16384.9/4.48/8.35 (малая выборка B2/B3: 18 484/42 182 тика). Снижения с возрастом нет.

### 3. Реакция сети на ситуации (ключевые выходы; mean / mean_abs / above%)
| Ситуация | Выход | BASELINE | B2 | B3 |
|---|---|---|---|---|
| еда на клетке | out2 eat | 32.78 / 14670.25 / 47.92% | 2.85 / 15.11 / 33.86% | 0.42 / 10.40 / 27.47% |
| зрелая еда видна | out2 eat | 8.48 / 15152.66 / 48.86% | 0.35 / 6.24 / 42.97% | 0.51 / 3.68 / 41.51% |
| зрелой еды нет | out2 eat | 3.06 / 15443.86 / 48.72% | 0.32 / 5.15 / 39.47% | 0.20 / 2.13 / 35.94% |
| впереди свободно | out1 speed | -1.92 / 15501.74 / 48.57% | 0.665 / 6.82 / 32.64% | 0.035 / 2.81 / 23.31% |
| впереди препятствие | out1 speed | 3.42 / 15349.57 / 48.20% | 0.096 / 4.05 / 30.82% | 0.047 / 1.69 / 25.92% |
| dig возможен | out3 dig | 0.48 / 15287.23 / 47.17% | -0.671 / 4.39 / 22.07% | -0.453 / 1.67 / 14.96% |
| build возможен | out4 build | 0.015 / 15749.82 / 48.52% | -2.253 / 6.63 / 26.60% | -1.269 / 2.90 / 20.57% |

Для сравнения overall above%: out2 48.73/39.66/36.25; out3 47.98/30.81/24.56; out4 48.01/29.71/26.52. Полные распределения всех 5 выходов по 7 ситуациям (n, min/max/mean/mean_abs/std/median/p5/p25/p75/p95/zero/hist) — в `neural_output_comparison.csv` (секция `situation`).

### 4. Возраст, питание, успешность организма
| Группа | BASELINE out2 mean_abs / above% | B2 | B3 |
|---|---|---|---|
| feeding_recent (≤100 тиков после еды) | 16028.29 / — | 9.437 / — | 5.893 / — |
| feeding_long_absence (≥500 тиков без еды) | 15539.66 / — | 5.086 / — | 2.065 / — |
| died_energy | 15416.64 / 48.72% | 5.293 / 39.66% | 2.305 / 36.25% |
| reproduced | 16189.37 / 49.83% | 6.616 / 43.74% | 3.047 / 38.59% |

Тики групп питания: A recent 11.58M / absence 60.67M; B2 4.98M / 42.43M; B3 4.18M / 38.11M. Организмов: died_energy 77 922 / 48 366 / 40 625; reproduced 9 708 / 7 140 / 6 246. По всем выходам репродуцировавшие имеют выше mean_abs/above%, чем погибшие от энергии: у B2 +26–28% по mean_abs, у B3 +34–40%, у A +5%. Успешные организмы также имеют выше пластическую активность (см. ниже).

### 5. Генетические веса
| Параметр | Вариант | mean_abs | std | min/max | zero% | near<0.01% |
|---|---|---:|---:|---:|---:|---:|
| w1 | BASELINE | 0.3819 | 0.5167 | -3.49/4.42 | 0.001 | 2.28 |
| w1 | B2 | 0.2384 | 0.3364 | -3.55/3.02 | 0.003 | 3.60 |
| w1 | B3 | 0.2357 | 0.3350 | -3.65/3.83 | 0.002 | 3.59 |
| w2 | BASELINE | 0.3992 | 0.5455 | -3.26/3.28 | 0.0002 | 2.00 |
| w2 | B2 | 0.2402 | 0.3395 | -2.53/2.31 | 0.008 | 3.44 |
| w2 | B3 | 0.2388 | 0.3373 | -2.43/2.32 | 0.001 | 3.90 |

Для b1 mean_abs/std: A 0.4201/0.5538, B2 0.2267/0.3093, B3 0.2343/0.3226; near% 1.86/3.32/3.83, zero% ≈0/0/0.003. Для b2 mean_abs/std: A 0.4254/0.5154, B2 0.2073/0.2831, B3 0.2171/0.3133; near% 1.89/5.89/4.66. Диапазоны min/max b1 A -2.33/2.73, B2 -2.08/1.99, B3 -2.38/1.83; b2 A -2.17/1.79, B2 -1.48/1.35, B3 -1.84/1.80.

| Параметр | early10→late10 mean_abs A | B2 | B3 | early10→late10 std A | B2 | B3 |
|---|---:|---:|---:|---:|---:|---:|
| w1 | 0.139→0.519 | 0.178→0.169 | 0.156→0.167 | 0.193→0.661 | 0.242→0.227 | 0.212→0.226 |
| b1 | 0.141→0.571 | 0.178→0.167 | 0.151→0.162 | 0.192→0.704 | 0.242→0.218 | 0.207→0.216 |
| w2 | 0.140→0.567 | 0.175→0.170 | 0.159→0.168 | 0.190→0.732 | 0.233→0.227 | 0.219→0.227 |
| b2 | 0.135→0.661 | 0.185→0.147 | 0.146→0.175 | 0.178→0.565 | 0.221→0.189 | 0.180→0.240 |

Новые геномы (early10→late10 mean_abs w1): A 0.142→0.521 (std 0.196→0.665), B2 0.180→0.248 (0.245→0.329), B3 0.155→0.184 (0.211→0.250); near-inactive к late10: A 1.42%, B2 3.31%, B3 4.04%. Деградации в ноль/распада весов B2/B3 нет; baseline, наоборот, сильно разгоняет генетические веса (mean_abs/std растут в 3–4 раза).

### 6. Пластичность
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| eligibility mean_abs / std (fixed) | 14508.55 / 17391.66 | 130.87 / 661.15 | 59.25 / 409.37 |
| eligibility p5/p95 | -28160 / 28160 | -264 / 220 | -82 / 74 |
| eligibility zero% | 0.545 | 7.566 | 9.006 |
| delta mean_abs / p5..p95 | 7.077 / -13.75..13.75 | 0.065 / -0.042..0.046 | 0.017 / -0.0055..0.0060 |
| delta zero% | 4.967 | 42.287 | 46.886 |
| clip events (count) | 9 468 032 268 | 455 149 811 | 229 057 306 |
| clip% от weight updates | 48.395 | 3.860 | 2.222 |
| ticks with clip% | 91.818 | 15.933 | 12.275 |
| drift |w2_plastic-w2| mean_abs | 2.152 | 0.738 | 0.638 |
| early10→late10 elig_abs | 11726→15457 | 46.44→5.57 | 12.85→34.51 |
| early10→late10 clip rate | 0.374→0.713 | 0.0160→0.0040 | 0.0143→0.0187 |

По outcome (per-org средние/итог): died_energy vs reproduced — elig_abs A 14506.9/15262.9, B2 130.87/176.82, B3 59.33/81.59; delta_abs A 7.055/9.997, B2 0.0651/0.1329, B3 0.0172/0.0368; clip rate A 0.4835/0.5241, B2 0.0386/0.0577, B3 0.0221/0.0399; итоговый drift (per-org mean) A 2.096/2.279, B2 0.607/1.081, B3 0.527/1.094; drift max A 4.17/4.35, B2 1.93/2.86, B3 1.70/2.87. Успешные (размножившиеся) имеют выше пластическую активность во всех вариантах, но у B2/B3 абсолютные значения на 2–3 порядка ниже baseline.

### 7. Скрытый слой и рекуррентность
| Метрика | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| hidden samples (каждый 8-й тик) | 15 284 290 | 9 212 888 | 8 054 333 |
| active neurons mean/min/max (h>0) | 16.02 / 2 / 30 | 16.41 / 4 / 29 | 16.06 / 3 / 30 |
| active% / low-activity% mean | 50.07% / 49.96% | 51.30% / 49.09% | 50.20% / 50.22% |
| hidden activation mean/std (fixed) | 6059.74 / 8957.94 | 0.529 / 0.873 | 0.474 / 0.820 |
| hidden p95 / zero% | 27136 / 49.93% | 2.31 / 48.70% | 2.06 / 49.80% |
| units used any / ≥10% / ≥50% | 32 / 32 / 22 | 32 / 32 / 18 | 32 / 32 / 19 |
| hidden→out mean_abs corr (5 выходов) | 0.0005–0.0006 | 0.0086–0.0141 | 0.0170–0.0211 |
| макс |corr| gives по выходам | 0.0014–0.0021 | 0.018–0.042 | 0.046–0.073 |

Все 32 скрытых нейрона активны в ≥39.7% выборки (в среднем ~16 активны одновременно); «мёртвых» нейронов нет. Абсолютные активации B2/B3 в ~11 000–12 800 раз меньше A при той же доле активных.

| Метрика обратной связи (среднее по 5 выходам) | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| fb mean_abs (fixed) | 15408–15411 | 0.637–0.695 | 0.296–0.414 |
| fb |value|≥1 / >1 | 95.3% / 95.3% | 50.3–52.6% / 0% | 0% / 0% |
| fb delta mean_abs (fixed) | 15418–15420 | 0.550–0.616 | 0.041–0.043 |
| fb sign flip% | 47.9–48.1% | 30.2–36.8% | 9.0–13.3% |
| corr(fb[k](t) → out[k](t+1)) | −0.0001..0.0001 | 0.463–0.473 | 0.346–0.376 |

### 8. Динамика во времени (выборка 100-тиковых окон)
| Метрика (среднее по 5 выходам) | BASELINE | B2 | B3 |
|---|---:|---:|---:|
| окон / тиков | 1497 / 149 700 | 1495 / 149 500 | 1489 / 148 900 |
| autocorr1 | ≈0.00 | 0.36–0.41 | 0.86–0.92 |
| смены знака / 100 тиков | 45.8–46.3 | 21.0–25.7 | 12.8–17.6 |
| пересечения порогов / 100 тиков (out2–4) | 45.3–45.7 | 18.4–19.8 | 9.7–11.4 |
| max flat-run mean (тиков) | 2.8–3.2 | 26.1–27.7 | 30.8–33.9 |
| flat ticks% / exact const% | 3.0–3.4% / 0.1–0.5% | 27.7–29.8% / 1.6–4.4% | 32.5–36.5% / 1.8–5.3% |
| corr с энергией / видимой едой | ≈−0.006..0.015 | −0.034..0.031 | −0.049..0.027 |
| ate / moved / dig / build success% | 0.40 / 17.48 / 14.01 / 14.00 | 0.10 / 17.74 / 3.97 / 3.95 | 0.11 / 18.04 / 2.18 / 2.16 |

B2/B3 дают значительно более инерционные, долго почти постоянные выходы (B3 сильнее B2); max flat-run достигает 99 тиков. Мгновенная корреляция выходов с энергией/видимой едой в окнах слабая; состояние питания/голодания проявляется в средних распределениях групп выше.

**Ответы на главные вопросы:**
1. **Почему амплитуда B2/B3 меньше?** Причина — рекуррентная обратная связь. В BASELINE в `in[34..38]` идёт неограниченный `prev_out`: в 95.3% тиков |fb|>1 (mean_abs 15409 fixed), почти равный выходу (15419), что замыкает положительную петлю; hidden активации вырастают до 6060 fixed, выходы — до 15419 fixed. B2 обрезает `prev_out` до ±1 (mean_abs fb 0.64–0.70, delta 0.55–0.62, |fb|≥1 50–53%), B3 сглаживает состояние `/8` (mean_abs 0.30–0.41, delta 0.041–0.043, sign flip 9–13%). В результате входы в скрытый слой остаются порядка сенсорных (hidden mean 0.53/0.47 vs 6060), а выходы — 5.2/2.2 fixed vs 15419 (в ~3000/7000 раз меньше). Внутренние веса/пороги/архитектура те же.
2. **Сразу или постепенно?** Практически сразу после инициализации, не постепенно в течение жизни. На старте (prev_out=0) сети идентичны; уже период 0 (2000 тиков) даёт mean_abs out2: A 5452.5, B2 1.27, B3 0.83; age-группы не показывают падения с возрастом (A 14914→16385; B2 4.94→8.09 до 5–20k; B3 2.30→3.33). Early10→late10 флуктуирует (B2 2.78→0.97; B3 1.16→1.09) вследствие популяционной динамики, а не прогрессирующей деградации организма.
3. **Снижается ли амплитуда из-за пластичности?** Нет, пластичность не причина. Расхождение есть уже до накопления пластического drift; eligibility/delta/clip у B2/B3 на 2–3 порядка меньше (elig 130.9/59.3 vs 14508.6; delta 0.065/0.017 vs 7.077; clip 3.86%/2.22% vs 48.4%), т.е. пластичность сама является следствием малых выходов/eligibility. Пластический drift B2/B3 меньше A (0.74/0.64 vs 2.15), успешные организмы имеют более высокую пластичность, а не наоборот; генетические w2 остаются ~0.24/0.34.
4. **Деградация генетических весов между поколениями?** Нет: у B2/B3 w1/w2 mean_abs ~0.236–0.240, std ~0.335–0.339, near-inactive 3.4–3.9%, zero <0.01%, early10→late10 почти без изменений (w1 mean_abs 0.178→0.169 B2; 0.156→0.167 B3; std 0.242→0.227/0.212→0.226); новые геномы late10 даже крупнее early10 (w1 mean_abs 0.180→0.248 B2, 0.155→0.184 B3). Деградации/распада нет. У BASELINE, напротив, генетические веса растут в 3–4 раза (w1 mean_abs 0.139→0.519, std 0.193→0.661), что связано с отбором/динамикой при неограниченной обратной связи.
5. **Различают ли сети полезные и бесполезные ситуации?** Частично да: распределения зависят от состояния — у B2 out2 mean на клетке с едой 2.85 против 0.35/0.32 (видимая/нет), mean_abs 15.11 vs 6.24/5.15; у B3 mean_abs 10.40 vs 3.68/2.13; out1 speed mean на свободном направлении B2 0.665 против 0.096 при препятствии. Но выбор действий неверен: при `dig_possible` out3 становится отрицательным (B2 mean −0.67 vs overall −0.31, above 22.1% vs 30.8%; B3 −0.45 vs −0.10, above 15.0% vs 24.6%), при `build_possible` out4 сильно отрицателен (B2 −2.25 vs −0.44, above 26.6% vs 29.7%; B3 −1.27 vs −0.07, above 20.6% vs 26.5%), а вероятность выше порога eat на клетке с едой не растёт (33.9%/27.5% против 38–43% в других eat-ситуациях). Сеть различает контекст по амплитуде/знаку, но для dig/build сигнал направлен против полезного действия.
6. **Сколько скрытых нейронов реально используется?** Все 32: каждый активен (h>0) в 39.7–59.0% выборки, 32/32 имеют active≥10%, 18–19 (B2/B3) и 22 (A) активны >50% тиков; в среднем одновременно активны 16.0–16.4 из 32 (ReLU ~50% нулей), мёртвых нет. Разница не в числе используемых нейронов, а в масштабе их активаций (mean 0.53/0.47 vs 6060 fixed).
7. **Отличается ли динамика успешных от погибающих?** Да, но это скорее следствие активности: reproduced имеют выше mean_abs всех выходов (B2 6.52–6.62 vs 5.19–5.34 у died_energy, +26–28%; B3 2.88–3.05 vs 2.16–2.30, +34–40%; A 16190 vs 15417, +5%), выше долю above-порогов и выше пластичность (elig/delta/clip/drift; например B2 clip rate 5.77% vs 3.86%, drift 1.081 vs 0.607). При недавнем успешном питании mean_abs out2 выше, чем при длительном голодании: B2 9.44 vs 5.09, B3 5.89 vs 2.07 (A 16028 vs 15540). B2/B3 чувствительнее к состоянию питания по относительной амплитуде, но абсолютно остаются сильно ниже A.
8. **32 нейрона — ограничение ёмкости?** Оснований считать это ограничением нет: все 32 используются, saturation/zero pattern такой же, как у A (≈50% нулей), baseline с теми же 32 нейронами достигает амплитуд 15k fixed и порогов действий; падение B2/B3 объясняется масштабом рекуррентного входа, а не нехваткой/насыщением скрытых нейронов. Корреляции hidden→out слабы во всех вариантах (mean_abs 0.0005–0.021), у B2/B3 даже выше, чем у A; признаков потери ёмкости или мёртвых нейронов нет.

**Итог:** деградация выходов B2/B3 не вызвана пластичностью, мутациями/дрейфом генетических весов, дефицитом скрытых нейронов или сенсорной слепотой. Она возникает сразу из-за ограничения/сглаживания рекуррентной обратной связи: без неограниченного self-amplifying `prev_out` скрытые активации и выходы остаются в «сенсорном» масштабе, гораздо ниже/около порогов действий; при этом сеть частично различает ситуации, но сигналы для dig/build в полезных ситуациях инвертированы/подавлены, а выходы инерционны (особенно B3). Никаких исправлений и подборов коэффициентов в рамках задачи не выполнялось.

## 2026-12-30 — Task 10.9G: Recurrent Feedback Dynamics Experiment

Эксперимент диагностический: менялся только способ формирования `in[34..38]` (кроме A и диагностических хуков). Архитектура, веса/bias, активации, пластичность, мутации, сенсоры `in[0..33]`,`in[39..45]`, механика действий, экология, размножение, RNG и параметры не менялись. Рабочий код репозитория остался в BASELINE; коммит не создавался.

**Варианты** (временные копии `/tmp/task109g_src{A,B,C,D}`):
- A — точный BASELINE: `in[34+k] = prev_out[k]` без ограничений.
- B — `clamp_fixed(prev_out[k], -2.0, +2.0)` (`FEEDBACK_LIMIT=from_int(2)`).
- C — `clamp_fixed(prev_out[k], -4.0, +4.0)` (`FEEDBACK_LIMIT=from_int(4)`).
- D — `clamp_fixed(prev_out[k], -8.0, +8.0)` (`FEEDBACK_LIMIT=from_int(8)`).
Условия: world seed 1000, RNG 12345, `AGE_DEATH_MODE=1`, 1 000 000 тиков (500 периодов), по 2 запуска.

**Диагностика (только в копиях):** `neural_diag` (выходы/скрытый слой/рекуррентность/ситуации/возраст/питание/исходы/генетика/пластичность/последовательности), счётчики действий и питания в тех же хуках, точный подсчёт переполнений int32 в `forward_plastic` (`mul`/`add`: события и evals с хотя бы одним переполнением). Значения — Q16.16 fixed (1.0=65536 raw). Гистограммы выходов: 65 грубых лог2-бинов (bin0=0; 1..32 положительные октавы raw∈[2^(b-1),2^b); 33..64 отрицательные); квантили — по внутренней 16-бинной/октаву гистограмме (≈4.4%); для lifetime-групп квантили по 65 грубым бинам. `near inactive` = |w|≤0.01 fixed. Пластичность: clipping всех обновлений точно, eligibility/delta/drift распределения — выборка каждого 64-го organism-тика; итоговый drift `|w2_plastic-w2_genetic|` посчитан точно при финализации; `w1` за жизнь не меняется (генетический), изменение w2 за жизнь = этот drift. Ситуации/возраст/питание/группы исходов — как в Task 10.9F (`feeding_recent` ≤100 тиков после eat; `feeding_long_absence` ≥500; `died_energy`; `reproduced`; классификация только постфактум). Последовательности: max 8 окон по 100 тиков каждые 5000 тиков, агрегированные autocorr1/смены знака/пороги/flat-run (|Δ|≤65 raw)/корреляции.

**Проверки:**
- Два запуска каждого варианта побайтно совпали по main.csv, feedback_actions.csv, neural_output.csv, neural_metrics.csv. Время: A 451/449 с, B 283/284 с, C 371/372 с, D 341/341 с.
- A main.csv SHA-256 `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2` — точно совпал с эталонным BASELINE (диагностика не влияет на симуляцию). Основные SHA: B `a619591a4e251f301d655dfb321ff245c6374cbf2c2965b7e8284ad32b3a7b1c`, C `5f85842c668acbad749b8c9b486549d41d02e59e3a4e4eb1f176aa42323bf9fd`, D `362945c1622c2c2a31a1ca30ffb4edcd4ca6c0c8747a693ebd7f4cfcff43f1a5`.
- Сохранённые файлы SHA-256: `feedback_A_baseline.csv` `81cf4ffc35e2e03eea352dd2a613368231be7f7cbf924f8fa0eb52186777febf`; `feedback_B_limit2.csv` `eaaa8b16f5d60e03a64d26045548e595cf7a563e0adb511131bb692de0ee7251`; `feedback_C_limit4.csv` `e921bb4564d777b709c774cef1483c2329af19b1d9b212fe0c16d6a1e58ad448`; `feedback_D_limit8.csv` `b25250c3b0dc8c16dee9daea70f66d7ce789b4d91fa506a7201b0f790073ed77`; `feedback_comparison.csv` `0dfa282c2d0e85fbecf1cad7aaf4dbe48fa0552f83956f9e235fa219dafc7b8f`; `feedback_neural_metrics.csv` `7a8bccdefe15ef83cc80ffae2c8a27a5b389670ed601867b6a126e3759e5d0f2`.
- `ctest --test-dir build/linux-debug --output-on-failure` — 8/8 passed (81.44 с). `windows-cross` dist_check OK (6 files).
- Сохранены: `feedback_A_baseline.csv`, `feedback_B_limit2.csv`, `feedback_C_limit4.csv`, `feedback_D_limit8.csv`, `feedback_comparison.csv`, `feedback_neural_metrics.csv`. Crash episodes: raw-период = `pmin*2 < prev_period_max`; эпизоды объединены с разрывом ≤10000 тиков.

### Популяция, выживаемость, итоги
| Метрика | A (baseline) | B (±2) | C (±4) | D (±8) |
|---|---:|---:|---:|---:|
| org_ticks | 122 274 316 | 93 196 657 | 120 075 628 | 107 240 233 |
| avg_pop / final_pop | 122.398 / 128 | 93.516 / 128 | 119.870 / 128 | 106.766 / 128 |
| min_pop / max_pop | 8 / 128 | 8 / 128 | 8 / 128 | 8 / 128 |
| births / deaths | 77 795 / 77 922 | 57 724 / 58 875 | 74 307 / 74 510 | 71 048 / 71 691 |
| seed_adds | 191 | 1 215 | 267 | 707 |
| crash raw периодов / эпизодов | 13 / 4 | 56 / 14 | 19 / 9 | 54 / 11 |
| avg_age | 2478.05 | 1526.82 | 1916.59 | 1476.55 |
| avg_fit / final_avg_fit | 26.843 / 19.109 | 13.547 / 13.961 | 19.761 / 25.094 | 13.877 / 18.664 |
| avg_lifetime_fit | 7.358 | 5.089 | 6.840 | 5.645 |
| avg_energy | 123.93 | 88.35 | 107.93 | 83.78 |
| avg_material / avg_builds | 0.986 / 292.68 | 0.784 / 168.18 | 0.944 / 220.57 | 0.900 / 221.56 |
| sat_pct (mean) | 92.88% | 62.05% | 83.98% | 75.62% |
| food units / период | 1109.93 | 712.39 | 977.92 | 830.09 |
| plant reseeds / grown cells | 1853 / 101 254 | 1190 / 65 476 | 1637 / 89 721 | 1390 / 76 097 |

### Действия и питание
| Метрика | A | B (±2) | C (±4) | D (±8) |
|---|---:|---:|---:|---:|
| eat attempts / successes / success% | 59 580 662 / 554 964 / 0.931% | 40 745 975 / 356 196 / 0.874% | 58 340 727 / 488 960 / 0.838% | 49 130 607 / 415 047 / 0.845% |
| dig attempts / successes / success% | 58 671 625 / 17 674 504 / 30.12% | 37 578 408 / 9 295 811 / 24.74% | 53 194 260 / 12 748 482 / 23.97% | 45 586 679 / 11 877 249 / 26.05% |
| build attempts / successes / success% | 58 705 449 / 17 589 993 / 29.96% | 38 829 664 / 9 237 506 / 23.79% | 52 420 158 / 12 668 838 / 24.17% | 45 555 862 / 11 802 591 / 25.91% |
| move attempts / successes / blocked | 45 464 304 / 21 132 513 / 24 331 791 | 42 295 978 / 16 494 423 / 25 801 555 | 51 809 947 / 23 503 369 / 28 306 578 | 46 026 417 / 20 069 169 / 25 957 248 |
| move success% / blocked% | 46.48% / 53.52% | 39.00% / 61.00% | 45.36% / 54.64% | 43.60% / 56.40% |
| stuck% (org_ticks) | 18.78% | 25.44% | 21.92% | 22.42% |
| move dist total / per1000 | 17 734 621 / 145.04 | 12 423 085 / 133.30 | 19 108 510 / 159.14 | 15 837 094 / 147.68 |
| mature_vis attempts% / success% / skip% | 48.76% / 5.552% / 51.24% | 45.81% / 4.885% / 54.19% | 50.26% / 5.590% / 49.74% | 46.35% / 5.177% / 53.65% |
| mature_on attempts% / skip% | 47.92% / 52.08% | 41.88% / 58.12% | 51.05% / 48.95% | 47.11% / 52.89% |
| mature_vis success / attempt% | 11.39% | 10.66% | 11.12% | 11.17% |
| food consumed total | 554 964 | 356 196 | 488 960 | 415 047 |
| distance to mature food mean / max | 14.942 / 104.96 | 16.715 / 133.19 | 16.458 / 98.83 | 15.625 / 110.03 |

### Численная динамика нейросети
| Метрика | A | B (±2) | C (±4) | D (±8) |
|---|---:|---:|---:|---:|
| out mean_abs (диапазон 5 выходов) | 15418.2–15420.7 | 12.27–12.71 | 28.87–29.33 | 48.31–48.51 |
| out std (диапазон) | 18350.4–18352.8 | 27.63–28.06 | 54.93–55.41 | 86.49–86.63 |
| hidden min / max | 0 / 32768 | 0 / 60.66 | 0 / 57.18 | 0 / 60.72 |
| hidden mean / mean_abs / std | 6059.74 / 6059.74 / 8957.94 | 1.106 / 1.106 / 1.952 | 1.730 / 1.730 / 2.926 | 2.355 / 2.355 / 4.093 |
| hidden zero% | 49.93% | 50.13% | 50.34% | 49.50% |
| active neurons mean / min / max | 16.02 / 2 / 30 | 15.96 / 3 / 29 | 15.89 / 4 / 28 | 16.16 / 4 / 29 |
| units any / ≥50% активных | 32 / 22 | 32 / 14 | 32 / 16 | 32 / 22 |
| above thr out2 / out3 / out4 | 48.73% / 47.98% / 48.01% | 43.72% / 40.32% / 41.66% | 48.59% / 44.30% / 43.66% | 45.81% / 42.51% / 42.48% |
| clamp out0 / out1 | 96.11% / 96.70% | 83.13% / 84.92% | 89.85% / 91.40% | 87.32% / 89.44% |
| overflow hidden evals (count / %) | 590 304 072 / 15.09% | 0 / 0% | 0 / 0% | 0 / 0% |
| overflow hidden events (mul / add) | 222 361 734 / 632 395 749 | 0 / 0 | 0 / 0 | 0 / 0 |
| overflow output evals (count / %) | 571 214 185 / 93.43% | 0 / 0% | 0 / 0% | 0 / 0% |
| overflow output events (mul / add) | 3 324 652 242 / 1 874 304 134 | 0 / 0 | 0 / 0 | 0 / 0 |
| fb mean_abs (диапазон) | 15408.3–15410.9 | 1.523–1.560 | 3.100–3.146 | 5.714–5.760 |
| fb delta mean_abs | 15418.6–15420.2 | 1.483–1.587 | 3.086–3.206 | 5.795–5.849 |
| fb limit_hit% (|fb|≥limit) | — (unbounded) | 62.75–65.39% | 64.78–66.33% | 60.81–61.20% |
| corr(fb[k](t)→out[k](t+1)) | ≈0 | 0.413–0.419 | 0.431–0.436 | 0.397–0.401 |

### Автокорреляция, инерционность, последовательности
| Метрика (среднее/диапазон по 5 выходам) | A | B (±2) | C (±4) | D (±8) |
|---|---:|---:|---:|---:|
| autocorr1 | -0.004..0.001 | 0.229–0.270 | 0.254–0.285 | 0.171–0.180 |
| смены знака / 100 тиков | 45.8–46.3 | 31.0–35.6 | 41.7–45.0 | 36.4–38.5 |
| пересечения порогов / 100 (out2–4) | 45.3–45.7 | 28.7–31.8 | 40.7–43.1 | 35.3–35.7 |
| max flat-run mean (тиков) | 2.8–3.2 | 17.3–18.4 | 4.2–4.7 | 10.5–11.5 |
| flat ticks% / exact const% | 3.0–3.4% / 0.1–0.5% | 18.1–19.4% / 1.0–3.1% | 4.5–5.1% / 0.3–0.7% | 11.1–12.4% / 0.8–1.8% |
| corr с энергией / видимой едой (окна) | ≈−0.005..0.006 | −0.021..0.038 | −0.011..0.031 | −0.024..0.043 |
| sequence ate / moved / dig / build % | 0.40 / 17.48 / 14.01 / 14.00 | 0.21 / 17.12 / 7.33 / 7.32 | 0.37 / 19.41 / 9.99 / 9.94 | 0.32 / 18.04 / 9.59 / 9.56 |

### Пластичность и обучение
| Метрика | A | B (±2) | C (±4) | D (±8) |
|---|---:|---:|---:|---:|
| eligibility mean_abs / std | 14508.55 / 17391.66 | 408.67 / 1729.45 | 1303.67 / 3665.20 | 1708.13 / 4252.29 |
| delta mean_abs / std | 7.077 / 39.823 | 0.1437 / 3.254 | 0.4038 / 6.212 | 0.9174 / 11.983 |
| clip% weight updates | 48.395% | 5.381% | 10.574% | 14.800% |
| ticks with clip% | 91.82% | 21.32% | 34.08% | 44.18% |
| drift mean_abs | 2.152 | 0.967 | 1.221 | 1.329 |
| early10→late10 eligibility_abs | 11726→15457 | 357→885 | 808→3192 | 1845→2695 |
| early10→late10 clip rate | 0.374→0.713 | 0.100→0.147 | 0.106→0.270 | 0.150→0.106 |
| early10→late10 drift | 1.675→2.583 | 1.207→1.529 | 1.247→1.920 | 1.515→1.405 |

### Генетика и успешность организмов
| Метрика | A | B (±2) | C (±4) | D (±8) |
|---|---:|---:|---:|---:|
| w1 mean_abs / std | 0.3819 / 0.5167 | 0.3862 / 0.5429 | 0.3950 / 0.5322 | 0.3197 / 0.4337 |
| w2 mean_abs / std | 0.3992 / 0.5455 | 0.3692 / 0.5191 | 0.3996 / 0.5343 | 0.3296 / 0.4486 |
| w1 early10→late10 mean_abs / std | 0.139→0.519 / 0.193→0.661 | 0.156→0.735 / 0.213→0.930 | 0.147→0.417 / 0.202→0.537 | 0.155→0.523 / 0.211→0.662 |
| w1 near inactive% / zero% | 2.275 / 0.0011 | 2.448 / 0.0008 | 2.057 / 0.0003 | 2.629 / 0.0016 |
| w2 near inactive% / zero% | 1.996 / 0.0002 | 2.862 / 0.0015 | 2.133 / 0.0023 | 2.428 / 0.0001 |
| reproduced / died_energy организмов | 9708 / 77922 | 7131 / 58875 | 8652 / 74510 | 9229 / 71691 |
| reproduced vs died_energy elig_abs | 15263 / 14507 | 509 / 406 | 1345 / 1297 | 1870 / 1706 |
| reproduced vs died_energy delta_abs | 10.00 / 7.06 | 0.225 / 0.141 | 0.599 / 0.402 | 1.50 / 0.919 |
| reproduced vs died_energy clip rate | 0.524 / 0.484 | 0.073 / 0.053 | 0.128 / 0.105 | 0.174 / 0.148 |
| reproduced vs died_energy final drift (per-org mean) | 2.179 / 2.083 | 1.231 / 0.847 | 1.421 / 1.126 | 1.494 / 1.250 |
| reproduced vs died_energy out2 mean_abs | 16189 / 15417 | 15.12 / 12.21 | 32.49 / 29.28 | 53.39 / 48.27 |
| reproduced vs died_energy out2 above% | 49.83 / 48.72 | 47.08 / 43.71 | 48.55 / 48.59 | 48.37 / 45.80 |

**Ответы на итоговые вопросы:**
1. **Какой предел сохраняет достаточную амплитуду выходов?** Для пересечения порогов действий достаточно уже ±2 (B): out mean_abs ~12.3–12.7 fixed, above-порогов 40–44%; ±4 (C) даёт наилучшее приближение к BASELINE по доле выше порогов (out2/out3/out4 48.59%/44.30%/43.66% против 48.73%/47.98%/48.01% у A) и clamp управляющих сигналов (89.85%/91.40% против 96.11%/96.70%), mean_abs выходов 28.9–29.3 fixed. ±8 (D) увеличивает mean_abs до 48.3–48.5, но не улучшает долю выше порогов (42.5–45.8%) и даёт худшую динамику, чем C. Т.е. «достаточная амплитуда» для порогов — уже ±2, а по совокупности управляющих сигналов оптимум среди ограниченных — ±4.
2. **При каком пределе появляются численные переполнения?** При ±2, ±4, ±8 переполнений int32 в forward нет вообще (0 событий hidden/output; hidden max 57–61 fixed, output ~±150 fixed). Переполнения есть только у неограниченного A: 15.09% hidden evals (222.36M mul + 632.40M add событий, 0.218/eval) и 93.43% output evals (3.32B mul + 1.87B add, 8.504/eval). Точная граница между ±8 и неограниченным не исследована; в проверенном диапазоне до ±8 численной нестабильности нет.
3. **Автокорреляция и инерционность:** A почти без памяти (autocorr1≈0, смены знака 45.8–46.3/100, flat-run 2.8–3.2 тика, flat ticks 3.0–3.4%). B наиболее инерционен среди ограниченных (autocorr1 0.23–0.27, смены знака 31–36/100, flat-run 17–18, flat ticks 18–19%); D промежуточный (autocorr1 0.17–0.18, flat-run 10.5–11.5, flat ticks 11–12%); C ближе всего к A по сменам знака/плоским участкам (autocorr1 0.25–0.29, смены 42–45/100, flat-run 4.2–4.7, flat ticks 4.5–5.1%). Корреляции выходов с энергией/видимой едой в окнах слабые во всех вариантах.
4. **Восстанавливается ли успешность питания и движения?** Частично: ±2 (B) не восстанавливает (eat success 0.874% vs 0.931%, dig/build 24.7/23.8% vs 30.1/30.0%, move success 39.0% vs 46.5%, stuck 25.4% vs 18.8%, food 356k vs 555k). ±4 (C) восстанавливает почти всё и по ряду локальных метрик приближается/превосходит A: move success 45.36% vs 46.48%, stuck 21.92% vs 18.78%, move dist/1000 159.1 vs 145.0, mature_on attempts 51.05% vs 47.92% (skip 48.95% vs 52.08%), mature_vis success 5.590% vs 5.552%; но eat success 0.838% vs 0.931%, dig/build 23.97/24.17% vs 30.12/29.96%, food 489k vs 555k — ниже A. ±8 (D) промежуточен (eat 0.845%, dig/build 26.05/25.91%, move 43.60%, food 415k). Полностью восстановить успешность действий не удаётся ни одному ограниченному варианту.
5. **Улучшается ли выживаемость и lifetime fitness?** Нет, по совокупности A остаётся лучшим: avg_pop 122.4, avg_fit 26.84, lifetime_fit 7.358, food 1109.9/период, crash 4 эпизода; B худший (93.5 / 13.55 / 5.089 / 712.4 / 14), C лучший среди ограниченных (119.87 / 19.76 / 6.840 / 977.9 / 9), D (106.77 / 13.88 / 5.645 / 830.1 / 11). У C выше A только final_avg_fit (25.09 vs 19.11) и move dist/1000; по avg_pop, lifetime_fit, food, births, crash/stuck C уступает A.
6. **Есть ли промежуточный режим лучше BASELINE?** Нет: ни B, ни C, ни D не превосходят A одновременно по устойчивости популяции, успешности действий, потреблению еды и lifetime fitness. C (±4) — лучший компромисс среди ограниченных и близок к A по населению/питанию/движению, но уступает по avg_fit/lifetime_fit/food/crash; A остаётся эталоном по итоговой приспособленности, но численно нестабилен (массовые int32-переполнения).
7. **Какой вариант перспективнее для ESP32-C6?** C (clamp ±4): отсутствие переполнений и ограниченный динамический диапазон (hidden ≤57 fixed, output ~±150 fixed), при этом население ~120, food 88% от A, lifetime_fit 93% от A, лучшие среди ограниченных crash-эпизоды/stuck/move/dig-успех и максимальная близость к A по доле выше порогов; B (±2) слишком сильно режет возможности и даёт худшие выживаемость/питание, D (±8) не даёт выигрыша над C по итогам и хуже по ряду метрик. A остаётся лучшим по итоговым популяционным/фитнес-метрикам, но на 32-битном fixed ESP32-C6 именно A создаёт массовые переполнения (hidden/output), поэтому для встраиваемой реализации перспективнее C как стартовая точка; окончательный выбор требует следующего эксперимента (в рамках этой задачи не выполнялся).

## 2026-12-30 — Task 10.9H: Multi-seed A vs C (±4) Comparison

Эксперимент только диагностический: A — точный BASELINE, C — clamp `prev_out` до ±4 (как Task 10.9G); других изменений нет. Рабочий код репозитория остался в BASELINE, коммит не создавался. Временные копии `/tmp/task109h_src{A,C}`; `TOTAL_TICKS=2000000`; seed передаются аргументами main_host (`world_seed rng_seed`), `AGE_DEATH_MODE=1`.
Пары: (1000,12345), (2000,23456), (3000,34567), (4000,45678), (5000,56789). Для каждой: A и C по 2 идентичных запуска (20 запусков). Лёгкая диагностика: per-period `neural_output.csv` (выходы/скрытый слой с выборкой каждого 8-го тика, recurrent fb, действия, pop min/max, overflow-дельты), `neural_metrics.csv` (итоговые действия/выходы/hidden/recurrent/overflow/sequence), `main.csv` — стандартный вывод main_host. Автокорреляция/flat-run: max 8 окон × 100 тиков каждые 5000 тиков, |Δ|≤65 raw (>0.001 fixed), 1000 периодов.
Проверки: повторные запуски каждого из 10 вариантов побайтно совпали по main.csv, neural_output.csv, neural_metrics.csv; у A seed1000 первые 500 строк main.csv совпали с BASELINE (SHA `51cbea74…`); CTest 8/8 (83.11 с); windows-cross dist_check OK. Время: A ~894–920 с/запуск, C ~525–560 с.
Сохранено: `ecosystem/feedback_multiseed/<A|C>_seed<ws>_r<1|2>/{main.csv,neural_output.csv,neural_metrics.csv}` (20 каталогов), `ecosystem/paired_comparison.csv` (и копия в `ecosystem/feedback_multiseed/paired_comparison.csv`). `paired_comparison.csv` SHA-256 `975037706e85315be325e8cee5b47b9084d899c99f1a5a49b51a1e85bc288127`: строки metric×seed с A, C, C−A и колонками mean/std/min/max по пяти seed (std — выборочное, n−1).

### Результаты по парам seed (A / C)
| seed | avg_pop | final_pop | lifetime_fit | avg_fit | crash ep | eat% |
|---|---:|---:|---:|---:|---:|---:|
| 1 (1000/12345) | 124.27 / 121.44 | 128 / 128 | 7.351 / 7.485 | 23.94 / 21.37 | 8 / 13 | 0.936 / 0.857 |
| 2 (2000/23456) | 122.63 / 120.63 | 8 / 128 | 7.418 / 7.037 | 22.60 / 18.59 | 8 / 15 | 0.940 / 0.868 |
| 3 (3000/34567) | 123.22 / 116.41 | 128 / 128 | 7.222 / 6.708 | 22.23 / 16.68 | 14 / 23 | 0.931 / 0.854 |
| 4 (4000/45678) | 126.23 / 116.35 | 128 / 128 | 7.392 / 7.100 | 22.80 / 18.73 | 8 / 17 | 0.935 / 0.878 |
| 5 (5000/56789) | 120.57 / 121.15 | 128 / 128 | 7.294 / 7.094 | 24.71 / 20.62 | 10 / 13 | 0.948 / 0.887 |

| seed | dig% | build% | move% | stuck% | dist/tick | food_units | autocorr1 | overflow events |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 30.16 / 23.77 | 30.04 / 23.48 | 50.32 / 51.06 | 17.11 / 20.02 | 0.157 / 0.190 | 3570.6 / 4098.7 | A≈0 / C .30 | A 15.5B / C 0 |
| 2 | 30.14 / 23.48 | 29.95 / 23.95 | 52.11 / 51.90 | 16.34 / 20.26 | 0.162 / 0.198 | 3294.1 / 3780.2 | A≈0 / C .31 | A 16.9B / C 0 |
| 3 | 30.10 / 22.91 | 30.05 / 23.10 | 50.30 / 50.96 | 17.11 / 20.82 | 0.156 / 0.195 | 3587.2 / 3883.7 | A≈0 / C .34 | A 16.5B / C 0 |
| 4 | 30.16 / 23.86 | 30.15 / 24.27 | 51.07 / 51.19 | 16.73 / 20.90 | 0.159 / 0.198 | 3344.6 / 4022.1 | A≈0 / C .29 | A 16.7B / C 0 |
| 5 | 30.09 / 25.05 | 29.88 / 24.79 | 49.72 / 50.79 | 17.50 / 18.65 | 0.156 / 0.177 | 3487.1 / 4200.3 | A≈0 / C .22 | A 14.4B / C 0 |

### Средние по 5 seed (mean ± SD, диапазон min..max)
- avg_pop: A 123.38±2.08 [120.57..126.23]; C 119.20±2.59 [116.35..121.44]; diff C−A −4.19±4.14 [−9.88..+0.58].
- final_pop: A 104.0±53.67 [8..128]; C 128±0 [128..128]; diff +24.0±53.67 [0..+120] (C>A на seed2, равенство на 4).
- births / deaths: A 157 763 / 158 027 (±~4.4k/4.3k); C 143 148 / 143 660 (±3.7k/3.6k).
- crash episodes: A 9.6±2.61 [8..14]; C 16.2±4.15 [13..23]; diff +6.6±2.61 [+3..+9] (C хуже во всех 5).
- avg_fit: A 23.25±1.03; C 19.20±1.85; diff −4.06±1.06 (C хуже 5/5).
- avg_lifetime_fit: A 7.335±0.079 [7.22..7.42]; C 7.085±0.276 [6.71..7.49]; diff −0.251±0.245 (C лучше только seed1: +0.134).
- avg_food_cells / avg_food_units: A 699.8±22.5 / 3456.7±132.2; C 787.6±28.1 / 3997.0±167.4; diff +87.8 / +540.3 (C выше 5/5).
- eat / dig / build success%: A 0.938±0.007 / 30.127±0.035 / 30.013±0.105; C 0.869±0.014 / 23.812±0.784 / 23.917±0.660 (C ниже 5/5).
- move success%: A 50.70±0.92; C 51.18±0.43; diff +0.48±0.51 (C лучше 4/5, seed2 −0.21).
- move_dist_per_tick: A 0.1577±0.0027; C 0.1915±0.0089; diff +0.0339±0.0077 (C выше 5/5, +21%).
- stuck%: A 16.96±0.44; C 20.13±0.91; diff +3.18±1.22 (C хуже 5/5).
- out mean_abs (диапазон 5 output): A ~15 730; C ~38.5 (±4.3, min/max 32.9..43.8); hidden mean_abs A 6922.7±202 vs C 2.17±0.27; fb mean_abs A 15719.7±106 vs C 3.285±0.101; fb max_abs A 32768 all vs C 4.0 all; C limit_hit% 71.6±3.7%.
- overflow: A 15.99B±1.03B событий/запуск, evals с overflow 39.4±3.6% (hidden 30.6±4.1%, output 95.6±0.7%); C — 0 во всех 5 seed.
- autocorr1 avg5: A −0.001±0.010; C 0.249±0.069 (C выше 5/5). flat-run mean avg5: A 6.73±4.94 [2.53..13.45]; C 9.05±5.80 [4.49..17.03] (diff +2.31±9.47; C выше 3/5, зависимость от seed сильнее).

**Выводы:**
- C превосходит A по avg_pop только в 1/5 пар (seed5 +0.58), по final_pop — 1/5 (seed2 +120, ещё 4 равенства 128), по avg_lifetime_fit — 1/5 (seed1 +0.134), по avg_fit — 0/5.
- C стабильно (5/5) даёт меньше fixed-point overflow (ноль против 14.4–16.9 млрд событий/запуск у A), выше avg available food (+12.5% cells/+15.6% units), выше move_dist_per_tick (+21%) и autocorr1 (0.249 vs ≈0), но хуже stuck% (+3.2 pp), eat/dig/build success (5/5) и дает больше crash episodes (5/5, +3..+9).
- Seed-зависимость: A очень стабилен по avg_pop/avg_fit/lifetime_fit (SD 2.08/1.03/0.079), но имеет катастрофический final_pop на seed2 (8); C имеет более широкий разброс avg_pop/lifetime (SD 2.59/0.276), зато final_pop всегда 128 и нет overflow.
- Итог: ±4 не является устойчивым улучшением по совокупности — BASELINE выигрывает по avg_pop/avg_fit/lifetime_fit в 4/5 пар (и в среднем), используя численно нестабильную динамику (огромные выходы/hidden, 95.6% output evals с переполнением, массовое насыщение). C — это численно стабильный компромисс: zero overflow, гарантированный final_pop 128, больше еды/дистанции движения, но ниже КПД питания/dig/build, выше stuck и crash episodes. Никаких исправлений не предлагалось и не вносилось.

## 2026-12-30 — Task 10.9I: Soft Compression of Recurrent Feedback

Только диагностический эксперимент во временных копиях `/tmp/task109i_src{A,B,C,D}`. Рабочий код репозитория остался в BASELINE; коммит не создавался. A — точный BASELINE. B/C/D — изменение только формирования `in[34..38]`:
`soft_feedback(x,L)`: в fixed (Q16.16) `den = 65536 + |raw(x)|/L` (int64), `num = raw(x)*65536` (int64), `q = round_nearest(num/den)` (sign-preserving, half away from zero), clamp int32; L=4(B),16(C),64(D). Никаких float/сглаживания/новых состояний; остальные входы, веса, plasticity, архитектура, действия, экология, RNG не менялись. Условия: world seed 1000, RNG 12345, `AGE_DEATH_MODE=1`, 1 000 000 тиков (500 периодов), по 2 запуска каждого варианта.
Проверки: повторные запуски каждого варианта побайтно совпали (main.csv/neural_output.csv/neural_metrics.csv); A main.csv SHA-256 `51cbea74…` совпал с BASELINE; CTest 8/8 (88.43 с); windows-cross dist_check OK. Время: A 315/314 с, B 252/252 с, C 232/230 с, D 162/162 с.
Сохранено в `ecosystem/feedback_compression/`: `{A,B,C,D}_r{1,2}_{main,neural_output,neural_metrics}.csv` (24 файла), `comparison.csv` (SHA256 `4795c08a…`), `neural_comparison.csv` (`3d01b0c3…`), `overflow_comparison.csv` (`98636e13…`). Метрики: main/actions/короткие сводки; overflow — exact int32 mul/add в hidden/output evaluation; threshold crossing — доля organism-ticks с `out2>0.3` (eat), `out3>0.5` (dig), `out4>0.5` (build); autocorr/flat-run — max 8 окон × 100 тиков каждые 5000 тиков, |Δ|≤65 raw.

### Сводная таблица A/B/C/D (seed 1000, 1M тиков)
| Метрика | A baseline | B L=4 | C L=16 | D L=64 |
|---|---:|---:|---:|---:|
| avg_pop / final_pop | 122.398 / 128 | 94.084 / 128 | 84.584 / 8 | 57.586 / 8 |
| births / deaths | 77 795 / 77 922 | 61 501 / 62 593 | 54 705 / 56 221 | 35 142 / 37 607 |
| crash raw / эпизоды | 13 / 4 | 107 / 18 | 88 / 24 | 95 / 30 |
| avg_fit / lifetime_fit | 26.843 / 7.358 | 10.867 / 4.770 | 11.607 / 4.775 | 6.963 / 3.516 |
| food_cells / units (avg) | 778 / 3906 | 927 / 4895 | 851 / 4461 | 671 / 3378 |
| food consumed total | 554 964 | 321 833 | 306 003 | 197 288 |
| eat / dig / build success% | 0.931 / 30.12 / 29.96 | 0.819 / 23.65 / 22.97 | 0.825 / 25.52 / 24.94 | 0.803 / 24.59 / 24.56 |
| move success% / stuck% | 46.48 / 18.78 | 37.50 / 27.12 | 39.60 / 25.25 | 36.94 / 28.08 |
| move_dist per tick | 0.1450 | 0.1273 | 0.1327 | 0.1247 |

| Нейродинамика | A | B L=4 | C L=16 | D L=64 |
|---|---:|---:|---:|---:|
| output mean_abs avg5 | 15419.7 | 16.16 | 68.61 | 199.31 |
| output max_abs max5 | 32768.0 | 806.8 | 1316.7 | 3642.7 |
| hidden mean_abs / max | 6059.7 / 32768 | 0.924 / 53.5 | 2.962 / 83.5 | 9.490 / 313.3 |
| fb mean_abs avg5 / max | 15409.8 / 32768 | 1.831 / 3.98 | 8.009 / 15.81 | 31.190 / 62.89 |
| eat >0.3 / dig >0.5 / build >0.5 % | 48.73 / 47.98 / 48.01 | 41.91 / 35.82 / 36.60 | 43.90 / 39.27 / 39.91 | 42.53 / 38.96 / 38.73 |
| autocorr1 avg5 | -0.0166 | 0.3878 | 0.1624 | 0.3375 |
| flat_run mean avg5 / max | 10.58 / 99 | 12.69 / 99 | 19.93 / 99 | 30.84 / 99 |
| hidden evals overflow% | 15.09% | 0% | 0% | 0% |
| output evals overflow% | 93.43% | 0% | 0% | 0% |
| overflow events (all cats) | 6 053 713 859 | 0 | 0 | 0 |

**Вывод:** ни один из B/C/D не удовлетворяет одновременно трём условиям. Все три полностью устраняют overflow (0 против 6.05B событий и 15%/93% overflow-evals у A), но существенно сжимают амплитуду (output avg5 16/69/199 против 15420, т.е. в 77–954 раза меньше; hidden 0.92/2.96/9.49 против 6060; fb 1.83/8.01/31.2 против 15410), меняют временную динамику (autocorr1 0.16–0.39 против ≈0; flat-run C/D длиннее) и ухудшают экологию/действия (avg_pop 57.6–94.1 против 122.4; lifetime_fit 3.52–4.78 против 7.36; avg_fit 6.96–11.61 против 26.84; dig/build/move/eat success ниже; stuck и crash episodes выше). B — лучший среди экспериментальных по средней популяции/final_pop=128, C — по пороговым долям и части action success, D — по амплитуде (но худший по экологии и flat-run); ни один не сохраняет полезную динамику BASELINE. Победитель искусственно не выбран; исправления в рабочий код не вносились.

## 2026-12-30 — Task 10.9J: Defined Fixed-Point Arithmetic Audit (neural forward/plasticity)

Аудит только в временных копиях; рабочий BASELINE и репозиторий не менялись, коммит не создавался.
Найдено: в `brain.cpp`/`plasticity.cpp` прямых signed-overflow операций нет; используются `fixed.h` helpers. В `mul(a,b)` произведение в int64 не переполняется (|a*b|≤2^62), но `>>16` отрицательного int64 и последующее сужение int64→int32 были implementation-defined (полагались на arithmetic shift + two's complement/low 32 bits). В `add/sub` сумма/разность уже считались через uint32 (defined wraparound), но финальный `static_cast<fixed>(uint32_t)` вне диапазона был implementation-defined и полагался на two's complement. Значения в BASELINE реально выходят за int32 (в 10.9G: ~6.05B overflow-событий), поэтому это не теоретический случай.
В temp-копии `fixed.h` helpers заменены на явно определённые: `fixed_from_u32_bits(u)` (range-safe преобразование битов в int32), `add/sub` через uint32 + этот helper, `mul` через sign-extended uint64 произведение по модулю 2^64, логический `>>16`, `uint32_t` bits + helper. Поведение (32 бита результата) сохранено: 6 000 507 edge/random проверок add/sub/mul — 0 расхождений.
Полный прогон: seed 1000/RNG 12345, AGE_DEATH_MODE=1, 1 000 000 тиков, одинаковый main_host/ms_diag, различие только в `fixed.h` temp-копии. База и defined-вариант выполнены (256 с каждый): main.csv SHA-256 оба `51cbea74f636fea95b4ed44052dd66c9ac5c8753819f9b6f4a654d685a0c55d2`; neural_output.csv оба `4a657dc9f039d7acaad0dbb332105e3aeaae313c6c5cd3173ca8743e05184299`; neural_metrics.csv оба `3e531a07d376b31d999f0ad6a74d800aecfd1e84c71c4bd9fcd740ccca135abc`. Побайтное совпадение всех трёх CSV, первая точка расхождения отсутствует.
Для переноса на ESP32-C6: изменённые add/sub/mul теперь полностью определены в C++17 (при условии two's complement target для интерпретации битов); вне neural forward/plasticity остаются implementation-defined/UB точки fixed.h: `to_int` (правый сдвиг отрицательного), `abs_fixed(INT32_MIN)` (`-x` UB), `div` (левый сдвиг отрицательного int64 и деление/сужение), `round_fixed` (возможное signed overflow при x+32768), а также 64-bit операции, требующие runtime helpers на RV32; они не входили в задачу и не менялись.

## 2026-12-30 — Task 11.1: Rich Sensory Inputs and Explicit Action Feedback

Рабочий BASELINE расширен сенсорным интерфейсом и обратной связью действий. Архитектура мозга осталась **70 → 32 → 5** (`IN=70`, `HID=32`, `OUT=5`, `sizeof(Genome)=9756`); выходы 0..4, физика движения, еда/dig/build, стоимости, экология, размножение, reward, plasticity и эволюция не менялись. Legacy-входы 0..45 сохранили индексы и смысл. Новые входы добавлены только в конец; индексы вынесены в единый `src/input_layout.h` (константы, стадии, коды причин, ACTION_COUNT, FUTURE_MEMORY_*).
**Новые входы 46..69:**
- 46 food_under (0/1); 47 under_resource = food/10; 48 under_stage = stage/3 (`STAGE_NORM`: 0,1/3,2/3,1 для GROWING/MATURE/DEPLETED; depleted только если диск истощённого растения накрывает клетку, т.к. per-cell owner в world отсутствует; FOOD_NEAR_STAGE=0 если еды нет/владелец неизвестен).
- 49 nearest_food_resource = food/10; 50 nearest_food_stage = stage/3.
- 51 ahead_free; 52 ahead_wall (стена или граница); 53 ahead_other_org; 54 can_dig (стена впереди && material<MAX_MATERIAL); 55 can_build (target_empty && material>0 && wall_count<max_walls) — условия совпадают с фактическими условиями `organism_act`.
- 56 other_nearby (другой живой организм в локальном 5×5); 57/58 other_bearing sin/cos(`theta_other−heading`), 0,0 если никого/дистанция 0; глобальные координаты других не раскрываются.
- 59 energy_norm = clamp(energy/REPRO_THRESHOLD, 0, ONE) (legacy in[2] остался energy/ENERGY_START, in[39] — material/MAX_MATERIAL без дублирования).
- 60 recent_food (timer/32); 61 recent_fail (timer/32).
- 62..65 action results move/eat/dig/build: −1 fail, 0 no attempt, +1 success.
- 66..69 failure reasons (код/6): move (wall/bounds/organism/other); eat (no food); dig (no wall/bounds/material full/other); build (target wall/food/organism/bounds/no material/wall limit).

**Action feedback lifecycle:** поля `Organism.last_action_result[4]`, `last_action_reason[4]` перезаписываются в `organism_act()` каждый тик по фактическому эффекту (изменение координат для move, фактическое потребление еды для eat, фактическое снятие/постановка стены для dig/build); отсутствие попытки = 0/0; результат не накапливается. `recent_food_timer`/`recent_fail_timer` (uint8): событие ставит `RECENT_EVENT_WINDOW=32`, каждый act уменьшает на 1 до 0, сбрасываются в `organism_reset()`, при рождении и рождении основателя. `organism_sense()` теперь принимает `const Organism* all_orgs, int n_orgs` (по умолчанию nullptr для совместимости старых тестовых вызовов); main_host/sim_visual передают массив организмов.

**Будущая рабочая память (не реализована):** в `input_layout.h` зафиксированы `FUTURE_MEMORY_BASE=IN`, `FUTURE_MEMORY_MIN_CHANNELS=8`, `FUTURE_MEMORY_MAX_CHANNELS=16`: READ-каналы памяти добавляются только после текущих IN, legacy/extended индексы не сдвигаются; состояние памяти будет fixed-array в Organism, сброс при рождении/reset; WRITE-сигналы — только новые выходы после OUT=5. Сейчас нет полей памяти/новых выходов.

**Файлы:** `src/input_layout.h` (новый), `src/config.h`, `src/organism.h/.cpp`, `src/main_host.cpp`, `src/sim_visual.cpp`, `src/render.h/.cpp`, `tests/test_sensors.cpp` (новый), `tests/test_brain.cpp` (9756), `CMakeLists.txt`; создан/обновлён `PROJECT_STATE.md`. Viewer: Brain-таблица показывает новые входы (группы FOOD EXTRA/AFFORDANCE/OTHER ORGANS/INTERNAL EXTRA/ACTION FEEDBACK) с вертикальной прокруткой; Overview и Brain показывают action feedback summary (результат/причину) и recent timers.
**Проверки:** CMake/Ninja build успешно; CTest 9/9 passed (test_sensors 546/546); viewer запущен (`ecosystem_vis --frames=240 --shot-frame=180 --seed=12345 --tab=brain --shot=/tmp/vis_task111_brain.ppm`), скриншот `/tmp/vis_task111_brain.png`: видны action feedback строки (`move none`, `eat none`, `dig FAIL(no wall)`, `build OK`), recent timers и скролл новых сенсоров. Коммит не создавался.

## 2026-12-30 — Task 11.1.1: Fix organism occupancy detection

Точечное исправление после Task 11.1. В `organism_sense()` проверка `target_other` (`IN_AHEAD_OTHER_ORG`) и в `organism_act()` проверка `target_org` теперь выполняются для любого организма в целевой клетке независимо от `target_food` (убраны условия `!target_wall && !target_food` / `!target_food`). Правила потребления еды, приоритеты dig/build/move, физика движения/скольжения, стоимости, экология, размножение, reward/plasticity, количество входов/выходов и fixed-арифметика не менялись. `IN_AHEAD_FREE` для клетки с едой+организмом теперь false; `target_empty` false; движение в занятую организмом клетку (в т.ч. с едой) блокируется, build не ставит стену; `IN_AHEAD_OTHER_ORG` и `last_action_reason[ACTION_MOVE]=MOVE_FAIL_ORGANISM` согласованы.

**Диагональная проходимость (проверено, не менялось):** `IN_AHEAD_FREE` = `in_bounds && !target_wall && !target_other` для целевой клетки по 8-направлению heading; боковые углы диагонального перехода не проверяются. Фактический `organism_act()` при пересечении обеих границ (`cx_crossed && cy_crossed`) проверяет три клетки — target `(cx2,cy2)`, `(cx2,cy)` и `(cx,cy2)` — и при блокировке делает slide сначала по X, затем по Y. Расхождения зафиксированы в `PROJECT_STATE.md`: (1) `ahead_free=1`, но оба боковых угла — стены → полное диагональное движение невозможно (stuck=1); (2) `ahead_free=0` при стене/организме в target, но при свободном боковом соседе возможен частичный slide; (3) на границе возможен slide вдоль границы; (4) при малом шаге движение внутри текущей клетки возможно без пересечения границы. Физика/геометрия не изменялись.

**Тесты:** в `tests/test_sensors.cpp` добавлен блок Occupancy detection: (1) организм в целевой клетке без еды; (2) организм в целевой клетке с едой (обнаружение `ahead_other_org=1`, `ahead_free=0`, движение заблокировано, food не тронута, build не ставит стену); (3) диагональный организм в целевой клетке; (4) еда в целевой клетке без организма (`ahead_other_org=0`, `ahead_free=1`, движение успешно); (5) свободная целевая клетка (ложных срабатываний нет). Проверены `ahead_other_org`, блокировка перемещения, отсутствие ложного обнаружения, `can_build`/build. Старые тесты не менялись и проходят.
**Проверки:** CMake/Ninja build успешно; CTest 9/9 passed, test_sensors 584/584. Изменённые файлы: `ecosystem/src/organism.cpp`, `ecosystem/tests/test_sensors.cpp`, `PROJECT_STATE.md`, `ecosystem/GPT_CHANGES.md`. Коммит не создавался, Git-операции не выполнялись.

## 2026-12-30 — Task 11.2: 8-channel Working Memory (78 → 32 → 13)

Реализована рабочая память организма. Архитектура мозга: **78 → 32 → 13** (`IN=78`, `HID=32`, `OUT=13`), `sizeof(Genome)=11836` байт. Входы 0..69 сохранены без изменений; входы **70..77** = `Organism.memory[0..7]`. Выходы **0..4** (`turn, speed, eat, dig, build`) сохранили семантику/пороги; выходы **5..12** пишут `memory[0..7]`. `ACTION_OUT=5`, `MEMORY_CHANNELS=8`, `OUT=13` — единый источник `src/input_layout.h` (`IN_MEMORY_BASE=70`, `OUT_MEMORY_BASE=5`).

**Память и цикл:** `Organism.memory[8]` (fixed) не входит в Genome, не наследуется и обнуляется в `organism_reset()`, при рождении (`organism_try_reproduce`), при рождении основателя (`seed_one_founder`) и при переиспользовании слота умершего организма (`Organism child{}` + явный сброс). Каждый тик: `organism_sense()` копирует `memory` в `in[70..77]` (чтение с clamp [-1,+1]); `forward_plastic()` считает 78→32→13 (без изменения hidden layer/активаций); `organism_act()` использует только `out[0..4]` как действия и после действий записывает `out[5..12]` в `memory` через `clamp_fixed(..., -ONE, +ONE)`. Новые значения памяти доступны сети со следующего тика. `prev_out`/рекуррентные входы 34..38 остались только по 5 action outputs (`ACTION_OUT`), memory outputs туда не попадают. Память не влияет на действия вне сети. `w2_plastic/elig`, `w2/b2` и циклы plasticity/genome адаптированы к OUT=13; reward/plasticity-алгоритмы, физика, действия/стоимости, экология, размножение, эволюция и сенсоры 0..69 не менялись.

**Файлы:** `src/input_layout.h` (`IN=78`, `OUT=13`, `ACTION_OUT=5`, `MEMORY_CHANNELS=8`, `IN_MEMORY_BASE=70`, `OUT_MEMORY_BASE=5`), `src/config.h` (legacy IN assert через ACTION_OUT), `src/organism.h/.cpp` (`memory[8]`, `prev_out[ACTION_OUT]`, чтение/запись/сброс памяти), `src/main_host.cpp`, `src/sim_visual.h/.cpp` (snapshot 78/13, prev_out только 5 действий, RenderView memory), `src/render.h/.cpp` (`VIEW_IN=78`, `VIEW_OUT=13`, `VIEW_ACTION_OUT=5`, группа WORKING MEMORY, отображение m0..m7/w0..w7 и `Neural net: 78 -> 32 -> 13`, карточки только 5 действий), `tests/test_memory.cpp` (новый), `tests/test_sensors.cpp`/`test_brain.cpp`/`test_model_c.cpp` (адаптация размеров; порог мутаций `diffs < mutable_genes/5`), `CMakeLists.txt` (test_memory), `PROJECT_STATE.md`.

**Тесты test_memory (108/108):** начальные нули (founders), чтение памяти в in[70..77] и реальный forward_plastic, запись out[5..12] после forward, write-after-read/доступность со следующего тика, clamp [-1,+1], независимость памяти организмов, сброс при рождении/`organism_reset`/переиспользовании мёртвого слота, сохранение семантики первых 5 выходов (память не запускает действия). Адаптирован `test_model_c` только в пороге числа мутировавших генов из-за роста Genome; поведение не менялось.
**Проверки:** Linux CMake/Ninja build успешно; CTest **10/10 passed** (test_memory 108/108, test_sensors 584/584, test_model_c 69/69); Windows cross-build + dist_check OK (6 files, imports verified); smoke/viewer: `ecosystem_vis --frames=400 --shot-frame=300 --seed=12345 --tab=brain --shot=/tmp/vis_task112_brain.ppm` → `/tmp/vis_task112_brain.png`: видны `Neural net: 78 -> 32 -> 13`, `Working memory state` m0..m7, `Memory write outputs` w0..w7 (обновляются в реальном времени), WORKING MEMORY в Brain; коммит не создавался.

## 2026-12-30 — Task 11.3: Working Memory Usage Experiment (A vs B, 3 seeds)

Диагностический эксперимент без изменения рабочей логики Task 11.2 (сеть 78→32→13, память 8 каналов). Эксперименты выполнялись во временных копиях `/tmp/task113_src`; рабочий код симуляции не менялся. A — обычная память; B — тот же бинарник/runtime-флаг, но после `organism_act()` `memory[0..7]` принудительно обнуляется (outputs 5..12 и plasticity работают как обычно). Условия: world seed 1000, population RNG seeds 12345/23456/34567, `AGE_DEATH_MODE=1`, 1 000 000 тиков, POP_INITIAL=64, POP_MAX=128, POP_MIN=8. Каждый запуск A/B выполнен дважды (всего 12 запусков + чистый reference). Логирование: агрегаты состояния памяти и разнообразия за период 2000 тиков (выборка разнообразия каждые 500 тиков), поведенческие корреляции в окнах 10 000 тиков (выборка organism-тиков каждые 100), биологические метрики по периодам и итогам; без per-tick логов.
**Корректность:** A (seed12345) main.csv SHA `4c21ed339b094b8f4843d234ca7d8aee70da43563190a11d1ee4d4c0a3bb658f` побайтно совпал с чистым reference (seed1000/12345); все пары повторных запусков совпали по main.csv и всем 5 CSV (SHA main A: 12345 `4c21ed33…`, 23456 `01e359cf…`, 34567 `b32425ff…`; B: 12345 `37907467…`, 23456 `3daf1adc…`, 34567 `61a9754c…`). B во всех метриках памяти даёт строго 0; logging-on/off smoke совпал.
**Результаты (A, среднее по seed):** memory mean_abs 0.9709 (0.9618–0.9886), RMS 0.9788, frac>0.1 0.989, frac>0.5 0.967, mean |Δm|/тик 0.964, adjacent corr 0.0163 (0.0049–0.0231), pairwise dist 3.828, near-duplicate org 0.3615, pair 0.00362; по каналам mean_abs 0.9704–0.9712. B: все 0, near-duplicate 1.0. Поведенческие корреляции A (mean |r| по окнам/каналам): действия 0.00753 (max 0.111), успех 0.00788, Δэнергии/энергия 0.00775, сенсоры 0.00808, фон sensor→action 0.00730; lifespan_corr mean 0.0375 (0.0261–0.0462). Популяция A vs B (mean): avg_alive 125.30 vs123.63, final_alive 128 vs88 (B seed23456 crash до8), births 80774.7 vs79728.3, deaths 80799.0 vs79851.7, mean_lifespan 1547.6 vs1546.1, reproducers 10130.3 vs10076.0, max_lifespan 118363 vs103226; межseed-разброс велик. Вывод: каналы активности/насыщенной памяти есть, но сохранение между тиками почти отсутствует и убедительной связи с будущими действиями/преимущества A над B не показано (только активность, не доказанная польза).
**Сохранено:** `ecosystem/memory_experiment/memory_metrics.csv`, `memory_channels.csv`, `memory_behavior.csv`, `population.csv`, `experiment_config.csv` (все с run_id/variant/world_seed/pop_seed; 6 запусков + повторы проверены), harness в `ecosystem/memory_experiment/harness/`, графики `ecosystem/memory_experiment/plots/*.svg`; отчёт `MEMORY_EXPERIMENT_REPORT.md`. Коммит не создавался.

## 2026-12-30 — Task 11.4: Memory Saturation Diagnostics (78 → 32 → 13)

Диагностика причины насыщения выходов рабочей памяти без изменения рабочей логики, весов, plasticity, reward, экологии и fixed.h. Работа только во временной копии `/tmp/task114_src` (добавлены `memory_diag.h/.cpp` и хуки в `main_host.cpp`); рабочий код не менялся. Условия: world seed 1000, population seeds 12345/23456/34567, `AGE_DEATH_MODE=1`, 1 000 000 тиков, `POP_INITIAL=64`, `POP_MAX=128`. Снимки на тиках 0/1000/10000/100000/500000/1000000; ранняя динамика — 100 окон по 100 тиков (первые 10 000); веса/смещения и изолированные тесты A–E (genome-only forward, с plasticity, memory=0, memory=0.5, memory −1 vs +1) для снимковых организмов; пластичность — 4 фазы + итог (выборка каждые 100/500 тиков), с ID и возрастом организмов.

**Корректность:** `--log=0` seed12345 main.csv SHA `4c21ed339b094b8f4843d234ca7d8aee70da43563190a11d1ee4d4c0a3bb658f` побайтно совпал с чистым reference; `--log=1` дал тот же SHA. main SHA seed23456 `01e359cf…`, seed34567 `b32425ff…` совпали с Task 11.3 A. Повторный полный диагностический прогон seed12345 побайтно совпал по всем 7 CSV. CTest **10/10 passed** (404.73 с).

**Результаты:** сырые выходы памяти до clamp огромны: mean_abs 15 585–16 019 (RMS ~18 450–18 705), 97.4–98.7% значений >0.5 и 96.5–98.3% >1, затем после `clamp(out[5..12],-1,+1)` mean_abs 0.976–0.989, frac>0.5=0.974–0.987, pos_frac≈0.499, sign flip 0.488–0.494 (почти случайный знак каждый тик). Временная динамика: tick0 raw 0.30/clamped 0; tick100 raw ~1956/clamped 0.493; tick1k 9045/0.653; tick10k 14 856/0.933; tick100k 15 634/0.987; tick1M 16 180/1.000; доля снимков с |m|>0.5 растёт 0→60%→92%→98.6%→100%. Все 8 каналов почти идентичны. Веса: genome `w2` mean_abs 0.126→0.896 (max 5.859), plastic `w2` mean_abs 0.126→1.433→1.992→2.441 (max ±3, доля строк с клипом 55.5% уже на 1k → 89.7% на 10k → 99.5% на 1M; у новорождённых init_plasticity копирует unclamped genome w2); `b2` не пластичен (bias_changed=0), |b2| 0.1–1.1. Пластичность одинакова для action/memory: changed_rate 0.54–0.65, mean|Δw|/вес-обновление 0.71–1.21, mean|Δw|/output-tick 22.8–38.7, eligibility mean_abs 11.7k–15.0k, max 32 768. Input sensitivity: на tick0 изменение памяти меняет выход на десятки % (D 0.5: +0.129 при raw 0.3; E −1 vs +1: 0.448), но после 1k отличие обнуления/фиксации памяти <0.3% (обычно 0.02–0.09%) на фоне raw~10^4; genome-only A уже даёт 2329 (1k) → 16 096 (1M), т.е. plasticity не единственная причина. Вспомогательный tick-1000 зонд (seed12345): `w1` mean_abs 0.132, `prev_out` input mean_abs 9381 (max 32 616), hidden mean_abs 1727 (max 31 410), raw memory 5938; при обнулении prev_out hidden падает до 0.37, raw memory до 3.4; точная 64-битная сумма выхода mean_abs 22 324 (max 348 787) выходит за int32 Q16.16 (±32768). Причина: сырые action outputs без ограничения возвращаются в `prev_out`→`in[34..38]`, линейная сеть+пластичность (клип ±3) усиливают сигнал, скрытая активность/выходы переполняют int32 и заворачиваются, а clamp памяти превращает почти любой сырой выход в ±1; memory-каналы — не специфическая причина, а жертва общей численной нестабильности BASELINE (все 13 выходов, action outputs тоже насыщены на 95–99%).

**Сохранено:** `ecosystem/memory_diagnostics/{raw_outputs,clamped_outputs,output_weights,plasticity,temporal_dynamics,input_sensitivity,diagnostic_config}.csv` (объединены 3 seed, с run_id/seed/world_seed/tick/organism_id/age), `verification.csv`, `plots/*.svg`, harness в `ecosystem/memory_diagnostics/harness/` (`memory_diag.h/.cpp`, `main_host_diag.cpp`, `run_diagnostics.sh`); отчёт `MEMORY_DIAGNOSTICS_REPORT.md`. Коммит не создавался, Git-операции не выполнялись.

## 2026-12-30 — Task 11.5: Clamp Recurrent Feedback `prev_out`

Устранено переполнение рекуррентных входов, обнаруженное в Task 11.4. В рабочем коде `Organism.prev_out[0..4]` теперь сохраняется через `organism_store_prev_out(o, out)` с `clamp_fixed(out[k], -FIXED_ONE, FIXED_ONE)`; вызовы в `src/main_host.cpp` и `src/sim_visual.cpp` переведены на helper. Сырые `out[0..4]` текущего тика и действия не изменяются, `in[34..38]` получает `prev_out` без дополнительного clamp/изменения; архитектура 78→32→13, активации, веса/bias, reward, plasticity, mutation/selection, размножение, экология, физика и fixed.h не менялись.

**Тесты:** в `tests/test_memory.cpp` добавлены 7 групп проверок (диапазон `[-1,+1]` без изменений; clamp выше +1 и ниже −1; `in[34..38]` на следующем тике; неизменность `out[0..4]`; независимость 8 каналов памяти; сброс `prev_out` в reset/рождении/посеве основателей/переиспользовании слота) через фактический путь `sense→forward_plastic→act→store→sense`. `test_memory` **328/328**; CTest **10/10** (402.46 с); Linux build OK; Windows cross-build OK; `dist/check: OK (6 files, ecosystem_sim.exe; ecosystem_vis.exe imports verified)`.

**Эксперимент A/B:** A — исходная запись `prev_out[k]=out[k]`; B — clamp. Временные копии `/tmp/task115_src{A,B}`, отличие исходников только в `organism_store_prev_out`. World seed 1000, population seeds 12345/23456/34567, `AGE_DEATH_MODE=1`. Сначала 100k пилот (6 запусков, без ошибок), затем 1M: 6 основных + 6 повторных запусков + B seed12345 `log=0`. Логирование: сырые выходы всех 13 нейронов, точные overflow-счётчики `mul/add` в hidden/output, mean_abs/RMS/насыщение памяти, adjacent-tick corr, память `memory[t]`↔`memory[t+1]` по среднему, разнообразие 8 каналов, population/выживание/размножение.

**Корректность:** A seed12345 1M `main.csv` SHA `4c21ed339b094b8f4843d234ca7d8aee70da43563190a11d1ee4d4c0a3bb658f` побайтно совпал с прежним эталоном; все 6 повторов (A/B × 3 seed) побайтно совпали по `main.csv`, `raw_outputs.csv`, `memory_metrics.csv`, `neural_metrics.csv`, `summary_metrics.csv`, `diagnostic_config.csv`; B `--log=0` main SHA `ebb39482972c60e76733f77efd2bf2ea3bd0608947515614c5fa68ee446d4e82` совпал с `--log=1`. В A/B различается только clamp в `organism_store_prev_out`.

**Результаты 1M (A → B, среднее 3 seed):** raw mean_abs всех 13 выходов ~15 739 → ~16.5–17.0 (≈940× ниже); raw RMS ~18 540 → ~37; raw range `[-32768,+32768]` → `[-956.8,+1004.7]`; output eval overflow frac 0.9553 → **0** (A ~1.56e9 overflow-evals, >1.5e10 mul/add overflow; hidden overflow frac 0.3010 → **0**); все overflow-счётчики B строго 0 за весь прогон. Память: mean_abs 0.9804 → 0.9214, RMS 0.9879 → 0.9474, frac>0.5 0.9780 → 0.9189, frac>0.99 0.9709 → 0.8555; adjacent corr 0.0070 → 0.0868 (~12×), memory[t]↔memory[t+1] mean corr 0.0581 → 0.4335 (~7.5×); diversity L2 3.828 → 3.557, near-dup org 0.361 → 0.244, near-dup pair 0.00362 → 0.00419; 8 каналов по-прежнему близки (mean_abs B 0.9197–0.9233). Остаточное насыщение памяти в B (~92% >0.5) связано с ограниченными, но превышающими 1 сырыми выходами (~16), а не с overflow/разрастанием рекуррентного сигнала. Популяция A→B: avg_pop 125.28 → 121.01, final_pop 128 → 88 (B seed34567 крах до 8; остальные 128), births 80 775 → 69 666, deaths 80 799 → 69 867, seed_adds 88 → 226, avg_fit 26.87 → 19.82, avg_lifetime_fit 7.40 → 7.35, avg_lifespan 1 591 → 1 779, avg_age 2 457 → 1 966, avg_builds 300 → 188, sat_pct 96.35 → 86.06; межseed-разброс B выше.

**Сохранено:** `ecosystem/memory_stability/` (`raw_outputs.csv`, `memory_metrics.csv`, `neural_metrics.csv`, `summary_metrics.csv`, `diagnostic_config.csv`, `population.csv`, `population_summary.csv`, `comparison.csv`, `comparison_diff.csv`, `verification.csv`, `plots/*.svg`, `short_100k/` пилот, `harness/`); отчёт `MEMORY_STABILITY_REPORT.md`. Обновлены `PROJECT_STATE.md` и этот файл. Коммит не создавался, Git/remote операции не выполнялись.

## 2026-12-31 — Task 12: Memory Write Scaling (divisor 1/8/16/32/64)

Чисто диагностический эксперимент во временной копии `/tmp/task12_src`; рабочий код симуляции остался в состоянии Task 11.5 (не изменялся), коммит не создавался. Варианты: A=1, B=8, C=16, D=32, E=64. Формула записи памяти: `memory[k] = clamp_fixed(div(out[5+k], from_int(divisor)), -FIXED_ONE, FIXED_ONE)` с существующим безопасным `div`; все варианты собраны из одного исходника, различие только в compile-time `-DMEMORY_WRITE_DIVISOR=N` (organism.cpp); `prev_out` clamp Task 11.5, IN/HID/OUT, первые 5 выходов, reward, plasticity, мутации/отбор, размножение, сенсоры, экология, физика и `fixed.h` не менялись.
**Методика:** world seed 1000; population seeds 12345/23456/34567; `AGE_DEATH_MODE=1`; 100 000 тиков для всех 5 вариантов, каждый дважды (30 запусков); затем 1 000 000 тиков для выбранных C (16) и D (32) на всех 3 seed, каждый дважды (12 запусков) + A 1M seed12345 reference. Логирование (read-only, без RNG): по 8 каналам и pooled — mean/mean_abs/RMS/std/min/max, доли `|m|>0.1/0.5/0.9`, sign flip, mean |Δm|/тик, корреляции lag 1/2/4/8/16; разнообразие (pairwise L2, channel std, near-duplicate организмы/пары, различия между каналами); поведение (`memory[t]`↔action[t], action[t+1], success[t+1], Δenergy, lifespan; фон sensor→action); численная диагностика (raw `out[5..12]` до масштабирования, stored после clamp, clamp_frac, overflow hidden/output, `prev_out` mean/max/at-limit/violations); популяция (avg_alive, final_alive, births, deaths, reproducers_total, mean_lifespan_dead, avg_energy, seed_adds, max_lifespan).
**Корректность:** все 15 пар повторов 100k и все 6 пар повторов 1M побайтно совпали по main.csv и всем 7 диагностическим CSV; `--log=0` vs `--log=1` main.csv совпали для всех 5 вариантов seed12345 100k; A 100k побайтно совпал с эталоном Task 11.5 (все 3 seed), A 1M seed12345 main SHA `ebb39482972c60e76733f77efd2bf2ea3bd0608947515614c5fa68ee446d4e82` совпал с эталоном Task 11.5; CTest 10/10 passed (404.32 с, test_memory 328/328). Во всех запусках overflow=0, prev_out violations=0.
**Результаты 100k (A→E, среднее 3 seed):** clamp_frac 0.665→0.290→0.098→0.050→0.0026; memory mean_abs 0.799→0.481→0.271→0.199→0.077; RMS 0.863→0.622→0.412→0.327→0.152; frac>0.5 0.784→0.432→0.206→0.127→0.023; lag1 0.119→0.141→0.269→0.346→0.540; lag2 0.738→0.824→0.865→0.853→0.852; lag4 0.687→0.752→0.796→0.763→0.777; lag8 0.601→0.640→0.685→0.623→0.671; lag16 0.504→0.517→0.561→0.470→0.567; diversity L2 2.971→1.980→1.066→0.797→0.346; near-dup org 0.138→0.027→0.023→0.117→0.243; near-dup pair 0.00305→0.00043→0.00243→0.0257→0.0724; channel mean_abs range 0.019→0.0034. Поведение (mean |r| по каналам, memory→action[t+1]) 0.087/0.116/0.155/0.213/0.158; memory→action[t] 0.034/0.045/0.106/0.127/0.114; memory→success[t+1] 0.038/0.038/0.036/0.048/0.035; memory→Δenergy 0.016/0.015/0.023/0.041/0.024; фон sensor→action 0.038/0.037/0.045/0.042/0.044; memory→lifespan 0.196/0.171/0.193/0.066/0.165. Популяция 100k: avg_alive A102.3±16.7 B108.5±16.3 C97.4±16.5 D95.1±26.2 E107.9±11.3; final_alive A/B 128, C/D/E 88±69 (один seed крах до 8); births 5412/5942/4938/4871/5994; reproducers 680/742/629/614/770; lifespan 1853/1806/1937/1928/1772; avg_energy 105.1/109.6/107.7/104.2/93.2.
**Выбор 1M и результаты (C vs D, среднее 3 seed):** выбраны C(16) и D(32) по совокупности снижения насыщения, роста временных корреляций и поведенческой связи (не только по mean_abs); C сохраняет больше разнообразия/популяции, D — сильнее снижает насыщение/повышает lag1. 1M: clamp 0.187 vs 0.064; memory mean_abs 0.392±0.045 vs 0.206±0.039; RMS 0.536 vs 0.345; frac>0.5 0.324 vs 0.133; lag1 0.193 vs 0.328; lag2 0.740 vs 0.800; lag4 0.646 vs 0.705; lag8 0.511 vs 0.565; lag16 0.381 vs 0.427; diversity L2 1.641 vs 0.842; near-dup org 0.025 vs 0.073; near-dup pair 0.0012 vs 0.0156; memory→action[t+1] 0.144 vs 0.202; memory→success[t+1] 0.043 vs 0.048; memory→Δenergy 0.024 vs 0.034; lifespan corr 0.100 vs 0.080; фон sensor→action 0.045 vs 0.048. Популяция 1M C vs D: avg_alive 114.8±8.7 vs 104.4±1.2; final_alive 127.7 vs 128; births 65 776 vs 62 466; reproducers 8 082 vs 8 100; mean_lifespan 1 732 vs 1 650; avg_energy 107.5 vs 95.2; overflow 0/0.
**Вывод:** divisor монотонно снижает насыщение и повышает lag1/временную связность; разнообразие при этом падает (не растёт), near-duplicate растут при D/E; поведенческие корреляции слабо растут до D, но остаются correlational и не доказывают полезной памяти/причинности; популяционных преимуществ устойчиво нет (межseed-разброс, один seed крах у C/D/E). Наиболее перспективный диапазон — 16–32 (C–D); явный победитель не выбран; E слишком сжимает сигнал, A слишком насыщен. Различия по насыщению/временным корреляциям велики относительно seed SD; по поведению/популяции статистически убедительного различия нет (n=3).
**Сохранено:** `ecosystem/memory_write_scaling/` (`memory_metrics.csv`, `memory_channels.csv`, `memory_behavior.csv`, `population.csv`, `raw_outputs.csv`, `experiment_config.csv`, `verification.csv`, `summary_metrics.csv`, `plots/*.svg`, `harness/`); отчёт `MEMORY_WRITE_SCALING_REPORT.md`. Обновлён только этот файл (рабочий код не менялся). Коммит не создавался, Git/remote операции не выполнялись.

## 2026-12-31 — Task 13: Memory Retention Test (real Task 12 Genomes, divisor 16 vs 32)

Чисто диагностический harness `ecosystem/memory_retention/` (рабочая симуляция не изменялась, эволюция/plasticity-update не запускались, коммит не создавался). Genome Task 12 не были сохранены, поэтому Task 12 воспроизведён до контрольной точки 100000 тиков для C(div16)/D(div32) на seeds 12345/23456/34567 (main.csv capture-запусков совпал с Task 12 SHA; у C/23456 и D/12345 было 8 живых, остальные 128); отобрано по 12 Genome на seed (6 C/16 + 6 D/32) стратифицированно по возрасту и food_eaten (36 Genome, varied age/energy/food; `harness/genomes_metadata.csv`).
**Методика:** для каждого Genome × divisor {16,32} × memory_mode {normal,zero} × signal_type {0 control, 1 env input49 0→0.8, 2 internal input59 0→0.8, 3 action feedback input62 0→+1} выполнялась последовательность 220 тиков: A=100 baseline (все внешние входы 0..69 =0, память стартует с нулей), B=10 сигнал, C=100 сигнал снят (baseline), D=10 повторный сигнал. Внешние входы 0..69 (включая 34..38 prev_out) удерживались на baseline 0, кроме сигнального входа в B/D; динамическим состоянием была только `memory[0..7]` (входы 70..77; в zero-режиме память обнулялась после каждого forward). Сеть: реальный `forward_plastic` с `w2_plastic = Genome.w2` без plasticity update; архитектура/веса/bias/fixed.h не менялись; 576 trials, 126720 organism-ticks. Проверялись точные overflow `mul/add` (0 во всех trials), повторные запуски, logging on/off, одинаковые Genome для div16/32, идентичность фазы A, zero-memory (все значения 0), совпадение action outputs с control после сигнала в zero-режиме (max diff = 0.0), восстановление baseline-входов, capture SHA Task 12, CTest 10/10 (405.01 с).
**Результаты:** память после сигнала сохраняет лишь очень короткий слабый след: mem delta vs control на последнем тике сигнала (t110) 0.0152/0.0087/0.0144 (div16: env/internal/action) и 0.0081/0.0044/0.0072 (div32); на первом baseline-тике t111 — 0.00178/0.00073/0.00173 (div16) и 0.00054/0.00021/0.00043 (div32); к t112 0.00033/0.00011/0.00031 и 0.00005/0.00002/0.00004; к t115 ~0 (в пределах квантования 1.5e-5). Время выше 1e-4: память mean 1.08/1.03/1.22 тика (div16), 0.64/0.36/0.64 (div32), med 0–1, max 2–3; выше 0.01 — почти 0. Action outputs на t111 отличаются от control во всех trials (изменены все 5 outputs почти везде): action delta mean 0.0361/0.0111/0.0139 (div16) и 0.0198/0.0056/0.0080 (div32), медиана 0.002–0.006, max 0.248; выше 1e-4 действия держатся mean 2.08/1.92/1.94 тика (div16) и 1.53/1.44/1.56 (div32), med 1–2, max 3–5; к t115 ~0. Divisor16 даёт ~2× больший остаток памяти/действий и чуть дольше, чем 32; качественно оба теряют след за 1–3 (до 5 для действий) тиков. Повторный сигнал B↔D: корреляция откликов памяти/действий 1.000, RMSE 0–2e-6. Классификатор только по текущему 8-канальному memory (leave-one-genome-out; nearest centroid и kNN5; 4 класса): на t110 balanced accuracy 0.319/0.312 (nearest centroid, div16/32), kNN5 0.215/0.250; с t111 по t210 ровно 0.250 (chance) для обоих divisor, бинарная control-vs-signal balanced accuracy 0.500; within-genome классификатор (обучен на фазе B) на post-сигнальных тиках даёт 0.25 и предсказывает control для всех trials; корреляция memory↔signal_type mean|r| 0.093/0.089 на t110 → 0.014/0.007 на t111 → 0.004/0.001 на t112 → 0 к t115. Реакции Genome сильно различаются: на div16/type1 t111 mem delta min 2e-5 / med 0.00037 / max 0.0122, action delta min 0.00031 / med 0.0053 / max 0.248; есть Genome с затуханием до 5 тиков; source D/seed34567 в среднем крупнее; корреляции с возрастом/пищей слабые.
**Вывод:** сеть сохраняет информацию о прошлом сигнале лишь как кратковременный след (1–3 тика для памяти, до ~5 для действий), недостаточный для классификации типа сигнала после его исчезновения; zero-memory контроль точно устраняет post-signal различия действий (0.0), подтверждая, что они причинно обусловлены именно памятью, а не инерцией других входов. Divisor16 даёт ~2× больший остаток, чем 32, но оба не обеспечивают долговременного хранения; классификатор после исчезновения сигнала на уровне случайности.
**Сохранено:** `ecosystem/memory_retention/` (`memory_timeseries.csv`, `action_timeseries.csv`, `signal_trials.csv`, `retention_metrics.csv`, `classification_results.csv`, `experiment_config.csv`, `verification.csv`, `plots/*.svg`, `harness/` с genomes_selected.bin, genomes_metadata.csv, retention_harness.cpp, select_genomes.py, analyze_retention.py, run_retention.sh); отчёт `MEMORY_RETENTION_REPORT.md`. Рабочий код не изменялся. Коммит не создавался, Git/remote операции не выполнялись.
