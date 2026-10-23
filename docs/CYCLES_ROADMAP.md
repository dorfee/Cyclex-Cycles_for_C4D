> Обновление: по запросу пользователя версия2026.10.23.01 собрана (SDK2026.3 без предупреждений, worker PASS, unit3/3). Ещё не установлена: Cinema открыта. Проверку UI/рендера выполняет пользователь. Предыдущие пометки «не собрано» ниже описывают состояние до этого запроса.

# Cinecycles — актуальный план по возможностям Cycles

Обновлено2026-10-23. Ориентир: [официальный Cycles Manual](https://docs.blender.org/manual/en/latest/render/cycles/index.html); при просмотре latest отображал Blender5.2LTS. Это список направлений, а не обещание полной совместимости: перед подключением сверять API закреплённого Cycles a456b761034dda42c32eef9f4aae0fa5a5c9f604 и C4D SDK2026.3/2027.

## Статусы и интерфейс

- **[X] в UI означает «не подключено»**, а не готовность. Заглушки отключены независимо от главного Enable тега, не попадают в IPC и не влияют на рендер. Для включения параметра нужно закончить всю цепочку UI → экспорт/IPC → Cycles → видимый результат; затем снять [X].
- **Есть путь:** CPU/OptiX, samples, размер/scale в собственном Preview, progressive-кадры/Stop, несколько Omni, базовая камера и equirectangular override, исключение ветки объекта. Отзывчивость установленной версии неудовлетворительная по отзыву пользователя; не считать проблему решённой.
- **Только исходники, не собрано:** порционный вывод кадра, запас CPU для UI, номер сборки в заголовке, Phong/NormalTag, несколько uniform diffuse/emission материалов и polygon selections, schema4. Код не является host PASS.
- **План / [X]:** все ещё не подключённые параметры из реестра ниже. Некоторые возможности уже существуют внутри ядра с defaults; [X] относится к управлению ими из Cinecycles.

Текущая устанавливаемая DLL остаётся bc9ef7b7cfc658ba4225bfd3b9739f82bdff6927aa88ea184af6e4425cd53606. Следующая версия исходников: **2026.10.23.01**; заголовок `Cinecycles Preview | Build 2026.10.23.01`. По действующему поручению НЕ пересобирать и НЕ устанавливать до отдельного запроса. Новый бинарный пакет не создан.

Размещение: глобальные параметры — Cinecycles Render Settings, несколько ближайших quality-полей — Preview, свойства лучей/камеры/света — соответствующие Cinecycles tags. Параметры штатного C4D Phong/camera/light/material не дублируются: в UI отмечена будущая поддержка их перевода. Shader-roadmap в Render Settings — справочные отключённые строки, не глобальные настройки каждого материала.

В Render Settings прежние Preview samples/Preview scale и Max bounces также помечены [X] и отключены: они раньше не читались этим путём. Настоящие samples и scale собственного Preview остаются работающими отдельными контролами. Идентификаторы и старые сохранённые значения не меняются.

## Порядок работ и критерии готовности

| Этап | Что сделать | Достаточная короткая проверка |
|---|---|---|
| P0 — отзывчивость | Измерить clone/export/first-frame/display/Stop. Проверить порционный вывод. Затем persistent worker/Cycles session и точечные изменения камеры/трансформов/материалов вместо полной перезагрузки; для topology нужен ограниченный rebuild. Не переносить SDK-доступ к живому документу в произвольный поток. | Одна сохранённая сцена, перемещение объекта/света, Scale, Stop; до/после одинаковые параметры, UI не зависает, повторные правки не накапливаются. |
| P1 — текущий shading | Завершить общий исходный срез Phong/NormalTag + material slots + diffuse/emission; сверить schema4, winding, hard edges и clone ownership. Затем Principled BSDF и один явно поддержанный reflection-layer. | Сфера+куб, Phong on/off, hard edge, negative/nonuniform scale, два материала и luminous polygon selection; CPU/OptiX. |
| P2 — текстуры, свет, окружение | Вернуться к renderEngine для graph/ports/asset paths. UV и textures, color/non-color различие, bump/normal. Native Area/Spot/Sun, HDRI, затем IES и light shader; shader overrides размещать на правильном уровне. | Один PBR-набор, normal map, два типа света, HDRI; перенос ресурсов и объяснимый отказ неподдержанного. |
| P3 — качество | Связать adaptive sampling, noise/min samples/time, denoiser и его auxiliary passes, bounce limits/clamping/caustics/light-tree control. Сначала готовые Cycles параметры, без собственной реализации интегратора. Path guiding отдельно после аудита backend. | Изменение каждого включаемого поля заметно в metadata/кадре/времени; denoise до/после, Stop сохраняется. |
| P4 — камера, лучи, film | Native DOF/orthographic/shift, дополнительные панорамы, motion blur; ray visibility/holdout/shadow catcher; прозрачный film и output passes. C4D view transform отделить от Cycles exposure. | Сцена стекло+shadow catcher, DOF, движущийся объект, alpha/EXR и пару ray masks. |
| P5 — геометрия | Adaptive subdivision/displacement, VDB/volumes, hair/curves, culling/simplify, terminator offsets. Сначала native evaluated geometry и готовые Cycles attributes. | По одному ограниченному fixture на volume, curves и displacement, контроль памяти/отмены. |
| P6 — passes и устройства | AOV/light groups/cryptomatte; дополнительные GPU и multi-device только после проверки pinned dependencies/драйверов. OSL отдельно. | Один многослойный EXR, выбор устройства без скрытого fallback; явный статус недоступного backend. |
| P7 — поставка и дополнительные задачи | Baking, очередь/анимация, упаковка зависимостей, восстановление после worker failure и clean-machine установка; C4D2026/2027 матрица. | Небольшой диапазон кадров, один bake, повторный запуск после ошибки и чистая установка с откатом. |

Проверки выполнять по затронутому пути. Не запускать весь прежний набор на каждую UI-правку. Общую сборку новых plugin+worker делать вместе только по разрешению пользователя; schema4 нельзя устанавливать только в одну сторону. Standalone и сборка не равны проверке C4D.

## Реестр заглушек

Все строки ниже показываются с префиксом [X] и отключены. Группы свёрнуты по умолчанию. Глобальные поля имеют ID30000…30112, Preview32500…32502; группы отдельно34000…34016, чтобы их можно было раскрывать. Точный машинный реестр: `docs/CYCLES_FEATURE_CATALOG.json`.

### Render Settings → Sampling / adaptive

Этап P3. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/sampling.html).

| Поле [X] | Статус |
|---|---|
| Adaptive sampling | Не подключено |
| Noise threshold | Не подключено |
| Minimum samples | Не подключено |
| Render time limit | Не подключено |
| Sampling seed | Не подключено |
| Animated seed | Не подключено |
| Sampling pattern | Не подключено |
| Path guiding (backend check required) | Не подключено |
| Guiding training samples | Не подключено |
| Light tree control | Не подключено |
| Light sampling threshold | Не подключено |

### Render Settings → Denoising

Этап P3. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/sampling.html).

| Поле [X] | Статус |
|---|---|
| Denoise final render | Не подключено |
| Denoise preview | Не подключено |
| Denoiser: OpenImageDenoise / OptiX | Не подключено |
| Denoising albedo / normal inputs | Не подключено |
| Denoise start sample | Не подключено |
| Denoiser quality / prefilter | Не подключено |
| Denoiser GPU selection | Не подключено |

### Render Settings → Light paths

Этап P3. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/light_paths.html).

| Поле [X] | Статус |
|---|---|
| Diffuse bounces | Не подключено |
| Glossy bounces | Не подключено |
| Transmission bounces | Не подключено |
| Volume bounces | Не подключено |
| Transparent bounces | Не подключено |
| Direct light clamp | Не подключено |
| Indirect light clamp | Не подключено |
| Filter glossy | Не подключено |
| Reflective caustics | Не подключено |
| Refractive caustics | Не подключено |
| Fast GI approximation | Не подключено |

### Render Settings → Film / output

Этап P4. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/film.html).

| Поле [X] | Статус |
|---|---|
| Transparent film / alpha | Не подключено |
| Transparent glass | Не подключено |
| Pixel filter: Box / Gaussian / Blackman-Harris | Не подключено |
| Pixel filter width | Не подключено |
| Cycles film exposure (separate from C4D view transform) | Не подключено |

### Render Settings → Performance / session

Этап P0. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/performance.html).

| Поле [X] | Статус |
|---|---|
| Persistent Cycles session | Не подключено |
| Camera / transform / material delta updates | Не подключено |
| Configurable CPU thread budget | Не подключено |
| Memory / tile budget | Не подключено |
| Texture cache (pinned backend audit required) | Не подключено |
| BVH options (pinned backend audit required) | Не подключено |

### Render Settings → Additional compute backends

Этап P6. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/gpu_rendering.html).

| Поле [X] | Статус |
|---|---|
| CUDA device selection | Не подключено |
| HIP / AMD support | Не подключено |
| oneAPI / Intel support | Не подключено |
| Multiple GPU selection | Не подключено |

### Render Settings → Geometry / volumes / curves

Этап P5. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/subdivision.html).

| Поле [X] | Статус |
|---|---|
| Adaptive subdivision | Не подключено |
| Render / preview dicing rate | Не подключено |
| Maximum subdivisions | Не подключено |
| Volume render step rate | Не подключено |
| Volume preview step rate | Не подключено |
| Volume maximum steps | Не подключено |
| Native C4D hair / curves translation | Не подключено |
| Curve shape / subdivisions | Не подключено |

### Render Settings → Simplify / culling

Этап P5. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/simplify.html).

| Поле [X] | Статус |
|---|---|
| Subdivision limit | Не подключено |
| Texture resolution limit | Не подключено |
| Camera culling | Не подключено |
| Distance culling | Не подключено |

### Render Settings → Motion blur

Этап P4. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/render_settings/motion_blur.html).

| Поле [X] | Статус |
|---|---|
| Export native C4D motion blur | Не подключено |
| Shutter position / curve | Не подключено |
| Rolling shutter | Не подключено |

### Render Settings → World / environment

Этап P2. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/world_settings.html).

| Поле [X] | Статус |
|---|---|
| Environment HDRI | Не подключено |
| Environment importance sampling | Не подключено |
| Environment ray visibility | Не подключено |
| World volume shader | Не подключено |

### Render Settings → Material / shader support roadmap

Этап P1. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/material_settings.html).

| Поле [X] | Статус |
|---|---|
| Phong / NormalTag export (source only, unverified) | Есть только несобранный код |
| Per-face material slots and emission (source only, unverified) | Есть только несобранный код |
| Principled BSDF: roughness / metallic / IOR | Не подключено |
| Transmission / coat / sheen / subsurface | Не подключено |
| Textures / UV / Asset Browser paths | Не подключено |
| Normal / bump mapping | Не подключено |
| Bump / true displacement | Не подключено |
| Alpha / transparent shadows | Не подключено |
| Volume material sampling | Не подключено |
| OSL scripts (backend check required) | Не подключено |

### Render Settings → Passes / AOV roadmap

Этап P6. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/../layers/passes.html).

| Поле [X] | Статус |
|---|---|
| Depth pass | Не подключено |
| Normal pass | Не подключено |
| Diffuse / glossy / transmission passes | Не подключено |
| Denoising data passes | Не подключено |
| Cryptomatte | Не подключено |
| Light groups | Не подключено |
| Custom shader AOV | Не подключено |

### Render Settings → Baking roadmap

Этап P7. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/baking.html).

| Поле [X] | Статус |
|---|---|
| Bake diffuse / normal / AO | Не подключено |
| Bake output / selected-to-active / cage | Не подключено |

### Camera tag → Camera translation roadmap

Этап P4. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/object_settings/cameras.html).

| Поле [X] | Статус |
|---|---|
| Export native C4D DOF / focus / aperture | Не подключено |
| Export native orthographic camera | Не подключено |
| Export native film shift | Не подключено |
| Fisheye / mirror-ball / cubemap panorama | Не подключено |
| Panorama latitude range | Не подключено |
| Panorama longitude range | Не подключено |
| Stereo panorama | Не подключено |

### Light tag → Cycles light settings roadmap

Этап P2. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/light_settings.html).

| Поле [X] | Статус |
|---|---|
| Native Area / Spot / Sun translation | Не подключено |
| Cast shadow override | Не подключено |
| Multiple importance sampling | Не подключено |
| Light maximum bounces | Не подключено |
| Shadow caustics | Не подключено |
| Area portal | Не подключено |
| Area spread | Не подключено |
| Light shader / IES / textures | Не подключено |

### Object tag → Cycles ray visibility roadmap

Этап P4. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/object_settings/object_data.html).

| Поле [X] | Статус |
|---|---|
| Camera ray visibility | Не подключено |
| Diffuse ray visibility | Не подключено |
| Glossy ray visibility | Не подключено |
| Transmission ray visibility | Не подключено |
| Volume scatter ray visibility | Не подключено |
| Shadow ray visibility | Не подключено |
| Holdout | Не подключено |
| Shadow catcher | Не подключено |

### Object tag → Cycles object shading roadmap

Этап P5. [Раздел руководства](https://docs.blender.org/manual/en/latest/render/cycles/object_settings/object_data.html).

| Поле [X] | Статус |
|---|---|
| Deformation motion blur | Не подключено |
| Motion steps | Не подключено |
| Shadow terminator geometry offset | Не подключено |
| Shadow terminator shading offset | Не подключено |
| Cast refractive caustics | Не подключено |
| Receive refractive caustics | Не подключено |
| Light / shadow linking | Не подключено |
| Adaptive subdivision / displacement override | Не подключено |

### Preview

Отключённые [X] Denoising, Noise threshold и Maximum bounces. Показанные значения — только макет UI, не действующие defaults worker. Работающие Live IPR / samples / device / width / scale не менялись этим срезом.

## Что не переносим дословно

Blender Grease Pencil editor и compositor UI не являются готовыми C4D/Cycles параметрами: их интерфейс не копируем. Metal не добавляем в Windows UI как обещание поддержки; возвращаемся к нему только при согласованном macOS-порте. Сотни Shader Editor nodes не превращаем в сотни глобальных чекбоксов: они идут через будущий материал/graph adapter. OSL, path guiding и новые настройки latest manual требуют сверки pinned backend и сборки.

## Готовые источники

LuxC4D — hierarchy/material assignment/normal export; Blender/Cycles — sync, shader graphs, light/object/camera/mesh APIs; Maxon — native UI/color/thread lifecycle; CCSycles — существующий pass buffer. renderEngine64e28354ab6324d4832317968c2a4484dc49e800 взять для материалов/текстур, как поручено пользователем. PrevizRender — только архитектурные принципы, собственного кода не переносить без разрешения. SHA/уведомления сохранять в PROVENANCE. Полный текст Blender Manual и его иллюстрации не копировались; названия возможностей использованы как справочная карта.

## Сделано этим срезом

Добавлены113 плановых полей в17групп и3 заглушки Preview; три прежних несвязанных поля Render Settings тоже отключены и помечены [X]. Добавлены guards в GetDEnabling и Controls, обновлён план. Сборка/установка/рендер-тесты не запускались. Статические проверки ресурсов не подтверждают их загрузку в C4D.
