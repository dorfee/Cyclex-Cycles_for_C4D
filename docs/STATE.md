# Текущее состояние — 2026-11-02

## Установлено и подготовлено
- Установлены plugin `2026.11.01.47-particles-fix` и worker
  `2026.11.01.worker-particles-v1`: Release exit0, SHA-256 сверены,
  22 runtime-файла/5 замен; предыдущая .46.1 сохранена. [Отчёт](releases/current.md).
- HEAD на начало упорядочения: `583eff1` (Particles, Cyclex naming).
  Source build ID всё ещё .47; это не доказывает, что новые исходники установлены.
- В исходниках после .47: native image drop, категория Cyclex, переименование
  видимого UI в Cyclex / Cycles (Blender). Не собраны и не проверены в host.
- Цель: C4D 2026.3/2027 Windows x64, CPU/OptiX; SDK 2026.3.
  C4D 2027 кадры ранее показаны пользователем; полной матрицы 2026/2027 нет.

## Реализовано в исходниках (с ограничениями)
- Отдельный Cycles worker; progressive IPR, persistent session, scene deltas,
  epoch/revision/ACK, shared memory, Reload и независимое сравнение сцены.
- Geometry/cache traversal, UV/normal/Phong, назначения/selection tags,
  transform/object properties, сцены с генераторами/деформерами/Cloner.
- Собственные B/C-графы; общий native/RS reader для IPR и modeless converter:
  graph inside source / copies only / copies+reassign. Images/каналы/Normal+Bump,
  вложенные classic/RS цепочки, inventory и предупреждения о приближениях.
- SDK viewport provider для собственных графов; Feedback с идентичностью
  plugin/worker, JSONL, ресурсами и binding diagnostics.
- Native Omni/Area Rectangle/Disc; часть native light tags и RS camera/DOF.
  Все типы native/RS света ещё не переведены; L0 — инвентарь и диагностика.
- Render Settings с 54 полями ядра, общий Final capture, Picture Viewer,
  Advanced Render и Team Render adapters. Новая host/network приёмка открыта.
- PointCloud particles: безопасные packed buffers, RGBA/units, материал,
  transform/visibility, channel defaults, tombstones, capability bit31/limits.
  Подробности и незавершённые узлы — [частицы](plans/particles.md).
- Cycles закреплён на `a456b761034dda42c32eef9f4aae0fa5a5c9f604`;
  SVM/ядро не модифицированы. Изменения — в C4D/worker адаптере.

## Что нельзя считать закрытым
- P0 CUDA illegal address, отдельные wait/Stop и host Asset Browser crash.
- Первая загрузка viewport текстур, высветление части IPR, Corn Plant MissingUv.
- VPBuffer alpha, Region, повторный Final/отмена/VRAM, Team Render на 2 машинах.
- Stereo/user Multi-Pass, полный свет/World/IES, C4D Layers, расширенные ноды,
  Particle Material/User Data/Custom Objects и macOS остаются работой.
- Чёрный RS-only viewport при Cyclex принят пользователем; bridge не развивать.

[Единая очередь](TODO.md). Эта реорганизация не запускала сборку, тесты, Cinema,
worker, рендер или установку. Пользовательский перенос иконки не изменён.
