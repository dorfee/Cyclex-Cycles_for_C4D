# Hydra H0: дешёвая инвентаризация, ранний no-go

2026-10-28. Разрешён только статический аудит объёма direct backend и запись версий.
**Решение: закрыть эксперимент миграции нынешнего worker на раннем H0 по объёму
замены; сохранить direct. H1 не начинать.** Полный H0 не выполнен: численные бюджеты,
ABI/поставка и функциональные критерии не утверждались/не проверялись.

Это инженерное решение о целесообразности текущей переделки, а не доказательство
низкой скорости, несовместимости или плохого качества Hydra. Ускорение, память и
размер нового пакета не измерялись. Раннюю остановку разрешил пользователь именно
при небольшом заменяемом объёме; это не фиктивный FAIL непроверенных G1–G10.

## Версии: реально найденное, без выбора новой зависимости

| Компонент | Зафиксированный факт | Источник |
| --- | --- | --- |
| Cycles standalone | **5.3.0**, SHA `a456b761034dda42c32eef9f4aae0fa5a5c9f604`, commit 2026-09-08. SHA одинаков у third_party и build/deps/cycles-source | `src/util/version.h`, git HEAD обоих checkout; `tools/build_cycles.ps1:16` |
| Локальный пакет библиотек | windows_x64 SHA `60d6e96b917568278d400a4024c98da0fb777338` | git HEAD и pin `tools/build_cycles.ps1:17` |
| Доступный локально OpenUSD | **26.03**, `PXR_VERSION=2603`, internal namespace `pxrBlender_v26_03__pxrReserved__` | `build/deps/windows_x64/usd/include/pxr/pxr.h:12`, `usd/pxrConfig.cmake:14` |
| USD в текущем дереве Blender | В таблице зависимостей указан **26.08**; это не версия доступного пакета и не выбранная совместимая версия | Blender SHA `3894a0daa57f61a2c73c20156ef50817c1808170`, `build_files/build_environment/cmake/versions.cmake:863` |
| API Cycles Hydra delegate | **Hydra 1.0 render-delegate API с чтением Scene Index (Hydra 2.0)**. Не отдельный чистый Hydra-2 HdRenderer | `render_delegate.h`: наследование HdRenderDelegate; `geometry.h`: Sync/HdDirtyBits; `util.cpp:22`: GetTerminalSceneIndex/GetPrim |
| Текущий worker .33 | `WITH_CYCLES_HYDRA_RENDER_DELEGATE=OFF`, `WITH_CYCLES_USD=OFF` | `build/cycles-optix/CMakeCache.txt:459,502` |
| USD для кандидата | **Не выбран.** Ни 26.03, ни 26.08 не объявлены проверенно совместимыми с этим delegate | H1/сборка не выполнялись |

Hydra не имеет отдельного выбранного номера пакета «1.0» или «2.0»: библиотеки входят
в конкретный OpenUSD; здесь 1.0/2.0 — поколения API. Наличие обоих API в доступных
заголовках не доказывает совместимость всех вызовов закреплённого Cycles.

## Метод подсчёта и границы

Читались только тексты исходников. SLOC — непустые строки после исключения // и
/* */ комментариев; скобки и препроцессор учитываются. Это не число инструкций и не
оценка производительности. Код может содержать несколько операций в одной строке.
JSON рядом хранит диапазоны и SHA256 каждого прочитанного файла для воспроизводимости.

Не включаем весь plugin/SDK/ядро Cycles в знаменатель ради красивого процента.
Отдельно показываем текущий worker и `DeltaScene`; shared-контракт остаётся за
границей заменяемого контура. Адаптированный код в наших файлах учитывается как
поддерживаемый нами; стороннее дерево Hydra не считается нашим удаляемым кодом.

| Файл | Физических строк | SLOC | Роль при возможной замене |
| --- | ---: | ---: | --- |
| `worker/main.cpp` | 603 | 565 | IPC, handshake, shared memory, session/cancel/ACK остаются; меняется вызов применения и часть интеграции. |
| `worker/delta_scene.h` | 1181 | 1151 | Основной сравниваемый контур; далеко не весь файл заменяется готовым delegate. |
| `worker/scene_builder.h` | 174 | 157 | Legacy snapshot/XML-совместимость и общие Matrix/Vector; не считать удалением в срезе только incremental. |
| `worker/pass_buffer.cpp` | 79 | 54 | Сохраняется: потокобезопасный накопитель кадров. |
| `worker/pass_buffer.h` | 51 | 27 | Сохраняется: контракт накопителя. |
| `shared/scene_delta_model.h` | 375 | 362 | Сохраняется: portable модель, decode/apply, epoch/revision и проверка дельт. |
| `shared/material_graph_wire.h` | 289 | 280 | Сохраняется: MaterialDesc v4 B/C, типы/сокеты. |
| `shared/material_binding_wire.h` | 84 | 79 | Сохраняется: Binding ID, UV/назначения. |

Итого worker .cpp/.h: **1954 SLOC**. Из них `DeltaScene` — **1151 SLOC**;
функция `main.cpp::render` — **103 SLOC**, смешивает применение с устройством,
сеансом, выводом, отменой и ACK и целиком не удаляется.

### Разделение DeltaScene

| Участок | Строки | SLOC | Что происходит с логикой |
| --- | --- | ---: | --- |
| declarations/handles | 1–79 | 69 | Меняется представление handles, но связь ID/ресурсов/владения остаётся. |
| UV attributes | 80–144 | 61 | Готовый delegate создаёт native атрибуты; наш binary→USD primvars/имена/default UV всё равно нужен. |
| portable readers/properties/change | 145–191 | 46 | Сохраняются чтение portable модели, семантика object properties и сравнение изменений. |
| common shaders | 192–215 | 24 | Native создание clay/light shaders можно делегировать; авторинг эквивалента остаётся. |
| material descriptor reads | 216–234 | 19 | MaterialDesc и legacy normalization остаются. |
| native create/connect | 235–275 | 41 | Готовый native shader builder может заменить эти вызовы; вместо них нужен USD graph authoring. |
| material set values | 276–324 | 49 | Параметры/типы/colorspace/enum/convention требуют маппинга в USD/cycles:*. |
| material readback | 325–395 | 71 | Нужен фактический native readback для Validate, не сравнение USD с самим собой. |
| material validation helpers | 396–441 | 44 | Нельзя удалить проверки native типов/сокетов/связей, не ослабив Validate. |
| material lifecycle | 442–535 | 88 | Часть clone/submit делает delegate; detection/version/cache/image ownership должны быть согласованы с ним. |
| binding semantics/variants | 536–640 | 104 | Семантика C4D binding, UV Context, SRT, named UV и адресных заглушек не появляется из стандартного USD автоматически. |
| mesh application | 641–806 | 166 | Native allocation/запись делает delegate, но binary→points/topology/corner normals/UV/subsets и минимальные изменения надо авторить. |
| light application | 807–859 | 53 | Может делегироваться native часть, но C4D axis/strength/spread/visibility→UsdLux/cycles значения всё равно переводятся. |
| scene sync/camera | 860–922 | 58 | Примы надо создавать/удалять и обновлять camera по нашим ID/дельтам; native setters заменяются USD setters. |
| native state validation | 923–1181 | 258 | Перенос/адаптация обязательны; готовый delegate не даёт Validate нашего контракта. |

**Валовой кандидат на делегирование — 491 SLOC:** UV upload, common shaders,
native node create/connect, material lifecycle, mesh/light application и scene sync.
Это сумма целых смешанных блоков, щедрая оценка области переписывания, а не 491 строка
чистой экономии. Некоторые её строки по-прежнему потребуются с USD API.

Для масштаба: выделенные тонкие участки native allocation/connect, начала mesh
upload, света и camera setters составляют **138 SLOC**. Это иллюстративная выборка
с включённой частью маппинга, не исчерпывающий предел всех возможных удалений и не
гарантированная экономия. Readback/validation отдельно занимают **373 SLOC** и
должны остаться или быть переписаны с эквивалентной независимой проверкой.

Не исчезают: C4D observer, реестр generated cache, пути Cloner/Symmetry, материалы
и теги frontend, MaterialDesc/Binding, IPC/coalescing/epoch/ACK, кадры и UI, защита
первого семпла/settle, управление остановкой. Старый snapshot-путь в этом эксперименте
тоже не удаляется. Их LOC не засчитываются кандидату в экономию.

## Что придётся добавить, если всё-таки мигрировать

- Авторинг постоянного USD Stage: ID↔SdfPath, создание/удаление, dirty scopes,
  binary arrays→USD points/topology/normals/primvars, assignments/subsets.
- MaterialDesc→native cycles:* nodes/sockets, Binding/UV variants и явные ошибки.
- Постоянный Hydra host/tasks/AOV, согласование reset/cancel/ACK и float-кадров.
- Обратное соответствие примов и фактических ccl-узлов для независимого Validate.
- Адаптеры наших ray visibility/holdout/pass ID/shadow terminator: просмотренный
  `geometry.inl:108–166` назначает собственный PrimId и общую visibility; это не
  готовая реализация наших переносимых object properties. `_geom` protected,
  light/node maps не образуют готового публичного реестра наших ID.
- Версионная связка USD/ABI/библиотек и её поставка, отсутствующая в current worker.

Число новых строк **не измерено**: кандидат не написан. Нельзя выдавать замену
вызовов ccl на USD setters или перенос старой функции в другой файл за удаление
всей логики. Утверждения «Hydra удалит весь worker» и «исчезнут 1151 SLOC» неверны.

## Раннее решение

По поручению пользователя эксперимент закрывается как **early no-go по ожидаемой
пользе при текущем небольшом объёме замены**. Поддерживаемый direct-адаптер уже тонкий:
готовые Cycles nodes/Session/ImageManager выполняют тяжёлую работу. Для замены
сотен строк смешанного application glue пришлось бы добавить второй перевод сцены
и сохранить существенную специфическую семантику/проверку состояния.

Это качественная оценка стоимости по коду, не доказанный численный FAIL G10:
предложенные 80% в плане не были утверждены и кандидат LOC не измерялся. Скорость
также не использовалась как основание — её никто не измерял. При нынешней задаче
не обоснован переход к дорогому H1 ради такой области замены.

- Direct остаётся единственным production backend; интерфейс ради кандидата не
  выделялся, код worker/plugin/shared/third_party не изменялся.
- H1/H2/H3 не начаты; сборок, конфигурации CMake, тестов, запуска приложений,
  скачивания/установки новых зависимостей и замены .33 не было.
- Готовые Hydra-файлы остаются источником отдельных решений при конкретной задаче.
  Возобновление эксперимента требует нового поручения с изменившимся объёмом/основанием;
  старая программа H0–H3 сохраняется в плане как неактивная справка.
- P0 crash .33 остаётся отдельной зарегистрированной ошибкой; этот аудит его не
  диагностирует и не объявляет устранённым. Материалы/теги PLAN-16 продолжаются.

[Машиночитаемые диапазоны и SHA](HYDRA_H0_INVENTORY.json).
Данные получены чтением локальных исходников; экспериментальных результатов здесь нет.
