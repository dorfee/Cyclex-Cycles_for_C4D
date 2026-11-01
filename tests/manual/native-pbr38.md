# Ручная приёмка .38 — ещё НЕ выполнялась

Сначала требуется отдельное разрешение на сборку общей пары plugin/worker.
Автоматические тесты также требуют отдельного разрешения. Визуальную проверку
делает пользователь; этот список не является результатом тестирования.

1. Открыть Cinecycles → Cycles Feedback Display, закрепить. Start IPR: проверить
   plugin build, отдельный worker build/exe, Cycles SHA, protocol и agreed caps.
   Старый worker: unknown и понятный отказ из-за отсутствия v6/camera capabilities.
2. Livery.2 original: Color OFF, Lambertian Layer Color bitmap, conductor/dielectric
   Reflectance и отдельная Normal. Проверить Base/Metallic/Coat, ID/причины выбора.
   Переименование metal-layer не должно менять Metallic; Fresnel должен менять.
3. В копиях Livery.2 обернуть Bitmap в Filter, Colorizer, один Layer, folder,
   сложный Layer, Fusion Normal/Base/Blend/Mask. Проверить fallback и полный путь
   в Feedback; неподдержанный режим не прячет источник и не останавливает сцену.
4. Monstera RS: Base/roughness/opacity/normal/height; Splitter → Ramp → Color Maker,
   correction bypass отмечен. Non-Color у data карт. Normal Map → Bump → Surface.
5. Сравнить automatic PBR и converter B/C в approximate mode, сохранив original.
   Native source, graph и назначения до команды Convert должны быть неизменны.
   Loose-карты присутствуют в B/C, отсутствуют среди worker image nodes/loads.
6. Coat/Sheen в обоих собственных B/C; сохранить/открыть старый граф, убедиться,
   что прежние asset/port IDs и имена не заменились. Проверить значения и текстуры.
7. Во время IPR создать/назначить материал, Add space в существующий, изменить
   nested native shader, Undo/Redo. Без Reload; неизменённые vertices/normals не идут.
   Без правок повторные Draw дают ноль новых ревизий. Validate Scene State отдельно
   только по разрешению на конкретный запуск.
8. Без scene Camera — hidden RS editor Perspective. Затем native camera и authored
   RS Camera, Render View/Active fallback и явный Stage/Final. Проверить portrait,
   landscape, pixel aspect, sensor-fit modes, shift X/Y. Ortho — адресный отказ.
9. DOF OFF/ON, f-number, focus distance и linked object/offset, движение focus object,
   circular и bladed aperture, angle/aspect. Изменение f-number не меняет exposure.
   Image bokeh/distortion/autofocus получают оговорённую диагностику.
10. Feedback: фильтры/search/copy/export/clear, повтор одной проблемы и её исправление,
    >10k сообщений, closed-panel journal, Stop/смена документа/worker refusal. Старые
    ACK/frames не влияют на новый Preview; старые записи остаются историей.

Отдельно остаётся прежняя F-матрица: V=+1 после .37, deliberate negative Tiles,
Seamless/Clip и зеркальный объект с Normal. Geometry normals здесь не менялись.
Tile Off/C4D Layers и offline не объявлять поддержанными по этой приёмке.
