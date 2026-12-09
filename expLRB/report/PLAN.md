# План LaTeX-отчёта по проекту expLRB

Спецификация (source of truth) для отдельной сессии, которая готовит отчёт.
Согласовано с пользователем (интервью 29.11.2026).

## Решения (согласовано)
- **Объём:** весь проект expLRB **+** кампания сравнения адронных конфигураций (основной результат).
- **Язык:** русский.
- **Формат:** `article`, ориентир 15–25 страниц, PDF.
- **Графика:** вставлять готовые PDF/PNG из `output/plots/analysis/` **+** собственные схемы в **TikZ**.
- **Раздел «Графики»:** каталог **типов** (назначение/оси/как читать) + отдельно сетки `Grid_Configs_*` и тайминги `Timing_*`.
- **Результаты кампании:** дождаться завершения; каркас и независимые разделы — сразу.
- **Титул:** плейсхолдеры (`\title{...}`, `\author{...}`, дата) — заполнит пользователь.
- **Профилирование фаз (§12.6):** включить в раздел «Будущий эксперимент».
- **Библиография:** минимальная (Geant4/Geant4-DNA, CPA100/EM_Opt4, HP-модели, ICSD, ЛРБ/У-400М).
- **Место:** `expLRB/report/`; коммитить только `expLRB`.

## Файлы
- `report/report.tex` — основной документ (pdfLaTeX: `\usepackage[T2A]{fontenc}`, `\usepackage[utf8]{inputenc}`, `\usepackage[russian]{babel}`; рисунки через `graphicx`, схемы — `tikz`).
- `report/figures/` — копии нужных PDF/PNG (из `output/plots/analysis/`) + сгенерированные TikZ-схемы.
- `report/refs.bib` (или `thebibliography`) — мини-библиография.
- `report/tables/` — сгенерированные из кода таблицы (UI-команды, параметры `runs.conf`).
- `report/Makefile` (или команда сборки) — `pdflatex -> bibtex -> pdflatex x2`.

## Структура документа
1. **Введение** — суть, цель, задачи. Облучение монослоя (186 000 клеток) и суспензии (905 000) пучком
   ²⁰Ne (50 МэВ/нуклон, 1.0 ГэВ на У-400М, ЛРБ ОИЯИ); вклад вторичных ядерных фрагментов
   (p,d,t,³He,α,Z≥3,n) в дозу, распределения кластеров ионизации (ICSD) и входные кинетические спектры
   в ядрах клеток.
2. **Описание будущего эксперимента** — планируемая постановка: сравнительная кампания адронных
   конфигураций на единой геометрии/EM/материалах/cut'ах, и профилирование фаз (инициализация физики,
   геометрии, расчёт) на уменьшенной статистике (§12.6).
3. **Программа (архитектура)** — C++20/Geant4 11.4 (MT). Классы: `main`, `DetectorConstruction`/
   `DetectorMessenger` (тракт, фильтры, `PreBioRegion`), `BioDetectorConstruction`/`CellPacker`/
   `TargetDef` (3-слойная клетка, KD-tree), `PhysicsList`/`PhysicsListMessenger`, `MaterialMessenger`,
   `TrackingAction`/`BioTrackInformation` (генеалогия треков), `BioSensitiveDetector`/`CellHit`,
   `EventAction`/`RunAction`/`RunMessenger`, `PrimaryGeneratorAction`/`PrimaryGeneratorMessenger`,
   `ScoringProfile`. Конфиг-слой: `config/runs.conf` (секции `[beam|geometry|materials|sample|physics|
   scoring|run|scenario|axis:hadronic]`), `analysis.conf`, `plot_scenarios.inc`. Скоринг-профили
   (`minimal/standard/full`, append-only канонический порядок колонок 0..34).
   **Параметры моделей:** EM (`EM_Opt4`, `G4EmDNAPhysicsActivator`/DNA_Opt6), адронные пресеты
   (`QGSP_BIC_HP` дефолт, `QGSP_BIC`, `QGSP_BERT_HP`, `FTF_BIC`, `Shielding`, `FTFP_BERT_HP`, `QBBC`,
   `INCLXX_HP`; исключён `*AllHP` — нет `G4PARTICLEHPDATA`), cut'ы (`BioRegion 0.5 µm`,
   `PreBioRegion 10 µm`, пороги), низкоэнергетические пороги e-/γ.
   **UI:** полный список — `/physics/*` (`setHadronic|setEM|enableHadronic|enableDNAActivator|
   setLowestElectronEnergy`), `/expLRB/det/*` (world, layers), `/expLRB/material/*`, `/expLRB/gun/*`,
   `/bio/cell/*`, `/bio/layer/*`, `/bio/score/*` (`target|profile|list`), `/bio/output/fileName`,
   `/bio/run/setEvents|beamOn`, `/run/*`, `/gun/*`.
   **Графика:** TikZ-схемы «поток данных события», «слои детектора/тракта», «классы и связи».
4. **Кластер (HTCondor + SLURM)** — архитектура взаимодействия: `jobs/submit.sh` (manifest-driven,
   `--axis`), `slurm_array.sh`, `htcondor.sub.in`, `job_run_one.sh`, `merge_all.sh`, мониторы.
   Общий lustre-`/home`; доступ к SLURM **только с локальной машины** (alias `slurm`), `inter` его не
   видит; HTCondor — на `inter`. Ресурсы: число задач/ядер, `THREADS`, `EVENTS_PER_JOB`, ядро-часы.
   **Графика:** TikZ-диаграмма потока «submit → узел → чанк → merge → plot».
5. **Графики (каталог)** — каждый тип: назначение, оси, как читать. Список типов:
   `DoseShare_*`, `Dose_BySpecies_*`, `Edep_Distribution_*`, `Edep_BySpecies_*` (лог),
   `Edep_BySpecies_DirectDelta_*`, `Edep_BySubChannel_*`, `Edep_ByFragment_*`, `ICSD_Breakdown_*`,
   `ICSD_FullRange_BioData_*`, `EntranceSpectra_*`, `Kinematics_AllSpectra_MeVu_*`, `FragmentCounts_*`,
   `HadronVertexZ_*`, `Compare_*`, `Grid_Configs_<base>` (сетка «величины × конфигурации»),
   `Timing_<base>` и `Timing_Overview_<sched>_<filt|nofilt>` (стоимость: wall + core·h на 10⁶ первичных).
   Отдельно — «как читать отношения на лог-оси» (§12.4).
6. **Summary** — результаты (реальные после завершения кампании), ограничения (ref01 vs ref09; 1-поточные
   suspension-задачи и лимит 24 ч; буферизация логов), дальнейшие шаги.

**Приложения:** A) полный список UI-команд (таблица); B) параметры `runs.conf` (таблица); C) структура
репозитория/файлов; D) методика нормировки времени (allocated core·h vs consumed; калибровка машин).

## Генерация таблиц/данных из кода
- UI-команды: собрать через `grep` по `src/*.cc` (конструкторы `G4UIcmd*`/`G4UIcommand`).
- Параметры сценариев/профилей: из `config/runs.conf`.
- Список 64 конфигураций: `config/macros/manifest.tsv` (колонки `base`,`had`).

## Результаты кампании (после завершения)
- Проверить завершение: оба планировщика пусты, `output/raw/*__*_*.root == 3200`, merged
  `output/root/*__*.root == 64`.
- Собрать/сгенерировать: `Grid_Configs_*.pdf` (на `inter`, `root -l -q 'plot.C+'`),
  `Timing_*.pdf`/`Timing_Overview_*` (локально: `scripts/collect_times.sh` + `plot_timing.C`).
- Вставить реальные числа (различия пресетов) в §6 и таблицу «вклад моделей».

## Сборка и коммит
- `pdflatex` (T2A/babel russian) — если доступен `latexmk`, использовать его.
- Коммитить **только** `expLRB/` (git root — `/home/mvologzhin/projects/geant4`), затем `push origin main`.


## 2026-12-09 — статус: тайминг-инструментация, отчёт INTEREST Wave 15

### Тайминг (код)
- `include/LrbTiming.hh` — таймеры фаз: измеряются wall-время (`std::chrono::steady_clock`) и **CPU-время процесса по всем потокам** (`std::clock`) + число потоков; включается `EXP_LRB_TIMING=<file>`; строка `[expLRB timing] phase=... wall_s=... cpu_s=... threads=... n_events=... n_had=...`.
- Фазы: `physics_ctor` (`main.cc`), `physics_init` = `PhysicsList::ConstructProcess` (EM/DNA/HP-таблицы), `geometry` (`DetectorConstruction::Construct`), `packing` (`BioDetectorConstruction`), `calc` (Begin→EndOfRun, master), `write`, `total` (`main.cc`).
- Объективная метрика — **cpu_s** (занятые ядра), а не wall; эффективность = cpu/(threads·wall). `n_had` — число треков, рождённых адронными процессами (`TrackingAction` → `RunAction::AddHadInteraction`, MT-безопасно через `G4Accumulable`).
- Пример (1 поток, `monolayer_filt_cells_had`, 1000 событий): `physics_init` CPU: HP≈1.7–1.9 с, не-HP≈0.28–0.39 с, EM-only≈0.03 с; `geometry+packing`≈0.52 с; `calc`≈30 с (Had) vs 29.1 с (EM-only) → адронный лист почти не влияет. `calc` не пропорционален `n_had` (фильтр 0.48 взаимод./соб. при 33.5 мс/соб.; без фильтра 0.08 взаимод./соб. при 157 мс/соб.) — время доминируется EM-транспортом первичного иона в клеточном слое.

### Данные/графики тайминга
- `scripts/collect_times.sh` (wall из condor_history/sacct; только теги `<base>__<preset>`), `plot_timing.C` → `Timing_*`/`Timing_Overview_*`.
- Стековая гистограмма по фазам: `output/timing/phase_stack.csv` + `output/plots/analysis/Timing_PhaseStack_monolayer_filt.{pdf,svg}` (8 адронных листов + один столбец EM-only; сегменты init/geometry/calc; метрика core·h/10^6).
- `Timing_Cells_{monolayer,suspension}_filter.{pdf,svg}` — стоимость клеточных сценариев (filter/no filter), по 8 пресетам.

### Отчёт INTEREST Wave 15 (English)
- `report/interest_wave15/` (main.tex + Chapters/ + Plots/ + Photo/ + build.sh; `main.pdf`, ~14 стр.). Титул по шаблону INTEREST (JINR/LRB, Wave 15, даты-плейсхолдер); приложение A — полный список UI-команд.
- Ключевые результаты: полная доза и ICSD слабо зависят от адронного листа; канал Z>=3 статистически ограничен (8–27 событий/лист, «×4.1» незначим); время доминируется EM.
- Основной русский отчёт: `report/report.tex` (+ `report/figures/`); отдельные векторные схемы `report/figures/tract_layers_{ru,en}`, `cell_scheme_{ru,en}`.

### Кластер
- `inter` (`ssh mvologzhin@192.168.192.12`): отдельный репозиторий и Geant4 (11.4-ref09); GitHub недоступен → синхронизация исходников через `scp` + `scripts/build.sh`.
