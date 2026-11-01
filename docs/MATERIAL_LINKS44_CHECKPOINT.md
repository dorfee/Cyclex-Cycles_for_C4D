# .44 — сохранение связанных изображений и кандидат V1a

## Уточнение приоритетов пользователя после .44

RS-only viewport при выбранном Cycles больше не является целью. V1a-команда
остаётся установленной исторической диагностикой, но её запуск/развитие и
bridge для этой цели сняты. Приоритет — немедленная загрузка собственных CC
текстур, IPR цвет/UV и CUDA стабильность. [Актуальная очередь](CUDA44_PRIORITIES_2026_10_31.md).

**Статус 2026-10-31:** .44 DLL собрана и установлена по отдельной команде.
Plugin `2026.10.31.44-material-links-v1a`, Release exit0, попыток 2.
Прежний worker/протокол/MaterialDesc/B-C asset/port IDs сохранены; заменена1 DLL,
.43 сохранена для отката. Тесты/host/IPR/V1a не запускались; визуальное исправление
viewport/IPR ещё не подтверждено. [Отчёт установки](BUILD_2026_10_31_44.md).

## Установленная причина потери связей

MCP session60382b1e435f, текущий Untitled 2 после пользовательской конвертации:
9 flower/leaf материалов содержат6/7 Image в CC-графе и0 связанных Surface входов
(UV Context не считается шейдингом). Все9 RS Surface подключены через Sprite.
Оставшиеся3 branch/trunk имеют прямой OpenPBR и связанные Base Color, Roughness,
Normal в CC-графе. Исходные RS-графы сохранились внутри тех же материалов.
[Снимок чтения](diagnostics/hydrangea-converted-20261031.json).

У bl_04 реальная цепочка Output <- Sprite.input <- RaySwitch.cameracolor <-
OpenPBR. Раньше AuditRsGraph принимал только непосредственный Standard/OpenPBR;
SDK fallback оставлял изображения инвентарём без используемых связей. Этот
пропуск объясняет потерю проводов при конвертации. Все причины визуальной
темноты и полноценный RS BRDF этим не считаются установленными/исправленными.

Чтением публичного GetBaseListForNode/GetDescription подтверждён Sprite mode:
graph=1, native selected=1001 `From Alpha`; cycle1000 `From Color Intensity`,
1001 `From Alpha`. GetDescIDForNodePort напрямую вернул ValueError; используемый
reader не вызывает этот тяжёлый диагностический путь. Native/graph enum IDs
не смешиваются: reader читает graph0/1. Настройки/графы не изменялись.

## Что изменено в общем reader и конвертере

- Известные Surface wrappers проходят по объявленным связям. Sprite.input
  приводит к Standard/OpenPBR; RaySwitch.cameracolor — основной camera/front
  источник. Циклы и глубина ограничены. Публичные ID проверены в реальном графе
  и AddSprite локального DunHouGo renderEngine, без исполнения его кода.
- Неизвестный промежуточный узел/классический shader с единственным связанным
  входом проходит этот вход с адресным Warning. Реальный граф может зависеть
  от констант/состояния узла: это **приближение**, не вычисление операции.
  В B/C остаётся существующий Color Adjust identity, подписанный `[Approx]`
  с исходным путём. Получается Image -> подписанный пропуск -> целевой порт.
- Известные Filter/Colorizer/correction/ramp/curves также оставляют подписанный
  пропуск, а не исчезают из редактируемой цепочки.
- Несколько неизвестных входов не выбирают первую картинку. Каждая доступная
  цепочка сохраняется отдельно: Image -> промежуточные поддержанные/подписанные
  узлы -> `[Retained -> исходный путь / целевой слот]`. Корень остаётся
  неподключённым к Surface. Сохраняются отброшенные Layer/Fusion ветви и связи
  неподдержанных RS Color Layer режимов. Это не универсальная копия произвольного
  foreign graph; циклы/лимиты/неподдержанные Surface остаются в оригинале/инвентаре.
- У Ray Switch связанные альтернативные прямые Standard/OpenPBR входы (включая
  back) читаются тем же reader и сохраняются такими цепочками. **В рендере пока
  используется front для всех лучей**. Настоящие front/back/ray switches ещё TODO;
  неподдержанные alternate-closures не объявляются переведёнными.
- Sprite.tex0 передаётся в Alpha, учитывает выбор RGB/Alpha и repeats. Stencil
  shader проходит имеющийся expression reader. **Hard cutoff заменён явно
  диагностируемым continuous opacity approximation**; без нового протокола нет
  Math/Backfacing. Порог выводится в Warning, gamma!=1 отмечается, named UV
  сохраняется цепочкой для правки без ложного подключения к первому UV.
  RS обход cutout без trace-depth ограничения не воспроизводится.
- Retained-цепочки существуют только для редактирования. Portable IPR начинает
  граф с material fields: неиспользуемые изображения не отправляются worker и
  не загружаются ради сохранения связей. Главная Surface/маска создаётся до
  bounded alternate recovery; ошибка лимита восстановления не затирает основной
  шейдер. Ошибки памяти не замалчиваются. Строгий режим сохраняет прежнюю семантику
  images-only — его нужно выключить для частичного PBR.

## Уже конвертированные карточки

Новая явная опция конвертера **Reconvert retained source into new copies; keep
existing Cycles graphs**. По умолчанию выключена. С Result `Copies + reassign`
или `Copies only` читает сохранённый RS/foreign source и создаёт новые B/C.
Старые CC/RS графы сохраняются, переназначение использует прежний один Undo.
При Result `graph inside source` существующий CC-граф по-прежнему пропускается.
Если foreign source не сохранился, нужен исходный материал/backup; новая опция
не угадывает утраченные связи. Нынешние материалы автоматически не переписаны.

## Вьюпорт: подготовлен только V1a

Опциональная команда `RS Viewport Probe V1a`, ID1987654357, главное Cinecycles
и Material Manager. Берёт выбранный RS-material, создаёт detached material/doc
copy, публично получает зарегистрированный RS MATERIALEXCHANGECLASS, вызывает
Create/Initialize/GetMaterialParameters/ConfigureTextureProviderRequest.
Записывает параметры, constant/textured и provider factory ID в Feedback.
Request/exchange/graph освобождаются до удаления detached owner. Нет jobs,
provider instantiation/ComputeIteration, bridge, регистрации чужого пространства,
изменения active-space/рендерера/исходного документа и запуска IPR.

V1a не является полным V1. Копия не воспроизводит весь контекст исходного
документа (color management/repositories/scene references), поэтому её отказ
не доказывает непереносимость RS. Успех не доказывает pixels или подключение
к viewport при Cinecycles. Следом нужны отдельно разрешённые provider execution,
updates/Undo/cancel/document-close и нагрузка. Массовый bridge ещё запрещён.

## Не выполненная приёмка

1. После отдельной сборки: Analyze/Convert Hydrangea из RS, затем reconvert
   нынешних CC+RS карточек в copies. Проверить цвета/листья, normal, alpha,
   обратную сторону с учётом явно ограниченного front-only результата.
2. Один Image через два неизвестных одновходных узла -> Base Color: провода
   и подписи сохранены. Два входа -> отдельные recovery chains, без ложного
   выбора. Filter/Colorizer/Layer/Fusion, unsupported Color Layer и normal wrappers.
3. Отсутствующие изображения, цикл и лимит: адресные предупреждения; main
   Surface сохраняется. Strict images-only остаётся отдельной политикой.
4. Undo/Redo восстанавливает назначения/копии, исходные графы не меняются;
   reconvert не перезаписывает существующий CC. Reader/converter общие.
5. Loose/retained Image отсутствуют в worker, изменения материала не высылают
   вершины. Это пока source review, не runtime PASS.
6. Отдельно разрешённый V1a на одной выбранной тестовой копии, затем полный
   V1 lifecycle/provider/viewport-attachment. V0 B/C-контроль тоже ещё не выполнен.

Проверено только чтением исходников/MCP и diff/whitespace. Компиляция, runtime,
полная поддержка Sprite/RaySwitch и viewport восстановление не заявляются.
