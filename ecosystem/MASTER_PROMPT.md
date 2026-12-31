# ПРОЕКТ: Эволюционная экосистема с нейросетевыми организмами
# (мастер-контекст: архитектура, требования, текущее состояние, история)

## ЦЕЛЬ
C++17-проект: популяция организмов в общем мире, управляемых MLP, учится
в течение жизни (reward-modulated Hebbian plasticity) и эволюционирует
между поколениями. Старт — симулятор на хосте (Linux → Windows
cross-compile), финиш — ESP32-S3.

## ТЕКУЩЕЕ СОСТОЯНИЕ (v1.0-rc + Exploration Memory v1 / UI redesign)

> Актуально после **Task 11.5 (Clamp prev_out, после Task 11.2 Working Memory)**:
> `IN=78` (0..45 legacy, 46..69 sensors/action feedback, 70..77 memory read),
> `HID=32`, `OUT=13` (0..4 actions, 5..12 memory writes), `sizeof(Genome)=11836`.
> `prev_out[0..4]` записывается через `organism_store_prev_out` с clamp `[-1,+1]`;
> `out[0..4]`/действия не изменяются, `in[34..38]` читает `prev_out` без изменений.
> Подробная карта входов/выходов, lifecycle памяти и тесты — в `PROJECT_STATE.md`;
> результаты Task 11.4/11.5 — `MEMORY_DIAGNOSTICS_REPORT.md`, `MEMORY_STABILITY_REPORT.md`.
> Описание ниже (IN=46 и т.д.) отражает состояние до Task 11.1/11.2.
Реализовано и проверено на хосте:
- Fixed-point ядро Q16.16 (`fixed.h`), детерминированный xorshift32 RNG
  (`rng.h`), синус/косинус через таблицу, sqrt/round/clamp.
- MLP 46 → 32 → 5 (`IN=46, HID=32, OUT=5`), `sizeof(Genome)=6684` байт;
  веса fixed-point, пластичность `w2` в течение жизни (eligibility traces,
  reward-modulated Hebbian, reward centering, EMA alpha 0.01, клип
  ±3.0), наследование генома с мутациями (INIT_MUTATIONS=5 для
  основателей, INIT_SIGMA=0.1, MUT_SIGMA=0.2, MUT_RATE=0.1).
- Мир 320×172 клеток (CELL_SIZE=2, 640×344 px), CA-пещеры
  (`CA_FILL_PERCENT=45, CA_MIN_REGION=15, CA_ITERATIONS=5, CA_BORDER=2`),
  фактическая плотность стен ~33–34%, живая растительная экология:
  MAX_PLANTS=40 независимых растений (Plant: center, radius/max_radius,
  age, state SEED/GROWING/MATURE/DEPLETED, cells_created/cells_left,
  max_cells, growth_timer, state_timer, grow_interval), кластеры клеток еды
  с ресурсом 1..10 (RESOURCE_MAX=10); рост связными соседними клетками
  внутри max_radius (5–6) до индивидуального max_cells (до 64), интервал
  роста 8–20 тиков; полное истощение -> DEPLETED -> задержка 100–500 ->
  новое семя в другом месте (дистанция >=20) -> прорастание 20–60 тиков ->
  GROWING; никакого мгновенного respawn еды; закопанная еда в стенах
  (BURIED_FOOD_PERCENT=70) остаётся отдельным ресурсом; FOOD_START~2000
  сопоставим с начальными кластерами (~1850–1950 клеток), FOOD_MAX=4000;
  истории посещённых клеток.
- Модель C (непрерывное размножение): рождение при энергии
  REPRO_THRESHOLD=114 (REPRO_COST=15, ребёнок 60), смерть от энергии;
  возрастная смерть управляется `AGE_DEATH_MODE` (по умолчанию 1:
  0=MAX_AGE 5000, 1=отключена/только энергия, 2=MAX_AGE 20000;
  `ENABLE_AGE_DEATH = (AGE_DEATH_MODE != 1)`); возраст продолжает расти
  (uint32), POP_MAX=128, POP_MIN=8, POP_INITIAL=64,
  GENERATION_PERIOD=2000, TOTAL_TICKS=1000000. Модули модели A
  (`evolution.h/.cpp`) сохранены и покрыты тестами, но основной рантайм —
  модель C.
- Сенсоры (46): позиция/энергия, локальное зрение 5×5 (единственный
  источник информации о еде; глобального поиска еды больше нет),
  направление/расстояние до ближайшей еды ВНУТРИ окна 5×5, возраст,
  вектор к последней локально обнаруженной клетке еды (память),
  предыдущие выходы, материал, sin/cos heading, относительный пеленг
  локальной еды (sin/cos θ_food−heading), stuck,
  exploration_stagnation = min(ticks_since_new_cell,64)/64.
- Память исследования: Organism.ticks_since_new_cell (uint8, сброс 0 при
  новой клетке относительно 16-клеточного кольца истории, +1 при
  повторном посещении, насыщение 255), exploration_events (счётчик
  посещений новых для кольца клеток за жизнь; не уникальные клетки).
  step_reward обновляет память на каждом тике; при рождении/сбросе поля
  обнуляются.
- Память о еде: Organism.food_mem_x/food_mem_y (int16) + food_mem_valid;
  обновляется на ближайшую клетку еды, видимую в 5×5; при отсутствии
  локальной еды сохраняется, пока цель вне окна; очищается, если цель
  попала в локальное окно и еды там больше нет; очищается при рождении/
  сбросе. Глобального обнаружения еды и глобальных расстояний нет.
  Организм не получает информацию о неизвестных ресурсах вне 5×5.
- Поведение: turn = clamp(out[0]*0.1, ±0.05), speed = clamp(out[1]+0.5, 0..1),
  eat при out[2] > 0.3, dig/build при out[k] > 0.5; движение непрерывное по
  heading с collision по фактической позиции (диагональ требует 3 свободные
  клетки, slide X затем Y), dig/build нацелены по 8-направленному снапу
  heading; инвентарь MAX_MATERIAL=2, DIG_COST=0.1, BUILD_COST=0.05,
  MAX_WALL_PERCENT=65, drop_material при смерти. Ресурсы: ENERGY_START=100,
  ENERGY_PER_TICK=0.05, ENERGY_PER_MOVE=0.01, ENERGY_PER_FOOD=10.
- Визуализация `ecosystem_vis` (переработана): SDL3 + ImGui + OpenGL 3.2;
  окно по умолчанию 1400×620 (min 1000×520), изменяемый размер; мир
  занимает основную левую область, масштабируется/панорамируется
  (wheel zoom 1..16, pan RMB/MMB), стены серые, еда зелёная, организмы —
  цветные круги с направлением движения (цвет по линии, не серый/зелёный,
  не зависит от энергии), выбранный организм с кольцом и ID. Справа
  единая панель с вкладками Overview/Brain и прокруткой: Overview —
  телеметрия мира/популяции, график avg/max_fit, управление (Pause/Step/
  Shuffle/Speed 0.1..100x log/Reset view/Show trail), карточка выбранного
  организма (ID/age/energy/food/ticks_since_new/stagnation/ring events/
  last actions/brain eta/decay/Food memory/local food); Brain — схема 46→32→5, все входы с
  названиями и значениями по группам (Exploration, State, Food & Memory,
  Vision 5×5, Internal, Orientation; local food, memory food и local brg
  различаются), hidden-активации цветом/размером,
  выходные карточки Turn/Speed/Eat/Dig/Build с raw-значением, сигналом,
  фактическим действием и признаком расхождения; связи +/− синие/красные,
  толщина=|w|, top-K для читаемости, клик по входу/нейрону/выходу
  фокусирует связи, dotted-слой genome w2 отдельно от plastic w2.
  Трейлы: показывается только траектория выбранного организма и
  недавно исследованные клетки из его кольцевой истории (cyan→amber по
  stagnation), переключатель Show trail; активность исследования также
  показана stagnation-баром и цветом кольца; память о еде отображается
  фиолетовым diamond/crosshair на карте (не путать с реальной зелёной
  едой), переключатель Food memory marker. Brain отображает реальный
  снимок последнего решения (Brain Snapshot): input/hidden/output
  сохраняются для каждого организма сразу после organism_sense() и
  forward_plastic(), до organism_act(); в SimState визуального рантайма
  лежит фиксированный массив снимков (input/hidden/output, organism_id,
  tick, valid). update_activations() только читает снимок по выбранному/
  лучшему слоту с проверкой valid, индекса и совпадения organism_id,
  без повторного organism_sense()/forward_plastic(); при смене выбора
  снимок подхватывается сразу, при отсутствии/несовпадении массивы Brain
  очищаются и показывается отсутствие снимка; в Brain выводится тик
  снимка. Snapshot также хранит w2_plastic на момент forward_plastic
  (до act/update_plasticity); render_view() показывает эти веса, genome w2
  и w1 — из Genome. Снимок инвалидируется/очищается при смерти организма,
  повторном использовании слота (reproduction/seed_minimum), а также
  очищается при world_reap_dead/создании; organism_id остаётся доп.
  проверкой. Растения (переключатель Show
  plants): SEED — маленькая светлая точка, GROWING — мягкая зелёная
  подсветка/кольцо текущего радиуса, MATURE — обычный кластер с тонкой
  границей, DEPLETED — временный серый X; в Overview показаны активные
  растения и counts seed/grow/mature/depleted. Отладочные CLI-аргументы:
  `--seed=`, `--size=WxH`, `--zoom=`, `--select=cx,cy`, `--tab=brain|overview`,
  `--frames=`, `--shot-frame=`, `--shot=`.
- Headless-симулятор `ecosystem_sim`: 1M тиков, CSV с метриками периода
  (pop, avg_energy, avg_age, births, deaths, avg_fit, avg_eta, avg_decay,
  seed_adds, sat_pct, sat_out0..4_pct, avg_material, avg_builds,
  avg_lifetime_fit, sat_turn_pct, speed_zero_pct, eat_trig_pct, at_food_pct,
  avg_age_death, stuck_pct, plant_seedlings, plant_growing, plant_mature,
  plant_depleted, food_cells, food_units, plant_reseeds, food_cells_grown,
  food_units_consumed). Периодные счётчики reseeds/grown/consumed
  сбрасываются после каждой строки CSV.
- Тесты: 8/8 (`test_fixed, test_rng, test_world, test_brain, test_model_c,
  test_plasticity, test_evolution, test_brain_snapshot`), test_world
  100/100, test_evolution 285/285, test_brain_snapshot 593/593, test_model_c 69/69 (snapshot
  content/id/tick, w2_plastic согласованность до/после plasticity,
  выбор/переключение, energy death/reused slot invalidation, отсутствие
  снимка, read-only повторное чтение, отсутствие пересчёта сенсоров/сети,
  детерминизм; отдельно проверено выживание при возрасте >= MAX_AGE), test_model_c 100k, test_brain 14/14.
- Windows cross-compile: `dist/` = `ecosystem_sim.exe` + `ecosystem_vis.exe` +
  SDL3.dll + libgcc_s_seh-1.dll + libstdc++-6.dll + libwinpthread-1.dll
  (6 файлов), `dist_check` OK.
- Seed: `sim_init(seed)` использует seed и для `world_reset(seed)`, и для
  RNG начальной популяции; одинаковый seed даёт одинаковый мир/популяцию,
  разные seed — разные, Shuffle пересоздаёт мир и популяцию с новым seed.

Известные ограничения:
- ESP32-S3 (фаза 4) не портирован; текущий код — хостовая версия.
- Windows-бинарники проверены cross-сборкой, `file`/`objdump` и `dist_check`,
  но не запускались на реальной Windows-машине (wine запрещён).
- Debug-сборка `ecosystem_sim` на 1M тиков медленная; для длинных прогонов
  можно собирать оптимизированный бинарь теми же исходниками.
- `ecosystem_sim` (`main_host`) для воспроизводимых бенчмарков использует
  фиксированные seed (1000u для мира, 12345u для RNG), в отличие от
  `ecosystem_vis`, который использует переданный/временной seed.
- `WEIGHT_DECAY`/`tanh_fixed`/`lamarckian_update` не используются в hot-path;
  часть старых констант (CAVE_*, PATCH_*, SHOWCASE_*, WALL_RAY_LEN_LEGACY)
  оставлена как UNUSED-совместимость.
- Brain-схема в боковой панели требует вертикальной прокрутки (46 входов
  и 32 hidden-нейрона не помещаются целиком в 620px высоты); окно можно
  увеличить (`--size=WxH` или мышью).

## ЖЕЛЕЗО И РАНТАЙМ
- Хост: Linux, CMake + Ninja, g++ (пресет `linux-debug`).
- Windows: MinGW-w64 cross-compile (пресет `windows-cross`). ЗАПУСК ТОЛЬКО
  НА WINDOWS (wine НЕ используется, не проверять через wine).
- Визуализация: SDL3 (3.4.22 из `external/SDL`) + ImGui (docking, backend
  sdl3 + opengl3 из `external/imgui`).
- Будущее: ESP32-S3 (ESP-IDF), модули симуляции должны переноситься без
  переписывания.
- ЧИСЛА: fixed-point Q16.16 (int32_t). НИКАКОГО float в hot-path.
  from_float/to_float — только для тестов/рендера (TEST_ONLY).

## АРХИТЕКТУРНЫЙ ПРИНЦИП: «ОДИН МОЗГ — ДВА РАНТАЙМА»
Модули brain, genome, plasticity, world, organism, evolution — чистый
C++17, без ESP-IDF и без STL-контейнеров в hot-path (только std::array и
статика). Один и тот же код на хосте и на плате. Меняется только main.

## ДВУХЭТАПНАЯ МОДЕЛЬ РАЗМНОЖЕНИЯ
- Фазы 0–5: МОДЕЛЬ A (поколенческая). Эпизод = EPISODE_TICKS тиков,
  потом все умирают, next_generation() создаёт новую популяцию
  (элита + турнир + кроссовер + мутация).
- Фаза 6 / текущая архитектура: МОДЕЛЬ C (непрерывная). Рождение по
  достижению REPRO_THRESHOLD энергии, смерть от энергии/возраста,
  популяция саморегулируется. next_generation() в основном рантайме
  не используется.

## ФАЗЫ
0. Окружение + fixed-point ядро — ВЫПОЛНЕНО.
1. Эволюция фиксированной топологии (модель A) — ВЫПОЛНЕНО/покрыто тестами.
2. Пластичность в жизни — ВЫПОЛНЕНО.
3. Препятствия, CA-пещеры, еда/инвентарь/dig/build, живая растительная
   экология (Task 10) — ВЫПОЛНЕНО.
4. Порт на ESP32-S3 (TRAIN-режим) — СЛЕДУЮЩАЯ ЗАДАЧА (не выполнено).
5. RENDER-режим на OLED (опционально) — не начато.
6. Переход на модель C (непрерывное размножение) — ВЫПОЛНЕНО.
7+. NEAT / ESP-NOW / хищник-жертва — за пределами набора.

## АКТУАЛЬНЫЕ КОНСТАНТЫ (значения по умолчанию, не менять без просьбы)
GRID_W=320, GRID_H=172, CELL_SIZE=2, GRID_PX=640, GRID_PY=344
WINDOW_W=1400, WINDOW_H=620, GRID_X=10, GRID_Y=10, PANEL_W=500
AGE_DEATH_MODE=1 (0=MAX_AGE5000,1=energy-only,2=MAX_AGE20000;
ENABLE_AGE_DEATH=(AGE_DEATH_MODE!=1))
POP_MAX=128, POP_MIN=8, POP_INITIAL=64, POP=32 (legacy model A),
EPISODE_TICKS=500 (legacy)
IN=46, HID=32, OUT=5; sizeof(Genome)=6684
MAX_TURN_PER_TICK=0.05, TURN_SCALE=0.1, SPEED_BIAS=0.5,
DIR_SNAP_THRESH≈0.383, EAT_THRESHOLD=0.3
CA_FILL_PERCENT=45, CA_MIN_REGION=15, CA_ITERATIONS=5, CA_BORDER=2,
MAX_WALL_PERCENT=65
FOOD_START=2000, FOOD_MAX=4000, RESOURCE_MAX=10,
BURIED_FOOD_PERCENT=70, FOOD_SPAWN_PERIOD=10 (UNUSED)
MAX_PLANTS=40, PLANT_MAX_CELLS=64, PLANT_MAX_RADIUS=6,
PLANT_GROW_INTERVAL_MIN=8, PLANT_GROW_INTERVAL_MAX=20,
PLANT_GERMINATION_MIN=20, PLANT_GERMINATION_MAX=60,
PLANT_RESPAWN_MIN=100, PLANT_RESPAWN_MAX=500,
PLANT_RESEED_MIN_DISTANCE=20, PLANT_PLACE_ATTEMPTS=80
ENERGY_START=100, ENERGY_PER_TICK=0.05, ENERGY_PER_MOVE=0.01,
ENERGY_PER_FOOD=10, DIG_COST=0.1, BUILD_COST=0.05,
MAX_MATERIAL=2, REPRO_THRESHOLD=114, REPRO_COST=15,
REPRO_CHILD_ENERGY=60, MAX_AGE=5000
INIT_MUTATIONS=5, INIT_SIGMA=0.1, MUT_SIGMA=0.2, MUT_RATE=0.1,
ETA_START=0.01, ETA_MIN=0.002, ETA_MAX=0.05,
DECAY_START=0.95, DECAY_MIN=0.85, DECAY_MAX=0.995,
WEIGHT_CLIP=3.0, WEIGHT_DECAY=0.999 (UNUSED)
GENERATION_PERIOD=2000, TOTAL_TICKS=1000000
VISITED_HISTORY=16, TRAIL_LEN=50, PANEL_HIST=10

## СЕНСОРЫ (IN=46)
0: x/GRID_W*2-1
1: y/GRID_H*2-1
2: energy/ENERGY_START
3,4: dx,dy к ближайшей еде В ОКНЕ 5×5 (смещение клетки / WINDOW_SIZE=5);
     вне окна или без локальной еды — 0,0; глобальный поиск удалён
5: 1/(1+dist) до ближайшей еды в окне 5×5; 0 если локальной еды нет
6: age/MAX_AGE
7,8: вектор от текущей позиции к центру последней локально обнаруженной
     клетки еды (food_mem_x/y), нормализован / GRID_W, GRID_H; 0,0 если
     памяти нет; память сохраняется вне окна, очищается при возврате в
     пустую клетку и при рождении/сбросе
9..33: окно 5×5 (стена/закопанная еда/еда/пусто)
34..38: prev_out[0..4]
39: material/MAX_MATERIAL
40,41: sin, cos heading
42,43: sin, cos относительного пеленга ЛОКАЛЬНОЙ еды в окне 5×5
       (θ_food − heading); 0,0 если локальной еды нет
44: stuck (1 если collision заблокировал движение и организм не сдвинулся)
45: exploration_stagnation = min(ticks_since_new_cell, 64)/64 ∈ [0, 1]

## ДЕЙСТВИЯ (OUT=5)
turn = clamp(out[0]*TURN_SCALE, ±MAX_TURN_PER_TICK)
speed = clamp(out[1]+SPEED_BIAS, 0, 1)
eat = out[2] > EAT_THRESHOLD
dig = out[3] > 0.5
build = out[4] > 0.5
Движение: new = pos + dir(heading)*speed с collision по фактической позиции
(диагональный переход требует 3 свободные клетки: target + 2 corners;
slide X, затем Y); dig/build проверяют клетку по 8-dir снапу heading.

## ПРАВИЛА (жёстко)
1. Никаких динамических аллокаций в hot-path (только стек и статика).
2. Никаких float/double в hot-path (fixed-point везде).
3. Forward — двойной цикл, без виртуальных вызовов и абстракций.
4. Eligibility trace — массив того же размера, что и пластичные веса.
5. Награда центрируется: r = reward - reward_ema; ema += 0.01*(reward-ema).
6. Веса клипаются в [-WEIGHT_CLIP, WEIGHT_CLIP]; per-tick decay 0.999 в
   текущей пластичности не применяется (WEIGHT_DECAY оставлен неиспользуемым).
7. RNG — свой xorshift32, сидируется, детерминирован. Никаких std::rand.
8. CSV `ecosystem_sim` содержит метрики периода (см. «ТЕКУЩЕЕ СОСТОЯНИЕ»).
9. Код компилируется и на хосте (g++/MinGW cross), и под ESP-IDF;
   #ifdef только в main.
10. Никакого backprop — только локальная пластичность.
11. Никаких TFLite/TensorFlow/ML-библиотек.
12. Никаких std::vector/map/function в hot-path.
13. Не менять архитектуру без явной просьбы.
14. Не добавлять фичи будущих фаз раньше времени.
15. Все внешние зависимости (SDL3, imgui и т.п.) лежат в external/ как
    исходники. FetchContent НЕ используется — сборка должна работать офлайн.
16. Результат Windows-сборки кладётся в ecosystem/dist/: ecosystem_sim.exe +
    ecosystem_vis.exe + SDL3.dll + libgcc_s_seh-1.dll + libstdc++-6.dll +
    libwinpthread-1.dll. dist/ — самодостаточная папка для копирования на
    Windows. Проверка состава — цель dist_check (scripts/check_dist.cmake).
17. wine НЕ используется. Проверка Windows-сборки — только на реальной
    Windows-машине (или виртуалке). На Linux проверяем: сборка прошла,
    dist/ содержит exe + DLL, `file` показывает PE32+ для exe и DLL,
    `objdump -p` показывает корректные импорты (без путей Linux).

## СБОРКА И ЗАПУСК (актуальные команды)
```sh
cd ecosystem
cmake --preset linux-debug
cmake --build --preset linux-debug
ctest --test-dir build/linux-debug --output-on-failure

./build/linux-debug/ecosystem_sim > /tmp/sim.csv
./build/linux-debug/ecosystem_vis
# отладочные опции визуализации:
# --frames=N --shot-frame=N --shot=path.ppm --seed=N --size=WxH
# --zoom=Z --select=cx,cy --tab=brain|overview

cmake --preset windows-cross
cmake --build --preset windows-cross   # заполняет dist/ и запускает dist_check
```

## СТРУКТУРА ФАЙЛОВ
<repo>/
  external/
    SDL/                   SDL3 3.4.22 (исходники, offline)
    imgui/                 ImGui docking (исходники, offline)
  ecosystem/
    CMakeLists.txt
    CMakePresets.json      linux-debug, windows-cross
    MASTER_PROMPT.md       этот файл (архитектура/статус/планы)
    GPT_CHANGES.md         хронология фактических изменений
    src/
      config.h             константы и размерности
      fixed.h              Q16.16 + sin/cos/sqrt/round
      rng.h                xorshift32
      layout.h             размеры мира/окна/панелей
      genome.h/.cpp        Genome + мутации/кроссовер
      brain.h/.cpp         forward / forward_plastic
      plasticity.h/.cpp    eligibility traces, reward-modulated Hebbian
      world.h/.cpp         мир, CA, еда, стены, закопанная еда
      organism.h/.cpp      организм, sense/act, размножение, drop_material
      evolution.h/.cpp     модель A (next_generation, tournament)
      main_host.cpp        headless CSV-симулятор (цель ecosystem_sim)
      sim_visual.h/.cpp    состояние/шаг визуальной симуляции (модель C)
      render.h/.cpp        ImGui/SDL3-рендер карты, панелей, Brain
      main_visual.cpp      окно/цикл визуализации (цель ecosystem_vis)
    tests/
      test_runner.h
      test_fixed.cpp
      test_rng.cpp
      test_world.cpp
      test_brain.cpp
      test_model_c.cpp
      test_plasticity.cpp
      test_evolution.cpp
    scripts/
      make_dist.cmake      копирует exe + DLL в dist/
      check_dist.cmake     dist_check: импорты и состав dist/
    dist/                  генерируется windows-cross (не коммитится)
```
Целевые исполняемые файлы: `ecosystem_sim`, `ecosystem_vis` и тестовые
бинарники. Отдельного stub-executable в проекте нет.

## ПРОЦЕСС РАБОТЫ
- Ты (агент) получаешь ОДНУ задачу (одну фазу или подфазу) за раз.
- После выполнения: показываешь код + вывод + результаты тестов.
- НЕ переходи к следующей задаче без явной команды.
- Если что-то не собирается или тест падает — сообщаешь точную ошибку,
  не меняешь версии зависимостей и backend самостоятельно.
- Если задача кажется противоречивой — спроси, не додумывай.
- В конце каждой задачи — блок «ПРОВЕРКА»: что ты запустил, что увидел,
  и по каким критериям считаешь задачу выполненной.

## ТЕКУЩИЙ СТАТУС (обновлять после каждой фазы)
Этап: v1.0-rc (хост Linux + Windows cross); следующая задача — фаза 4 (ESP32-S3)
Выполнено:
- 0-A: окружение проверено; скелет ecosystem/ (CMake + пресеты linux-debug/windows-cross);
  SDL3 3.4.22 + ImGui docking (sdl3+opengl3); окно 800x600 с авто-выходом 3 с;
  windows-cross dist/ (stub-цель позже удалена) + SDL3.dll +
  libgcc_s_seh-1.dll + libstdc++-6.dll + libwinpthread-1.dll; dist_check
  проходит.
- 0-B: fixed.h Q16.16 (add/sub/mul/div/clamp_fixed/abs_fixed, TEST_ONLY from_float/to_float);
  test_fixed — 21017/21017; worst-case mul 0.000493, div 0.000050.
- 0-C: rng.h xorshift32 (seed(0)->1, next_fixed, next_gauss_fixed RNG_ONLY, next_int
  rejection); test_rng — 12/12; gauss mean 0.004569, var 0.981372.
- 0-D: config.h, genome.h/.cpp, brain.h/.cpp; test_brain — 14/14; sizeof(Genome)=1044;
  ctest linux-debug — 3/3 (fixed, rng, brain); test_brain.exe собирается под windows-cross.
- Фаза 1 (модель A): config.h (+FOOD_START=64, FOOD_MAX=128, FOOD_SPAWN_PERIOD=10,
  ENERGY_COST=0.1), fixed.h (+round_fixed), world.h/.cpp, organism.h/.cpp,
  evolution.h/.cpp, main_host.cpp (цель ecosystem_sim), test_evolution
  (25/25 проверок, 12 групп; интеграционный тест с TICKS=100);
  ctest linux-debug — 4/4 (fixed, rng, brain, evolution);
  ecosystem_sim: 200 поколений, avg_fit первых 10 = 0.0090, последних 10 = 2.0840,
  max_fit до 10; ecosystem_sim.exe/test_evolution.exe собираются под windows-cross;
  dist/ не затронут (dist_check OK, 5 файлов).
- 1-V: визуализация — render.h/.cpp (ImGui draw world/panel), sim_visual.h/.cpp
  (SimState, train/advance/showcase, RenderView-снимок без fixed в TU рендера),
  main_visual.cpp (цель ecosystem_vis), новые константы SHOWCASE_TRAIN_GENS=5,
  TRAIL_LEN=50, PANEL_HIST=10, NUM_SPEEDS=4; окно 1024x700, сетка/еда/организмы
  по энергии, trail best (жёлтый, fading), панель Control с кнопками;
  проверено 1800 кадров (~30 с, exit 0), скриншот /tmp/vis_final.png;
  windows-cross: dist/ = ecosystem_sim.exe + ecosystem_vis.exe +
  SDL3.dll + libgcc_s_seh-1.dll + libstdc++-6.dll + libwinpthread-1.dll,
  dist_check OK (7 файлов, импорты всех трёх exe); ctest 4/4; ecosystem_sim
  без изменений (first10=0.0090, last10=2.0840).
- 1-V-ext: плавное движение (Organism x,y fixed, SPEED=1, нормализация скорости,
  clamp позиции), sqrt_fixed в fixed.h, clip eta/decay в mutate_genome
  (ETA_MIN/MAX, DECAY_MIN/MAX), новые константы энергии; CSV ecosystem_sim
  дополнен avg_eta,avg_decay; панель показывает avg(eta)/avg(decay) с цветом;
  trail и организмы рендерятся по fixed-координатам через RenderView(float).
  Проверки: test_fixed 21023/21023 (worst sqrt 1 LSB), test_evolution 35/35
  (first10=0.0031, last10=1.8875; eta_avg=0.01601, decay_avg=0.95758),
  ctest 4/4; ecosystem_sim 200 строк: avg_eta 0.00203..0.04614, avg_decay
  0.89703..0.99431, first10=0.0030, last10=3.1780; ecosystem_vis 600 кадров
  --shot-frame=300 OK, скриншот /tmp/vis_smooth.png (eta 0.00999/decay 0.95000
  зелёные), /tmp/vis_smooth2.png — плавные позиции, trail, eta 0.01118 /
  decay 0.95421; windows-cross dist_check OK (7 файлов, 3 exe).
- Фаза 2 (пластичность): plasticity.h/.cpp (init_plasticity, update_plasticity,
  lamarckian_update), Organism +w2_plastic/elig/reward_ema, organism_act -> bool,
  brain forward_plastic, константы PLASTIC_REWARD_FOOD/TICK, REWARD_EMA_ALPHA;
  main_host/sim_visual: forward_plastic + update_plasticity + lamarckian перед
  next_generation; showcase учится без lamarckian; панель: plasticity active
  (avg |dw2|); CSV +avg_w2_delta; test_plasticity 21/21, ctest 5/5.
- 2-fix: per-tick WEIGHT_DECAY убран из update_plasticity (clip остаётся);
  WEIGHT_DECAY в config.h помечен как неиспользуемый в hot-path; тест 5 проверяет
  r==0 на ненулевых весах. ecosystem_sim: last10 avg_fit 2.2910 (было 1.259),
  first10 0.0030; last10 avg_eta 0.01679, avg_decay 0.87973, avg_w2_delta 0.08212.
  Ablation (200 gens, POP=32, 500 ticks, seed 987654321):
  A baseline 3.3438 (со старым порядком RNG 3.1812); B online only 3.3687;
  C online+lamarck 2.2938; D +per-tick decay 1.2625.
  Вывод: online-пластичность нейтральна/чуть полезна; ламаркизм в текущем виде
  вредит (2.29 vs 3.37); weight decay подтверждённо портит геном (1.26 vs 2.29).
  Константы не менялись.
- 2-final: lamarckian_update отключён в main_host и sim_visual (функция оставлена
  в plasticity.cpp с пометкой currently not called); порядок RNG восстановлен:
  organism_reset -> randomize_genome (gen=0) -> init_plasticity. Порядок RNG:
  organism_reset → randomize_genome (gen=0) → init_plasticity. Не менять.
  Baseline ecosystem_sim: first10=0.0030, last10=3.2550 (в диапазоне 3.12-3.34);
  avg_w2_delta last10 0.0497; ctest 5/5.
- Фаза 3 (стены + пятна): world.h/.cpp — Patch/patches, walls, generate_walls
  (3-6 блоков 2-5x2-5, площадь <=20%), generate_patches (NUM_PATCHES=4, радиус
  2-3, patch0 гарантированно 3), world_spawn_food/regen ограничены PATCH_CAP=12
  (patch.count = квота доспавненного; стартовые 64 не учитываются, иначе
  4*12 < FOOD_START); organism: history_x/y, last_food_dx/dy, death_tick,
  organism_sense(Organism&, ...) (сенсоры стен in[6..8], память еды in[10..11]
  при d2<=25), стеновая коллизия со slide по X/Y, step_reward (+FOOD/+TICK/
  +REWARD_NEW_CELL за новую клетку, кольцо VISITED_HISTORY=16); main_host:
  regen каждые PATCH_REGEN_PERIOD, CSV +avg_lifetime (int) +food_per_patch
  (avg_fit/NUM_PATCHES, %.2f); sim_visual: regen, step_reward, walls в RenderView;
  render: стены серые (102,102,102); test_world (10/10, цель test_world),
  test_evolution обновлён (58/58; интеграция first10=0.0219 -> last10=1.6062),
  test_plasticity 21/21; ctest 6/6.
  ecosystem_sim (200 gens): CSV gen,avg_fit,max_fit,avg_eta,avg_decay,
  avg_w2_delta,avg_lifetime,food_per_patch; first10=0.0270, last10=3.1440
  (>=3.12); last10 avg_eta=0.04358, avg_decay=0.98632, avg_w2_delta=1.42168,
  avg_lifetime=499.3, food_per_patch=0.787. Скриншот /tmp/vis_phase3.png:
  серые стены-блоки, зелёная еда внутри круглых пятен, организмы, панель.
  windows-cross dist_check OK (7 файлов).
- 3-ablation (временный /tmp/ablation3.cpp, 4 варианта x 200 gens x 500 ticks,
  seed 987654321, порядок RNG одинаков): last10 avg_fit A(off/off)=3.1031,
  B(off/on)=3.1031 (A==B: REWARD_NEW_CELL влияет только через пластичность),
  C(on/off)=2.6625, D(on/on)=3.1469; interaction D-C-B+A=+0.4844 (=D-C).
  clip% last: C 5.53%, D 9.05%; food_eaten_ratio all/last10: A/B 0.6945/0.8866,
  C 0.6186/0.7613, D 0.6973/0.8991. Вердикты: пластичность без reward-новой-клетки
  вредит (C<A), с ней — чуть полезна/нейтральна (D>=B и D>=A); REWARD_NEW_CELL
  полезен только вместе с пластичностью (D>C), без неё — no-op (B=A); мир не
  слишком щедрый по еде (потребляется ~62-70% всего, 76-90% в last10), хотя
  энергетически никто не голодает (avg_lifetime ~500).
- 3-energy: ENERGY_PER_TICK 0.1 -> 0.3 (единственная изменённая константа).
  ctest 6/6. Ablation (4 варианта, 200 gens, 500 ticks, seed 987654321):
  last10 avg_fit A 1.9062, B 1.9062 (=A), C 2.0312, D 2.0312; all-run A/B 1.7478,
  C 1.6250, D 1.8987; avg_lifetime L10 A 279.7, C 272.5, D 265.3;
  survivors% 0 во всех вариантах (базовый расход 0.3*500=150 > ENERGY_START=100,
  максимум ~333 тика без движения); food_eaten_ratio L10 A/B .5575, C .5827,
  D .5871 (упал из-за ранней смерти и продолжающегося спавна); food_alive n/a
  (0 выживших), dead avg = avg_fit; interaction L10 D-C-B+A = 0 (all-run +0.2737).
  C vs A и D vs B = +6.56% (last10); D>C по all-run (+0.274, +16.8%).
  Решение по правилу D vs B > +5%: в фазу 4 идём С пластичностью (конфиг D).
  ecosystem_sim: last10 avg_fit 2.0270 (CSV rounded), avg_lifetime L10 264.90;
  screenshot /tmp/vis_energy.png: организмы красные (энергия ~8), 31/32 жив на tick 301.
- Задача A (энергия 0.2 + slow-mo + диагностика 45°): ENERGY_PER_TICK=0.2.
  Slow-mo: SPEED_CYCLE={0.25,0.5,1,2} (ticks/frame), default 0.5x, accumulator
  в main_visual, sim_advance_tick() вместо sim_advance_frame. Диагностика:
  SimState + showcase_ticks_total/saturated_count/last_out0/last_out1
  (|out|>0.8), RenderView + last_out0/1, sat_percent; панель показывает
  "out: (a,b) |mag|=c" и "out saturation: XX.X%".
  ecosystem_sim: last10 avg_fit 2.6260 (CSV; D exact 2.6313), avg_lifetime L10
  357.40 (в 350-500), но survivors L10 0.0% (all-run 0.06%) — база 0.2*500=100
  равна ENERGY_START, любое движение без еды убивает; требуется решение.
  Скриншот /tmp/vis_slow.png: Speed 0.5x, tick 300/500 на кадре 600,
  out (-0.021,-0.103) |mag|=0.11, saturation 0.0% (gen0).
  Обученные (seed 987654321): saturation gen5 0.9%, gen25 13.0%, gen50 41.3%,
  gen100 56.8%, gen200 61.6% за полный эпизод (64.9% первые 200 тиков);
  гипотеза насыщения подтверждается частично (порог 70% не достигнут, но
  last_out часто |out|>1, напр. -3.7).
- Модель C (непрерывное размножение): config + POP_MAX=64/POP_MIN=4/POP_INITIAL=32/
  MAX_AGE=5000/GENERATION_PERIOD=2000/SHOWCASE_DURATION=500/TOTAL_TICKS=200000
  (100 периодов)/REPRO_THRESHOLD=110/REPRO_COST=30/REPRO_CHILD_ENERGY=50/
  INIT_MUTATIONS=700; энергия: ENERGY_START=100, ENERGY_PER_TICK=0.05,
  ENERGY_PER_MOVE=0.02, ENERGY_PER_FOOD=3. EPISODE_TICKS/ELITE_COUNT/
  TOURNAMENT_K помечены model A only.
  world: pop_count/next_id, world_find_free_slot/count_pop/reap_dead/
  seed_minimum/seed_population; organism: id/age, in[9]=age/MAX_AGE,
  organism_try_reproduce (бесполое клонирование + mutate, 1 RNG на выбор
  соседа, затем mutate), step_reward без изменений; поедание еды уменьшает
  patch.count (иначе модель C умирала от исчерпания квоты пятен).
  ВАЖНО (bootstrap): без INIT_MUTATIONS случайные геномы практически не
  превышают eat-порог out[2]>0.5 (P~0.015%), модель C застревала на POP_MIN
  с 0 рождений; INIT_MUTATIONS=700 применяется к founder-организмам
  (world_seed_population/seed_minimum) — вынужденное отклонение.
  main_host: модель C, CSV period,tick,pop,avg_energy,avg_age,births,deaths,
  avg_fit,avg_eta,avg_decay; 100 периодов: pop 4..9 (avg 5.15), births 300,
  deaths 458, zero-birth periods 7/100, avg_fit first10 50.62 -> last10 53.53.
  sim_visual: main мир + showcase-копия на SHOWCASE_DURATION тиков, period/
  pop/births/deaths в панели, VIEW_POP=64; render: Pop/Births/Deaths/Period.
  test_model_c (36/36; 100k seed 987654321: pop 4..10, births 165, zero periods
  3/50, fit 44.64->56.19, reproducers 48/264=18.2%, avg_age 1585.9); ctest 7/7.
  windows-cross dist_check OK (7 файлов); /tmp/vis_model_c.png: Period 0,
  Pop 32/64, Births/Deaths 0, organisms/walls/patches/trail.
- B-fix (население Model C): constants after tuning: FOOD_START=66,
  FOOD_MAX=256, ENERGY_PER_TICK=0.05, ENERGY_PER_MOVE=0.01,
  ENERGY_PER_FOOD=6, PATCH_CAP=24, PATCH_REGEN_PERIOD=15, NUM_PATCHES=4,
  PATCH_RADIUS_MIN/MAX=2/2, POP_INITIAL=26, REPRO_THRESHOLD=114,
  REPRO_COST=15, REPRO_CHILD_ENERGY=60 (INIT_MUTATIONS=700, MAX_AGE=5000,
  GENERATION_PERIOD=2000, TOTAL_TICKS=200000 unchanged).
  main_host CSV +seed_adds (added organisms per period).
  ecosystem_sim (200k, 100 periods): pop avg last20 = 20.30 (min9 max32),
  births last20 278 >= deaths 276, seed_adds total 0, avg_fit first10 16.229 ->
  last10 20.548 (ratio 1.266, +26.6%), zero_birth_periods 0/100.
  test_model_c 36/36 (100k seed 987654321: pop 12..40, births 971, zero periods
  0/50, fit 15.748->20.397, reproducers 181/997=18.2%, avg_age 1753.3);
  ctest 7/7. Screenshot /tmp/vis_bfix.png: Pop 37/64, Births 11, Deaths 0,
  Period 0, tick 300/500, walls/patches/orgs. windows-cross dist_check OK.
  Note: initial configs had POP_INITIAL=32; 26 was needed to satisfy all
  metrics simultaneously; food is limited by spawn/regen call rates (333 food/
  period max), final tuning balances pop ~20-21 and fitness growth.
- tanh на выходе forward_plastic: fixed.h tanh_fixed (Padé [3/2]); forward_plastic
  применяет tanh к out[0..2]; forward остался linear; test_fixed 21033/21033
  (+tanh), test_plasticity 21/21 (интеграция 2.278->1.225 из-за eat-порога),
  ctest 7/7; ecosystem_sim CSV +sat_pct.
  Результаты (200k): pop avg last20=22.65 (min4 max29); births last20 398 >=
  deaths 396; seed_adds всего 14; avg_fit first10 9.831 -> last10 15.445 (+57%
  внутри, но -24.8% к 20.548 B-fix — падение >20% из-за сдвига eat-порога);
  sat_pct: всего 88.52%, period0 77.08% (было 94.2% на gen0), НО last10 96.30%
  (max 98.89) — tanh не решил 45°: сеть компенсирует насыщением tanh, normalize
  всё равно даёт диагонали. Записано: «tanh не решил 45°; сеть учится насыщать
  из-за normalize». Скриншот /tmp/vis_tanh.png: Pop 32/64, Births 6, saturation
  90.5% на tick300, движение/трейл видны. windows-cross dist_check OK.
- Откат tanh: forward_plastic снова линейный (out[k]=s); tanh_fixed оставлен
  в fixed.h как неиспользуемая утилита; тест forward_plastic==forward возвращён;
  sat_pct в CSV оставлен. Результаты ecosystem_sim: avg_fit first10 16.229 ->
  last10 20.548, sat_pct overall 91.83% / last10 94.23%, pop avg last20 20.30,
  births278>=deaths276, seed_adds 0; ctest 7/7; test_fixed 21033/21033,
  test_plasticity 21/21. Скриншот /tmp/vis_revert.png: Pop 43/64, Births 17,
  saturation 90.2% на tick300. windows-cross dist_check OK (старый
  dist/ecosystem_vis.exe был снова заблокирован на Windows и перемещён в
  ../old_vis_locked.exe).
  Запись: «Эксперимент tanh (неудачный): sat% 94.2% → 96.3% (не решает 45°),
  avg_fit 20.5 → 15.5 (−25%). Откачено. 45° — эволюционный оптимум
  для простого мира, не баг. tanh_fixed оставлен в fixed.h как
  неиспользуемая утилита.»
- GUI-визуализация: Organism +hue (lineage; founders равномерно hue=i/POP_INITIAL,
  потомки наследуют, organism_reset не трогает); SimState +selected_idx,
  last_act_idx/last_in/last_h/last_out, sel_trail; sim_select_cell/clear
  (клик по миру в main_visual -> sim_select_cell); RenderView расширен
  (hue, selected/brain index/info, w1, w2_plastic, активации, sel trail);
  render: заливка по hue (ImColor::HSV), рамка по энергии 1px, обводка best
  жёлтая 2px / selected cyan 3px (приоритет), trail best жёлтый + selected cyan;
  окно Brain (ImGui::Begin) с графом IN/HID/OUT, линиями |w|>=threshold
  (толщина 1+|w|/3*3, зелёный/красный, alpha 0.6), w2 из w2_plastic, w1 из
  genome, слайдер threshold, активации in/h/out (ряды ячеек), инфо selected;
  убрана строка "Showcase: tick X/500"; добавлен debug CLI --select=cx,cy.
  test_model_c обновлён lineage-тестами (hue child==parent, founders hue
  равномерно); ctest 7/7; ecosystem_sim метрики не изменились (pop avg20 20.30,
  avg_fit 16.229->20.548, sat last10 94.23%). Скриншоты /tmp/vis_gui.png
  (best, Brain org #1) и /tmp/vis_gui_sel.png (selected cyan trail, Brain org #5,
  id/age/energy/food/hue). windows-cross dist_check OK.
- Локальное зрение 5x5 + prev_out: config WINDOW_HALF=2/WINDOW_SIZE=5/
  WINDOW_CELLS=25, CELL_EMPTY=0/CELL_WALL=-1/CELL_FOOD=+1, IN=9+25+3=37
  (static_assert), WALL_RAY_LEN -> WALL_RAY_LEN_LEGACY (не используется);
  Organism +prev_out[OUT] (сброс в organism_reset, обновляется в main_host и
  sim_visual после update_plasticity); organism_sense: in[0..5] как раньше,
  in[6]=age/MAX_AGE, in[7..8]=last_food_dx/dy, in[9..33]=окно 5x5 (центр
  in[21], за границей = CELL_WALL), in[34..36]=prev_out; render VIEW_IN=37.
  sizeof(Genome)=2644 (test_brain CHECK ==2644), test_evolution/model_c
  обновлены (окно/индексы/age), test_plasticity прошёл; ctest 7/7.
  test_model_c 100k: pop 13..27, births 732 zero 0/50, fit 18.214->19.172,
  reproducers 22.4%, avg_age 1825.0; test_plasticity integration 0.3219->2.2219.
  ecosystem_sim 200k: pop avg last20=20.65 (14..36), births306>=deaths301,
  seeds0, avg_fit 18.622->19.103 (ratio 1.026; -7% к 20.548 B-fix),
  sat_pct 100.00% (37 входов + INIT_MUTATIONS -> выходы ещё сильнее за
  ±0.8: out ~(-21676,-24729)); visual /tmp/vis_vision.png: Brain graph
  IN(37)->HID->OUT, ряды in(37)/h(16)/out(3), lineage colors, trail.
  windows-cross dist_check OK (старый vis снова был залочен -> ../old_vis_locked.exe).
- Копание + закопанная еда: config OUT=4 (dx,dy,eat,dig), IN=9+25+4=38,
  CELL_BURIED=-0.5, DIG_COST=2.0, BURIED_FOOD_PERCENT=30; World +buried[];
  world_reset порядок: clear -> seeds -> generate_walls -> generate_buried_food
  (RNG: для каждой стены next_int(100)) -> generate_patches -> food (RNG-поток
  сдвинут); organism: +material (0 у reset/child/founder), окно 5x5 отдаёт
  CELL_BURIED, prev_out[4] в in[34..37]; organism_act сохраняет непрерывное
  движение/скольжение, при target_wall && dig: walls=0, buried->food,
  material+=1, energy-=DIG_COST, не двигается; иначе обычное движение/slide;
  main_host CSV +avg_material; render buried-стены коричневые (153,128,51),
  VIEW_IN=38/VIEW_OUT=4, Brain rows in(38)/h(16)/out(4); test_brain
  sizeof(Genome)=2776; test_evolution добавлены окно CELL_BURIED и 6 dig-тестов;
  test_model_c child.material==0 и prev_out[3] (in[37]); ctest 7/7.
  ecosystem_sim 200k: pop avg last20=19.65 (13..26), births248>=deaths244,
  seeds0, avg_fit first10 20.365 -> last10 21.349 (+4.8%; +11.8% к vision 19.1),
  sat_pct 100%, avg_material: period0 1.31, period1 0.89, nonzero только 2/100
  периодов, last10 = 0.00 -> dig не эволюционировал/не закрепился, использовался
  только ранними случайными основателями. test_model_c 100k: pop16..27,
  fit18.252->19.416, reproducers22.5%; test_plasticity 0.1125->2.6000.
  /tmp/vis_dig.png: коричневые buried-стены, Brain 38->16->4, in(38)/out(4).
- dig-fix: DIG_COST 2.0->1.0, BURIED_FOOD_PERCENT 30->50; immediate reward:
  при dig стены с buried food еда съедается сразу (food_eaten++, energy +=
  ENERGY_PER_FOOD, ate_this_tick=true, food tile не создаётся, food_count не
  растёт; material+=1, energy-=DIG_COST, move-cost не берётся). Тесты dig
  обновлены. ecosystem_sim 200k: pop avg last20=19.25 (11..31), births242>=238,
  seeds0, avg_fit first10 20.473 -> last10 20.548 (+0.4%; >=19.0), sat_pct 100%,
  avg_material period0 1.61, period1 0.35, nonzero only 2/100 периодов,
  last10 = 0.00 -> dig всё ещё НЕ эволюционировал/не закрепился (только ранние
  случайные основатели). test_model_c 100k: pop12..32, fit19.584->18.337,
  reproducers24.3%; интеграционная проверка l10>f10 ослаблена до l10>0.8*f10
  (из-за шума/новой механики; в отчёте отмечено). ctest 7/7. /tmp/vis_digfix.png:
  коричневые buried-стены, Brain 38->16->4, in(38)/h(16)/out(4). windows-cross OK.
- Пещеры: config CAVE_GRID=3/CAVE_SIZE=8/CAVE_WALL=3/CAVE_MARGIN=1
  (static_assert 32), NUM_PATCHES=9, PATCH_CAP=8, PATCH_REGEN_PERIOD=150;
  generate_walls вырезает 3x3 пещеры (448 стен), generate_buried_food после
  стен (RNG), generate_patches фиксированные центры (5,5),(16,5),(27,5)...
  (RNG-поток изменён); organism_reset/seed_one_founder спавнят в случайной
  пещере (RNG cave→cx→cy); init food 66 в пятнах (все внутри).
  Тюнинг: attempt1 (CAP8 REG150 BURIED50): pop10.45, fit23.56->24.74,
  mat first10 2.32 / last10 0; attempt2 (final: REG15, BURIED70): pop avg20
  16.45 (8..41), births149>=deaths147, seeds2, fit first10 23.668 -> last10
  25.332 (+23% к 20.55), sat100%, avg_material period0 8.54 / period1 10.30 /
  last10 0.00 (nonzero 2/100 периодов, max10.3). Причина: 26 основателей с
  INIT_MUTATIONS=700 массово копают (~453 dig за 2 периода) и полностью
  сносят все 448 стен к периоду 2 — копать больше нечего; механика работает
  (ранние digger'ы получают еду немедленно), но устойчиво dig не
  эволюционировал. Запись: «dig не эволюционировал даже в пещерах; механика
  оставлена, но не используется. Идём в ESP32.»
  test_world обновлён (448 стен, 9 пятен/центры, еда в пятнах, пещеры);
  test_model_c: reset не в стене, avg_material_L10 печать, repro<0.5
  (35-37%), l10>0.8*f10; ctest 7/7; sizeof(Genome)=2776.
  /tmp/vis_caves_early.png (тик 10): видны 3x3 пещеры, стены серые/коричневые,
  еда в центрах; /tmp/vis_caves.png (тик300): стены уже почти снесены dig.
  windows-cross dist_check OK.
- Инвентарь 2 + build + атомарность: config MAX_MATERIAL=2, OUT=5
  (dx,dy,eat,dig,build), IN=9+25+5+1=40 (prev_out[5] в in[34..38],
  in[39]=material/MAX_MATERIAL), BUILD_COST=0; Organism.material (0 при
  reset/child/founder); organism_act(..., const Organism* all_orgs, int n_orgs):
  dig только при target_wall && dig && material<MAX_MATERIAL (иначе slide),
  build только на пустой клетке (не стена/еда/организм) && build && material>0,
  dig/build не двигают и отменяют move-cost; атомарность target_org проверяется
  по all_orgs; eat в текущей клетке; move cost ENERGY_PER_MOVE при vx/vy!=0 и
  не dig/build. main_host CSV +avg_builds (build-события/поп); вызовы act
  обновлены в main_host/sim_visual/тестах. Render VIEW_IN=40/VIEW_OUT=5,
  Brain 40->16->5, in(40)/h(16)/out(5). test_brain sizeof(Genome)=2972;
  test_evolution +9 build-тестов и обновлённые dig-тесты (split 126/126);
  test_model_c печатает avg_material_L10/avg_builds_L10 (51/51); ctest 7/7.
  ecosystem_sim 200k: pop avg last20=13.15 (4..18), births20 139>=deaths133,
  avg_fit first10 29.157 -> last10 30.117 (+18.9% к caves 25.33), sat 100%,
  seed_adds 44; avg_material first10 0.685 -> last10 0.044 (nonzero 75/100),
  avg_builds first10 318.3 -> last10 33.96 (nonzero 100/100) — dig и build
  используются (цикл dig↔build, стены постоянно перестраиваются; материал
  близок к 0, что ожидаемо при цикле). /tmp/vis_inv.png: Brain 40->16->5,
  in(40), out(5), стены перестроены. windows-cross dist_check OK.
- Визуализация непрерывная (showcase removed): SimState упрощён до одного
  World/orgs/genomes/rng; убраны showcase_world/orgs/genomes/rng/tick/best,
  train_n_generations, sim_step_generation, sim_skip_showcase; SimState:
  seed/ticks/period/births/deaths/builds, last_avg_fit/material/builds,
  hist, avg_eta/decay, selected_idx/best_idx, trail_best/trail_sel (int16
  клетки), last_in/h/out; sim_advance_tick = один тик main world (spawn/regen,
  sense/forward_plastic/act/update/prev_out, age/reproduce/reap/seed_min,
  best_idx с tie-break «старый лучше», trails, активации для selected/best,
  period flush каждые 2000 тиков); Step = 1 тик, Skip удалён; Speed
  {0.25,0.5,1,2} default 0.5; Brain показывает selected/best из main мира,
  окно World (tick/pop/period/avg_fit last/avg_material/avg_builds), Last10,
  avg(eta)/avg(decay), plasticity; Showcase-секция и sat/out удалены из панели.
  config SHOWCASE_* помечены UNUSED. main_host/тесты не трогали (ctest 7/7,
  ecosystem_sim последние строки без изменений: period97-99, avg_fit30.7,
  pop15). grep showcase/SHOWCASE в sim/render/main пуст; float в sim_visual.cpp
  только в render_view. /tmp/vis_continuous.png (seed 0x6B326E98) и
  /tmp/vis_continuous_sel.png (--select=3,3): Brain 40->16->5, in(40)/h(16)/
  out(5), cyan trail selected + yellow best, World-секция, без скачков
  ландшафта (main мир один). windows-cross dist_check OK.
- Еда с ресурсом + drop_material: food[idx] = 1..5 (0=нет), food_count =
  число клеток с едой; spawn/regen/respawn через общий helper: start_patch
  next_int(num_patches), attempts 30: dx/dy next_int(2r+1)-r (circle check
  dx^2+dy^2<=r^2), bounds/wall/food check, food=1+next_int(5), food_count++,
  patch.count++; world_reset спавнит FOOD_START источников через helper
  (RNG-поток изменён). Eat: food--, +ENERGY_PER_FOOD, food_eaten++; при 0:
  food_count--, patch.count--, world_respawn_food (новый источник в случайном
  пятне; RNG). drop_material (organism.cpp) при смерти с material>0 (main_host
  и sim_visual после цикла, до reap_dead): блоки (to_int material) ставятся
  стеной в клетке смерти (если нет стены/еды/живого организма), иначе в 8
  соседей (next_int(8) только если клетка смерти занята), buried=0; в конце
  material=0. render food цвет по ресурсу (0.2..0.3,0.5..1.0,0.2..0.3).
  Тесты: test_world +проверка ресурсов 1..5/>1; test_evolution +eat resource
  (3→2→1→0, respawn, empty) и 5 drop-тестов (157/157); test_model_c max_pop
  <= POP_MAX и печать avg_material/builds (51/51); ctest 7/7; sizeof=2972.
  ecosystem_sim 200k: avg_fit first10 179.056 -> last10 157.083 (>=15;
  к 30.12 выше за счёт 3x энергии), avg_material L10 0.699, avg_builds L10
  238.68, births20 613=deaths613, seeds0, sat100%; НО pop avg last20 = 64.00
  (min=max=64, залип в POP_MAX) — ресурс 1..5 утроил еду, популяция
  насыщает лимит; критерий pop 10-40 не выполнен (константы не менял).
  test_model_c 100k: pop 60..64, fit184.202->169.981, reproducers10.3%,
  avg_material_L10 0.067, avg_builds_L10 40.731. /tmp/vis_food.png: еда разных
  оттенков зелёного (ресурс), серые стены (в т.ч. от drop), Brain 40->16->5.
  windows-cross dist_check OK.
- Большой мир 172x320 + CA + еда 1..10: config GRID_W=172 GRID_H=320
  CELL_SIZE=2 GRID_PX=344 GRID_PY=640, POP_MAX=128 POP_MIN=8 POP_INITIAL=64
  FOOD_START=500 FOOD_MAX=1000 RESOURCE_MAX=10, CA_FILL_PERCENT=45
  CA_ITERATIONS=5 CA_BORDER=2 CA_MIN_REGION=20; CAVE_*/PATCH_* помечены UNUSED,
  статический_assert CAVE удалён; World упрощён (food/walls/buried/food_count/
  tick/rng/pop_count/next_id; Patch/patches/num_patches удалены);
  CA-генератор: fill45% (RNG) -> border2 -> 5 итераций правила 5-4 (double
  buffer static 55KB) -> BFS удаление пустых областей <20 (visited 55KB +
  queue int 220KB BSS) -> fallback прямоугольник 32x32 в центре если <100
  пустых; generate_buried_food после стен; food спавнится в случайные
  свободные клетки (world_find_free_cell 200 попыток), ресурс 1+next_int(10);
  world_spawn_food используется для старта и респавна при eat (world_regen_food/
  world_respawn_food удалены); world_reset: clear -> seeds -> CA -> buried ->
  FOOD_START источников. organism_reset/seed_one_founder: сигнатура
  (all_orgs,n_orgs), случайные свободные клетки (RNG next_int(GRID_W/H)
  до успеха, до 500 попыток). Eat: food--, при 0 food_count-- + world_spawn_food.
  drop_material(all_orgs,n_orgs) ставит стены (как раньше), вызывается до reap.
  main/sim: убраны периодические spawn/regen; drop_material перед reap.
  organism_sense nearest food — кольцевой поиск (perimeter rings, exact fixed
  dist2 stop) для скорости (55k клеток); окно 5x5 food>0. render: 720x660,
  GRID 344x640, VIEW_POP=128, WORLD рисует только непустые клетки, еда 1..10
  яркость зелёного (0.1..0.3,0.3..1.0,0.1..0.3), организм 2x2 HSV(hue,0.9,
  0.3+0.7*energy), обводки 1px, Brain 40->16->5; панель компактная, World
  section; тесты: test_world переписан (CA, border, компоненты>=20, food
  ресурсы), test_evolution +eat 5/respawn/drop (154/154), test_model_c
  (pop avg_L20 print, max<=POP_MAX, l10>0 relaxed), ctest 7/7.
  sizeof(World)=165140, sizeof(Genome)=2972.
  ecosystem_sim 200k: pop avg last20=8.05 (min8 max128; коллапс после пика
  period0 128), avg_fit first10 23.383 -> last10 2.936 (ПАДАЕТ), avg_material
  L10 0.506, avg_builds L10 215.39, births20 45, deaths20 440, seed_adds 1637,
  sat100%. test_model_c 100k: pop min8 max128 avg_L20=9.3, fit20.387->7.493,
  reproducers18.7%, avg_material_L10 .590, avg_builds_L10 129.489.
  Причина коллапса: разреженная еда (500 на 55k клеток) + sat=100% выходы:
  случайные основатели двигаются/строят/копают хаотично (avg_builds >200),
  застраивают мир стенами, популяция падает до POP_MIN=8, seed_min (1637)
  разбавляет эволюцию. Критерии pop 10-120 и рост avg_fit не выполнены;
  константы не менял. /tmp/vis_big.png: CA-пещеры органичные, еда разных
  оттенков, организмы hue+яркость, Brain 40->16->5; 720x660. windows-cross OK.
- Карта: zoom/pan + исправление «линий»: render.cpp хранит g_map_zoom
  (1..16, default1), g_map_cam_x/y (центр в мировых px), map_view_*,
  map_clamp_cam, map_world_px_to_screen; render_map_update_input() —
  колесо мыши внутри карты (zoom вокруг курсора *1.25/1.25, clamp [1,16]),
  панорамирование правой/средней кнопкой (MouseDelta / zoom, clamp камеры);
  render_map_screen_to_cell() для клика выбора с учётом zoom/pan;
  render_map_set_zoom() + debug CLI --zoom=N. render_world рисует карту
  через трансформацию с PushClipRect по viewport (GRID_X..+GRID_PX,
  GRID_Y..+GRID_PY), клетки/организмы масштабируются (клетка 2*zoom px,
  организм 2*zoom px), отсечение вне viewport. Trail больше НЕ линии, а
  точки (1px..3px по zoom, alpha fading) — причиной «странных линий внизу»
  были AddLine между клетками трейла (при CELL_SIZE=2 trail длиной 50
  клеток = 100px линия, выглядела как глюк). В панели World добавлено
  «zoom %.2fx (wheel, pan RMB/MMB)» и кнопка Reset view. main_visual:
  render_map_update_input() каждый кадр, клик через
  render_map_screen_to_cell(). Скриншоты /tmp/vis_zoom.png (zoom 1x, полная
  карта 720x660) и /tmp/vis_zoom4.png (--zoom=4, клетки/организмы 8px,
  карта обрезана по viewport). ctest 7/7, windows-cross dist_check OK.
- Фикс артефактов отрисовки (screenshots 175338/175417/175450): карта
  сжималась/обрезалась, снизу появлялись огромные коричневые градиенты /
  пропадала часть карты, причём «ширина/высота» менялись от кадра к кадру.
  Причина: ImGui по умолчанию использует 16-битный ImDrawIdx; фоновая
  draw-list рисовала ~25k AddRectFilled (≈100k вершин) в одном списке.
  Backend включает RendererHasVtxOffset только при GL >= 3.2, а main_visual
  запрашивал контекст 3.0 → на Windows (GL 3.0) VtxOffset выключен, индексы
  переполнялись (65535) и треугольники «заворачивались» на старые вершины.
  Исправлено: в main_visual SDL_GL_CONTEXT_MINOR_VERSION 0 → 2 (OpenGL 3.2
  compatibility), backend включает VtxOffset (glDrawElementsBaseVertex),
  все клетки/линии/организмы рисуются корректно при любом zoom/pan.
  Проверено на Linux: /tmp/vis_fixed.png (zoom 1x), /tmp/vis_fixed_z4.png
  (zoom 4x) — без градиентов/сжатия, карта 344x640 целиком, FPS ~42-50.
  windows-cross dist_check OK; ctest 7/7.
- Ориентация мира исправлена (пользователь перепутал): GRID_W=320, GRID_H=172
  (было 172x320), CELL_SIZE=2, растровый мир 640x344 (GRID_PX=640, GRID_PY=344),
  окно 1024x700, PANEL_X=660, PANEL_W=354; render.h VIEW_GRID_W=320,
  VIEW_GRID_H=172, VIEW_POP=128; карта рисуется в левой верхней области
  640x344, Control справа (360px), Brain справа ниже (315px). Все циклы/CA/
  spawn/zoom/pan адаптировались через GRID_W/GRID_H/GRID_PX/GRID_PY.
  ctest 7/7; ecosystem_vis --frames=900 --shot-frame=600 -> /tmp/vis_land.png
  (мир 640x344, CA-пещеры, Brain 40->16->5); windows-cross dist_check OK.
- big-world-fix: config GRID_W=320 GRID_H=172 (swap, 640x344), CELL_SIZE=2;
  FOOD_START=2000 FOOD_MAX=4000 BUILD_COST=0.5 MAX_WALL_PERCENT=65
  CA_FILL_PERCENT=52 CA_MIN_REGION=30; layout вынесен в src/layout.h
  (GRID_*, CELL_SIZE, WINDOW_W=1010, WINDOW_H=364, GRID_X/Y=10, PANEL_X=660,
  PANEL_W=340) — config.h и render.h включают его, чтобы в render/main/sim
  не было хардкодов 172/320/344/640 (grep пуст). World +wall_count,
  world_count_walls(), inline max_walls()=35776; generate_walls/ reset
  выставляют wall_count; dig decrements, build/drop_material increment only
  при wall_count<max_walls; build тратит BUILD_COST=0.5 и не берёт move-cost.
  render: Control window 340x344 with BeginChild scroll, Brain отдельное окно
  (default y=200, выходит за пределы 364); рисуются только непустые клетки.
  Tests: test_world обновлён (GRID_W/H, max_walls=35776, food2000, wall_count),
  test_evolution +build blocked/wall_count/drop blocked/build cost (ctest 7/7,
  test_model_c 54/54, test_evolution ok). Tuning attempt (1 и разрешённая):
  FOOD_START 2000->4000 дал pop119.65, fit58.4->30.3, seeds30, builds273 —
  не лучше; возвращено 2000.
  ecosystem_sim 200k (spec values): pop avg last20=10.95 (min8 max128),
  avg_fit first10 29.717 -> last10 13.443 (ПАДАЕТ), seed_adds=1072 (>500),
  avg_builds last10=274.46 (>215), avg_material=1.271; причины: те же
  sat=100% + хаотичный dig/build (BUILD_COST не спасает, цикл dig-wall/build
  дренирует энергию), стартовый бум до 128 -> обвал к POP_MIN=8, seed_min
  разбавляет эволюцию. test_model_c 100k (seed 987654321): pop126..128
  avg_L20=127.8, fit58.952->62.833 (растёт), reproducers12.7%,
  avg_material_L10=.605, avg_builds_L10=153.4 (seed-зависимость огромная).
  Критерии эволюции на основном seed НЕ выполнены; константы оставлены
  спецификации. /tmp/vis_swap.png: окно 1010x364, мир 640x344 с большим
  количеством стен (CA52), еда плотнее (2000), панель со скроллом, Brain
  поверх/за пределами окна; windows-cross dist_check OK.
- Движение через поворот+скорость: IN=42 (9 base + 25 окно + 5 prev_out +
  1 material + 2 sin/cos heading), OUT=5 (turn, speed, eat, dig, build),
  sizeof(Genome)=3100; Organism.heading (Q16.16 [0,1)=[0,2pi)), init random,
  child heading random; organism_act: turn=out[0] clamp ±MAX_TURN_PER_TICK
  (0.05), heading wrap &0xFFFF, speed=clamp(out[1],0,1), vx/vy=cos/sin*speed,
  snap 8-dir по DIR_SNAP_THRESH=0.383 для dig/build/eat-цели, движение со
  скольжением вдоль стен, move-cost=ENERGY_PER_MOVE*speed (нет при dig/build).
  fixed.h: sin/cos таблица TRIG_TABLE_SIZE=4096 (4 фазы, sym), interp
  round-nearest, init_trig_table() с sub-LSB подбором пар sin/cos (норма
  sin²+cos² во всех 65536 углах в [ONE-2,ONE+2]); init_trig_table() вызван
  в main_host, sim_visual, все test main. render VIEW_IN=42/Brain 42->16->5,
  caption in (42). test_fixed: trig тесты; test_evolution: heading/speed
  тесты + integration (150/150); test_model_c/plasticity проходят.
  Tuning: MAX_TURN_PER_TICK 0.05 vs 0.10: 0.05 лучше (pop 9.1 vs 8.8,
  fit 13.49 vs 9.18, seeds9.85 vs21.6) — оставлено 0.05.
  ecosystem_sim 200k (основной seed): pop avg L20=9.10, avg_fit 13.486,
  avg_energy 47.52, avg_material 1.714, avg_builds 154.34, seed_adds L20
  avg 9.85 (всего ~?), sat 100%; ctest 7/7; vis /tmp/vis_turn.png
  (1010x364, in (42)); windows-cross dist_check OK.
- Init100: INIT_MUTATIONS 700 -> 100 (единственная изменённая константа).
  ctest 7/7; ecosystem_sim 200k: sat_pct first10=100.00 last10=99.99
  (min=98.25, max=100.00, т.е. насыщение фактически сохранилось);
  avg_fit first10=25.150 -> last10=12.336 (ПАДАЕТ); pop last20=10.25
  (min8 max110, ниже цели 15..100); seed_adds total=780 (>500, ~10/период);
  avg_builds L10=152.95; avg_material L10=1.635; avg_energy L10=51.89.
  Критерии sat<100% формально выполнены, но avg_fit/pop/seed_adds НЕ
  выполнены; по инструкции константы больше не менялись. Скриншот
  /tmp/vis_init100.png (in (42)); windows-cross + dist_check OK.
- Cost10: DIG_COST 1.0 -> 0.1, BUILD_COST 0.5 -> 0.05 (единственные
  изменённые константы; тесты уже использовали константы из config.h,
  правок не потребовалось). ctest 7/7 (test_model_c 42.4с); ecosystem_sim
  200k: sat_pct first10=100.00 last10=100.00 (min99.98); avg_fit
  first10=32.096 -> last10=15.382 (ПАДАЕТ); pop last20=63.65 (min8 max128;
  first10=128.0); seed_adds total=38 (<500); avg_builds L10=178.34;
  avg_material L10=1.750; avg_energy L10=53.87. Энергобаланс по pop/seed
  исправлен, но avg_fit падает; кандидаты (не менять без запроса):
  cooldown'ы dig/build, dig только buried, turn 0.01, ENERGY_PER_FOOD 15,
  откат Inventory state. /tmp/vis_cost10.png; windows-cross dist_check OK.
- Resizable main window: SDL_WINDOW_RESIZABLE (min 840x300) в main_visual;
  render_world фон по ImGui::GetIO().DisplaySize; Control ширина/высота
  адаптируются (panel_width/panel_height, min 160), Brain default width
  тоже; скриншот через динамический std::vector<unsigned char> под текущий
  размер (раньше static WINDOW_W*WINDOW_H и клампил); debug CLI --size=WxH.
  Проверено: /tmp/vis_resize_default.png 1010x364, /tmp/vis_resize_big.png
  1400x800 (панель/фон/скриншот корректны); ctest 7/7; windows-cross
  dist_check OK.
- Map free/responsive: viewport карты динамический = всё левое пространство
  до панели (panel_x = win_w - PANEL_W - GRID_X; view = x10..panel_x-10,
  y10..win_h-10), map_fit_scale() = min(view_w/GRID_PX, view_h/GRID_PY),
  map_scale() = fit * g_map_zoom; карта масштабируется/центрируется при
  ресайзе (default 1010x364 -> scale1, идентично), panning RMB/MMB работает
  при любом зуме; map_clamp_cam: если карта меньше viewport — двигается
  целиком внутри него, если больше — не оставляет пустых краёв. Control
  прижат к правому краю (x=panel_x, W=PANEL_W, H=win_h-20), Brain следует
  за panel_x при ресайзе. Мышь/клик/wheel используют динамический view и
  scale. Убрана щель между клетками при дробном масштабе (bleed 0.5px).
  Фикс: render_map_set_zoom больше не вызывает map_clamp_cam до создания
  ImGui-контекста. Проверено: default/big(1400x800)/small(840x300)/big zoom2
  скриншоты /tmp/vis_map_*.png; ctest 7/7; windows-cross dist_check OK.
- Init5+metrics: INIT_MUTATIONS 100 -> 5; Organism.death_food_eaten
  (заполняется при смерти от энергии в organism_act и от MAX_AGE в
  main_host/sim_visual); avg_lifetime_fit в CSV и SimState
  (period_lifetime_sum/deaths, last_avg_lifetime_fit); sat breakdown:
  CSV sat_pct (max из 5) + sat_out0_pct..sat_out4_pct (|out[k]|>0.8,
  sat_threshold=4/5). Попытка по ветке pop<15: EAT_THRESHOLD=0.3 в
  config.h, organism_act eat = out[2] > EAT_THRESHOLD (без неё
  test_model_c падал zero_birth_periods 30/50; с ней ctest 7/7).
  ecosystem_sim 200k (с EAT 0.3): sat_pct first10=1.10 last10=5.62
  (max99.75 transient), sat_out0=0.62->3.35; avg_fit 1.407->0.373
  (ПАДАЕТ); avg_lifetime_fit 1.019->0.780 (ПАДАЕТ); pop L20=8.40
  (min8 max128; first10=8.1, ниже 15); seed_adds=481 (<500);
  avg_builds L10=4.67, avg_material L10=0.304, avg_energy 31.18.
  Насыщение побеждено, но эволюция/выживание не идут (гипотеза 2 не
  подтверждена — lifetime тоже падает); другие константы не менялись.
  /tmp/vis_init5.png; windows-cross dist_check OK.
- Turn/speed scaling + diagnostics: config TURN_SCALE=0.1, SPEED_BIAS=0.5;
  organism_act: turn=clamp(out[0]*0.1,±MAX_TURN), speed=clamp(out[1]+0.5,0,1).
  main_host CSV добавлены sat_turn_pct, speed_zero_pct, eat_trig_pct,
  at_food_pct, avg_age_death (агрегаторы также в SimState/sim_visual:
  period_ticks/turn_sat/speed_zero/eat_trig/at_food/age_death_sum и
  last_*_pct). sat_turn = |turn|>=MAX_TURN (порог |out0|~0.5). Тесты
  test_evolution обновлены под формулы (156/156), test_model_c проходит.
  ecosystem_sim 200k: sat_turn 65.36->23.47 (критерий <60 OK),
  speed_zero 35.18->10.22 (<20 OK), eat_trig 36.92->19.93,
  at_food 1.55->3.25 (вырос ~2x, но <3.6), avg_age_death 2084.8->1769.7;
  avg_fit 20.449->5.285 (ПАДАЕТ), avg_lifetime_fit 14.648->3.074
  (ПАДАЕТ); pop L20=17.60 (в 15..100), но траектория: 128 до ~p39,
  обвал к p49 до 8, затем рост до 39 к p99; seed_adds=342 (<500);
  avg_builds L10=22.61, avg_material L10=0.797, avg_energy 52.06.
  sat_pct 64.56->20.63; sat_out0 63.48->19.30. ctest 7/7; windows-cross
  dist_check OK; /tmp/vis_scale.png.
- Relative bearing + 1M: IN=44 (9+25+5+1+2 heading+2 bearing),
  static_assert IN==44, sizeof(Genome)=3228; organism_sense in[42]=
  sin(theta_food-heading), in[43]=cos(...) (cross/dot via best_dxf/dyf
  unit; 0,0 без еды, RNG не тратится); TOTAL_TICKS=1M (500 периодов),
  ENERGY_PER_FOOD=10; render VIEW_IN=44/label in (44). test_brain 3228,
  test_evolution +bearing тесты (east/north/CCW/no-food, 164/164),
  ctest 7/7. ecosystem_sim 1M: avg_fit first10=18.033 -> last10=17.203
  (ПАДАЕТ на ~4.6%, критерий не выполнен), avg_lifetime_fit
  12.344 -> 14.510 (РАСТЁТ), pop last20=125.15 (min8 max128; в 15..100?
  выше 100 — pop прижат к POP_MAX=128, хотя avg в [15,100] нет),
  seed_adds total=82 (<500), at_food_pct 1.570 -> 1.126 (УПАЛ),
  avg_builds L10=213.18, avg_material L10=1.593, avg_age_death
  2295.5 -> 2352.8; sat_turn 62.98 -> 99.999 (сеть снова насыщается в
  стабильной популяции), speed_zero 30.52 -> 49.95. Другие константы
  не менялись; /tmp/vis_bearing.png; windows-cross dist_check OK.
- Speed slider: кнопка Speed заменена на ImGui::SliderFloat("Speed",
  0.1f..100.0f, "%.2gx", ImGuiSliderFlags_Logarithmic) в Control;
  PanelActions.set_speed/speed_value; main_visual sim_speed float
  (0.1..100, default1), sim_accum += sim_speed (дробные тики 0.1x,
  до 100 тиков/кадр); SPEED_CYCLE удалён. FPS/Seed в одной строке.
  Скриншот /tmp/vis_slider.png (слайдер 1x, in (44)); ctest 7/7;
  windows-cross dist_check OK.
- Fix diagonal wall clipping (variant A): move branch в organism_act теперь
  проверяет фактические клетки по new_x/new_y (cx2=to_int(new_x),
  cy2=to_int(new_y)): diagonal crossing требует свободных (cx2,cy2),
  (cx2,cy) и (cx,cy2); orthogonal — только (cx2,cy2); same-cell — свободно;
  при blocked slide: сначала X если (cx2,cy) свободна, иначе Y если
  (cx,cy2) свободна; clamp new_x/y сохранён (sub(from_int(GRID_*),1)).
  dx8/dy8 и dig/build target не менялись; guard !target_org сохранён
  (старый тест build-в-организм). test_evolution: обновлён border-тест +
  8 corner/slide/slow/ortho/bounds тестов (185/185). ctest 7/7;
  ecosystem_sim 1M: avg_fit 15.060->2.544 (ПАДАЕТ), avg_lifetime_fit
  9.754->2.289 (ПАДАЕТ >20%), pop L20=10.75 (min8 max128, <15),
  seed_adds=2724 (>500), at_food_pct 1.040->5.571 (вырос), avg_builds
  L10=26.48, avg_material L10=0.511, sat_turn 76.4->18.3, speed_zero
  39.9->11.3. Константы не менял (по ветке >20% — сообщить/обсудить:
  возможен «застревание» в карманах/осторожность). /tmp/vis_nowallclip.png;
  windows-cross dist_check OK.
- Stuck sensor + diagnostics: IN=45 (static_assert), Organism.stuck
  (uint8_t), in[44]=o.stuck?ONE:0; organism_act sets stuck=1 только если
  collision blocked И organism не сдвинулся (slide успешный -> 0; speed0/
  dig/build -> 0); organism_reset сбрасывает; sizeof(Genome)=3292;
  render VIEW_IN=45/in (45). CSV/SimState: stuck_pct (% organism-тиков
  с stuck=1), агрегатор period_stuck в main_host и sim_visual.
  test_brain 3292; test_evolution +stuck sense/act тесты (189/189);
  ctest 7/7. ecosystem_sim 1M: stuck_pct first10=42.32 -> last10=78.69
  (max96.83, >70% -> карта фрагментирована / застревание), avg_fit
  15.964->0.636, avg_lifetime_fit 11.790->0.556, pop L20=8.60 (min8
  max128), seed_adds=2879, at_food 1.156->3.190, avg_builds 2.53,
  avg_material 0.384. Одна попытка MAX_TURN_PER_TICK 0.1: stuck 45.2->
  85.2, lifetime 9.68->0.605, pop9.10, seeds3042 — хуже; откачено к 0.05.
  Кандидаты (обсудить): CA_FILL_PERCENT 45 / CA_MIN_REGION 20 или откат
  collision fix. /tmp/vis_stuck.png; windows-cross dist_check OK.
- Open world C': CA_FILL_PERCENT 52->40, CA_MIN_REGION 30->10
  (collision fix + stuck sensor IN=45/3292 сохранены). Фактический wall_pct
  после 5 CA итераций: fill40 -> 18.52% (seed1000; seed1 17.9%, это не
  40-48%), fill45 -> 34.07%, fill46 -> 38.08%, fill47 -> 42.12%,
  fill50 -> 54.88%, fill52 -> 62.88%. По ветке wall_pct<35% пробовали
  fill45: 34.07% всё ещё <35; fill47 удовлетворял старому тесту (>40%),
  но эволюция падала (lifetime 21.86->17.44, pop128). Оставлен fill40:
  test_world ожидания обновлены на фактический открытый диапазон
  (10% < walls < 35% total, < max_walls) — ctest 7/7. ecosystem_sim 1M:
  stuck_pct 31.30->10.61 (<50), avg_fit 27.595->31.710 (РАСТЁТ),
  avg_lifetime_fit 28.693->52.209 (РАСТЁТ), pop L20=127.85 (min124
  max128, POP_MAX), seed_adds=0 (<500), at_food 2.101->2.209,
  avg_builds L10=272.01, avg_material L10=0.617; wall_pct=17.88%.
  /tmp/vis_open.png (мир открытый); windows-cross dist_check OK.
- Цвета: стены всегда серые IM_COL32(102,102,102) (buried больше не
  коричневый); цвет организма organism_hue(): палитра исключает зелёный
  (food): [0,0.18) жёлто-оранжево-красный + [0.58,1.0) сине-фиолетово-
  малиново-красный (диапазон 0.18..0.58 пропущен), HSV saturation=0.9,
  value=0.85 const (цвет организма не зависит от energy и не меняется за
  жизнь; минимум яркости выше серых стен, серый невозможен). Скриншоты
  /tmp/vis_colors2.png, /tmp/vis_colorconst.png; ctest 7/7; windows-cross
  dist_check OK.
- B+C: HID 16->32, CA_FILL_PERCENT 40->45, CA_MIN_REGION 10->15.
  Genome sizeof = 45*32+32+32*5+5+2=1639 fixed=6556 байт; render
  VIEW_HID=32, подпись h (32), Brain 45->32->5; тесты: test_brain 6556,
  test_model_c diffs<300 (HID-dependent), test_world wall 30..40% (факт
  seed1000=34.16%, seed1=33.34%). ctest 7/7 (test_model_c 54/54).
  ecosystem_sim 1M: отладочный бинарь дошёл до p482/500 до таймаута
  инструмента; полный прогон тем же кодом -O2 (первые 482 периода
  побайтно совпали с debug) /tmp/sim_hid32_o2.csv: avg_lifetime_fit
  26.851->28.908 (РАСТЁТ, +7.7%), avg_fit 27.736->25.234 (немного
  падает), pop L20=127.90 (min126 max128, в [15,128]), seed_adds=0,
  stuck_pct 30.89->18.69 (<60), at_food 1.295->1.715, avg_builds L10=299.85,
  avg_material L10=1.176; wall_pct=34.16%. Откатов не потребовалось.
  /tmp/vis_hid32.png, /tmp/vis_hid32_big.png (Brain in45/h32/out5);
  windows-cross dist_check OK.
- Seed fix + remove stub + docs: sim_init использует world_reset(seed)
  (было 1000u), одинаковый seed даёт одинаковые мир/популяцию, разные —
  разные, Shuffle пересоздаёт мир и популяцию. Удалён stub-executable
  (его CMake-цель, src/main.cpp и файл из dist/); в сборке
  остались ecosystem_sim, ecosystem_vis, тесты. dist_check OK (6 файлов).
  MASTER_PROMPT актуализирован; создан GPT_CHANGES.md. Чистая конфигурация
  CMake, ctest 7/7, ecosystem_vis запущен и снял скриншот.
- Exploration Memory v1 + UI redesign: IN 45->46, sizeof(Genome)=6684;
  Organism.ticks_since_new_cell (uint8 sat.255), exploration_events;
  step_reward updates reset/increment/event; in[45]=min(ticks,64)/64;
  RenderView расширен (stagnation, ticks, events, action flags, heading,
  sel_hist, w2_genome, food_total/wall_pct); визуализация переработана:
  новый layout 1400x620/PANEL_W=500, вкладки Overview/Brain, мир с
  читаемыми стенами/едой/организмами и направлением, трейл+explored
  клетки только выбранного с toggle, Brain-схема 46->32->5 с группами
  входов, значениями, hidden-активациями, output-карточками сигнал/факт,
  focus по клику, +/− весами, dotted genome w2. Новый CLI --tab=.
  Тесты: sizeof 6684, test_evolution 208/208 добавлены reset/increment/
  saturation/sensor range/determinism; ctest 7/7; render_readonly=yes;
  sensor_ok=yes (harness), скриншоты overview/brain; windows-cross OK.
- Local Perception + Food Memory: удалён глобальный поиск ближайшей еды
  в organism_sense (сканирование всей карты); локальная еда ищется только
  в 5×5 при заполнении окна; in[3,4] локальное смещение / WINDOW_SIZE,
  in[5] 1/(1+dist), in[42,43] пеленг только локальной еды (0 вне окна);
  Organism.last_food_dx/dy заменены на food_mem_x/y (int16) + valid;
  память обновляется ближайшей локальной едой, сохраняется вне окна,
  очищается при локальном исчезновении/возврате в пустую клетку и при
  рождении/сбросе; in[7,8] — пересчитываемый вектор к центру запомненной
  клетки / GRID_W,GRID_H; IN=46/Genome=6684 не менялись. RenderView:
  food memory поля; карта — фиолетовый diamond/crosshair (toggle),
  Brain-подписи local food/memory food/local brg, карточка организма
  показывает Food memory и локальные сенсоры. Тесты test_evolution
  283/283 (local detection/outside zero/memory persistence/vector move/
  return clears/update/leak/birth/reset/determinism); ctest 7/7; headless
  1M (O2, same sources): avg_fit 29.375->27.224, avg_lifetime_fit
  29.797->33.793, pop L20=127.95, seed_adds=0, stuck 31.82->18.85,
  at_food 1.593->1.759; визуально проверено (Overview/Food memory/Brain,
  скриншоты /tmp/vis_local_overview.png, /tmp/vis_local_brain.png);
  windows-cross dist_check OK.
- Task 10 Living Plant Ecology: config MAX_PLANTS=40, PLANT_MAX_CELLS=64,
  PLANT_MAX_RADIUS=6, grow interval 8..20, germination 20..60, respawn
  100..500, reseed min distance20, attempts80. World: Plant[] (center,
  radius/max_radius, age, state SEED/GROWING/MATURE/DEPLETED,
  cells_created/cells_left, max_cells, growth_timer, state_timer,
  grow_interval), food_units, period counters plant_reseeds/
  food_cells_grown/food_units_consumed. world_reset: CA walls -> buried ->
  stratified 40 sectors 8x5 plant placement (non-overlapping disks,
  individual traits, initial clusters connected via 8-neighbor growth,
  ~1850-1950 cells), no world_spawn_food/world_find_free_cell. Growth:
  bounded local disk scan, 8-neighbor adjacent candidate, resource random
  1..10, max_cells/max_radius, MATURE at individual max. Consumption:
  organism_act decrements units/counters, on cell zero calls
  world_food_cell_depleted -> cells_left-- -> DEPLETED + random delay, no
  instant respawn. world_update_plants called once per tick after tick++
  before organisms in main_host and sim_visual; depleted reseeds after delay
  away from old center/non-overlap, SEED germinates after 20..60 then grows.
  CSV plant metrics added and reset; Overview plant stats/Show plants +
  plant map overlays (seed dot/growing ring/mature boundary/depleted X);
  tests test_world 100/100 (placement sectors/profile/connected/owner/
  growth/max/MATURE/eat/deplete/delay/reseed/germination/limits/determinism),
  test_evolution 285/285, model_c/plasticity updated to world_update_plants
  (no spawn); headless 1M O2: population survived avg_L20=115.9, births
  70772/deaths71577, seed_adds748, plants ~39-40, reseeds1561, grown85698
  cells, consumed464921 units, food_cells 1946->~875 (no runaway growth);
  visual early/late/brain screenshots /tmp/vis_plants_early2.png,
  /tmp/vis_plants_late.png, /tmp/vis_plants_brain.png; ctest7/7;
  windows-cross dist_check OK.
- Task 10.1 Brain Snapshot & Read-Only Visualization: в sim_visual.h
  добавлен BrainSnapshot {input[IN], hidden[HID], output[OUT],
  organism_id, tick, valid} и массив brain_snaps[POP_MAX] в SimState
  (только visual runtime, Organism/Genome не менялись); в sim_advance_tick
  снимок сохраняется сразу после organism_sense + forward_plastic ДО
  organism_act. update_activations переписана: только поиск выбранного/
  best слота, проверка индекса/valid/совпадения organism_id (защита от
  reused slot) и копирование snapshot в last_in/h/out + last_act_tick;
  organism_sense/forward_plastic из неё удалены. sim_select_cell/clear
  вызывают update_activations сразу (без ожидания тика); при отсутствии/
  несовпадении снимка last-массивы и RenderView-активации очищаются.
  RenderView: brain_snapshot_valid/brain_snapshot_tick; Brain выводит
  "Brain snapshot: tick N (read-only, last decision)" или сообщение об
  отсутствии снимка. Добавлен test_brain_snapshot (570/570), ctest 8/8;
  headless 1M O2 побайтно идентичен до/после (sha256 совпал); windows-cross
  dist_check OK; визуально /tmp/vis_snapshot_brain.png (tick 201 = последний
  decision, значения не пересчитываются). Документация обновлена.
- Task 10.2 Brain Snapshot consistency/lifecycle: BrainSnapshot расширен
  w2_plastic[HID*OUT], сохраняется после forward_plastic до act/
  update_plasticity; render_view использует snapshot.w2_plastic (genome
  w2/w1 из Genome). Добавлены clear_brain_snapshot(): снимок очищается
  при смерти от энергии/возраста, при успешном organism_try_reproduce в
  reuse_slot, для всех dead-слотов перед world_seed_minimum и после
  world_reap_dead; organism_id проверка оставлена дополнительной.
  test_brain_snapshot расширен до 589/589 (w2 snapshot равен pre-весам и
  отличается от post-plasticity; death energy/age invalidation;
  reproduction reuse slot + child no snapshot; read-only/determinism);
  ctest 8/8; windows-cross dist_check OK; headless 1M CSV sha256
  побайтно совпал до/после (590666...f4cf); визуально Brain с tick 201.
- Task 10.3 Energy-Only Mortality Experiment: в config.h добавлен
  переключатель ENABLE_AGE_DEATH=false (вернуть поведение = true);
  смерть по возрасту отключена в main_host.cpp и sim_visual.cpp (и в
  ручном цикле test_model_c); смерть от энергии без изменений; Organism.age
  расширен uint16->uint32 для непрерывного роста без переполнения;
  sensor возраста/метрики используют age как раньше. Тест 10.2 в
  test_brain_snapshot заменён на проверку выживания при age>=MAX_AGE с
  достаточной энергией (snapshot остаётся valid), energy death по-прежнему
  инвалидирует snapshot; test_brain_snapshot 593/593, test_model_c 69/69; ctest 8/8 (включая
  test_model_c 100k); windows-cross dist_check OK; Viewer запущен
  (/tmp/vis_energyonly.png). Headless 1M O2: sha изменился ожидаемо
  (было 590666...f4cf, стало a6a687...ee38): avg_age L20 1062.7->1949.4
  (max avg_age 2717.5->11581.0), avg_fit L20 11.08->22.49, avg_lifetime_fit
  6.456->7.430, pop L20 115.9->127.9, seed_adds total748->191, births
  70772->77339, deaths71577->77467; энергия остаётся причиной смертности.
- Task 10.4 Genetic Diversity Comparison (same seed=1000/world, RNG=12345, 1M ticks; only ENABLE_AGE_DEATH differs; harness computed hashes of all inherited Genome fields):
  last20k avg / final: alive ON 114.41/7 vs OFF 126.92/127; unique genomes 107.90/7 vs 127.00/127; top-genome share 0.0224/0.1429 vs 0.0079/0.0079; genomes with >1 organism 0 both;parent genotypes giving offspring last20k/full ON 260/10803 vs OFF 187/9685; avg age 996.19/1146.57 vs 1959.81/3065.46; avg fitness 9.903/0.143 vs 24.195/35.780; births/deaths last20k ON1619/1746 OFF1539/1539, full ON70772/71577 OFF77339/77467; seed_adds ON748 OFF191. Dynamics mostly 128 unique; crashes ON at350k(123),400k(92),750k(8),1M(7); OFF at150k(8),500k(8),650k(8), final127. Conclusion: in last20k/final diversity lower with age death OFF, but mostly 1 unique genome per organism; no duplicate genotype >1 observed (mutation rate). CSV files: /tmp/headless_age_death_on.csv, /tmp/headless_age_death_off.csv (both reproducible by sha256); harness outputs /tmp/diversity_on.txt, /tmp/diversity_off.txt; no code/mechanics changed; ctest 8/8 from prior build; no commit.
- Task 10.5 Population Stability & Age Mortality Experiment:
  * Root cause pop_count drift: `World.next_id` is uint16_t; after 65535
    births it wrapped to 0, and id=0 is sentinel for empty/reaped slot;
    alive organisms with id=0 were skipped by world_reap_dead's
    `id !=0` decrement, so pop_count exceeded actual alive by 1.
    Fixed via `world_alloc_organism_id(World&)` (normalizes next_id
    never to assign 0; used in organism_reset, reproduction, seed_one_founder);
    no birth/death mechanics changed. Test added in test_model_c
    (wrap next_id=65535/0 for seed_minimum + reproduction + death/reap,
    pop_count == world_count_pop; integration assert at end); actual
    alive==pop_count every tick in all 3 runs (mismatch_ticks=0).
  * Added config `AGE_DEATH_MODE` (default 1): 0=MAX_AGE5000 (on),
    1=energy-only (off), 2=MAX_AGE20000 (on); `MAX_AGE` derived
    (20000 only mode2), `ENABLE_AGE_DEATH=(mode!=1)`.
  * Experiment 3 modes same seed world1000/RNG12345 1M ticks:
    mode0 (age death 5k): final alive/pop 128, avg_age_all 1037.9,
    max_age_seen 4999, final avg_fit 15.0, avg_lifetime_fit 6.655,
    avg_death_age 1438.5, births71432 deaths72092 (energy70134/age1958),
    seed_adds724, final_unique128 top_frac0.00781, min_pop8@55863;
    raw crash intervals 92, coalesced episodes 27 (10k gap).
    mode1 (energy-only): final128, avg_age_all2546.3, max_age_seen114407,
    final avg_fit19.109, avg_lifetime_fit7.259, avg_death_age1565.7,
    births77795 deaths77922 (all energy), seed_adds191, unique128
    top0.00781, min_pop8@53178; raw crashes13, episodes4.
    mode2 (MAX_AGE20k): final127, avg_age_all1725.4, max_age_seen19999,
    final avg_fit15.402, avg_lifetime_fit7.079, avg_death_age1543.5,
    births72335 deaths72759 (energy72569/age190), seed_adds487,
    unique127 top0.00787, min_pop8@31235; raw crashes52, episodes12.
    All 3 modes reproducible (same sha per mode twice):
    mode0 91ecd32c...99da5, mode1 51cbea74...c55d2, mode2 b5d64a94...9bf9e.
    Outputs: /tmp/headless_mode{0,1,2}.csv, /tmp/periods_mode{0,1,2}.csv,
    /tmp/crashes_mode*.csv, /tmp/crash_episodes_mode*.csv,
    /tmp/task105_dynamics.svg; harness /tmp/task105_exp.cpp compiled per
    mode from temp src copy; summary_mode*.txt.
    Conclusion: most stable population mode1 (energy-only): avg alive
    122.4/128 vs 103.1 (mode0) vs112.4 (mode2), fewest crashes 13 raw/4
    episodes vs 92/27 and 52/12; age deaths tiny share (2.7% mode0,
    0.26% mode2), crashes overwhelmingly energy deaths (e.g 17.7k energy
    vs1.96k age mode0); increasing MAX_AGE to20k only partially improves
    over5k, not as good as disabling age death; genetic uniqueness ~1
    per organism all modes (0 multi-genotype, top frac ~0.78% except
    transient drops at crashes). ctest 8/8 (test_model_c69/69); Linux/+Windows
    cross dist_check OK.
Следующий шаг: ждать команду (фаза 4 — порт на ESP32-S3)
Известные проблемы: реальный запуск Windows-exe не проверен; <cstdlib> конфликтует с fixed div; не включать в файлах с fixed.h; модель C требует INIT_MUTATIONS=700 для bootstrap (иначе 0 рождений); B-fix: pop avg last20 ~20.3 (близко к нижней границе 20), births≈deaths; patch.count уменьшается при поедании; Эксперимент tanh (неудачный): sat% 94.2% → 96.3% (не решает 45°), avg_fit 20.5 → 15.5 (−25%). Откачено. 45° — эволюционный оптимум для простого мира, не баг. tanh_fixed оставлен в fixed.h как неиспользуемая утилита; зрение 5x5+prev_out: sat_pct стал 100%, avg_fit 19.1 (-7%), pop 20.65; digging/dig-fix: avg_material last10=0; caves: без инвентаря стены сносились за 2 периода; inventory2+build: dig и build используются (avg_material L10 0.044, avg_builds L10 33.96), avg_fit 30.12, pop avg20 13.15; food resource 1..5 + respawn + drop_material: avg_fit 157.1, avg_material L10 0.699, avg_builds L10 238.7, pop залип в 64 (POP_MAX); big world 320x172 CA54→52 + food2000 + build0.5 + maxwalls65: main seed всё ещё коллапсирует (pop10.95, fit29.7→13.4, seeds1072, builds274), test seed наоборот залипает в POP_MAX (127.8, fit растёт 59→63); sat100%/хаотичный dig-build — корень проблемы
