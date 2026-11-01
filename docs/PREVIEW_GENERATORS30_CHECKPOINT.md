# .30 — Preview, создание материалов, Perspective и generated lights

2026-10-27. Source ID `2026.10.27.30-preview-generators`.

Поздняя ручная проверка пользователя: .30 загружена, обнаружен crash при движении/
переключении камеры после Start. [Дамп, восстановленный трейс и TODO .31](CRASH_2026_10_27_30.md).
Дальнейший текст описывает состояние на момент подготовки/сборки .30, до этой проверки.
Plugin и worker собраны Release по отдельному разрешению пользователя, оба target exit 0.
[Пакет, логи и хэши сборки .30](BUILD_2026_10_27_30.md).
Версия НЕ установлена. Unit/host/render/UI и любые автоматические тесты не запускались.
Cinema не управлялась. Установленная .29 и worker .29 не заменены. Binding v2 / 152 байта и Camera/Light IPC не менялись;
worker/Cycles/SDK/чужие проекты не редактировались.

## Реализовано в исходниках

- Preview: единый RequestStop/DrainCompletion, session epoch/accept gate, быстрый stop
  при смене документа до следующего обхода, finally + private completion event,
  Wait(0) вместо зависимости от _finished/_done, асинхронный AskClose даже после join
  транспорта, адресное ожидание этапа очистки, Start для нового документа после stop.
- Защищены кадры, ACK, прогресс и validation старой сессии; natural worker finish
  больше не сохраняет _live=true при _pending=false. Reload привязан к исходному документу.
- Материалы: общая функция PopulateSurface; explicit B/C, native Add default C;
  проверка end node и этап ошибки, metadata type/nodeBased/spaces/firstShader для заглушек.
- Камера: общий resolver Render View / editor / Active fallback / explicit Stage;
  CameraObject getters и конкретные причины с фактическими параметрами.
- Generated lights: отдельный реестр root/path/ID, прежний light translator с override
  matrix, cache/InstanceObject/MoData, dirty fields и tombstone, сохранение ID в fresh
  reference capture, исключение прототипов и участие в выборе авто-света.
- Световой MoData не блокируется отсутствием geometry cache; retired slots повторно
  используются с новым ID. Нет автоматического полного экспорта сцены и нового IPC.
- Подготовлены дополнительные Lifecycle regression cases и ручная матрица; НЕ запускались.

## Границы и непроверенное

Причина конкретного застревания .29 не доказана: наблюдались неактивные кнопки
после смены документа при отвечающих Windows-окнах и отсутствии worker. Код закрывает
найденные незащищённые пути завершения; успешная ручная приёмка ещё нужна.

SDK MoData fallback гарантирует выбор единственной source hierarchy. Для нескольких
source hierarchies используются готовые evaluated references. MultiInstanceEntry::_instIndex
не трактуется как индекс прямого дочернего объекта: документация SDK такого соответствия
не устанавливает. Если evaluated references недоступны, индекс не угадывается. Этот случай
диагностируется; Blend/time-offset/per-clone color не объявляются реализованными.

Свет в Symmetry экспортируется только при наличии evaluated light cache. Поскольку
runtime-инспекция не запускалась, пока неизвестно, создают ли оба native Symmetry
этот кэш. Для его отсутствия есть адресная диагностика и TODO отдельного адаптера отражений.

Tile Off/Seamless/Side/Mix, UV Context, Normal/Bump, конвертеры материалов и расширение
offline snapshot не добавлены. Существующий magenta для неподдержанного не скрыт.
Editor Perspective использует native getters, но результат исправления camera capture
не подтверждён в host. Ортографический режим и lens shift пока адресно отклоняются.

Принятый план и результаты CSV: [PLAN-16](../../plans/PLAN-16-materials-tags.md).
Ручная приёмка: [preview-panel.md](../tests/manual/preview-panel.md).

Проверка контракта SDK чтением: [MultiInstanceEntry](https://developers.maxon.net/docs/cpp/2027_0_0/structcinema_1_1_multi_instance_entry.html),
[MODATA_IDS](https://developers.maxon.net/docs/cpp/2025_2_0/group___m_o_d_a_t_a___i_d_s.html).
Нельзя вывести индекс source child только из имени _instIndex; MoData fallback поэтому
ограничен одной source hierarchy. Это вывод из недостаточности опубликованного контракта,
а не утверждение, что ядро C4D не хранит такую информацию.
