# IPR: действующие контракты и приёмка PLAN-15

В исходниках есть persistent worker, progressive frames, mailbox, camera/object/
material/light/mesh deltas, cancellation, ACK/epoch/revision и независимое сравнение
с полным capture. Это не закрывает P0/производительность. [Проблемы](../issues/stability.md).

## Сохранить
- Последнее актуальное состояние побеждает; ACK только после применения worker.
  Stale epoch/base/пакеты/кадры не принимаются. Reload — явное восстановление.
- Repeat Draw не создаёт scene_revision; settle меняет render_revision.
  Matrix-only правка не отправляет vertices и не обновляет mesh topology.
- SDK scene read вне Draw; owned buffers и bounded capture/display; Timer работает
  при отсутствии Draw. Не запускать симуляцию/ExecutePasses ради observer.
- Источник камеры по умолчанию Render View; Stage только в явном Final Camera.
- Нормали/UV/selection/material slots и отрицательный/nonuniform scale сохраняются.

## Что измерить и проверить отдельно
- Во время drag до отпускания мыши проходят poll → delta → reset → новый frame →
  bitmap commit → Draw. Как минимум два новых camera кадра за 2s удержания —
  минимальный критерий первого интерактивного сценария, не обещание скорости.
- На лёгкой тёплой сцене цели: observation→SceneApplied ACK P95 <=150ms,
  raw frame→Draw P95 <=150ms; ориентир >=5 новых кадров/s. Superseded/no-ACK
  поколения не удалять из статистики; cold/settle/recovery учитывать отдельно.
- Burst/перекрывающиеся ranges/структурные правки, Undo/Redo, скрытые generated
  caches, смена документа, Stop/Reload/разрыв IPC. Не терять изменения до ACK.
- Дельты дают одинаковую нормализованную сцену с независимым full capture.
- Нагрузка capture/OCIO/display на 100ms, память/VRAM и хвосты ожиданий. Нельзя
  доказывать отзывчивость Process.Responding или повторным показом старого frame.

CPU/OptiX и host сценарии запускаются только после конкретной команды;
сохранять trace/frames даже при провале. P0 имеет приоритет перед FPS.
