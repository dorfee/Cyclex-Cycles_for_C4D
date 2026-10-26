# PLAN-16 M5a — изображения в каналах Principled

Дата: 2026-10-26. Исходный Build ID: `2026.10.26.23-images-m5a`.
На момент подготовки .23 исходники не собирались. 26.10 этот срез вошёл в
общую .24: DLL + worker собраны и установлены вместо r7, см.
[BUILD_2026_10_26_24.md](BUILD_2026_10_26_24.md).
Тесты и Cinema не запускались; HOST PASS не заявлен.

## Пользовательский путь после разрешённой сборки

1. Создать Cinecycles Principled и открыть его нодовый редактор.
2. В поиске нод найти **Cinecycles Image Texture**, добавить узел, выбрать File.
3. **Color → Base Color / Emission Color**. Для числовых карт использовать
   **Value / Luminance → Roughness / Metallic / Specular / Transmission**;
   **Alpha → Alpha** для прозрачности. IOR и Emission Strength также принимают
   числовые связи, но обычные карты 0–1 не являются физическим IOR.
4. У объекта должны быть UVW и Material Tag с UVW-проекцией. Selection Tag и
   выбор UVW справа от Material Tag используют уже существующий M4a resolver.
5. Включить incremental Cinecycles IPR. Это путь шейдерных графов; старый offline
   snapshot пока поддерживает uniform и явно отказывает текстурному графу.

Подготовленный путь ещё не проверен в Cinema. Доступность ассета в поиске,
файловый диалог, связи, перенос сохранённого графа и отображение требуют host-проверки.

## Реализовано в исходниках

- Новый native Maxon asset `org.cinecycles.node.image` в существующем node space.
  URL/File chooser, Color Space, Interpolation, Extension, Alpha Mode;
  выходы Color, Value и Alpha; английские/русские подписи.
- ReadCinecyclesGraph обходит входы Surface и активные связи Image Texture.
  Constant-ноды по-прежнему вычисляет SDK. Другие varying-графы не выдаются за
  поддержанные. Приглушённые wires пропускаются по Wires::INHIBIT.
- MaterialDesc v2: ImageTexture и RgbToBw, два выхода изображения Color/Alpha,
  filename UTF-8 + NUL (до 32768 bytes), отдельные enum-параметры. Value раскрывается
  в настоящий Cycles RGBToBWNode, не использует альфа вместо яркости.
  Decoder проверяет UTF-8, размер, generation, диапазоны enum, типы и DAG.
- Capability `1 << 17`: новый incremental клиент требует её. DLL и worker этого
  этапа нужно собирать/обновлять вместе. Смешанные версии MaterialDesc v1/v2 не
  объявляются совместимыми; старый worker отклоняется до начала IPR.
- Existing epoch/revision/ACK/latest-wins и shared-memory транспорт сохранены.
  Файл/цветовое пространство/фильтр/Extension/Alpha Mode — поля материала;
  подключение или отключение связи — только структура этого материала.
  Пиксели и SDK-объекты через IPC не передаются.
- Геометрический экспорт IPR читает собственные значения портов только для
  bookkeeping слотов; реальный шейдер берётся из MaterialDesc. Поэтому известная
  varying-связь больше не должна блокировать Geometry через constant-only reader.
  Старый offline reader явно сообщает о своей границе, не рендерит тихо defaults.
- Worker создаёт готовые ImageTextureNode/RGBToBWNode, использует ImageManager,
  ready interpolation/extension/alpha enum и ShaderGraph::connect/ConvertNode.
  Редактируемый граф отделён от finalized графа Cycles, как в M2a.
  ImageHandle сохраняется в редактируемом узле, clone разделяет готовый ресурс.
  При замене Session эти handles освобождаются до старого ImageManager;
  порядок разрушения Job также сохраняет эту зависимость.
  Явный Reload с новой epoch пересоздаёт Session/ImageManager, чтобы заново
  загрузить файл, перезаписанный по тому же пути. Обычные дельты сохраняют Session.
- Shader-варианты кешируются по (material ID, UV ordinal, диагностические flags).
  Используется AttributeNode с `cinecycles_uv_<ordinal>` из M1/M4a. Одинаковые
  привязки делят shader-вариант и ImageManager; C4D-материалы не копируются.
  Невостребованные варианты удаляются после перепривязки мешей. Значения сокетов
  обновляют лишь графы данного материала. Camera revisions не клонируют графы.
- При Missing/Unresolved UV, неподдержанной проекции или параметрах Material Tag
  текстурное назначение получает magenta diffuse placeholder и адресную диагностику.
  Uniform материалы не требуют UV. Отсутствующий локальный файл обрабатывает
  штатный missing-image path Cycles. Геометрия/Phong/winding не менялись.

## Цвет

Worker работает в Linear Rec.709 (sRGB primaries), как существующий поток uniform
из C4D через OCIO_RENDERING_TO_LINEAR. При WITH_OCIO собственная in-memory конфигурация
worker закрепляет scene_linear с alias lin_rec709_scene, не меняя среду/файлы Cinema.
При сборке без OCIO Cycles использует свой builtin Rec.709 путь.

| Color Space | Значение |
| --- | --- |
| Auto, цветовой канал | Cycles/OIIO metadata + bit depth, builtin sRGB / linear; не определение по расширению |
| Auto, числовой канал или только Alpha | Data / Non-Color |
| sRGB | builtin sRGB → linear Rec.709 |
| Non-Color | значения данных без гамма-преобразования |
| Linear sRGB | уже линейные значения в рабочем пространстве |

Manual выбор приоритетен. Один Auto Image в цветовой и числовой роли требует
явного выбора либо двух узлов. В worker stderr пишутся material/node ID, путь,
выбранная политика и настройки при изменении материала. Фактически найденный
профиль каждого файла пока отдельно не протоколируется: Auto доверен ImageManager.
Не обещаются произвольные профили C4D/ICC/ACES, UDIM, asset/remote URLs, секвенции,
автообновление при перезаписи того же файла на диске (для этого явный Reload).
Локальные пути разрешаются
готовым GenerateTexturePath (документ/tex/search paths). Результаты кешируются
на эпоху IPR; повторный опрос графа не выполняет поиск того же файла на диске.
Смена каталога документа меняет ключ кеша. Неразрешённый относительный путь
в несохранённом документе требует выбора абсолютного файла; worker не угадывает
его по своему рабочему каталогу.

## Границы

- Это M5a, а не завершение всего PLAN-16. Типизированные общий/локальный UV Context,
  Mapping и остальные проекции M4b/M6 ещё нужны. Решение D8 не отменено; полный
  первый PBR-срез до них не объявляется законченным. Сейчас только Material Tag UVW.
- Нет Normal Map, Bump, Mix, Decal и Displacement: M7/M8/M9 остаются открыты.
  RGB normal-карту нельзя подключать к Base Color и считать нормалями.
- В первом адаптере поддержана непосредственная связь собственный Image → Principled.
  Промежуточные varying-конвертеры C4D/Color Correct не поддержаны. Для числовых
  карт есть собственный Float-выход Value, чтобы не требовать сторонний конвертер.
- Missing-image placeholder через Color не гарантирует пурпурный цвет, если файл
  подключён лишь в числовой канал: действует обычная семантика Cycles. Общий
  magenta placeholder относится к неподдержанной UV-привязке целого назначения.
- Preview swatch и C4D viewport exchange остаются безопасными uniform/default
  превью; текстурное изображение вычисляется в IPR, не в фоновой задаче C4D.
- M1/M2a/M3/M4a также ещё не собирались. Первая общая сборка может выявить ошибки
  интеграции SDK; статический просмотр не заменяет компиляцию/host-приёмку.

## Продолжение и проверка (не разрешение на запуск)

После отдельного разрешения — собрать DLL + worker, затем отдельно согласовать
конкретные проверки. Пользователь визуально оценивает UV-F, sRGB albedo,
Non-Color roughness/metallic, Alpha, общий материал с разными UVW/Selection,
смену файла в IPR, пустой путь/отсутствующий файл/объект без UV, Stop/закрытие сцены.
Unit-проверки v2 должны покрыть UTF-8/NUL/oversize, capability, Color/Alpha links,
enum bounds, stale generation и замену/удаление Image. Они здесь не запускались.

Backup: `E:\Documents\ChatGPT\EXE\work\plan16-m5-images\original`, manifest
`original-hashes.json`; подготовленные изменения — `prepared`, квитанция публикации
— `published-hashes.json`. Документ плана обновлён фактическим статусом.
