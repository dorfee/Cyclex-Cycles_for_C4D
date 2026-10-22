# Разбор интеграции после GUI-сбоя, 2026-10-21

## Подтверждённые источники

CCSycles root `b668554798df2545eae49e76a68669f015a12d5d`, nested cycles `492e2814a96ff7fbf35db3261c71321fd4926a09`; LuxC4D `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164`. Референсы не изменялись.

1. `CCSycles/csycles_tester/Program.cs`: отдельное приложение Eto.Forms, path_init/initialise, app.Run, shutdown.
2. `csycles_tester/CSyclesForm.cs`: меню scenes перечисляет scene*.xml; RenderScene создаёт параметры/scene/session, reset/start/wait/destroy. Это не C4D CommandData и не VideoPost.
3. GUI tester нельзя считать готовым совместимым компонентом этой копии: `CSyclesForm.cs` вызывает `new Session(Client, session_params)`, а текущий `csycles/Session.cs` объявляет только `Session(SessionParameters)`. Оба файла включены в проекты; tester ссылается на текущий csycles.csproj. Это статически найденное расхождение, не результат сборки tester.
4. Актуальная цепочка: `csycles/Session.cs` → `CSycles.Session.cs` (DllImport/Cdecl) → `cycles/src/ccycles/ccsession.cpp` → ccl::Session и OutputDriver. Для C++ worker нужен native session/output код, а не слой C#/Eto.
5. `cycles/src/ccycles/CMakeLists.txt` строит ccycles SHARED и связывает cycles_session/scene/device/kernel/util и внешние библиотеки. Поиск готовых ccycles DLL, cycles EXE, OpenImageIO/TBB/Embree LIB в E:/VIBECODE результатов не дал. Это не запрещает сборку, но готовый бинарный backend локально не найден.
6. `LuxC4D/src/luxc4dexporter.cpp`: CommandData::Execute получает существующий документ; проверяет VideoPost/settings, вызывает converter.convertScene и writer. Смены editor document здесь нет.
7. `LuxC4D/src/luxc4dexporterrender.cpp`: проверяет путь внешнего Lux, экспортирует сцену, executeProgram запускает приложение. Windows helper в utilities.cpp использует _wspawnl(_P_NOWAITO). Переносить нужно последовательность export/launch/lifecycle с адаптацией к Cycles worker, не запускать тяжёлый рендер/Wait в UI C4D.

## Ошибки собственного menu-среза

- До проверки API-контракта добавлены CreateTestScene/InsertBaseDocument и вызваны вложенно из MCP. `c4d_basedocument.h:1965–1971` предупреждает: InsertBaseDocument может уничтожить пустой активный документ и сам делает SetActiveDocument. Старый doc wrapper MCP стал невалидным; получен ReferenceError. Следующий запрос завис, появился GUI/null crash report. Это доказательство плохого тестового пути; один этот факт не доказывает первопричину всего GUI ACCESS_VIOLATION.
- Не было основания заявлять меню видимым: GetSubContainer собрался, регистрация команды была подтверждена, но само меню пользователем/визуально не подтверждено. CallCommand native sub-ID возвратил False при фактическом успешном переключении renderer; тест ошибочно считал bool результатом действия. Состояние и Undo затем подтвердили переключение.
- Исправленная отложенная версия MessageData/SpecialEventAdd собрана, но не запускалась и не считается проверенной. Сохранена как эксперимент; повторно не устанавливать без ревью и ограниченной проверки.
- Работающий settings probe: native description содержит все 4 параметра и статус; detached clone/save/load прошли, включая session 44d9751d01b4. Это не работающий CPU renderer.

## Дальнейший срез

Использовать обычные отдельные CommandData регистрации LuxC4D, без генерации/замены editor documents в команде интеграции. Основное действие должно экспортировать непустой снимок текущей сцены и запускать настоящий Cycles session во внешнем worker. Сначала согласовать session/start/cancel/wait/destroy и OutputDriver с закреплённым Cycles API и доступными зависимостями. Проверять реальный кадр с геометрией, источником света и ожидаемым содержимым; успешный тест float-буфера не называть проверкой рендера.

До этого: вернуть установленную DLL к поведению проверенного status/settings-среза. GUI/CLI host не запускать по текущему указанию пользователя сначала разобраться в коде. Глобальные Redshift-кнопки остаются не заблокированы.
