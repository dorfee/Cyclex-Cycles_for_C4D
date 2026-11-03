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

## S4 — RenderView: вылет по шестерёнке / после restart (P0)

Поставка plugin local-20261102-204927-917. Пользователь сообщил crash при нажатии
settings и после restart — «вообще не запускается IPR». Эти два действия сами
по себе не локализуют fault. Прочитаны native reports 2026-11-02 20:55 и 21:05
(локальное время): c0000005, fault Cinema4D.exe+0x33DC3, тот же короткий стек
Cinema → Windows thread-pool. Прямых кадров Cyclex в fault stack нет; запись
ModuleName=Cyclex.xdl64 относится к списку загруженных модулей. Ранняя ошибка
владения/состояния интеграции этим не исключена. Не называть это доказанным
отказом Maxon или CUDA.

Последние report/minidump (21:05) сохранены в игнорируемой
`local/evidence/renderview-settings-crash/`; matching plugin PDB и source snapshot
есть в установленном пакете. Первый report был прочитан до его перезаписи Cinema;
отдельного первого dump не сохранено. MCP после заявленного пользователем restart
показал пустой Untitled 1 и зарегистрированную старую команду RenderView. Панель
не открывали, Start/gear не нажимали, render/capture_viewport не выполняли.

По новому поручению подготовлена изоляция: прежний Cyclex IPR из сохранённого
source пакета 171814 (старый command ID) и отдельный RenderView (Test). В Test
BitmapButton/радиоканалы заменены квадратными GeUserArea, изменение layout
отложено до Timer/CoreMessage с защитой от повторного входа. Это консервативная
правка подозрительного пути, а не установленная причина/доказанный crash fix.
Сборка/установка по последующей явной команде выполнены: Plugin Release
local-20261102-213406-080, worker/INI сохранены, 29 файлов сверены. Cinema/worker
не запускались, исправление S4 не подтверждено; воспроизведение каждого действия
требует отдельной команды.

### Повтор на двух панелях: 22:01

На установленной local-20261102-213406-080 пользователь прислал новый вылет.
Native report/minidump 2026-11-02 22:01:23 сохранены отдельно:
`local/evidence/renderview-settings-crash/dual-ipr-220123/`. Исключение c0000005,
thread53944, instruction Cinema4D.exe+0x33DC3. ExceptionInformation=[0,0x20]:
чтение адреса 0x20; сохранённый RCX=0. Это повтор того же fault site; замена
кнопок/разделение UI проблему не устранили. В конце report 12 CRITICAL Stop
basecontainer.cpp(353) в 22:01:20, без ID параметра/ожидаемого/реального типа.
Позднее пользователь уточнил: действие было в старой версии интерфейса;
новый Test сейчас работает, цветовой UI требует доработки. Это не устанавливает
конкретный ошибочный вызов и не закрывает S4 как проверенное исправление.
Отчёты204927 и213406 ведутся в одной задаче S4 по повторяющемуся fault site.
Утверждение из присланной редакции «один и тот же баг legacy независимо от сборки»
сильнее имеющихся доказательств: подтверждён только последний legacy trigger.
Положительное ручное сообщение о Test отделено от формальной приёмки I1.

SDK c4d_basecontainer.cpp не содержит внутренней строки 353: это host код,
прямого соответствия нашему getter нет. SDK contract запрещает читать значение
другим типом; UI BFM_ACTION проверен по asynctest/customdata_customgui, а Float
VSCROLL — по liquidtool. Эти проверки исходников не определяют виновный вызов.
Нет новых Feedback/IPR файлов в просмотренной Temp после старых 20:44 — этого
недостаточно, чтобы заключить, запускался ли worker.

Подготовлена только ограниченная диагностика, не функциональный crash fix:
`preview.ui.phase` в существующем Feedback JSONL пишет build/route/control и
границы open/restore/layout/init/capture/sidebar/color profile. Не вызывается из
Draw; максимум256 записей на backend за процесс. `preview.ui.color_types` пишет
только datatype CM документа и полей3901–3908 (до16 записей), без чтения значений
через неподходящий getter. Параметры/сцена/worker/CM поведение не меняются.
Эти изменения ещё не собраны и не установлены, host/тест/repro не запускались.

## Другие ограничения
- Старые r7/cache/material crashes не объявлены устранёнными новой сборкой;
  [исходный crash bundle](../evidence/crashes/2026-10-25_2239-r7/README.md).
- Feedback repeats camera до3030 и reflective-layer повторения — D1, причина
  аварии не установлена. Размер открытого JSONL не доказывает постоянную потерю.
- Закрытие PV/Cinema, два Final, Final после IPR, документы/Undo, teardown/VRAM
  и сетевые отказы должны быть приняты до объявления стабильного релиза.
Все дополнительные capture/dump/host/GPU запуски требуют отдельной команды.
