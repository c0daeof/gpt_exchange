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
