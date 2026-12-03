# Развитие Cyclex

Будущий объём и порядок этапов. Действия, приоритеты и критерии приёмки — [TODO](TODO.md),
известные дефекты — [KNOWN_ISSUES](KNOWN_ISSUES.md). Описание намерения не означает
поддержку, сборку или разрешение на тест.

## Принципы

- Устойчивость и корректность вывода важнее косметики и FPS.
- Брать готовое: закреплённый Cycles (`a456b761…`), Blender как reference, Maxon SDK
  2026.3, существующий код проекта. Ядро/SVM Cycles не форкать.
- Plugin → собственный worker → IPC/shared memory. Без указателей и SDK-объектов через границу.
- Неподдержанное диагностировать адресно; заглушку не выдавать за поддержку.
- Штатные сцены/материалы/назначения Cinema остаются штатными и конвертируемыми.

## 0. Новый репозиторий и лицензия

1. Чистая сборка из этого репозитория (`BUILD_ALL.bat`), unit-тесты, установка и smoke-проверка.
2. Смена лицензии новых версий на Cyclex License 1.0 (черновики в `licenses/cyclex/`):
   переписать адаптации LuxC4D, заменить иконки/графику Blender, юридическая проверка.
   Выпущенные версии остаются GPL-3.0-or-later.

## 1. RenderView, Look и сохранение

| Этап | Результат | Задача |
|---|---|---|
| 1 | RGBA и прозрачность от worker до RenderView / Picture Viewer / файла | I2 |
| 2 | Render Settings: нативные вкладки, только подключённые controls | I3 |
| 3 | Общий Look для RenderView и финального вывода | I4 |
| 3б | RenderView v2 и Post-FX с пинами «в файл» | I7, I9 |
| 3в | Один профиль Render Settings + группа «IPR only» | I8 |
| 4 | Cyclex Save Here для Beauty и секвенций | R5 |
| 5 | AOV после базового Saver | R6 |

- **Look**: одни настройки документа и общий обработчик; Linear/sRGB, tone mapping,
  exposure/gamma/saturation, OCIO из реального конфига. Display transform ровно один раз.
  Alpha — data, не объект цветокоррекции.
- **Post-FX**: цепочка White balance → Exposure & tone → Color wheels → View transform →
  Curves → LUT → Vignette, хранится в Render Settings. Пин «в файл» на каждой стадии;
  если запинена display-referred стадия, view transform запекается в файл, а Cinema
  получает display-профиль. Вся цепочка сводится в один 3D LUT. Inspector нативный.
- **Save Here**: отдельный VideoPost с привычным интерфейсом Cinema Save, готовые кодировщики
  SDK. Явные переключатели Color Corrections / Tone Mapping / Output Transform / Post Effects;
  текстовая цепочка фактических операций. Checker/HUD/zoom не запекаются.
- **AOV**: каталог закреплённого Cycles (световые, technical, ID/маски, Cryptomatte, Light Groups),
  multilayer или отдельные EXR. Technical AOV без tonemapping. Недоступный проход
  диагностируется до рендера, по умолчанию всё выключено.
- Pause/Resume — I5.

## 2. Материалы и authoring

Один backend Cyclex / Cycles (Blender names), общий reader для IPR и конвертера.

1. Довести native/RS/Classic, C4D Layers, normal/UV/projected bindings, image chains.
2. M6 — Ramp и общие утилиты; M7 — расширение Principled (SSS, anisotropy, thin film);
   M8 — отдельные closures по необходимости (Translucent, Glass, Metallic, Toon …).
3. M13 — Glossy/Refraction/Sheen/Holdout/Ray Portal; M10 — Light Path/Geometry/Object Info
   и др. управляющие узлы; M11 — OSL отдельной сборкой Cycles (CPU).
4. Triplanar (M12) — macro-нода после неизменённой Image Texture.
5. Authoring без лишних шагов: Add-кнопки (материал/камера/свет с тегом), вкладки тегов,
   точные слайдеры портов. Обновления материалов в IPR не занимают main thread (D1).

## 3. Геометрия: Hair, Curves, инстансы, объёмы

Порядок: **G1 → P3/G2** (инстансы, Custom Objects, scatter), **H1 → H2** (сплайны → волосы),
**V1 → V2** (объём в mesh → VDB/grids), затем G3 (true displacement/subdivision) и R8 (motion blur).

- Hair и сплайны — одна native Cycles curve geometry; нужен evaluated render strands,
  а не только guides.
- Scatter — инстансинг из Cloner/Matrix/Multi-Instance/Custom Objects Cinema, без переноса
  Geometry Nodes и своей симуляции. Mesh загружается один раз на prototype.
- Объёмы — отдельный output/domain, density/temperature/flame grids через готовые загрузчики;
  свою fluid/smoke simulation не писать.
- Новые descriptors — через согласованное расширение схемы/capabilities; retired bits не
  переиспользовать, неизвестный worker молча не включать.

## 4. Свет, камеры, Final и сеть

Согласовать native/RS mapping, units и теги; принять Point/Spot/Area/Sun/IES/World (L1, L2),
затем L5 (Light Linking, Dome Tex1/Back Plate и др.). RS Perspective/DOF — отдельная приёмка.
Далее: Picture Viewer / Region / alpha / Save → Team Render (анимация и кадр на ≥2 машинах) →
общий бюджет времени (R3) → Stereo/Multi-Pass и scripts/CLI/Queue (R4).

## 5. Частицы

PointCloud → явный Particle Material (Color → Base Color, Alpha → Principled Alpha) →
typed User Data Color/Scalar/Vector (P2) → Custom Objects через общий registry инстансов (P3).
Missing/stale cache на кадре диагностировать; молчаливой замены на сферы нет.

## 6. Производительность IPR

Тяжёлые сцены и интерактивность (D2): бюджет опроса на кадр, политики Live Update,
Multi-Instance и общие клоны. Гипотеза **parsertest** (ветка в исходном репозитории):
SDK-независимое описание сцены (Mesh/Instance/Material/Light/Camera с content hash),
delta = дифф описаний. Этапы SP0–SP4 с go/no-go по метрикам D2; IPC/epoch/ACK не меняются.

## 7. Поставка и платформы

- Windows: воспроизводимая сборка из чистого checkout (основа — `scripts/build.ps1`),
  CMakePresets, пакет с manifest/build IDs/hashes, installer с проверкой закрытия Cinema и rollback.
- Перед публичной поставкой: лицензии SDK/зависимостей, выданные Maxon IDs с миграцией
  временных, подпись (B3).
- Процесс: один main, короткие PR, шаблоны issue/PR, bug form (C4D/OS/GPU/лог/сцена).
  CI сначала только ручной; недоверенный PR не выполняется на runner с SDK/ключами.
- **B2 — Apple Silicon / Cinema 4D 2027**: arm64 plugin/worker, CPU → Metal → OIDN →
  пакет с dylibs/rpath, подпись/notarization. Сборка только на macOS/Xcode.
  OS-слой уже частично выделен в `src/core/platform`. Mac-сборка — ветка `macos`,
  `scripts/macos/` и `BUILD_ALL_macOS.command` (RP3).

## Вне объёма

- Hydra migration, Cycles как DLL внутри процесса Cinema, свой ObjectData «Cycles Light».
- Мост RS-only viewport при выбранном Cyclex (чёрный viewport принят пользователем).
- Устаревшие OpenCL/branched-path defaults старых интеграций.
- Статичный GLB/PBR import — продуктовая цель на будущее, объём не определён.
