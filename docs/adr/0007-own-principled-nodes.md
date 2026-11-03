# ADR 0007 — собственное пространство узлов и два семейства

Принято и реализовано: авторинг не требует установленного/лицензированного RS.
Использовать публичный Maxon NodeSpace/Node Editor и готовые Cycles ShaderGraph,
Principled/Normal/Bump/ImageManager. Один backend, семейства Cyclex и Cycles
(Blender). Новые visible labels не меняют technical org.cinecycles.* / node / port
IDs и сохранённые пользовательские graphs/names.

Общий reader нормализует native/RS поддержанную часть для IPR и converter.
Automatic IPR не переписывает исходную сцену. Конвертер выполняет явный результат
inside source / copies only / copies+reassign, одним Undo и с сохранением источника.
Image/data spaces, Base Weight/Emission Strength и Normal+Bump различаются.
Неподдержанные цепочки сохраняют доступные связи/constant fallback с диагностикой;
произвольную первую texture не выбирать. Полная parity/процедуры не обещаны.
Текущие MaterialDesc6/v5 — shared; [reader/конвертер](../reference/materials.md).
