# Reverse Engineering Guide — this PC

Полный гайд по использованию инструментов реверс-инженерингу на вашем ПК. Установленная основа (Ghidra 12.1.4 + JDK 21 + Node 24 + REA) позволяет анализировать бинари, плагины, скрипты, веб-приложения и другой код из одного терминала.

**Установлено на диск:**
- `E:\tools\ghidra_12.1.4_PUBLIC` — декомпилятор и дизассемблер
- `E:\tools\jdk-21.0.13+9` — Java Runtime для Ghidra
- `E:\tools\node-v24.22.1-win-x64` — Node.js 24
- `E:\VIBE-MCP\REA\` — REA (Reverse Engineer Agent) — CLI и MCP сервер

---

## 1. Быстрый старт

### 1.1 Проверить инструменты

```bash
# В PowerShell, в рабочем каталоге проекта
E:\tools\rea.cmd doctor
```

Выведет версии Ghidra, JDK, Node, статус базы данных и готовность к работе.

### 1.2 Запустить MCP сервер (для Claude Code)

```bash
E:\tools\rea.cmd mcp --http --port 8765
```

Сервер запустится на `http://127.0.0.1:8765/mcp`. Теперь в Claude Code можно регистрировать MCP инструменты REA.

### 1.3 Команды в CLI

```bash
# Анализировать бинарь
E:\tools\rea.cmd analyze path/to/binary.dll

# Декомпилировать функцию по адресу (hex)
E:\tools\rea.cmd decompile 0x180000000 --file path/to/binary.dll

# Найти все функции
E:\tools\rea.cmd decompile-all path/to/binary.dll --out ./decompiled/

# Поиск строк в бинари
E:\tools\rea.cmd search-strings "U-Render" path/to/binary.dll

# Сравнить две версии
E:\tools\rea.cmd compare version1.json version2.json
```

---

## 2. Архитектура REA

### 2.1 Слои инструмента

```
┌─────────────────────────────────────────────┐
│   Claude Code (MCP клиент)                  │
│   другой Claude чат                         │
│   CLI (rea.cmd)                             │
└──────────────────┬──────────────────────────┘
                   │
        ┌──────────┴──────────┐
        │                     │
   CLI mode              MCP mode (HTTP SSE)
        │                     │
└──────────┬──────────────────┴─────────────┐
│                 REA Agent                  │
│  (Node.js скрипты, инструменты анализа)  │
└──────────────────┬──────────────────────────┘
                   │
    ┌──────────────┼──────────────┐
    │              │              │
  Ghidra      Cutter/Rizin   Сторонние
  JDK           (отдельно)    анализаторы
                              (apktool,
                               JEB, ...)
```

### 2.2 Основные MCP инструменты (в Claude Code)

Когда REA работает в MCP режиме, доступны:

| Инструмент | Назначение |
|---|---|
| **analyze** | Обзор бинарня: функции, строки, RTTI, экспорты |
| **decompile** | Код функции по адресу (Ghidra pseudocode) |
| **decompile-all** | Все функции в директорию |
| **search-strings** | Поиск строк (ASCII, Unicode, ANSI) |
| **xrefs** | Перекрёстные ссылки (кто вызывает функцию) |
| **resolve-containing-procedure** | Узнать, в какой функции находится адрес |
| **procedure-pseudo-code** | Исходный код функции в pseudocode |
| **open-binary** | Загрузить бинарь в Ghidra для анализа |

---

## 3. Примеры использования

### 3.1 Анализ плагина (как U-Render)

**Задача:** найти точку входа SceneHook и логику обновления сцены.

**步骤:**

```bash
# 1. Открыть бинарь в Ghidra (первый раз долго)
E:\tools\rea.cmd open-binary \
  "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64" \
  --provider ghidra

# 2. Найти строки, связанные с событиями
E:\tools\rea.cmd search-strings "EXECUTIONFLAGS\|SceneHook\|Live Update" \
  "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64"

# 3. Для каждой интересной строки — найти функции, которые её используют
E:\tools\rea.cmd xrefs "EXECUTIONFLAGS" \
  --file "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64"

# 4. Декомпилировать функцию (по адресу из xrefs)
E:\tools\rea.cmd decompile 0x1801a3b60 \
  --file "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64"

# 5. Декомпилировать всё в директорию для полного обзора
E:\tools\rea.cmd decompile-all \
  "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64" \
  --out ".\local\research\urender_full_decompile"
```

### 3.2 Поиск утечек через xrefs

**Задача:** найти, кто вызывает функцию `MaterialShaderHelper::rasterizeShaderBitmap`.

```bash
E:\tools\rea.cmd xrefs "rasterizeShaderBitmap" \
  --file "U-RenderR23.xdl64" \
  --depth 2
```

Вернёт адреса всех CALL инструкций на эту функцию, и для каждого покажет, в какой функции находится вызов.

### 3.3 Сравнение двух версий плагина

```bash
# 1. Анализировать версию 1
E:\tools\rea.cmd analyze U-RenderR23-v1.xdl64 > v1.json

# 2. Анализировать версию 2
E:\tools\rea.cmd analyze U-RenderR23-v2.xdl64 > v2.json

# 3. Сравнить
E:\tools\rea.cmd compare v1.json v2.json
```

Покажет: новые функции, изменённые функции, удалённые функции, новые строки.

### 3.4 Использовать REA в MCP режиме (Claude Code)

```bash
# В отдельном терминале запустить MCP сервер
E:\tools\rea.cmd mcp --http --port 8765
```

Потом в Claude Code (в этом же чате):
1. Зарегистрировать MCP сервер: `E:\tools\rea.cmd setup --client claude_code --yes`
2. В промпте использовать инструменты как встроенные

Или через `c4d.mjs` в scratchpad:
```bash
export PATH="/e/tools/node-v24.22.1-win-x64:$PATH" MCP_TOKEN=<token> node c4d.mjs call decompile '{"address":"0x1801a3b60","file":"path/to/binary.dll"}'
```

---

## 4. Workflow анализа (пошагово)

### Этап 1: Разведка

```
┌─ Какой формат? (PE/DLL, ELF, Mach-O, ...)
├─ Размер и компиляция (debug symbols?, stripped?)
├─ Какой язык? (C++, C#, Java, ...)
├─ Защита? (код шифрован?, packed?)
└─ Есть RTTI? → E:\tools\rea.cmd analyze --rtti binary.dll
```

### Этап 2: Поиск точек входа

```
─ Символы (если есть):
  E:\tools\rea.cmd analyze binary.dll | grep "Export"

─ Строки (если нет символов):
  E:\tools\rea.cmd search-strings "ClassName\|FunctionName" binary.dll

─ RTTI (для C++):
  E:\tools\rea.cmd analyze binary.dll --rtti | grep "class\|vtable"
```

### Этап 3: Следовать по xrefs

```
─ Найти интересные функции
  E:\tools\rea.cmd xrefs "strFromStep2" binary.dll

─ Для каждой xref — декомпилировать контекст
  E:\tools\rea.cmd decompile <адрес> --file binary.dll
  
─ Повторить для новых функций (эффект "расследования")
```

### Этап 4: Документировать

```
─ Сохранить нужные функции в файл
─ Добавить комментарии (что делает, почему интересна)
─ Связать с исходным кодом (если есть)
─ Версионировать в git
```

---

## 5. Практические примеры для Cyclex

### 5.1 Анализ U-Render (как мы это делали)

Результаты лежат в `local/research/urender/README.md`:
- Q3: `FUN_1801a3b60` = `SceneHook::Execute` — точка события обновления сцены
- Q4: `FUN_1801ab380` = live update parse & send (категории обновлений)
- Q2: `FUN_1802854d0` хеширует буферы **до** извлечения
- Q1: `FUN_1802784f0` обрабатывает instanced polygons (матрицы вместо копий геометрии)
- Q5: `FUN_1801a3ab0` = SceneHook Draw → вызывает `wglShareLists` для GL контекста

**Как повторить (если потребуется новый анализ):**

```bash
cd e:\VIBECODE\Cinecycles

# 1. Открыть бинарь
E:\tools\rea.cmd open-binary \
  "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64"

# 2. Искать по адресам из README
E:\tools\rea.cmd decompile 0x1801a3b60 \
  --file "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64"

# 3. Сохранить результаты
E:\tools\rea.cmd decompile 0x1801a3b60 \
  --file "E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64" \
  > local/research/urender/FUN_1801a3b60_pseudocode.txt
```

### 5.2 Анализ Cyclex собственного плагина

Если нужно понять, почему ваш код делает что-то странно:

```bash
# Найти точку входа плагина
E:\tools\rea.cmd search-strings "Cyclex\|RenderView\|IncrementalScene" \
  "plugin/build/Cyclex.xdl64"

# Анализировать структуру
E:\tools\rea.cmd analyze "plugin/build/Cyclex.xdl64" > cyclex_analysis.json

# Поиск утечек памяти (строки с malloc/new без delete)
E:\tools\rea.cmd search-strings "malloc\|new \|delete" "plugin/build/Cyclex.xdl64"
```

---

## 6. Инструменты помимо REA

### 6.1 Cutter (Rizin UI)

Если нужен интерактивный анализ:
```bash
# Скачать Cutter (не входит в установку)
# https://cutter.re/

# Открыть бинарь в Cutter
# Левая панель: все функции и RTTI
# Центр: дизассемблер/pseudocode
# Правая: скрипты и плагины Rizin
```

**Плюсы:** графический интерфейс, интерактивные аннотации, видео покрытия  
**Минусы:** медленнее чем CLI, нужно скачать отдельно

### 6.2 PE Explorer / CFF Explorer

Для анализа PE заголовков, импортов, ресурсов:
```bash
# Посмотреть экспорты DLL
dumpbin /exports "plugin/U-RenderR23.xdl64"

# Посмотреть импорты
dumpbin /imports "plugin/U-RenderR23.xdl64"
```

### 6.3 Strings.exe (SysInternals)

Быстрый поиск текстовых строк (альтернатива REA search-strings):
```bash
# Скачать: https://download.sysinternals.com/files/Strings.zip
strings64.exe "U-RenderR23.xdl64" | grep "SceneHook"
```

---

## 7. Интеграция в Claude Code (в другом чате)

### 7.1 Способ 1: MCP сервер (рекомендуется)

В другом Claude Code чате:

```bash
# Запустить REA в фоне (первый терминал)
E:\tools\rea.cmd mcp --http --port 8765

# В Claude Code:
# Settings → MCP Servers → Add
# Name: rea
# Command: E:\tools\rea.cmd mcp --http --port 8765
# (или через ~/.claude.json: "mcp": {"rea": {...}})
```

После этого все инструменты REA доступны как встроенные MCP инструменты.

### 7.2 Способ 2: Node.js клиент

Использовать `c4d.mjs` как базу (модифицировать для REA):

```javascript
// rea-client.mjs
const fetch = (...args) => import('node-fetch').then(({default: fetch}) => fetch(...args));
const URL = 'http://127.0.0.1:8765/mcp';

async function call(method, params) {
  const r = await fetch(URL, {
    method: 'POST',
    headers: { 'content-type': 'application/json' },
    body: JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'tools/call', params: { name: method, arguments: params } })
  });
  return r.json();
}

// Использование:
const result = await call('decompile', {
  address: '0x1801a3b60',
  file: 'E:\\soft\\U-RENDER...\\U-RenderR23.xdl64'
});
console.log(result);
```

### 7.3 Способ 3: Прямой CLI из другого чата

В другом Claude Code чате:

```bash
E:\tools\rea.cmd analyze "path/to/binary.dll" | head -100
E:\tools\rea.cmd search-strings "pattern" "binary.dll"
```

Просто запускать команды как обычно.

---

## 8. Типичные ошибки и решения

### "Ghidra startup timeout"

```bash
# Переменная окружения (в rea.cmd уже выставлена на 1 час)
set REA_GHIDRA_STARTUP_TIMEOUT_MS=3600000

# Если всё ещё медленно — Ghidra анализирует большой бинарь
# Решение: подождать или использовать Cutter с Rizin
```

### "File not found" при xrefs/decompile

```bash
# Убедиться, что --file передан, и пути в Unix-стиле (или backslash правильно экранирован)
E:\tools\rea.cmd decompile 0x180000000 \
  --file "E:/soft/U-RENDER 2021.1.3 for Cinema 4D/R23/U-Render/U-RenderR23.xdl64"
  # Не забыть кавычки если пробелы в пути
```

### "Address not found"

```bash
# Адрес может быть для другого бинарня или другой архитектуры
# Решение: сначала запустить analyze, потом выбрать адреса из xrefs
E:\tools\rea.cmd analyze binary.dll | grep "function\|0x"
```

### Медленные xrefs на больших бинарях

```bash
# Ограничить поиск по шаблону (не полный текст)
E:\tools\rea.cmd xrefs "malloc" binary.dll | head -50

# Или использовать Cutter для интерактивного анализа
```

---

## 9. Ссылки на документацию

- **REA GitHub:** https://github.com/trufflesecurity/rea
- **REA CHANGELOG:** `E:\VIBE-MCP\REA\CHANGELOG.md`
- **Ghidra Wiki:** https://github.com/NationalSecurityAgency/ghidra/wiki
- **Cinema 4D SDK:** https://developers.maxon.net/docs/cpp/2026_3_0/
- **U-Render анализ (текущий проект):** `local/research/urender/README.md`

---

## 10. Быстрая справка команд

```bash
# Анализ
rea analyze <binary> [--rtti] [--symbols]
rea search-strings <pattern> <binary>
rea xrefs <pattern> [--file <binary>] [--depth N]

# Декомпиляция
rea decompile <address|procedure> [--file <binary>]
rea decompile-all <binary> --out <dir>
rea procedure-pseudo-code <address> [--file <binary>]

# Полезно
rea compare <v1.json> <v2.json>
rea address-to-file-offset <address> [--file <binary>]
rea resolve-containing-procedure <address> [--file <binary>]

# CLI
rea doctor  # проверить инструменты
rea mcp --http --port 8765  # стартовать MCP сервер
rea --help  # полный список
```

---

## 11. План: что попробовать первым

**Если вы в другом чате Claude и хотите начать:**

```
1. Запустить MCP сервер (в PowerShell):
   E:\tools\rea.cmd mcp --http --port 8765

2. Зарегистрировать в Claude Code:
   E:\tools\rea.cmd setup --client claude_code --yes

3. В Claude: "analyse E:\soft\U-RENDER 2021.1.3 for Cinema 4D\R23\U-Render\U-RenderR23.xdl64"

4. Попросить: "find all cross-references to SceneHook"

5. Декомпилировать интересные функции:
   "decompile 0x1801a3b60"

6. Сохранить выводы в проект:
   Cinecycles/local/research/urender/
```

**Или через Node.js:**
```bash
export PATH="/e/tools/node-v24.22.1-win-x64:$PATH"
# Модифицировать c4d.mjs для REA и использовать как REST клиент
```

---

**Гайд обновлён:** 2026-11-11  
**Установка основы:** 2026-11-09  
**Версия REA:** 6.8.0  
**Версия Ghidra:** 12.1.4
