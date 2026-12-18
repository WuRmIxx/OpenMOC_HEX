# OpenMOC с гексагональной геометрией и сектором 60°

Комплект содержит 14 изменённых и новых файлов OpenMOC, единый патч и карту правок. Патч рассчитан на [mit-crpg/OpenMOC, коммит `c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f`](https://github.com/mit-crpg/OpenMOC/commit/c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f). Тесты, демонстрационные задачи и результаты расчётов в комплект не входят. Исходная лицензия OpenMOC находится в файле [LICENSE](LICENSE).

## Как применить изменения

Расположите этот комплект рядом с чистой копией OpenMOC.

```bash
git clone https://github.com/WuRmIxx/OpenMOC_HEX.git
git clone https://github.com/mit-crpg/OpenMOC.git
cd OpenMOC
git switch -c hexagonal-boundaries c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f
git apply --check ../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch &&
  git apply ../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch
git diff --stat
git status --short
```

Если Git сообщает, что ветка `hexagonal-boundaries` уже существует, выполните из каталога `OpenMOC` следующий блок. Он использует существующую ветку и проверяет, применён ли патч.

```bash
git switch hexagonal-boundaries && (
  patch=../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch
  if git apply --reverse --check "$patch" 2>/dev/null; then
    echo 'Патч уже применён.'
  elif git apply --check "$patch"; then
    git apply "$patch"
  else
    exit 1
  fi
)
```

### Если патч конфликтует с текущими файлами

Если обе проверки завершаются ошибкой, создайте отдельное рабочее дерево на базовом коммите. Этот способ позволяет собрать версию из патча и сохранить локальные правки в исходном каталоге. Выполните из каталога `OpenMOC`. Для нового рабочего дерева выберите свободное имя каталога.

```bash
git worktree add --detach ../OpenMOC-hex-clean c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f &&
  cd ../OpenMOC-hex-clean &&
  git apply --check ../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch &&
  git apply ../OpenMOC_HEX/openmoc-hexagonal-boundaries.patch
```

Если базового коммита нет в локальной истории, загрузите его командой `git fetch https://github.com/mit-crpg/OpenMOC.git c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f` и повторите блок. Исходная рабочая копия остаётся доступна в каталоге `OpenMOC`.

`git diff --stat` покажет изменения в существующих файлах, а `git status --short` также покажет три новых файла. Для ручного переноса скопируйте все 14 файлов по путям из таблицы, сохранив структуру каталогов.

## Сборка и запуск с Python 3.7

Активируйте окружение с зависимостями OpenMOC. Убедитесь, что компилятор C++ и SWIG доступны в `PATH`. Из корня OpenMOC с применённым патчем выполните:

```bash
python setup.py install --prefix "$PWD/.openmoc-install" --fp=double
```

### Выбор сборки для текущего терминала

После успешной сборки выполните в том же каталоге (в том числе если использовали отдельное рабочее дерево):

```bash
openmoc_build="$PWD/build/lib"
export PYTHONPATH="$openmoc_build${PYTHONPATH:+:$PYTHONPATH}"
```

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

from openmoc import Hex, HexLattice, TrackGenerator, TrackGeneratorSector
print("Интерфейс OpenMOC HEX доступен.")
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

Подробнее о зависимостях и параметрах сборки — в [руководстве OpenMOC](https://mit-crpg.github.io/OpenMOC/usersguide/install.html).

## Что изменилось

Штатный двумерный `TrackGenerator` обрабатывает правильный шестигранник и равносторонний сектор 60°. Внешняя граница должна принадлежать одной корневой ячейке. Одна из сторон должна быть параллельна X или Y. Задайте положительное число азимутов, кратное 12, и `REFLECTIVE` или `VACUUM` для каждой стороны. Эта ветка использует явную 2D-трассировку и требует отключить CMFD, декомпозицию области и разбиение на прямоугольные модули.

`Hex` задаёт правильную гексагональную призму. `HexLattice` размещает вселенные в целочисленных координатах `(q, r)`. Заполните все плитки, пересекающие границу объёмлющей ячейки. Граничные условия задаются на объёмлющей ячейке. Для `HexLattice` код выдаёт явную ошибку при 3D-трассировке и записи файла перезапуска геометрии.

Экспериментальный класс `TrackGeneratorSector` включён вместе с его настройками сборки и SWIG. Обычный `TrackGenerator` поддерживает равносторонний сектор через общую ветку построения треков для треугольника и шестигранника.

## Файлы и строки

Номера относятся к файлам после применения патча. Для одной операции удаления указан номер строки в базовой версии. Ссылки открывают соответствующие фрагменты.

| Файл | Строки | Содержание правки |
| --- | --- | --- |
| `config.py` | [136](config.py#L136) | Подключение `TrackGeneratorSector.cpp` к сборке. |
| `openmoc/swig/openmoc.i` | [43](openmoc/swig/openmoc.i#L43), [177](openmoc/swig/openmoc.i#L177) | Подключение заголовка экспериментального генератора к C++-обёртке и интерфейсу Python. |
| `openmoc/swig/thisown.i` | [178–190](openmoc/swig/thisown.i#L178-L190) | Удержание объекта `Universe`, переданного в `HexLattice.setUniverse`, после освобождения его Python-обёртки. |
| `src/Geometry.cpp` | [1873–1874](src/Geometry.cpp#L1873-L1874), [1876](src/Geometry.cpp#L1876), [1891–1900](src/Geometry.cpp#L1891-L1900), [3525–3533](src/Geometry.cpp#L3525-L3533), [3709–3714](src/Geometry.cpp#L3709-L3714), [3790 в базовой версии](https://github.com/mit-crpg/OpenMOC/blob/c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f/src/Geometry.cpp#L3790) | Знак в ключах плоских областей источника (FSR), обход `HexLattice` при сборе высот по Z и проверка поддержки формата перезапуска с переносом объявления карты вселенных. |
| `src/HexagonalBoundary.h` | [1–54](src/HexagonalBoundary.h#L1-L54), новый файл | Внутренние структуры граней, вершин и параметров внешней границы. |
| `src/Region.cpp` | [2](src/Region.cpp#L2), [1037–1139](src/Region.cpp#L1037-L1139) | Реализация гексагональной области `Hex` и её граничных условий. |
| `src/Region.h` | [15](src/Region.h#L15), [17](src/Region.h#L17), [25](src/Region.h#L25), [178–207](src/Region.h#L178-L207) | Объявление класса `Hex` и зависимости заголовка. |
| `src/TrackGenerator.cpp` | [2–3](src/TrackGenerator.cpp#L2-L3), [5](src/TrackGenerator.cpp#L5), [7–26](src/TrackGenerator.cpp#L7-L26), [975–997](src/TrackGenerator.cpp#L975-L997), [1126–1333](src/TrackGenerator.cpp#L1126-L1333) | Распознавание внешней границы, выбор согласованных азимутов и шага, построение треков и связывание отражённых концов. |
| `src/TrackGenerator.h` | [46–47](src/TrackGenerator.h#L46-L47), [149](src/TrackGenerator.h#L149) | Предварительное объявление структуры границы и объявление общего метода инициализации треков. |
| `src/TrackGenerator3D.cpp` | [1553–1557](src/TrackGenerator3D.cpp#L1553-L1557) | Проверка, которая останавливает 3D-трассировку при наличии `HexLattice`. |
| `src/TrackGeneratorSector.cpp` | [1–428](src/TrackGeneratorSector.cpp#L1-L428), новый файл | Реализация экспериментального генератора сектора. |
| `src/TrackGeneratorSector.h` | [1–57](src/TrackGeneratorSector.h#L1-L57), новый файл | Объявление экспериментального генератора сектора. |
| `src/Universe.cpp` | [2–5](src/Universe.cpp#L2-L5), [9–199](src/Universe.cpp#L9-L199), [1133–1142](src/Universe.cpp#L1133-L1142), [2625–2797](src/Universe.cpp#L2625-L2797) | Распознавание треугольника и шестигранника, вычисление габаритов по вершинам, реализация поиска плиток и пересечения граней `HexLattice`. |
| `src/Universe.h` | [18](src/Universe.h#L18), [47–50](src/Universe.h#L47-L50), [131](src/Universe.h#L131), [133](src/Universe.h#L133), [143–144](src/Universe.h#L143-L144), [146–147](src/Universe.h#L146-L147), [227–234](src/Universe.h#L227-L234), [237–240](src/Universe.h#L237-L240), [257–258](src/Universe.h#L257-L258), [260–262](src/Universe.h#L260-L262), [285–318](src/Universe.h#L285-L318) | Тип `HEX_LATTICE`, виртуальные методы для специализированной решётки и объявление `HexLattice`. |
