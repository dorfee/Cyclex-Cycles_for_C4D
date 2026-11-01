# Render Settings / Picture Viewer / Team Render — .46 source checkpoint

Дата: 2026-10-31. Исходники .46 собраны и установлены по команде пользователя.
Plugin/worker Release завершились с exit 0; DLL, worker и ресурсы сверены по SHA-256.
**Автоматические проверки, Cinema/worker, Picture Viewer, IPR и Team Render не запускались. Ни один новый путь не имеет статуса host PASS.**
[Отчёт сборки/установки и откат](BUILD_2026_10_31_46.md).

## Подготовленный код

- Нормализованные профили IPR/Final, 54 поля ядра; defaults новых узлов:
  IPR 1024, Final 4096, OptiX. Device и интерактивное качество хранятся в том же
  документе, быстрые контролы Preview больше не образуют отдельный профиль.
- Новая динамическая Description поверх малого `vpcinecycles` resource; ошибка
  загрузки ресурса диагностируется. **Причина прежней пустой страницы не доказана
  запуском**; новая Description тоже требует просмотра в host.
- SDK disk level 1 / marker 1 отличает .45: legacy IPR получает прежние эффективные
  32 samples/full scale, Final samples/device сохраняются. Старые отключённые
  `CC_FUTURE_*` значения не активируются. Порты/asset IDs материалов не менялись.
- Settings entity fields 2 (versioned settings) и 3 (versioned job/window),
  capabilities bits 27/28/29; envelope protocol 1, MaterialDesc 6 сохранены.
  Обновление параметров не добавляет геометрию в IPC. Изменения SceneParams
  пересоздают Session после завершения предыдущей работы.
- Финал использует один `IncrementalScene` как однократный capture без mailbox,
  observer, ExecutePasses, StopAllThreads или normals self-test. Читается render
  document Cinema; незавершённые assets ждут в отдельных main-thread slices,
  pinned cache entries удерживаются до окончания worker.
- Native VideoPost SkipRenderProcess -> INNER/open -> SetLine. Есть прогрессивный
  кадр, RGBA/RGB + alpha buffer, progress/sample/time, TestBreak по строкам,
  first-frame/capture timings, source plugin и actual worker identities.
- Final/IPR exclusion в процессе Cinema: финал сначала дренирует Preview,
  повторный Final/Start IPR не создаёт второй worker. Автовозобновления IPR нет.
- Незаблокированная Advanced Render использует SDK DescriptionCustomGui с тем же
  BaseVideoPost. Кнопки вызывают native PV / native Team Render; Save/нумерация
  остаются в Cinema. Неверно выбранный renderer не меняется и не запускается
  под видом Cycles. Собственного image writer/AOV exporter нет.
- NET flag + server callbacks; animation использует штатное распределение кадров.
  Single-frame: 256px области, явные task/attempt/job/frame/settings identities,
  lease/heartbeat, повторная выдача, идемпотентная сборка. На клиенте сохраняется
  worker/scene между областями; отправляются job deltas без повторной геометрии.
  Сервер пишет именно предоставленный SDK frameBmp. GPU teardown подтверждается
  client leave; закрытые/просроченные клиенты учитываются отдельно.
- Private albedo/normal передаются форматом FrameReady 2 (RGBA + 3 + 3 floats),
  capability bit 30. Собранный кадр денойзится публичными Cycles Denoiser/
  RenderBuffers через command 20, без пользовательских auxiliary output passes.
- MSG_GETALLASSETS использует существующий inventory, включая наши графы.
  Недоступные клиенту файлы запрашиваются через NetRenderGetAssetFromServer на
  SDK IO queue. Сам inventory не загружает изображения.
- Общая проверка `core/render_capabilities.h` не подменяет режим. Snapshot CPU/
  OptiX availability проверяется worker до отправки сцены; разные совместимые
  build IDs допустимы, разные pinned cores/capabilities диагностируются.
- CUDA report теперь можно записать до join из синхронизированного кэша, без GPU
  запросов watchdog. Нормальное завершение тоже сохраняет lifecycle/VRAM snapshot.
  Cycles Progress пишет переходы стадий и total/render/non-render time в CSV.

## Ограничения, которые нельзя скрывать

1. Stereo, user Multi-Pass, motion subframes/fields, OIDN и новые geometry/volume/
   guiding pipelines не реализованы. Ошибка относится к запрошенному заданию,
   регистрация Team Render остаётся доступной для остальных сценариев.
2. Frame-wide Time Limit для distributed single-frame пока не реализован:
   положительное значение отклоняется явно. PV и animation поддерживают его
   через SessionParams.time_limit. Это остаётся открытой задачей полного плана.
3. NET denoise input ограничен существующими 256 MiB: `24 + pixels*40` + envelope.
   Для большего вывода пользователь должен явно выключить денойз или уменьшить
   размер. Нового неограниченного IPC обхода нет.
4. Contract VPBuffer premultiplied/straight **UNVERIFIED**. RGB конвертируется с
   сохранением ассоциации; Save Straight Alpha не применяется второй раз внутри
   плагина. Без PNG/EXR edge acceptance выпуск блокируется.
5. Native Region border inclusivity, net custom-message dispatch и frameBmp/alpha
   assembly требуют проверки по реальному host SDK, не только чтения заголовков.
6. Main-thread synchronous entry отклоняется; не обслуживаемая main queue имеет
   bounded wait/cancel. Headless Team Render Client — отдельная приёмка; scripts,
   CLI и Render Queue не объявлены поддержанными.
7. Новый сетевой callback/peer cleanup не доказывает устранение прежнего host
   crash tool_system/Asset Browser и прежнего CUDA wait hang .45.

## Проверено в этой работе

Только чтение исходников, SDK/референсов и diff. Исправлены найденные чтением
ошибки: отделение final от persistent handshake, CopyFrom API, DestroyWindow
signature, lifetime capture/assets/OCIO, server destination bitmap, callback
revision capture, backend capability checks и integer Description bounds.
Это **не** компиляция, unit PASS или host PASS.

## Следующий допуск

Сначала отдельная команда на конкретную сборку plugin + worker .46. Затем
отдельные команды на wire tests, CPU/PV, OptiX/PV и минимум двухмашинный Team
Render. Установка — отдельная команда с резервированием текущих DLL/worker/res
и сохранением плоского `plugins/Cinecycles`, без вложенного второго Cinecycles.
Матрица: RENDER46_COMPATIBILITY.json. Приёмка: tests/manual/render46.md.


### Завершение сверки исходников

Добавлены native Team PV command presence guard (300002144), защита от запуска
чужого выбранного renderer, общий final/IPR activity gate и main-queue dispatch
сбора assets вне Draw. Progress/cancel callbacks копируют revision по значению;
последний denoise Session освобождается до after-memory snapshot. Эти изменения
также имеют только source-review статус. Проверочные программы не выполнялись.

Последняя сверка чтением: legacy disk marker, scalar/version/crop guards, public
SDK signatures и source routing просмотрены. Compilation/runtime evidence отсутствует.
