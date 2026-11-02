# Материалы, свет и финальный рендер — оставшийся PLAN-16

## Что сохраняем
Один Cycles backend и два authoring семейства Cyclex / Cycles (Blender), прежние
IDs. Общий reader для временного IPR descriptor и редактируемого converter result.
Приоритет: собственный авторский граф → поддержанный RS граф → classic/PBR;
открытый Node Editor space не определяет источник. Исходные graphs/tags/UV не
меняются автоматическим IPR. Модельный converter с 3 Result и единым Undo уже есть.

Поддерживаемая часть PBR включает Base Color/Weight, Roughness, Metalness, IOR,
Opacity, Normal+Bump, Transmission, Emission, Coat/Sheen. Приближения адресно
диагностируются; это не объявление полного OpenPBR/процедурного RS.

## Материалы и назначения: завершить/принять
- Classic: включённый Color имеет приоритет; выключенный не блокирует верхний
  активный Lambertian/Oren–Nayar. Glossy/base/coat выбираются по активным слоям,
  Metallic по Fresnel Conductor/Dielectric, не имени; log Layer ID/Data ID/reason.
- Layer/Filter/Colorizer/Fusion обходятся по публичным links/Layer Shader API.
  Сохранять image → промежуточная цепь → порт; неоднозначность даёт константу
  входа/явную диагностику, а не произвольный Bitmap. Depth/cycle guards обязательны.
- Inventory отдельно от used graph. Loose images не грузятся/не идут worker;
  converter сохраняет loose nodes. Filename guessing только явная опция.
- Проверить Livery.2 (Color off, Lambertian nested Bitmap/Normal), Monstera
  (Normal Map→Bump.Base Normal→Surface.Normal), Office и Sprite/RaySwitch:
  текущие обходы промежуточных узлов — приближения, не их полная поддержка.
- Принять SDK Flat/Cubic axis/offset/tiling и generated UV без мутации сцены;
  projected Normal/Bump остаётся отдельным ограничением. Проверить tag material
  через GetMaterial()/ID, selection/Side/не-UVW и C4D Layers/material tag stack.
- C4D Layers не закрывать фактом Reflectance/Layer Shader: это разные механизмы.
- Правки/назначения/new graphs/Undo без Reload и geometry resend; native/converter
  поддержанная часть нормализуется одинаково. [Текущие баги](../issues/materials-viewport.md).

## Свет и RS camera
L0 инвентарь/typed diagnostic готов; [native/RS parameters](../reference/light-parameters.md)
и JSON сохраняют реальные IDs/типы. Полная поддержка всех типов ещё не реализована.
Порядок: сверить SDK params/units/defaults → таблица выбора → ready Cycles nodes →
раздельная приёмка. Native Omni/Area Rectangle/Disc уже есть; далее Spot/Infinite/Sun,
Area variants и RS physical/dome/IES/portal/background/World согласно фактическому
SDK. Unsupported источник пропускать с Warning, без отказа всей пригодной сцены.
Не угадывать enum через неверный GeData type, не менять units/normalization молча.
Light tags управляют только реализованными свойствами; скрытые заглушки не оживлять.
Generated lights/Cloner registry и native visibility должны переживать дельты.

RS Perspective scene/hidden editor: matrix, framing/shift/pixel aspect, DOF/f-number,
focus target+offset и bokeh используют готовую Cycles camera. Autofocus — manual
distance с предупреждением; exposure/post/distortion/new projections не переводятся.
Проверить движущийся target и camera-only deltas без geometry.

## Picture Viewer / Advanced / Team Render
Код подготовлен/собран начиная с .46, runtime-матрица ещё открыта. Общие profiles
IPR/Final, defaults новых документов 1024/4096/OptiX; legacy scenes сохраняют
свои эффективные значения. [Поля и API](../reference/render-settings.md),
[матрица](../reference/render-compatibility.json).
Штатные Output/Save/frame range, SkipRenderProcess→INNER/open→VPBuffer::SetLine,
TestBreak, progress; перед Final остановить и дренировать IPR, без auto-resume.
Albedo/normal денойза внутренние. Файлы сохраняет Cinema.
Проверить alpha association PNG/EXR Straight Alpha ON/OFF, Region borders,
два Final, Final после IPR, закрытие PV/выход, VRAM/отмену и несовместимый worker.
Team animation и single-frame — разные native SDK adapters: >=2 hosts, assets,
tile/job/attempt identities, retry/disconnect/idempotent assembly и full-frame denoise.
Distributed single-frame Time Limit пока отклоняется; budget надо реализовать.
Stereo/user Multi-Pass и непроверенные sync RenderDocument/scripts/CLI/Queue не
подменять Combined/другим маршрутом молча. Неподдержанная опция останавливает
конкретное задание, не отключает остальные варианты Team Render.
