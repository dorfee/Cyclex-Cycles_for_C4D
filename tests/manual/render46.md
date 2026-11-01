# .46 — подготовленная приёмка (не запускалась)

Каждый конкретный build/test/host/render run требует отдельной команды пользователя.
Сначала собрать candidate в staging, не заменяя .45. Затем сохранить текущую рабочую
DLL, worker и res перед отдельно разрешённой установкой.

## 1. Источник и wire

- Подготовленный `render_settings_tests`: версии/размеры, roundtrip всех полей,
  NaN, fractional integer, subset overflow, crop bounds/overflow, frame limit.
- Перепроверить Settings/Job capabilities, несовместимый worker до отправки сцены;
  совместимые разные plugin/worker build IDs должны приниматься.
- Матрица не меняет implemented_unverified на verified по успеху компиляции.

## 2. UI / миграция

- C4D 2026.3 и 2027.0: страница renderer не пуста, resource failure адресный.
- Новая сцена: 1024/4096/OptiX; старая .45: реальные старые Final значения,
  IPR 32/full; отключённые future значения не влияют на worker.
- Save/reopen, clone, Undo/Redo, switch document: новые/старые профили стабильны.
- Preview -> Render Settings и обратное: samples/device/scale/motion quality,
  выбранный документ, нет скрытых overrides/новых ревизий от повторного Draw.
- Advanced dock/undock, close/reopen, document destruction; редактируется тот же
  BaseVideoPost. При выбранном RS собственная кнопка не запускает RS как Cycles.

## 3. Локальный PV — отдельно CPU и OptiX

- Полный кадр и прямоугольный Region с контрастной сеткой по всем границам,
  non-square pixel aspect, lens shift, Stage и scene/hidden RS Camera.
- Сравнить normalised material/mesh/light/camera с IPR; менять camera/material/
  settings и проверить сохранение неизменённой геометрии в исходящей передаче.
- Sampling/adaptive/min samples/time limit, bounces/clamp/film/filter/threads/
  tile/texture options дают ожидаемое изменение; нет неработающих enabled полей.
- Combined с denoise, внутренние albedo/normal не видны среди Output passes.
- Полупрозрачные края на контрастном фоне: PNG и EXR, Straight Alpha OFF/ON,
  обычный workflow и OCIO. Сравнить raw buffer, PV и Cinema Save: ни двойного
  alpha divide, ни halos, ни второго display transform.
- Три кадра с меняющимися camera/material/geometry; Cinema сохраняет имена,
  диапазон, формат/битность. Записать per-frame capture/start/compile/BVH overhead.
- Позитивный time limit: успешное завершение с реальными samples, не USERBREAK.

## 4. Team Render — минимум два хоста

- Установить согласованные plugin/worker/res на обоих клиентах; worker folder
  каждого клиента локальный. GUI master и headless client проверяются раздельно.
- Animation: распределение разных кадров, native save и нумерация, geometry/
  material/camera animation, relative/file/asset textures без общего диска.
- Single-frame: разные assigned regions, повторное использование worker/session,
  неизменённая геометрия не отправляется заново на каждый tile. Частичные кадры
  в PV, правильные orientation/Region/pixel coordinates, отсутствие швов.
- Denoise только после полной сборки; поддержать Color, Color+Albedo,
  Color+Albedo+Normal, проверить alpha/HDR. Auxiliary passes не пользовательские.
- Повторить один Submit, доставить старый attempt/frame/job, отключить клиента,
  задержать kernel startup/heartbeat, отменить и закрыть master/client: нет двойной
  сборки, неполный кадр не становится successful, late callbacks безопасны.
- Несовместимый worker/core/device: адресная ошибка до отправки его сцены.
- Time Limit >0 single-frame и слишком большой denoise input: явная ошибка
  только этого запроса; после явного изменения соответствующего параметра
  supported Team Render запускается. Никакого автоматического mono/Combined fallback.

## 5. Стабильность и выпуск

- Stop IPR -> Final: старый process/threads завершены до запуска final worker.
  Start IPR во время финала не создаёт второй worker; автоresume отсутствует.
- Два финала подряд: процессы и GPU allocations освобождены; device-wide VRAM
  snapshots записаны с оговоркой о других GPU-процессах/driver caches.
- Cancel по строке, закрытие PV во время рендера и выход из Cinema: штатное
  поведение host, без use-after-free. Нативный crash .45 остаётся отдельной P0.
- Device error: первая причина, backend/device/driver/VRAM, последние 20 событий,
  epoch/revisions/reset/ACK. Pending wait >1 sec: cached report до join/kill,
  без CUDA вызовов watchdog и автоматического restart.
- Не обслуживаемая main queue / sync entry: ограниченная отмена/ошибка,
  не зависание. Scripts/CLI/Queue не признаются supported по случайному успеху.
- Зафиксировать результаты, версии и картинки; только затем обновить матрицу.
