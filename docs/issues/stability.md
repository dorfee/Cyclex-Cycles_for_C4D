# Устойчивость: открытые проблемы и доказательства

## S1 — CUDA illegal address (P0)
User trace: integrator_shade_surface / integrator_sorted_paths_array / prefix_sum,
обнаружение на copy_from_device. Перед ошибкой изменился native Area размер
133→68, но соседство не доказывает причину: GPU ошибка может проявиться позже.
Проверить cancel/drain barrier и отсутствие scene mutation при выполняющихся
ядрах. Сохранять первую ошибку, backend/device/driver/VRAM, последние 20 событий
delta/revision/reset/ACK и timing. Не вводить auto-restart и скрытый backend fallback.

Worker fault ring/JSON/first-error policy есть с .45; cached pre-join partial
dump при cancel stall >1s добавлен в .46 и присутствует в worker/main.cpp.
Его runtime-полнота/гонки/выход при hang ещё не приняты. Следующее: читать
сохранённые trace, сопоставить driver events и общий GPU viewport/worker;
CPU/OptiX/CUDA_LAUNCH_BLOCKING на копии — только конкретные разрешённые запуски.

## S2 — Stop/Session::wait hang (отдельный P0)
2026-10-31 worker59252: rev3 показывал samples1/3/5; User Stop → cancel →
session_wait_begin без return/done. Host controls ready примерно через3.06s.
Это совместимо с принудительным Cleanup, но старый лог не доказывает actual kill.
Рядом nvlddmkm153; TDR и причинность не доказаны. В этом эпизоде worker уже
исчез до проверки, его стек восстановить нельзя.
Нужны actual backend readiness, Cleanup milestones (cancel/pipe/wait/termination
requested/result), сохранение cached first-error/partial context до join и
контролируемая приёмка. Большой material delta102graphs/6490ops и reread отдельно
разобрать по dirty/image-ready/reset; не назначать их причиной GPU по соседству.
Evidence: build/logs/triage/20261031-hang45/evidence.json.

## S3 — Asset Browser execute-null host crash (отдельный P0)
2026-10-31 Cinema41384, native dump13:34:24: c0000005 execute@0, return
tool_system_module+0xce8ed → tool_system/c4d_base/c4d_assetbrowser. Cinecycles
в исходном fault stack нет; это не исключает раннюю порчу состояния интеграцией.
Живой host dump показывает crashhandler/modal loop; IsHungAppWindow=true для
Main/Asset Browser вопреки Responding=true. Worker59012 rev177 wait вернулся,
render_joined code0: этот случай не повторяет S2. CUDA error здесь не зафиксирован.
Уточнить exact action/asset/drop target, затем SDK callbacks/владение/уничтожение.
Не закрывать окна, не повторять render и не обвинять другой модуль без доказательств.
Evidence: build/logs/triage/20261031-hang45-live и local/legacy-work/hang45-live.
Matching private plugin PDB доступен; отдельного worker PDB тогда не было.

## Другие ограничения
- Старые r7/cache/material crashes не объявлены устранёнными новой сборкой;
  [исходный crash bundle](../evidence/crashes/2026-10-25_2239-r7/README.md).
- Feedback repeats camera до3030 и reflective-layer повторения — D1, причина
  аварии не установлена. Размер открытого JSONL не доказывает постоянную потерю.
- Закрытие PV/Cinema, два Final, Final после IPR, документы/Undo, teardown/VRAM
  и сетевые отказы должны быть приняты до объявления стабильного релиза.
Все дополнительные capture/dump/host/GPU запуски требуют отдельной команды.
