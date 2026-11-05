# Зависимости и референсы

| Компонент | Закреплённая ревизия / назначение |
|---|---|
| Official Cycles | a456b761034dda42c32eef9f4aae0fa5a5c9f604; third_party/cycles и build/deps/cycles-source |
| macOS arm64 libraries | 5a140a8ccc8c070221b1b06e2c6f89f136c5758d; gitlink lib/macos_arm64 из pinned Cycles, пока не скачаны |
| Windows libraries | 60d6e96b917568278d400a4024c98da0fb777338; build/deps/windows_x64 |
| OptiX SDK | fff65c2a7c592f1ea5f1661ad7d2381cf965f9bd; build/deps/optix-9.0.0 |
| CUDA toolkit | Текущий build helper использует build/deps/cuda-12.8, sm_89; профиль иных GPU требует отдельной проверки |
| Cinema SDK | Внешний SDK 2026.3; CMake SDK + MSVC2022; в Git не копируется |
| cgltf | 85cd62382dfea638278962690cf515023f33ed00; MIT, vendored header/LICENSE |
| LuxC4D | 7d0cc1fe6b4f5afd526d1b4ac7ec0df249b3d164; GPL-3.0-or-later, scene traversal/tags |
| Blender | 3894a0daa57f61a2c73c20156ef50817c1808170; integration reference intern/cycles/blender |
| CCSycles | b668554798df2545eae49e76a68669f015a12d5d; pass accumulator/wrapper reference, notices по файлам |
| RhinoCycles | 454a5b30fa78effff33c44e0ba0464074ff71a20; integration/sync reference |
| Maxon examples | 55bd2ff16df7e4ade24c5aed9aba8433dbfb5432; старые build files не заменяют SDK2026.3 |

Активный build/deps Cycles и third_party закреплены одинаково; SVM изменений
нет. lib/windows_x64 в build checkout может отражать состояние локальной
зависимости — это не патч SVM. Reference E:/VIBECODE/cycles может быть McNeel
веткой и не заменяет официальный pinned core.
tools/prepare_cycles.ps1 и build_cycles.ps1 содержат актуальные pinned checks;
чтение этих scripts не является разрешением их запускать.

CPU/OptiX собраны, OIDN в текущей зависимости отключён. OpenCL/OSL/USD/Hydra и
другие отключённые options не объявлять доступными по upstream feature list.
Перед публичной поставкой сверить лицензии SDK/зависимостей, необходимые
библиотеки, NVIDIA driver/GPU compatibility, подписи и full runtime package.
Точные исходные notices — [PROVENANCE](../../licenses/PROVENANCE.md).
