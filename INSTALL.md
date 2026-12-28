# Установка и сборка OpenMOC_HEX

[← Описание проекта](README.md)

Комплект рассчитан на [mit-crpg/OpenMOC, коммит `c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f`](https://github.com/mit-crpg/OpenMOC/commit/c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f). Инструкция ниже предполагает чистый исходный проект и отдельный каталог для патча.

## Как применить изменения

Для первой установки откройте Bash в каталоге, где можно создать две соседние папки. В `OpenMOC_HEX` находится патч, в `OpenMOC` выполняются сборка и установка.

```bash
git clone https://github.com/WuRmIxx/OpenMOC_HEX.git &&
git clone https://github.com/mit-crpg/OpenMOC.git &&
cd OpenMOC &&
git switch -c hexagonal-boundaries c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f
```

Из корня чистого OpenMOC проверьте и примените один патч.

```bash
patch=../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch
git apply --check "$patch" && git apply "$patch" &&
git apply --reverse --check "$patch" && git status --short
```

Проверка с `--reverse --check` оставляет изменения на месте. Ожидаются 12 изменённых файлов и новый `src/HexagonalBoundary.h`. Все 13 файлов, включая актуальные `Geometry.cpp` и `TrackGenerator.cpp`, уже учтены. Ничего копировать вручную не нужно. Для сборки используются оригинальные `config.py` и `openmoc/swig/openmoc.i`.

Полные файлы в `src/` и `openmoc/swig/` комплекта позволяют [сверить результат с патчем](TESTING.md#проверка-единого-патча). Для установки достаточно патча.

## Обновление

Если ранее применяли отдельные патчи HEX и таймера или добавляли таймеры вручную, сначала обновите комплект и проверьте состояние исходников. Выполните из корня OpenMOC при том же расположении каталогов.

```bash
patch=../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch
git -C ../OpenMOC_HEX pull --ff-only &&
if git apply --reverse --check "$patch" 2>/dev/null; then
    echo 'Все изменения уже присутствуют. Повторно применять патч не нужно.'
elif git apply --check "$patch"; then
    echo 'Патч применим. Выполните git apply "$patch".'
else
    echo 'Проверьте базовую версию и локальные правки. Используйте чистое рабочее дерево.'
fi
```

При конфликте оставьте текущие файлы на месте. Создайте отдельное рабочее дерево в свободном каталоге. Если базового коммита ещё нет в локальной истории, предварительно выполните `git fetch https://github.com/mit-crpg/OpenMOC.git c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f`.

```bash
git worktree add --detach ../OpenMOC-hex-clean c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f &&
cd ../OpenMOC-hex-clean &&
git apply --check ../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch &&
git apply ../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch
```

Для отката в дереве, куда применён только единый патч, сначала проверьте локальные изменения через `git status --short`. Команда `git apply --reverse --check "$patch"` проверяет возможность отката, а `git apply --reverse "$patch"` выполняет его. После отката пересоберите модуль.

## Сборка и запуск

Активируйте окружение Python с зависимостями OpenMOC. В Miniforge с уже настроенным окружением Python 3.7 это может быть `conda activate openmoc`. Для проверки профилирования использовались Python 3.12.16, GCC 14.2 и SWIG 3.0.12. Для Python 3.12 нужен совместимый `setuptools` с поддержкой `distutils`.

```bash
python --version
python -c 'import numpy, h5py, matplotlib, setuptools'
g++ --version
swig -version
```

После изменения `Timer.h` или смены точности нужна полная пересборка. Выполните в корне OpenMOC с применённым патчем. Блок сохраняет предыдущий `build` под другим именем. Значение `fp=double` выбирает двойную точность. Для воспроизведения проверки профилирования замените `double` на `single`.

```bash
export CC=gcc CXX=g++ LDSHARED="g++ -shared"
prefix="$PWD/.openmoc-install"
fp=double
if [ -d build ]; then
    mv build "build.backup.$(date +%s%N)"
fi &&
python setup.py install --cc=gcc --prefix "$prefix" --fp="$fp" &&
python setup.py install --cc=gcc --prefix "$prefix" --fp="$fp" --skip-build
```

Вторая команда копирует созданную SWIG-обёртку в локальный префикс без повторной компиляции. При ошибке сборки остановитесь и проверьте первую строку с `error:` в выводе компилятора.

### Выбор сборки для текущего терминала

После успешной сборки выполните в том же каталоге (в том числе если использовали отдельное рабочее дерево):

```bash
openmoc_build="$PWD/build/lib"
ls "$openmoc_build"/_openmoc*.so "$openmoc_build"/openmoc/openmoc.py &&
export PYTHONPATH="$openmoc_build${PYTHONPATH:+:$PYTHONPATH}"
```

Если `ls` не нашёл оба файла, проверьте `find build -name "_openmoc*.so"` и укажите соответствующий каталог вместо `build/lib`. Проверьте, что он содержит и `openmoc/openmoc.py`.

Так Python будет искать пакет и расширение `_openmoc` в каталоге сборки перед остальными путями из `PYTHONPATH` и пользовательским `site-packages`. Префикс установки сам по себе этого не гарантирует. Если указать `PYTHONPATH` только перед командой проверки, настройка не сохранится для запуска расчёта.

### Проверка перед расчётом

Перейдите в каталог с расчётным скриптом за пределами исходников OpenMOC. В том же терминале выполните:

```bash
python - "$openmoc_build" <<'PY'
import sys
from pathlib import Path

if not sys.argv[1]:
    sys.exit("Задайте openmoc_build в текущем терминале.")
build = Path(sys.argv[1]).resolve()
print("Python:", sys.executable)
import openmoc
import _openmoc

for module in (openmoc, _openmoc):
    path = Path(module.__file__).resolve()
    print(module.__name__, path)
    if build not in path.parents:
        sys.exit(f"Загружена другая сборка {module.__name__}. Ожидался каталог {build}")

from openmoc import Hex, HexLattice, TrackGenerator, Timer
timer = Timer()
if not all(hasattr(timer, key) for key in ("stopAndRecord", "printTimerReport")):
    sys.exit("Загружена сборка без обновлённого Timer. Пересоберите модуль и SWIG.")
print("Геометрия HEX и штатный Timer доступны.")
PY
```

После успешной проверки запускайте скрипт тем же интерпретатором из этого каталога. Если возникает `module 'openmoc' has no attribute 'HexLattice'` и путь ведёт в `~/.local/lib/python3.7/site-packages`, проверьте настройку `PYTHONPATH` выше. Если путь ведёт в каталог задачи, проверьте, нет ли рядом со скриптом файла `openmoc.py` или пакета `openmoc`, который перекрывает сборку.

### Сохранение настройки в Conda или Miniforge

По желанию после проверки сохраните текущий путь для активного окружения. Пример для окружения `openmoc`:

```bash
conda env config vars set PYTHONPATH="$PYTHONPATH"
conda deactivate
conda activate openmoc
```

Команда сохраняет **весь** текущий `PYTHONPATH`, включая дополнительные каталоги. Если они нужны только в текущем терминале, пропустите этот шаг. При переносе или удалении каталога сборки обновите путь. Чтобы снять настройку, выполните `conda env config vars unset PYTHONPATH` и заново активируйте окружение.

## Профилирование

В существующем скрипте после `solver.computeEigenvalue(...)` достаточно вызвать `solver.printTimerReport()`, чтобы увидеть измеренные этапы C++. Для этапов, которыми управляет скрипт, используйте тот же `openmoc.Timer`. Пример ниже показывает места вызовов. Вместо комментариев оставьте соответствующие операции вашей модели.

```python
import openmoc

timer = openmoc.Timer()
timer.clearSplits()                 # Один раз перед новой задачей
timer.startTimer()                  # Внешний интервал Run time

timer.startTimer()                  # Все операции с материалами
timer.startTimer()
# Загрузите материалы через materialize.load_from_hdf5(...)
timer.stopAndRecord("HDF5 loading")
# Проверьте материалы
timer.stopAndRecord("Materials")

timer.startTimer()
timer.startTimer()
# Создайте HexLattice и заполните ячейки
timer.stopAndRecord("HexLattice")
# Создайте остальные объекты модели и задайте geometry
timer.stopAndRecord("Geometry")

geometry.initializeFlatSourceRegions()
tracks = openmoc.TrackGenerator(geometry, 24, 0.05)
tracks.setNumThreads(1)
tracks.generateTracks()
tracks.initializeVolumes()

timer.startTimer()
solver = openmoc.CPUSolver(tracks)
solver.setNumThreads(4)
timer.stopAndRecord("Solver setup")
solver.computeEigenvalue(2000)

# Если строите графики, оберните их в отдельный интервал Plotting
timer.stopAndRecord("Run time")
solver.printTimerReport()
```

Для запуска без решателя завершите `Run time` после подготовки модели и вызовите `timer.printTimerReport()`. За один запуск вызывайте один из двух методов отчёта. Не измеряйте повторно вызовы, которые уже профилируются в C++. Обозначения всех интервалов приведены в [карте таймеров](docs/CHANGES.md#интервалы-таймера).

При стандартном уровне журналирования отчёт виден в терминале и файле `log/openmoc-*.log` в каталоге вывода OpenMOC. [Пример и проверка отчёта](TESTING.md#пример-timing-report).

Подробнее о зависимостях и параметрах сборки — в [руководстве OpenMOC](https://mit-crpg.github.io/OpenMOC/usersguide/install.html).

[Проверки и тестирование](TESTING.md) · [Карта изменений](docs/CHANGES.md)
