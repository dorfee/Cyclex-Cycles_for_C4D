# Развитие Cyclex

Текущая очередь с критериями — [TODO](TODO.md). Это карта намерений, а не список
поддерживаемых возможностей. Реализация и runtime-статус — [STATE](STATE.md).

1. **Устойчивость и наблюдаемость.** CUDA/Stop/host crash, сохранение первого
   отказа, lifecycle/VRAM, меньшая стоимость material updates и честные замеры IPR.
2. **Материалы и authoring.** Два семейства поверх одного backend, общий reader,
   native image drop, быстрый viewport. Завершить classic/RS adapters, C4D Layers,
   normal/UV/projected bindings; затем Ramp, более полный OpenPBR/узлы.
3. **Свет и камеры.** Полный согласованный native/RS mapping, units/normalization,
   tags, Spot/Sun/Area/IES/World через готовые Cycles APIs. RS Perspective/DOF
   проверяется отдельно; новые проекции/distortion/post effects не обещаются.
4. **Финал и сеть.** Принять Picture Viewer, alpha/Region и native Save; затем
   обе формы Team Render, time budget, Multi-Pass/AOV/Stereo и безопасный CLI/Queue.
5. **Частицы.** Закончить PointCloud acceptance, явный Particle Material/User Data,
   Custom Objects и cache/Cloner договорённости; не писать новую симуляцию.
6. **Поставка и сообщество.** Чистая воспроизводимая сборка, dependency lock,
   build matrix, small PRs, diagnostics, Stable/Preview и совместимые пакеты.
7. **Платформы и расширение Cycles.** Apple Silicon CPU/Metal после выделения
   Windows IPC/locks/process APIs. Intel Mac/Linux — отдельное решение по спросу.
   Volumes/curves/subdivision/motion blur/path guiding/baking/OSL — отдельные
   этапы с готовыми Cycles/SDK конвейерами, а не включение UI-заглушек.

Статичный GLB/PBR import остаётся исходной продуктовой целью; его актуальный
объём/состояние надо сверять с существующим importer/cgltf перед продолжением.
Полный каталог будущих полей — [feature catalog](reference/cycles-features.json);
старые фазы/defaults в каталоге не считаются текущим support matrix.

Снято из активных целей: RS-only viewport bridge при Cyclex; массовое добавление
служебных графов ради него. Hydra migration не ведётся без нового обоснования.
Не наследовать устаревшие OpenCL/branched-path defaults из старых интеграций.
