# Исходники и зависимости

Ревизии ниже сняты с локальных копий в `E:\VIBECODE` 2026-10-21. Это инвентарь исходников на старте. Cycles закреплён локальным Git-подмодулем; `cgltf.h` и MIT `LICENSE` скопированы как неизменённые файлы. Сборка пока не выполнена.

| Локальный каталог | Origin | HEAD | Лицензия/назначение | Решение |
|---|---|---|---|---|
| `third_party/cycles` (из локального `cycles-C4D`) | `https://github.com/blender/cycles.git` | `a456b761034dda42c32eef9f4aae0fa5a5c9f604` | Cycles, Apache-2.0 | Подмодуль добавлен; исходник не изменён. Build ещё не проверен. |
| `LuxC4D` | `https://github.com/LuxRender/LuxC4D.git` | `7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164` | Исходники содержат GPL-3.0-or-later уведомления | Кандидат для переноса и адаптации экспортёра сцены; сверять каждый API-вызов с выбранным SDK. |
| `Cinema-4D-Cpp-API-Examples` | `https://github.com/Maxon-Computer/Cinema-4D-Cpp-API-Examples.git` | `55bd2ff16df7e4ade24c5aed9aba8433dbfb5432` | Apache-2.0 | Полезен как справочник по callback/регистрации. Текущий checkout содержит legacy `projectdefinition.txt`; использовать его сборочную систему нельзя. |
| `third_party/cgltf` (из локального `cgltf`) | `https://github.com/jkuhlmann/cgltf.git` | `85cd62382dfea638278962690cf515023f33ed00` | MIT | `cgltf.h` и `LICENSE` скопированы без изменений; hash верифицируется с исходником. |
| `cycles` | `https://github.com/mcneel/cycles.git` | `c231d5538778e9265800e63342a562c4f4326cf3` | Apache-2.0 | Циклсовая ветка McNeel; сравнить API/патчи, но не подменять ей выбранный официальный origin без решения. |
| `CCSycles` | `https://github.com/mcneel/CCSycles.git` | `b668554798df2545eae49e76a68669f015a12d5d` | Требует проверки точных notices | Референс интеграции. |
| `RhinoCycles` | `https://github.com/mcneel/RhinoCycles.git` | `454a5b30fa78effff33c44e0ba0464074ff71a20` | Требует проверки точных notices | Референс архитектурных решений для интеграции Cycles; значительная часть кода не является C++. |

Перед первой сборкой Cycles проверить CMake, поддерживаемый CPU backend, OptiX, набор библиотек и условия распространения на уже закреплённом SHA. Перед переносом любого файла записать путь, исходный SHA, исходное уведомление и сделанные изменения в `licenses/PROVENANCE.md`.

Cinema 4D SDK не копировать в репозиторий. Сборка должна получать внешний SDK через локальную настройку `C4D_SDK_DIR`.