# PLAN-16 — automatic PBR / classic shaders / RS Camera / Feedback

**Актуально: установлена .38.1 startup-fix.** .38 не загрузилась у пользователя;
исправлено преждевременное глобальное создание Feedback. Раскладка упрощена
до plugins/Cinecycles/. [Отчёт .38.1](BUILD_2026_10_29_38_1.md).
Сборка exit0, 22 файла сверены; загрузка в host ещё требует подтверждения.

Дата: 2026-10-29. Статус: **.38 собрана и установлена, Release exit 0/0;
22 runtime-файла сверены по SHA256, .36 сохранена для отката. Тесты, Cinema, IPR
и конвертер агентом не запускались; ручная приёмка впереди.**
[Пакет, установка, логи и откат](BUILD_2026_10_29_38.md). Основа — исходники .37,
включая UV-конвенцию, editor Perspective и material stamps.

Таблица ниже описывает реализацию; успешная компиляция теперь подтверждена для
всей пары. Отметки «требуется проверка» относятся к поведению в host/worker.

## Что подготовлено

| Область | Исходники | Подтверждение |
| --- | --- | --- |
| Dockable Cycles Feedback Display | `feedback.h/.cpp`, меню Cinecycles, кнопка Preview; severity/search/copy/export/clear; 10 000 сообщений | Только чтение кода |
| Журнал | `%TEMP%/Cinecycles-Feedback-<pid>-<tick>.jsonl`; записи независимо от открытой панели; clear очищает только вид | Запуск не выполнялся |
| Контекст | Документ, epoch, стабильный Material ID IPR, путь, Reflection Layer ID и native parameter ID; сообщения reader, конвертера, камеры, захвата и структурированные ошибки worker | Только чтение кода |
| Повторы/восстановление | Счётчик повторов; снимок активных проблем материала, отсутствующие проблемы помечаются resolved | Требуется ручная приёмка |
| Потоки | Worker копирует UTF-8 в ограниченную очередь; сообщения обрабатывает main-thread event/MessageData timer. Нет GUI/журнала/захвата графа из Draw | Только чтение путей вызова |
| Build identity | Plugin печатает собственный build ID. Worker после 8-byte HelloAck присылает отдельный BuildInfo; executable берётся из фактического пути CreateProcess | Требуется проверка пары/старого worker |
| Общий reader | Один `convert::Plan` и выражения для IPR и конвертера; runtime `Portable` строит MaterialGraphData без создания C4D материалов | Только исходники |
| Приоритет источников | Собственный Cinecycles → RS node space → classic; активное пространство редактора не влияет | Требуется host-проверка |
| Classic | Color только при enabled; верхний diffuse либо нижний glossy + верхний Coat; Metallic из Fresnel, с предупреждениями об аппроксимации | Livery.2 ещё не запускался |
| Native containers | Bitmap, Filter, Colorizer, Fusion Normal + Mask, Layer через публичный Layer Shader API; depth/cycle guards и адресные fallback | Требуются варианты Livery.2 |
| RS | Standard/OpenPBR: сохранённые порты и реальные связи; images/channels/affine math; известные correction/ramp/curves bypass; Splitter/Color Maker; Normal → Bump | Не утверждается паритет с RS |
| PBR | Base/weight, roughness, metallic, IOR, opacity luminance, transmission, HDR emission, Coat и Sheen; новые порты B/C, прежние IDs сохранены | Сборка и ручная проверка впереди |
| Изображения | Отдельный reference-only inventory; loose-файлы не разрешаются/не загружаются ради inventory; worker получает только достижимый граф; converter оставляет loose-ноды | Требуется сверка worker/Feedback |
| Наблюдение | Stamps всех source graph spaces + native shader DATA; выбранный материал первым, graph capture вне Draw; ID и ACK сохранены | Измерения responsiveness не выполнялись |
| Камера | Native/RS, включая hidden editor Perspective; публичные RS virtual FOV getters для sensor-fit; pixel aspect и film shift; focus link + offset; analytic DOF | Требуется ручная проверка |
| Camera-only wire | 108 байт вместо 56: matrix/FOV/projection, viewplane+pixel aspect+fit, DOF, lens/f-number. Native validation расширена | Unit-кейсы только подготовлены |

## Контракты и повторное использование

- MaterialDesc **v6**, feature bit22. Reader worker сохраняет v5: дополнительные
  параметры Principled получают прежние нейтральные defaults. v6 требует полного
  набора параметров. Socket 10 остаётся Normal; 11–17 — Coat/Sheen.
- Для v6 предел 255 nodes / 1024 links; v5 остаётся 64 / 128. IDs и socket stride
  не меняются. ImageManager и Cycles ShaderGraph используются прежние.
- Extended Perspective camera — capability bit23; independent BuildInfo — bit24,
  message18. Старый worker без identity показывается unknown. Отсутствие нужных
  capabilities блокирует запуск до отправки сцены; разные совместимые build IDs
  не запрещены.
- Ни экспортёр геометрии, ни Phong/corner normals/negative determinant не
  переписывались. UV (u,1-v) остаётся в границе изображения после tag/context.
- Classic/RS читаются без вычисления произвольных upstream графов. Common RS
  Standard/OpenPBR использует public stored ports/links; Material Exchange остаётся
  fallback. Неоднозначная ветвь получает константу входа, Normal — геометрическую
  нормаль. Ошибка ресурса локальна входу; pending сохраняет последний shader.
- Конвертер использует тот же reader, сохраняет выбор B/C и действий над исходником.
  Approximate mode теперь default; Strict можно включить явно. Опция filename
  reconstruction остаётся выключенной и не участвует в автоматическом IPR.
- Готовое: Maxon MaterialExport/ReflectionLayer/Layer Shader API, LuxC4D parameter
  access и screen window, Blender camera aperture, pinned Cycles nodes. Ни одна
  reference-папка, vendor-файл или установленный бинарник не менялись.

## Ограничения, которые нельзя считать исправленными по чтению кода

Внешний вид сознательно приблизительный. Процедурный/оптический Fresnel,
неподдержанные Reflectance лобы, complex Layer, grading/gradient, tint/thin-wall/
SSS и сложный Bump Blender диагностируются. Неизвестная операция не угадывается.
Нормали поддержаны в tangent space; Green flip поддержан, остальные native axis/
space операции диагностируются с возвратом к geometric normal.

В закреплённом `orscamera.h` нет публичного autofocus mode. Принята политика:
сохранённая ручная дистанция либо linked target + offset, с явным сообщением.
Image bokeh — circular fallback, distortion и RS post/exposure не переводятся.
F-number не меняет экспозицию. Если virtual RS FOV недоступен, используется
aperture/focal fallback и записывается предупреждение.

Флаг «connected» в inventory означает участие в отправляемом графе. «loading»
означает pending resolution asset/resource; это не измерение внутреннего этапа
декодирования пикселей ImageManager. Фатальные ошибки worker приходят существующим
структурированным Error IPC. Частые sample/Draw/transport события остаются в CSV.

Полные Material Tag stacks / Tile Off / Front–Back / C4D Layers, displacement,
конвертация произвольных foreign shaders и финальный offline adapter остаются
предыдущими отдельными задачами. Hydra H0 no-go сохраняется, H1 не начат.

## TODO / bugs — остаются открытыми

- [x] .38 startup: глобальный GeDialog перенесён в CommandData; .38.1 собрана и установлена.
- [ ] Пользователь подтверждает загрузку .38.1, renderer и восстановление node assets.

- [x] Общая сборка plugin + worker .38 и установка; Release exit 0/0.
  Исправлены SDK compile errors, сторонние frameworks не менялись.
- [ ] Отдельно разрешённый запуск unit: v5/v6, PBR socket ranges, extended camera,
  mailbox/model. Подготовлены исходные cases, **не запускались**.
- [ ] Livery.2: прямые Bitmap + отдельные Layer/Filter/Colorizer/Fusion варианты.
  Проверить реальные Layer order, Fresnel, shader paths и отсутствие loose в worker.
- [ ] Monstera: RS → automatic IPR и converter B/C; curves warnings, normal+height,
  opacity; получить нормализованное совпадение поддержанной части.
- [ ] Native и hidden RS Perspective: landscape/portrait/non-square pixels,
  sensor fits, знак film Y, focus link motion, offset, circular/bladed DOF.
- [ ] Новые материалы/Add, nested shader edits, Undo/Redo без Reload; camera/
  material deltas не меняют вершины; повторный Draw не даёт ревизию.
- [ ] Feedback: смена документа/Stop/refused worker, dedup/resolved, closed-panel
  JSONL, Clear/Export, old worker unknown и несовместимые capabilities.
- [ ] P0 crash .30/.33 и Preview document lifecycle остаются открытыми до ручной
  проверки на прежних сценах. Эта работа не доказывает их устранение.
- [x] Рабочая .36 сохранена; установлена общая пара .38, 22 файла проверены.

Ручные шаги: [native-pbr38.md](../tests/manual/native-pbr38.md).
Source snapshot .37: `E:/Documents/ChatGPT/EXE/work/native_pbr38/before`;
hash guards: `baseline.json` рядом сохраняет исходный чекпоинт. Последующие
compile fixes и фактически собранные source hashes записаны в build-info.json
пакета .38; published.json старого чекпоинта не описывает эти исправления.
