# Конвертер .36 — изображения материала

2026-10-28. Source ID `2026.10.28.36-converter-images`.
**.36 собрана и установлена: plugin/worker Release, exit 0/0; .35 сохранена.**
22 runtime-файла сверены по SHA256. [Пути, логи, откат](BUILD_2026_10_28_36.md).
Тесты и запуск новой реализации в Cinema агентом не выполнялись; ручная приёмка впереди.
Тесты, конвертация, рендер и изменения пользовательской сцены не запускались.
По прямой просьбе пользователя выполнено чтение материала в живой Cinema через MCP.

## Решение пользователя

Переносить все связанные с материалом изображения, даже если неизвестен целевой
канал. Известные входы подключать; остальные файлы сохранять неподключёнными
Image Texture-нодами с именем файла и исходным контекстом. Общая реализация B/C.
Повторные ссылки на один URL не требуют дублировать один файл в графе;
использования записываются в отчёт, разные роли подключённых карт сохраняются.
Файлы не запекаются, не перезаписываются и не копируются в другую папку.

## Что установлено через MCP

Материал `MI_Mercedes_AMG_GT3_Evo_Livery.2`, type 5703, без node space:

- Color выключен, Reflectance и Normal включены.
- Слои: Reflectance_dielectric (GGX, layer ID7/data527360),
  Reflectance_metal (GGX, ID6/data526848), BaseColor (Lambertian, ID5/data526336).
- В Layer Color всех трёх — Bitmap, файл
  `E:/Documents/ChatGPT/EXE/outputs/tex/29_MI_Mercedes_AMG_GT3_Evo_Livery_baseColor.png`.
- Отдельная Normal Bitmap:
  `E:/Documents/ChatGPT/EXE/outputs/tex/30_MI_Mercedes_AMG_GT3_Evo_Livery_normal.png`.

Сохранённые ответы: `E:/Documents/ChatGPT/EXE/work/converter36/live.result.json`,
`reflectance.result.json`, `materials.result.json`. Рабочая сцена не менялась.
Исходный .35 converter читает только Standard Surface-данные SDK exporter;
отдельного чтения этих слоёв и независимого инвентаря изображений не было.
Точный результат exporter для этого материала не снимался: наблюдение source
не объявляется подтверждением содержимого его `_textures` или приёмкой .36.

## Изменения

1. Готовый SDK `GetAllAssets` (Python-аналог GetAllAssetsNew), без диалогов,
   TEXTURESONLY/NOSUBSTANCES/MULTIPLEUSE/DONOTRESOLVE/CURRENTTAKEONLY.
   Ресурс отбирается по владельцу материала/шейдера, не по имени файла/материала.
2. Обход принадлежащих материалу Bitmap, включая вложенные, выключенные и
   неиспользуемые. Чтение сохранённых URL и path/filename/url-портов всех исходных
   node space, включая неподключённые ноды. Без вычисления или запекания графа.
   Все ImageReference из SDK, в том числе неподдержанных каналов, тоже сохраняются.
3. Известные native Bitmap: Color либо единственный diffuse Reflectance Layer
   Color при выключенном Color; Normal, Alpha, Luminance; Roughness при одном
   однозначном reflective lobe. GetReflectionLayerIndex/GetDataID/GetParameter;
   без фиксированных номеров слоёв и выбора по имени BaseColor.
4. Пути разрешаются штатным GenerateTexturePath с контекстом исходного документа.
   Для найденного ресурса хранится абсолютный URL; пропавший/asset URL остаётся
   ссылкой в коллекции. Отсутствующий required bitmap не превращается в успешный
   материал без карт: возможна только явно отмеченная images-only копия.
5. Штатные Normal/Multiply color blend через уже имеющийся Color Adjust;
   native bitmap profile, nearest/linear, tangent normal Green flip, Alpha/A.
   Экспортёрские scale/offset не применяются повторно к native replacement.
6. Перед commit — создание неподключённых Image Texture для ещё не представленных
   URL. Фактический authored filename проверяется через DEFAULTVALUE (без ожидания
   синтезированного PortValue), отсутствие выходного порта/цепочки — ошибка публикации.
7. Если exporter отказал или strict не разрешает шейдинг, но изображения найдены:
   создаётся отдельная `[images only]` копия с неподключёнными картами. **Она никогда
   не переназначает Material Tag и не добавляет default-граф в исходный материал**,
   даже если выбран Add Space. Отчёт явно сообщает этот fallback.
8. Analyze показывает source/export image inventory и целевые входы. Изображение
   в неизвестном native Reflectance слоте сохраняется loose, а не угадывается.
   Ошибка inventory SDK видна в отчёте; полнота стороннего provider не предполагается.

## Готовые решения и границы

`E:/YandexDisk/COLLECTION/C4D_Script_4/AR_Scripts_1.72`: просмотрены AR_MatRSLegacy,
AR_MatMerge, AR_ExportMat. Это legacy RS creation/операции назначений и сохранение
материалов; ExportMat прямо предупреждает, что не собирает текстуры. Их код не
копировался и не выполнялся. Копия 1.78 в MatConverters содержит NodeTexToMat/PSR:
это создание/управление RS texture nodes, не универсальный современный конвертер.

В `E:/VIBECODE/MatConverters` повторно изучены renderEngine/TexToMatO (typed file
ports, GetAllAssetsNew/owner/nodePath/nodeSpace), DazToC4D (diffuse Reflectance с
выключенным Color), Maxon examples и прежний AUDIT. Используются публичные SDK API,
уже имеющиеся B/C assets/GraphTransaction/Undo и прежний shader translator.
Код из источников с неустановленной лицензией не скопирован.

Это сохранение ссылок и известных входов, не точная эмуляция всей Reflectance
стопки. Маски/разные lobes, сложные shader chains, Custom ICC, Add/Subtract mix,
object/world normals и часть bitmap grading требуют отдельных адаптеров.
У неизвестного или непрозрачного third-party provider полнота не может быть
доказана без host-приёмки; diagnostic не должен обещать невыданные им ресурсы.
Неактивные Take/XRef overrides, внешние зависимости внутри процедурных контейнеров,
Substance и копирование файлов не входят в этот срез. Неподключённые ноды не
передаются в Cycles, пока не подключены к поддержанному Surface.

Исходники проверяются чтением/diff. Сборка и каждый автоматический запуск требуют
отдельного разрешения. [Ручные сценарии](../tests/manual/material-images36.md).
