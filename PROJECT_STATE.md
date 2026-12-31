# PROJECT_STATE — текущее состояние проекта

## Актуальная задача
Task 11.5: ограничение рекуррентной обратной связи `prev_out` — выполнена (после Task 11.4).
`Organism.prev_out[0..4]` при записи ограничивается `clamp_fixed(..., -FIXED_ONE, +FIXED_ONE)`
через `organism_store_prev_out()`; `out[0..4]` и действия не изменяются, `in[34..38]`
по-прежнему читает `prev_out` без clamp. Ранее (Task 11.2): 8-channel working memory —
архитектура мозга **78 → 32 → 13** (`IN=78`, `HID=32`, `OUT=13`), `sizeof(Genome)=11836` байт;
входы 0..69 без изменений, 70..77 — чтение памяти; выходы 0..4 — действия, 5..12 — запись памяти.
Память `Organism.memory[8]` — fixed, индивидуальная, не в Genome, не наследуется,
обнуляется при рождении/reset/переиспользовании слота; ограничена [-1,+1].
Физика движения, еда/копание/строительство, стоимости, экология, размножение,
reward, plasticity (кроме размерности 13 выходов), сенсоры 0..69 и действия не изменялись;
в Task 11.5 не менялись архитектура, активации, веса/bias, plasticity, mutation/selection,
размножение, экология, физика и fixed.h.

## Карта входов (единый источник истины — `ecosystem/src/input_layout.h`)
### Legacy 0..45 (индексы и смысл заморожены)
- 0–1: нормализованные x/y позиции; 2: energy/ENERGY_START.
- 3–5: направление/близость ближайшей еды в 5×5; 6: age/MAX_AGE.
- 7–8: вектор к запомненной клетке еды; 9–33: окно 5×5 (`EMPTY=0, WALL=-1, FOOD=1, BURIED=-0.5`).
- 34–38: предыдущие outputs; 39: material/MAX_MATERIAL; 40–41: sin/cos heading.
- 42–43: относительный пеленг локальной еды; 44: stuck; 45: stagnation.

### Расширенные 46..69 (Task 11.1)
- 46 `IN_FOOD_UNDER`: еда прямо под организмом (0/1).
- 47 `IN_FOOD_UNDER_RESOURCE`: ресурс еды под организмом / RESOURCE_MAX (0..1).
- 48 `IN_FOOD_UNDER_STAGE`: стадия под-клетки / 3 (0=нет/неизвестно, 1/3=GROWING,
  2/3=MATURE, 1=DEPLETED; depleted только если диск истощённого растения накрывает клетку).
- 49 `IN_FOOD_NEAR_RESOURCE`: ресурс ближайшей видимой еды / RESOURCE_MAX (0..1).
- 50 `IN_FOOD_NEAR_STAGE`: стадия ближайшей видимой еды / 3.
- 51 `IN_AHEAD_FREE`: клетка впереди проходима (0/1; стены/границы/другой организм блокируют).
- 52 `IN_AHEAD_WALL`: впереди стена/граница (0/1).
- 53 `IN_AHEAD_OTHER_ORG`: впереди другой организм (0/1).
- 54 `IN_CAN_DIG`: возможно успешное копание в целевой клетке (0/1).
- 55 `IN_CAN_BUILD`: возможно успешное строительство в целевой клетке (0/1).
- 56 `IN_OTHER_NEARBY`: другой живой организм в локальном окне 5×5 (0/1).
- 57 `IN_OTHER_BEARING_SIN`, 58 `IN_OTHER_BEARING_COS`: относительный пеленг
  ближайшего другого организма в 5×5 ([-1,1]; 0,0 если никого/дистанция 0).
- 59 `IN_ENERGY_NORM`: clamp(energy/REPRO_THRESHOLD, 0, 1); legacy in[2] сохранён.
- 60 `IN_RECENT_FOOD`: recent food timer / 32 (0..1).
- 61 `IN_RECENT_FAIL`: recent fail timer / 32 (0..1).
- 62–65 `IN_ACTION_MOVE/EAT/DIG/BUILD_RESULT`: -1 fail, 0 no attempt, +1 success.
- 66–69 `IN_ACTION_MOVE/EAT/DIG/BUILD_REASON`: код причины / 6 (0 если не fail/нет причины).

## Task 11.1.1: Occupancy detection fix
- `organism_sense()` (`target_other` / `IN_AHEAD_OTHER_ORG`) и `organism_act()`
  (`target_org`) проверяют наличие другого живого организма в целевой клетке
  **независимо от наличия там еды** (убрано условие `!target_food`). Еда не
  блокирует обнаружение организма; потребление еды, приоритеты и стоимости
  действий не изменены.
- `IN_AHEAD_FREE` теперь false для клетки с едой и другим организмом; `target_empty`
  false для строительства; движение в клетку с другим организмом блокируется.
- Диагональная проходимость: `IN_AHEAD_FREE` проверяет только целевую клетку
  (`in_bounds && !target_wall && !target_other`) и не проверяет боковые углы
  диагонального перехода. Фактический `organism_act()` при пересечении обеих
  границ проверяет три клетки (target + два боковых соседа) и при блокировке
  пробует slide по X, затем по Y. Конкретные расхождения: `ahead_free=1`, но
  оба боковых угла — стены → полное диагональное движение невозможно (движение
  заблокировано, stuck=1); `ahead_free=0` при стене/организме в target, но при
  открытом боковом соседе возможен частичный slide; на границе мира возможен
  slide вдоль границы; при малом шаге внутри текущей клетки движение может
  произойти без пересечения границы. Геометрия/коллизии не менялись.

## Action feedback: жизненный цикл
- Результат и причина обновляются в `organism_act()` каждый тик и отражают
  фактически выполненное действие (сдвиг координат, потребление еды, снятие/постановка стены).
- Отсутствие попытки = result 0, reason 0; неудачная попытка = result -1 + reason.
- Предыдущие результаты не накапливаются: каждый `organism_act()` перезаписывает все 4 канала.
- Recent timers: событие ставит timer=32; каждый `organism_act()` уменьшает на 1 (до 0);
  сбрасываются при `organism_reset()`, рождении и рождении основателя.
- Причины неудач: move (wall/bounds/organism/other); eat (no food);
  dig (no wall/bounds/material full/other); build (target wall/food/organism/bounds/no material/wall limit).
- `recent_food_timer` обновляется при фактическом получении еды (eat или buried-food dig).

## Working memory Task 11.2 (реализовано)
- Входы 70..77 = `Organism.memory[0..7]` (fixed) читаются в `organism_sense()`; clamp [-1,+1] при чтении/записи.
- Выходы 5..12 = новые значения `memory[0..7]`; запись выполняется в `organism_act()` после
  forward/действий через `clamp_fixed(out[5+m], -ONE, +ONE)`. Сеть читает старую память
  в начале тика, новые значения доступны со следующего тика.
- Память не наследуется (не в Genome), обнуляется в `organism_reset()`, при рождении
  (`organism_try_reproduce`, `Organism child{}` + явный сброс) и при рождении основателя
  (`seed_one_founder`); при переиспользовании слота умершего организма новый `child{}`
  перезаписывает слот, старая память не утекает.
- `prev_out` (рекуррентные входы 34..38) остаётся только по 5 action outputs (`ACTION_OUT=5`);
  memory outputs в prev_out не попадают. `ACTION_OUT=5`, `MEMORY_CHANNELS=8`, `OUT=13`
  (единый источник — `input_layout.h`).
- Viewer: группы WORKING MEMORY (входы чтения), строка "Neural net: 78 -> 32 -> 13",
  текущие значения `m0..m7` и outputs записи `w0..w7` (в Brain и Overview).

## Изменённые/добавленные файлы Task 11.1
- `ecosystem/src/input_layout.h` (новый): единый layout входов/action feedback.
- `ecosystem/src/config.h`: константы стадий/результатов/причин, интерфейс будущей памяти.
- `ecosystem/src/organism.h/.cpp`: новые поля feedback/timers, сенсоры, обновление в act,
  сброс в reset; `organism_sense` принимает массив организмов для локального восприятия других.
- `ecosystem/src/main_host.cpp`, `sim_visual.cpp`: передают массив организмов в sense;
  sim_visual копирует feedback в RenderView.
- `ecosystem/src/render.h/.cpp`: VIEW_IN=IN, новые строки/группы входов, вертикальная прокрутка
  Brain-канваса, отображение action feedback/причин/таймеров.
- `ecosystem/tests/test_sensors.cpp` (новый), `CMakeLists.txt`, `test_brain.cpp` (новый размер Genome).

## Изменённые/добавленные файлы Task 11.2
- `ecosystem/src/input_layout.h`: `ACTION_OUT=5`, `MEMORY_CHANNELS=8`, `OUT=13`,
  `IN_MEMORY_BASE=70`, `IN=78`, `OUT_MEMORY_BASE=5`.
- `ecosystem/src/config.h`: legacy IN static_assert uses `ACTION_OUT`; остальные константы без изменений.
- `ecosystem/src/organism.h/.cpp`: `Organism.memory[8]`, `prev_out[ACTION_OUT]`,
  чтение памяти в sense, запись out[5..12] в act с clamp, сброс памяти при reset/birth/founder.
- `ecosystem/src/main_host.cpp`, `sim_visual.cpp`, `sim_visual.h`: циклы action outputs
  используют `ACTION_OUT`; snapshot-массивы хранят 78 входов/13 выходов; RenderView memory.
- `ecosystem/src/render.h/.cpp`: `VIEW_IN=78`, `VIEW_OUT=13`, `VIEW_ACTION_OUT=5`,
  группа WORKING MEMORY, отображение памяти/записей и размеров сети; карточки действий только 5.
- `ecosystem/tests/test_memory.cpp` (новый), `test_sensors.cpp`/`test_brain.cpp`/`test_model_c.cpp`
  (адаптация размеров/порога мутаций под 78→32→13), `CMakeLists.txt`.

## Проверки Task 11.2
- CMake/Ninja build (linux-debug): успешно.
- CTest: 10/10 passed (test_memory 108/108, test_sensors 584/584, test_model_c 69/69).
- Windows cross-build + dist_check: OK (6 files, imports verified).
- Smoke/viewer: `ecosystem_vis --frames=400 --shot-frame=300 --seed=12345 --tab=brain
  --shot=/tmp/vis_task112_brain.ppm` → `/tmp/vis_task112_brain.png`: отображаются
  `Neural net: 78 -> 32 -> 13`, `Working memory state` m0..m7 и `Memory write outputs` w0..w7,
  значения обновляются в реальном времени.
- Ранее (Task 11.1/11.1.1): CTest 9/9; test_sensors 584/584.
- Viewer: запущен `ecosystem_vis --frames=240 --shot-frame=180 --seed=12345 --tab=brain --shot=/tmp/vis_task111_brain.ppm`, скриншот `/tmp/vis_task111_brain.png`; видны action feedback summary,
  "dig FAIL(no wall)", "build OK", recent timers и вертикальный скролл новых сенсоров.

## Task 11.5: ограничение рекуррентной обратной связи prev_out

- `src/organism.h/.cpp`: добавлена `organism_store_prev_out(Organism&, const fixed out[OUT])`,
  записывающая `prev_out[k] = clamp_fixed(out[k], -FIXED_ONE, FIXED_ONE)` для `k=0..4`.
- `src/main_host.cpp`, `src/sim_visual.cpp`: запись `prev_out` переведена на helper;
  сырые `out[0..4]` и действия не изменяются, `in[34..38]` читает `prev_out` как раньше.
  Архитектура, активации, веса/bias, plasticity, reward, эволюция, экология, физика и
  `fixed.h` не менялись.
- `tests/test_memory.cpp`: добавлены проверки диапазона/клампа `prev_out`, чтения в
  `in[34..38]`, неизменности `out[0..4]`, независимости памяти и сброса при рождении/
  переиспользовании слота (фактический путь sense→forward_plastic→act→store→sense).
- Проверки: `test_memory` **328/328**, CTest **10/10** (402.46 с), Linux build OK,
  Windows cross-build OK, `dist/check: OK (6 files ...)`.
- Эксперимент A (raw) vs B (clamp): world seed 1000, seeds 12345/23456/34567, пилот 100k
  + полный 1M, повторы побайтно совпали; A main SHA `4c21ed33…` совпал с эталоном;
  B `log=0` = `log=1`. B: overflow 0 (A output eval ov 95.5%, hidden 30.1%), raw mean_abs
  15 739 → ~16.5–17, memory mean_abs 0.980→0.921, frac>0.5 0.978→0.919,
  adj corr 0.007→0.087, lag1 mean corr 0.058→0.433; остаточное насыщение памяти в B
  связано с ограниченными выходами >1, а не с overflow/разрастанием рекуррентности.
- Артефакты: `ecosystem/memory_stability/` (CSV, `short_100k/`, `plots/*.svg`, `harness/`),
  `MEMORY_STABILITY_REPORT.md`; коммит не создавался.
