# Подготовка к платформам и сообществу — предложение, ещё не реализовано

Цель: один репозиторий/ветка main, короткие PR и одинаковые build/package команды
локально и в CI. Сначала воспроизводимая Windows сборка из чистого checkout;
macOS profile не объявлять рабочим до порта.

- Общий orchestration (например Python), CMakePresets для общих профилей и
  игнорируемые UserPresets/локальные SDK paths. BAT/.command только запускают его.
  Сохранить SDK CMake и Cycles hook. Build/test/package/install — раздельно.
- Закрепить Cycles SHA, SDK/toolchain/dependencies; кэш по OS/arch/compiler/SHA.
  Plugin/worker собирать по изменившимся зависимостям, shared учитывается обоими.
- До публичного релиза сверить SDK/dependency licensing и получить Maxon-issued
  plugin IDs: plugin_ids.h помечает нынешние IDs как temporary. Спланировать
  совместимую миграцию/aliases, не переименовывать IDs существующих сцен вслепую.
- Пакет platform+arch: plugin+совместимый worker+resources/licenses/manifest;
  фактические независимые build IDs, protocol/caps, Git SHA и hashes. Installer
  проверяет закрытую Cinema, плоский layout и rollback. Stable/Preview отдельно.
- CONTRIBUTING, bug form (IDs/C4D/OS/GPU/log/minimal scene), PR template,
  CODEOWNERS и маленькие разрешённые сцены. Не публиковать local assets/dumps.
- Сначала ручной workflow_dispatch по конкретной команде пользователя; включение
  автосборок/тестов на push/PR — отдельное согласованное изменение политики.
  Недоверенный PR не выполняется на личном runner с SDK/ключами подписи.
- Проверка обновлений в UI и копирование diagnostics — будущие функции.
  Не подменять plugin отдельно от несовместимого worker и не обновлять во время
  открытой Cinema. Публикация/подпись/notarization — отдельный release шаг.

macOS Apple Silicon: вынести Windows named pipes/shared memory/process/events/
locks/timers в platform adapter; готовый Cycles CPU → Metal → IPR/PV. SDK/Xcode,
dylibs/package/signing, lifecycle и цвет проверить на Mac. Intel Mac/Linux — по
отдельному решению. Код scene/material reader в основном общий, но готовый Metal
backend сам по себе не портирует наш IPC. Своё GPU ядро/SVM не писать.
