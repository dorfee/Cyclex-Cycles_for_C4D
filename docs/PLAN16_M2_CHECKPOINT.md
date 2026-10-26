# PLAN-16 M2a — MaterialDesc и дельты сокетов

Дата: 2026-10-25. Исходный Build ID: `2026.10.25.20-material-m2`.
Основной план: `E:\VIBECODE\plans\PLAN-16-materials-tags.md`.
Это ограниченный законченный срез исходников, **не подтверждение сборки/приёмки M2**.

Установлена прежняя рабочая r7 (`2026.10.25.18-selection-r7`). M1 и M2a не собирались
и не устанавливались. Тесты, рендеры и Cinema не запускались. Перед конкретной
сборкой и перед запуском тестов требуется отдельное разрешение пользователя.
Автоматические визуальные проверки не выполнять: пиксели оценивает пользователь.

## Что подготовлено

1. `shared/material_graph_wire.h`: MaterialDesc v1, capability `1 << 14` (16384).
   Граф Surface содержит локальные ID, типы, связи и хэш структуры без значений.
   Allowlist: готовые Cycles Principled, Diffuse, Emission, AddClosure, Color, Value.
   Текстуры, Context, Volume/Displacement в эту версию не входят.
2. Значение сокета — отдельное абсолютное поле `(material ID, node ID, socket ID)`
   с хэшем структуры и типом Float/Color3. Правка одного значения не отправляет
   граф, UV или вершины. Emission сохраняет прежнюю семантику color × strength
   на стороне проверенного экспорта, с силой 1 в worker; цвет повторно не конвертируется.
3. IPR `MaterialFields` использует прежний `MaterialSlot`/`WriteMaterial` как
   адаптер существующего Principled и native uniform diffuse/emission к MaterialDesc.
   Старые поля 1–9 в новых IPR-пакетах не дублируются. Отдельный offline snapshot
   остаётся прежним. Новый worker также принимает старый incremental клиент без
   MaterialDesc capability и нормализует его старые поля в тот же внутренний граф.
4. Decoder проверяет версию, bounds, типы, конечность, диапазоны, уникальность,
   канонический порядок, DAG, достижимость Surface, несовместимые связи и capability.
   После применения всей транзакции проверяется поколение каждого входящего сокета;
   порядок операций не влияет. Candidate model/epoch/base/ACK-барьер сохранены.
5. Mailbox не отправляет сокеты, оставшиеся от другой структуры/удалённого материала.
   Latest-wins и независимые ключи сохраняют параллельные правки. Неактивные поля
   прежних поколений могут оставаться в COW/slot storage; они не являются активными
   параметрами графа. Это позволяет корректно вернуться к ранее использованной структуре.
6. Worker сохраняет канонический **не finalized** ShaderGraph. Смена структуры
   пересоздаёт только этот канонический граф; скаляр меняет его существующий сокет.
   Cycles получает отдельную render-копию изменённого материала через готовые
   `ShaderNode::clone`/`ShaderGraph::connect`, по принципу upstream `copy_nodes`.
   Это необходимо: `ShaderGraph::finalize` оптимизирует граф, после него изменение
   запрещено и указатели на оптимизированные узлы могут стать невалидными.
   Повторная компиляция изменённого материала допустима. Shader ID и привязки
   мешей остаются теми же; камера пропускает материал по immutable COW полям.
7. Validate Scene State читает реальные типы/значения/связи канонического графа,
   Surface и существование Shader в сцене. Дополнительно сверяется хэш значений,
   прочитанных из фактически переданной render-копии до оптимизации. Оптимизированная
   топология Cycles намеренно не сравнивается с авторской: constant folding допустим.
8. Добавлены счётчики `materialStructures`, `materialSocketUpdates`. Worker trace
   пишет `material_graphs_changed` и `material_sockets_changed` с числом изменений
   за ревизию в числовой колонке `samples` (здесь это счётчик, не число сэмплов).
   У камеры обе величины должны быть 0; у правки Roughness — 0 и 1. Подготовлены
   исходники проверок в существующем `scene_delta_tests.cpp`; их не запускали.
   Попутно `ValidScalar` отклоняет неизвестное поле с нулевой длиной до чтения float.

## Формат v1 (little endian)

Material field 10 — структура, header 24 bytes:

| Offset | Значение |
| --- | --- |
| 0 | version u32 = 1 |
| 4 | node_count u32, 1–64 |
| 8 | link_count u32, 0–128 |
| 12 | Surface source node ID u32 |
| 16 | structure hash u64, FNV над header[0..16) и records |

Затем nodes по возрастанию ID: `(ID u32, type u32)`, ID 1–255.
Links: `(from ID u32, output ordinal u32 = 0, to ID u32, input socket u32)`;
порядок по `(to ID, input socket)`. Единственный выход каждого типа фиксирован
таблицей allowlist; неявного преобразования типов нет.

Поле сокета: `256 + node ID × 32 + socket ID` (16-bit field, socket 1–31).
Payload: `structure hash u64`, `value type u32` (1 Float, 2 Color3), `reserved u32 = 0`,
затем 4/12 bytes Float32. Socket ID принадлежат Cinecycles; имена backend проверены
по закреплённому Cycles, произвольных строк/указателей в payload нет.

Principled: 1 Base Color, 2 Emission Color, 3 Roughness, 4 Metallic, 5 IOR,
6 Specular IOR Level, 7 Transmission Weight, 8 Alpha, 9 Emission Strength.
Diffuse: 1 Color. Emission: 1 Color, 2 Strength. AddClosure: closure inputs 1/2.
Color/Value: stored parameter 1 Value, с готовым Color/Value output.

## Границы и продолжение

- Полный обход произвольного C4D-графа ещё не реализован: эффективные Color/Value
  продолжают читаться старым SDK-путём и передаются как значения Principled.
  Поддержка Color/Value в worker — инфраструктура, а не новые доступные UI-ассеты.
- Новый интерфейс/ноды не добавлялись. UV Context остаётся отдельными типизированными
  метаданными, общий/локальный контекст согласован планом; в обычный Vector его не сводить.
- Image Texture, colorspace, paths, Normal/Bump и placeholders неподдержанных узлов
  ещё предстоят. Существующая ошибка на неподдержанном varying shader не устранена
  этим срезом. M2 целиком завершённым не считать.
- Приемка новых исходников не выполнена. Нет доказательства сохранения пикселей
  или быстродействия в Cinema; есть чтение API и ручной просмотр diff.
- Следующий срез исходников: M4a — стабильная привязка Material Tag/Selection к UVW
  справа/первой карте, без пересылки позиций. Затем M5 + базовый M6: Image Texture
  и типизированный общий/локальный UV Context, с расширением MaterialDesc и обходом
  C4D-графа. M3 Object Tag можно вести независимо.

## Отложенные проверки после отдельного разрешения

Сборка plugin+worker одной версии (смешанные пакеты не устанавливать).
Один согласованный запуск unit-проверок: negotiation, malformed graphs/values,
stale generations, one-socket update, independent burst через ACK, возврат
Principled → diffuse → Principled, дельты против полного состояния.
Worker/host-проверки позднее: фактический socket update без geometry upload,
канонический граф без use-after-finalize, единичный material compile и старый offline.

## Восстановление

Предыдущие исходники и SHA256: `E:\Documents\ChatGPT\EXE\work\plan16-m2-materials\original`
и `original-hashes.json`; подготовленные — в соседней `prepared`.
Ранее M1: `E:\Documents\ChatGPT\EXE\work\plan16-m1-uv`.
Установленные DLL/worker не тронуты. Файлы Cinema, SDK и upstream не менялись.
