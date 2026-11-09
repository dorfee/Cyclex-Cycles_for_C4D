# Внешние материалы для дальнейшей разработки

- E:/VIBECODE/MatConverters и DunHouGo/renderEngine — RS ports/graph conventions;
  читать исходники, не выполнять wrappers для исследования. Публичный SDK остаётся
  контрактом, не названия из сторонней статьи.
- E:/VIBECODE/cycles4d-manual: index.html, CINECYCLES_NOTES_RU.md, CONTENTS.md,
  DOWNLOAD_MANIFEST.json. Сохранено 795 файлов/170 HTML, три image404; закрытого
  adapter source там нет. Полезны UV context/TextureTag, masks/decals, IES/World,
  units и camera deltas; не наследовать OpenCL/старые defaults. Архив отдельно,
  не перепубликуется в нашем репозитории.
- FunRay reference inventory не обнаружил renderer sources: это не подтверждённый
  SDK2026 port. Не исполнять download scripts/бинарники из такого справочника.
- Hydra H0 — no-go на замену текущего direct backend без нового обоснования.
  Старые LOC/скорость нельзя выдавать за доказанный benchmark или переносить
  численные выводы на изменившийся код.
- U-Render 2021.1.3 (R23, закрытый бинарник): статический разбор ресурсов/строк —
  `local/research/urender/` (не публикуется). Полезна архитектура bridge: описание
  сцены с ID+hash, Mesh/Instance, манифест, политики live-обновления (гипотеза SP
  в TODO). Шейдеры/код не копировать; до Ghidra-проверки это наблюдения, не факты.
- Старые обзорные статьи/экспорт чата в backup — подсказки, не SDK-факты.
  Список upstream references/SHAs — dependencies.md и licenses/PROVENANCE.md.
