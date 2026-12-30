# PROJECT_STATE — текущее состояние проекта

## Актуальная задача
Task 11.1: Rich sensory inputs and explicit action feedback — выполнена.
Архитектура мозга: **70 → 32 → 5** (`IN=70`, `HID=32`, `OUT=5`), `sizeof(Genome)=9756` байт.
Выходы 0..4 (`turn, speed, eat, dig, build`) и их семантика/пороги не изменялись.
Физика движения, еда/копание/строительство, стоимости, экология, размножение,
reward, plasticity и эволюция не изменялись.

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

## Интерфейс будущей рабочей памяти (Task 11.2+, пока НЕ реализован)
- Константы `FUTURE_MEMORY_BASE=IN`, `FUTURE_MEMORY_MIN_CHANNELS=8`,
  `FUTURE_MEMORY_MAX_CHANNELS=16` в `input_layout.h`.
- Будущие READ-каналы памяти добавляются только после текущих IN; legacy/расширенные
  индексы не сдвигаются. Память хранится в fixed-array Organism и сбрасывается при рождении/reset.
- Будущие WRITE-сигналы добавляются только после OUT=5; существующие выходы не переиспользуются.
- Сейчас память не реализована: дополнительных полей, входов или выходов нет.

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

## Проверки
- CMake/Ninja build: успешно.
- CTest: 9/9 passed (включая новый test_sensors: 546 проверок).
- Viewer: запущен `ecosystem_vis --frames=240 --shot-frame=180 --seed=12345 --tab=brain --shot=/tmp/vis_task111_brain.ppm`, скриншот `/tmp/vis_task111_brain.png`; видны action feedback summary,
  "dig FAIL(no wall)", "build OK", recent timers и вертикальный скролл новых сенсоров.
