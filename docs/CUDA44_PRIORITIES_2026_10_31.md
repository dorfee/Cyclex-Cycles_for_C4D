# .44 — приоритеты и CUDA worker error, 2026-10-31

## Актуализация P0: подготовка .45, не runtime fix

Добавлены диагностические исходники и first-error/Reload policy, без сборки и
запусков. Сохранён worker56948 CSV: rev265 также mesh/assignment/binding changes;
не объявлять свет причиной. Два nvlddmkm153 рядом сохранены, TDR и GPU sharing
не доказаны. [Диагностика/границы](CUDA45_DIAGNOSTICS.md), [будущие запуски](CUDA45_RUN_PLAN.md).
P0 остаётся открытым до локализации и разрешённой проверки; P1 viewport/цвет/UV без изменений.


## Решение пользователя

**Cycles renderer + RS-only материалы: чёрный viewport принят как допустимое
ограничение. Убрать из активных bugs/приёмки.** Не продолжать RS exchange
delegation V1a/V1 и bridge ради этого сценария. Уже поставленную необязательную
диагностику .44 не запускать; её наличие не требует реализации поддержки.
Это отменяет прежние активные V1/TODO в PLAN-16 и observations .44.

Рабочий фокус: CC B/C viewport сразу с текстурами, высветление IPR на части
материалов, MissingUv Corn Plant/Cloner и стабильность GPU worker.

## Новый P0 — ошибка GPU worker, не доказанное падение C4D

Пользователь сообщил в Untitled 3, epoch10:

```
Error [worker.error] Untitled 3 epoch=10
Illegal address in CUDA queue copy_from_device (integrator_shade_surface integrator_sorted_paths_array prefix_sum)
```

Это зарегистрированная ошибка worker. По сообщению нельзя заключить, что
упала сама Cinema, доказать ошибку драйвера/нехватку VRAM или назначить виновным
конкретный материал, свет либо операцию. Метод copy_from_device — точка
обнаружения; исходную причину/момент повреждения памяти ещё установить.

В предоставленном фрагменте перед ошибкой:

- Light.1 C4D object_type5102, LIGHT_TYPE[90002]=8, цвет(1,1,1), brightness12.86,
  areaShape[100015]=1. Размер менялся133.273 ->68.369 C4D units.
- Перевод type1, strength(1286,1286,1286), size_m(1.333,1.333) ->(0.684,0.684),
  radius_m0.1, spread_rad3.142, enabled1. Сам факт изменения размеров и Info
  `[resolved]` не является доказанной ошибкой перевода света или причиной CUDA.
- Material Mat, type5703/nodeBased0, source space empty: обычный classic source.
  Reader Info x92; Warning Default Specular layer4/data526336/distribution1/
  Fresnel0, skipped because another supported lobe selected / enabled Color
  takes priority, x92. Это отдельный повторяющийся diagnostic, не доказанная
  причина GPU illegal address и не основание подключать другой слой вслепую.
- Timing: clone15, export1344, first-frame1688, max-display-slice4 мс;
  trace `C:/Users/Feodor/AppData/Local/Temp/Cinecycles-IPR-48748-76475734.csv`,
  dropped0. dropped0 не исключает ошибку GPU и не подтверждает корректность кадра.

## Очередь дальнейшей работы

1. **P0 CUDA:** разобрать сохранённый CSV и worker/Feedback журнал вокруг error,
   соотнести revisions/ACK/обновления сцены, материала, света и ресурсы GPU.
   Сверять с готовыми session/device/queue механизмами закреплённого Cycles;
   не подменять diagnosis автоматическим перезапуском или ослаблением валидации.
   Без отдельного разрешения не воспроизводить рендер и не запускать GPU tests.
2. **P1 первый CC viewport:** формирование/публикация generation snapshot,
   первый material update, request/provider output и invalidation. Запрос не
   должен зависеть от добавления чужого объекта/материала. Причина ещё не доказана;
   не читать graph из ConfigureTextureProviderRequest/Draw и не дёргать scene export.
3. **P1 Corn Plant:** MissingUv на leaf bindings Cloner; найти, где теряется UV
   прототипа/кэша/instance. Не скрывать placeholder простым снятием флага.
4. **P1 цвет IPR:** сравнение decode/material/view transform с Hydrangea как
   положительным контролем; «gamma2,2» пока гипотеза. Не вводить компенсацию на глаз.
5. **P2 Feedback:** проверить полезность повторных Info x92, стабильность Warning
   ключей и семантику resolved при смене параметров. Новые сообщения объединять
   и не показывать обычное обновление значения как «восстановление ошибки».
   Сам по себе счётчик повторов не означает92 отдельных отказа.

В этом шаге исправления кода, сборки, установки и новые runtime-запуски не
выполнялись. Обновлены приоритеты и сохранены факты; реализация не заявляется.

CSV сохранён для следующего разбора: `E:/VIBECODE/Cinecycles/build/logs/triage/20261031-cuda44/Cinecycles-IPR-48748-76475734.csv`, SHA256 `d317afb36ec414284d36a81db1a6f9dab05b09d1e4b385ae55b427a1744609b1`.
