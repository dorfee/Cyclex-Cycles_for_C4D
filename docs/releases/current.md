# Cyclex IPR + Cyclex RenderView (Test) — собраны и установлены

2026-11-02. Явная команда пользователя: «собери замени».

- Plugin: **local-20261102-213406-080**; worker: **2026.11.02.worker-lights-v1**.
- Plugin Release exit0, SDK 2026.3. Worker не пересобирался/не заменялся;
  закреплённый Cycles `a456b761034dda42c32eef9f4aae0fa5a5c9f604`.
- Установка: `C:\Users\Feodor\AppData\Roaming\Maxon\Maxon Cinema 4D 2027_C7F976AA\plugins\Cyclex\Cyclex.xdl64`.
- Worker: `E:\VIBECODE\Cinecycles\build\cycles-install\cinecycles_worker.exe`.
- Plugin SHA-256: `7532832D9948CF77BDB1B75B68B40D016ABBADDE199BFB461B880C20156AE550`.
- Worker SHA-256: `C8156CE174FC06D8C7EAA8874C678014C15B4172364A87B9DF20F13054ED8442`.
- 29 файлов поставки совпали SHA-256; заменена только DLL. Resources и INI прежние.
- Полный откат plugin/resources/INI + worker runtime (398 файлов, хэши сверены):
  `E:\VIBECODE\Cinecycles\build\backups\20261102-213348-567-before-dual-ipr`.
- Пакет/receipt, 121-file source snapshot/manifest и matching PDB:
  `E:\VIBECODE\Cinecycles\build\manual\20261102-213406-080-plugin`.
- Логи: `E:\VIBECODE\Cinecycles\build\logs\manual\20261102-213406-080-plugin`.
  SDK style warnings и прежние light_source.h C4702 сохранены в plugin.log.

Два отдельных пункта меню: **Cyclex IPR** — прежний UI/display/lifecycle из
source установленного пакета 171814, старый ID/RestoreLayout; **Cyclex RenderView
(Test)** — экспериментальный UI с новым ID/RestoreLayout. В Test квадратные
channel/settings GeUserArea-кнопки, отложенные HideElement/LayoutChanged с reentry
guard. Открытие обеих панелей допустимо; второй IPR отклоняется до завершения
Stop первого. Один observer, Final/Shutdown обслуживают оба backend.

CM/слои/PNG/PV adapter и прежние Scene Converter/теги/материалы/свет сохранены.
Worker protocol и MaterialDesc не менялись. [Контракт](../reference/ipr.md) и [приёмка](../TODO.md#приёмка-ipr-i1).

**При этой сборке/установке агент не запускал Cinema/worker, тесты, UI/MCP/IPR/Final.**
Позднейшие ручные наблюдения пользователя отмечены отдельно в [STATE](../STATE.md).
Целевая Cinema и worker отсутствовали перед сборкой и перед заменой. Пользовательский
вылет старой 204927 остаётся [S4](../issues/stability.md); компиляция/изоляция не
подтверждают устранения crash или правильности color/alpha/teardown. Предыдущие
пакеты/PDB/откаты сохранены, включая 171814 и before-renderview.

Пользовательский повтор22:01 на этой установленной версии: тот же fault и12
BaseContainer CRITICAL, [S4](../issues/stability.md). Bounded UI phases/CM datatype
logging подготовлены после него только в исходниках и в эту DLL не входят.
