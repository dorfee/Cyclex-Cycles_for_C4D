# V0 — отдельный ручной запуск после сборки

Это инструкция, не разрешение и не отчёт PASS. Агент ничего отсюда не запускал.

1. Сохранить рабочие сцены самим пользователем. Использовать копии Untitled3 RS
   и Untitled4 Cinecycles с Hydrangea; записать фактический build ID.
2. В Cinecycles открыть Feedback, выполнить Viewport Diagnostics V0. Проверить
   begin/inventory/space/material: CC отсутствует, RS graph/end доступны; документ
   и source graph не изменились, нового Undo/материала/графа нет.
3. В течение60с обычным действием пользователя вызвать отображение материала.
   Команда сама redraw/evaluation/IPR не вызывает. Выполнить её повторно, чтобы
   получить summary раньше. При0 вызовов записать «не наблюдалось», не «нет exchange».
4. Повторить на существующем B/C в отдельной копии: параметры channel constant /
   textured, provider request→decode→output, ошибка/fallback адресные. Ничего
   автоматически не создавать ради сравнения. Захват выключается через60с.
5. Проверить переключение документов и окончание наблюдения: названия owner
   относятся к исходному материалу, неизвестный owner остаётся неизвестным.
6. Закрыть test doc во время штатного user-requested обновления: журнал не должен
   удерживать сцену. Не завершать потоки/освобождать ресурсы насильно.
7. Экспортировать JSONL кнопкой Feedback. Исходные RS callbacks V0 не перехватывает;
   никакого вывода о RS provider portability до отдельного V1 не делать.

V1 (отдельное разрешение): registered RS class через GetNodeSpaceData, Initialize
с RS graph/end/solo, параметры/color+alpha/roughness/normal, provider request и
полный asynchronous lifetime/cancel/graph edit/Undo/document close; проверить
публичное подключение без graph mutation. Update(false,true) и observer invalidation
также не считать доказанными заранее. Результат определяет необходимость V2.

Нагрузка (ещё один отдельный запуск):50 материалов ×4 карты4K, shared/unique;
одинаковые viewport/device/resolution/cache conditions, V0 выключена. Cold time,
material update latency, median/p95 frame, private memory baseline/peak/settled,
10 циклов и освобождение document resources. Для direct delegate overhead p95
<=max(2ms,20% RS baseline); memory plateau обязателен. Результаты не получены.
