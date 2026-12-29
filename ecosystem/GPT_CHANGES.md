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
