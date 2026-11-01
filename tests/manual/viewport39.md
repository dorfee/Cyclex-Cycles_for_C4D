# .39 — ручная приёмка нормалей, Layer Mask и viewport

**NOT RUN.** Это подготовленные сценарии, не результаты. Сборка и каждый
автоматический/host/UI/render-запуск требуют отдельного разрешения пользователя.
Визуальную проверку выполняет пользователь после установки кандидата.

1. Сохранить рабочую .38.1 перед отдельно разрешённой установкой. Проверить
   renderer, B/C, Image/UV/Normal assets; путь `plugins/Cinecycles/` без второго уровня.
2. Одинаковая геометрия и один простой материал у двух Porsche: сравнить flat,
   Phong smooth, angle-limited Phong, Normal-only (flat), Normal+Phong (авторские
   normals). Затем edge breaks, смена угла, удаление/Undo обоих тегов без Reload.
   Проверить также nonuniform/mirrored transform и нормали деформированного cache.
3. Отдельно разрешённый прежний NormalsRegression — 30 случаев. Не запускать
   вместе со сборкой автоматически. После разрешения записать фактический результат.
4. `EXT_Carpaint_Inst.1`: одинаковые источники для automatic native и новой
   конвертации B/C; Layer Mask conductor 0/0.5/1, mask texture, Mix/Amount.
   Feedback объясняет PBR approximation. Сравнивать нормали только с одинаковыми
   material parameters, не со старой images-only копией.
5. В B и C подключить асимметричный F/checker в Base Color; сверить ориентацию
   с native material и IPR, UV Context offset/negative scale/rotation/tiling,
   локальное override, repeat/clip/extend/mirror, closest/linear.
6. По очереди добавить Roughness/IOR/Metallic/Alpha/Emission/Transmission;
   у цветовой и data-карты проверить gamma. Base Color alpha без связи в Opacity
   не должен сам вырезать поверхность. Alpha output и Coverage различаются.
7. Tangent Normal OpenGL/DirectX, strength 0/1; влияние на diffuse/specular.
   Normal→Bump сохраняет normal, height-only bump имеет документированный fallback.
   Сопоставить нормаль текстуры с геометрическим Normal Tag как разные механизмы.
8. Mix/ColorAdjust/MaskMultiply, RGB/value; solo Image/Normal/ColorAdjust.
   SDK constant Color/Math тоже меняет материал; пустой Image оставляет константу.
   Неизвестный varying node, named UV и spatial projection дают локальный fallback.
9. Empty/missing/relinked file, absolute/relative/asset URL, один файл для
   color/data, 4K/8K sources и отмена. Неподдержанный Normal не скрывает Base Color.
   Проверить замену файла при том же пути с refresh и повторный неизменённый Draw.
10. Во время запроса viewport: Undo/Redo, удалить материал/объект, переключить
    документ, закрыть Preview. Не должно быть доступа к освобождённому graph/doc.
    Отметить задержку отмены, progressive texture resolution и потребление памяти.
11. Стандартные UV tools, Material Tag UV projection, selection, overlays,
    manipulators и native viewport shading остаются рабочими. Наличие текстур не
    означает поддержку C4D Layers/Tile Off либо полное совпадение с Cycles.
12. Повторить relevant пункты в C4D2026.3 и 2027. При проблеме viewport проверить
    fallback с `CINECYCLES_VIEWPORT_TEXTURES=0` в новом запуске Cinema.

Для каждого пункта записать build ID, C4D version, сцену, действия, фактический
результат и ограничения. Непроверенное остаётся TODO, а не PASS.
