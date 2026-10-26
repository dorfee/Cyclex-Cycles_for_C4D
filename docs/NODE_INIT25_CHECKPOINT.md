# .25 — node space initialization and common worker location

2026-10-26, source Build ID `2026.10.26.25-node-init-fix`.
26.10 по новому разрешению пользователя .25 собрана Release и установлена.
Сверены 21 файлов пакета и установленной копии. Worker .24 сохранён.
Тесты и Cinema не запускались; host-приёмка остаётся пользователю.
Отчёт: [BUILD_2026_10_26_25.md](BUILD_2026_10_26_25.md).

## Сообщения пользователя после установки .24

```text
Cinecycles: set CINECYCLES_WORKER_DIR to the folder containing cinecycles_worker.exe and its dependencies before starting Cinema 4D.
Cinecycles material: Illegal argument: There's no node space with id org.cinecycles.nodespace. [nbm_material_setup.cpp(97)]
```

Это две отдельные ветки кода. Первая строка возникает в RenderWithWorker (offline),
а не в IPR и не является причиной отсутствующего node space.

## Найдено чтением исходников

В общей JSON-базе Image Texture значение filename имело dataType
net.maxon.interface.url-C, но content был строкой. Сериализованный Url — объект
с referenceDataType/_scheme/_path/_authority/_data: именно так он записан в
SDK2026.3/plugins/example.nodes/res/nodes/net.maxonexample.nodes.module.db.json.
Поскольку файл базы содержит также Principled и node space, ошибка чтения одного
значения может сорвать регистрацию всего пространства. Первоначального сообщения
загрузчика .24 пока нет; причинную связь подтверждает следующая ручная host-проверка.

Исправлено на сериализованный пустой relative Url. SDK url.h определяет IsEmpty
по пустым path/authority, даже когда scheme задан: пустое File не становится путём
к каталогу документа. Запись проекта и данных существующих материалов не менялась.
Qualified enum string IDs приведены к SDK-форме port#enum#value; дополнены подписи
фильтрации/Extension/Alpha Mode в en-US/ru-RU.

## Подготовленные изменения

- InitNodeSpace хранит шаг/первоначальную ошибку и пишет ApplicationOutput.
  CreateMaterialCommand при отсутствии регистрации показывает эту ошибку,
  а не продолжает CreateDefaultGraph с отсутствующим пространством.
  FreeNodeSpace не unregister-ит базу, которая не зарегистрировалась.
- Новый core/worker_location.h использует готовые Windows file/module/profile API.
  IPR и offline вызывают один resolver: явный CINECYCLES_WORKER_DIR,
  затем WorkerDirectory в Cinecycles/cinecycles.ini, затем portable-каталоги
  worker/cycles-install/сам каталог плагина. Некорректное явное значение не
  маскируется другим worker. Проверяется наличие cinecycles_worker.exe.
- После выбора папки и Start/Render IPR запоминает её в собственном cinecycles.ini
  рядом с DLL; новый INI получает UTF-16 BOM для путей с кириллицей.
  Это настройка нашего плагина: системная среда, файлы Cinema и preferences не меняются.
  Чтение пути в render thread не обращается к документу или C4D SDK.
  Если сохранение недоступно, текущий IPR использует выбранную папку и сообщает об этом.
- Автоперезапуска IPR/рендера и повторных регистраций из потоков не добавлено.
  IPC/worker .24 не менялись; для .25 требуется собрать только plugin и обновить
  DLL + три JSON ресурса из одного пакета. При разрешённой установке нужно
  сохранить/создать собственный INI с текущим runtime-путём, если его ещё нет:
  E:\VIBECODE\Cinecycles\build\cycles-install.

## Проверка пользователем после отдельного разрешения на сборку и замену

Полностью перезапустить Cinema, создать Cinecycles Principled и Image Texture,
выбрать File. Если node space не появился, Console теперь должен содержать
первоначальный шаг и ошибку загрузки. IPR folder должен восстановиться из INI.
Офлайн-путь получает ту же папку, но перевод текстурных графов в offline остаётся
отдельной невыполненной задачей PLAN-16; эта правка не объявляет его готовым.

Исходный .24 и hashes перед правкой: E:\Documents\ChatGPT\EXE\work\fix25\original.
Diff прочитан. Сборка и установка затем выполнены по отдельному разрешению; тесты и host не запускались.
