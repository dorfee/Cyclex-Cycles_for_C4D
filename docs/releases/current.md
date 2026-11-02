# Cinecycles .47 — собрана и установлена

2026-11-01. Команда пользователя: «собери замени, синема закрыта».

- Plugin: `2026.11.01.47-particles-fix`; worker: `2026.11.01.worker-particles-v1`.
- Обе Release-сборки exit 0 с первой попытки. C/LNK warnings: plugin 0, worker 0. SDK SourceProcessor style warnings сохранены в логе.
- Установлены plugin, worker и ресурсы: сверено 22 runtime-файла, заменено 5.
- Плоская установка: `C:\Users\Feodor\AppData\Roaming\Maxon\Maxon Cinema 4D 2027_C7F976AA\plugins\Cinecycles\Cinecycles.xdl64`. Вложенной Cinecycles нет.
- Worker: `E:\VIBECODE\Cinecycles\build\cycles-install\cinecycles_worker.exe`.
- Plugin SHA-256: `01C09D1018D060BB70C2169ADBE85903CD392E1D13F58B8999D902D4443C680A`.
- Worker SHA-256: `4AB096F47020D93AAF1178553E9F335F084C62879329FABCCAF37555AD3FB0D8`.
- Резервная копия предыдущей .46.1 и worker .46, ресурсов и source snapshot: `E:\VIBECODE\Cinecycles\build\backups\20261101-192308-before47-particles`.
- Пакет/манифест: `E:\VIBECODE\Cinecycles\build\manual\20261101-192308-47-particles`.
- Логи/receipt: `E:\VIBECODE\Cinecycles\build\logs\manual\20261101-192308-47-particles`.

Включены исправления [ревью частиц](../plans/particles.md): безопасные PointCloud buffers, Normal Map, RGBA/единицы, назначения/visibility, дельты/удаление, capability bit31 и лимиты.
Незавершённые Particle Material/User Data/Custom Objects остаются ограничениями, указанными в отчёте.

**Cinema, worker, тесты, IPR и Final не запускались.** Компиляция и хэши установки подтверждены; runtime/визуальная приёмка открыта.
