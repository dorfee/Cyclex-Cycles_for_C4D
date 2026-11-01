# .40 — scene tolerance / light skip, NOT RUN

Сборка и каждый автоматический/host/render-запуск требуют отдельного разрешения.
Визуальную приёмку выполняет пользователь; этот список ещё не выполнен.

1. `Downtown_Office_rs.c4d`: Start IPR; Mesh-source Retro03 получает адресное
   Warning light.unsupported, capture завершается, есть handshake и первый кадр.
2. Поддержанный Rectangle/Disc/Omni → неподдержанный Area Mesh/Sphere/Spot →
   поддержанный: исчезает только этот источник, возвращается без Reload, old
   warning resolved, стабильный entity ID получает полный record при восстановлении.
3. Повторить в generated cache/Cloner/обоих Symmetry, удалить и Undo источник.
   Проверить отсутствие дублированного прототипа, повторов предупреждения и
   экспорта неизменённых вершин. При отсутствии работающих lights — camera auto-light.
4. При движении камеры/Draw новый отказ ждёт безопасный observer; нет GetName/
   Feedback/создания сущностей в Draw, повторный неизменённый Draw не даёт revision.
5. Намеренно неверная камера/путь worker/невалидные данные: Error Feedback
   содержит причину и stage, worker не остаётся awaiting handshake после отказа,
   кнопка Start доступна. Не провоцировать OOM или повреждение памяти ради теста.
6. Relative/absolute/asset image: source identity сохраняется при resolver/cache;
   подключённая карта — connected, pending — loading, missing — missing, loose
   или выкинутая Finish — unused. Loose не декодируются и не отправляются worker.
7. Дельты supported/skip/restore сравнить независимым Validate Scene State
   только после разрешения конкретного запуска. Геометрия посторонних объектов
   и матрицы/сокеты материала не должны меняться при пропуске одного light.
8. Записать реальные build IDs, C4D version, действия, кадр/лог, latency и ошибки.
   Сборка exit0 и этот checklist не означают host PASS.
