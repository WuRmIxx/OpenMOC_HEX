# Установка и сборка OpenMOC_HEX

[← Описание проекта](README.md)

Комплект рассчитан на [mit-crpg/OpenMOC, коммит `c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f`](https://github.com/mit-crpg/OpenMOC/commit/c9ac4e1ecc9c13bacb44fd470f7fce8c9355606f). Инструкция ниже предполагает чистый исходный проект и отдельный каталог для патча.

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

`git diff --stat` покажет изменения в существующих файлах, а `git status --short` также покажет один новый файл. Для ручного переноса скопируйте все 10 файлов по путям из [таблицы изменений](docs/CHANGES.md#файлы-и-строки), сохранив структуру каталогов.

При обновлении с предыдущего комплекта создайте чистое рабочее дерево на базовом коммите и заново примените патч. Оригинальные `config.py` и `openmoc/swig/openmoc.i` из базового OpenMOC остаются необходимыми для сборки; копировать их из этого комплекта больше не нужно.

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

from openmoc import Hex, HexLattice, TrackGenerator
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

[Проверки и тестирование](TESTING.md) · [Карта изменений](docs/CHANGES.md)
