# .45 — второй эпизод: host crash + зависший crash handler

2026-10-31, пользователь: «снова зависание глянь». Это самостоятельный эпизод,
не повторное доказательство предыдущего Cancel/Session::wait hang.

## Установленные факты

- Cinema PID41384 (запуск12:50:57), worker59012 (запуск13:31:19), оба ещё живы
  при чтении13:47–13:51. CPU Cinema449.4375 CPU-seconds не изменился между
  снимками; worker384.828125→384.96875 — практически idle, не активный render.
- Из ограниченного окружения Get-Process.Responding=true. Этот признак здесь
  **ложно успокаивает**: elevated IsHungAppWindow13:49:31 подтверждает hung=true
  для Main и Asset Browser, оба UI thread2560. Документ Office_Scene-test.c4d *
  (звёздочка — несохранённые изменения), renderer Cycles по текущему контексту.
- Свежие штатные _BugReport.txt и minidump.dmp созданы13:34:25/13:34:24.
  Это уже обработанная host exception, а не просто отсутствие кадров IPR.
- Штатный crash dump: `.exr -1` даёт c0000005, ExceptionAddress0,
  Parameter[0]=8, Parameter[1]=0: **попытка исполнения по нулевому адресу**.
  `.ecxr`: rip0, thread2560. Непосредственный return address:
  `tool_system_module+0xce8ed`, далее+0xccdff и другие tool_system кадры.
  Вниз по исходному стеку c4d_base → c4d_assetbrowser → GUI dispatch.
  Cinecycles в исходном fault stack не присутствует. Это локализует место
  обнаружения, но не исключает более раннюю порчу состояния/неверный контракт
  со стороны нашего кода или других плагинов. Нельзя объявлять Maxon виновным
  либо Cinecycles невиновным только по отсутствию его кадров.
- Живой dump Cinema13:48:37: main UI thread2560 уже внутри
  crashhandler_module → user32 MessageBox/модального message loop. Вложенная
  обработка tool_system_hybrid/tool_system/c4d_base ждёт condition variable.
  Это объясняет наблюдаемое зависание после исходной аварии. Соответствующее
  окно ошибки могло не стать видимым; агент не пытался его закрыть.

## Что делает IPR

Worker59012, rev177: кадры/ACK доходили до sample656, frame sequence492.
На85037125 записан progress928 без последующего frame_ack. Потом85078750:
session_cancel_requested `final tile or error` → session_wait_begin →
session_wait_returned → render_done code0;85078765 render_joined.
Таким образом, **для этого эпизода wait вернулся и render thread завершился**.
Новый render/автоперезапуск агентом не выполнялись. После join worker idle,
ожидает обслуживания/ACK; отсутствие ACK совместимо с остановкой host UI,
но точную первую причину по этим последовательностям не назначаем.

В живом dump Cinecycles transport thread59728 (0xe950) находится в SleepEx
в client::Run+0x133e; display preparation thread ожидает Win32 event.
Стек нашего плагина расшифрован matching private PDB .45. В worker Release
отдельного PDB нет, поэтому там только module offsets/системные функции;
конкретную строку worker main по одному смещению не называем.
Нет зафиксированного CUDA worker.error в этом эпизоде. В проверенном System
окне13:32–13:36 +03 не найдено nvlddmkm/Display/DxgKrnl событий. Это ограниченная
проверка, не доказательство отсутствия любых проблем GPU вне окна.

Feedback перед аварией содержит RS camera.approximation repeats вплоть до3030;
спам остаётся P2, не объявляется причиной execute-null. Предыдущий0-byte JSONL
теперь имеет данные — размер/LastWriteTime открытого файла не использовать как
доказательство постоянной потери журнала без чтения содержимого.

## Сохранённые доказательства

В build/logs/triage/20261031-hang45-live/:

- Cinema-native-133424.dmp + Cinema-native-BugReport-133425.txt — исходная авария.
- Cinema-native-133424.exception.txt — code/exception context/original stack.
- Process-41384-20261031-134836.dmp — живое состояние после аварии, ~2.3MB.
- Process-59012-20261031-134839.dmp — живой worker, ~0.9MB.
- .stacks.txt/.deep.txt, windows-41384.json, worker CSV и Feedback snapshot.
- evidence.json — SHA256/размеры, источник, ограничения символов.

Снимки только стеки/модули/thread info, **без full-memory heap**, локально,
не отправлялись наружу. Минидампы получены штатным MiniDumpWriteDump с query/read
handle; ни внедрения кода, ни SuspendThread/Terminate/новых renderer запусков.
DbgEng затем читает только сохранённые файлы, к процессу не прикрепляется.

## Следующие шаги

- [ ] Уточнить точное действие и asset: добавление/drag из Asset Browser,
  назначение материала, какая цель drop. Запрошено отдельно у пользователя.
- [ ] На основе trigger проверить SDK integration callbacks/создание объектов
  и материалов при выбранном Cinecycles; null в tool_system не исправлять
  случайным снятием валидации или изменением CUDA барьера.
- [ ] Если нужно, разбирать исходный call-site/конкретный недостающий callback
  по совпадающей версии SDK/host. Закрытые Maxon symbols здесь отсутствуют;
  имена tool_system функций не выдумываются по module offsets.
- [ ] Отдельный прежний P0: cached hang snapshot до done и Cleanup milestones
  остаются актуальны, но не подменяют разбор этой host exception.
- [ ] Контролируемое воспроизведение на копии, сборка/установка/тест — только
  отдельными командами. В этом шаге сцену и исходники не меняли, не собирали,
  приложения/worker не закрывали и не перезапускали.
