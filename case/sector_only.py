"""Сектор ТВС 60°, 63 группы. Требуется OpenMOC_HEX.

python sector_only.py                   расчёт с отражающими границами
python sector_only.py --geometry-only   только геометрия и треки
python sector_only.py --threads 4 --plots расчёт и карта материалов

Для замены сечений измените блок MATR в sector-mgxs-hdf5.py.
При первом запуске и после изменения этого файла HDF5 создаётся автоматически.
"""

import time

if __name__ == '__main__':
    program_start = time.perf_counter()

import argparse
import math
from pathlib import Path
import runpy

import openmoc
import openmoc.materialize as materialize


###############################################################################
#                            Параметры расчёта
###############################################################################

num_threads = 4
num_azim = 24
azim_spacing = 0.05
tolerance = 1.e-5
max_iters = 2000

pitch = 1.275
width = 23.6
sqrt3 = math.sqrt(3.)
folder = Path(__file__).resolve().parent
mgxs = folder / 'sector-mgxs.h5'
writer = folder / 'sector-mgxs-hdf5.py'


###############################################################################
#                         Карта сектора и материалы
###############################################################################

# F = ТВЭЛ (C01), G = канал (C02), CTR = центр (C03), E и K = край (C04, C05).
# В нижней строке r = 0. В каждой строке q растёт от 0 слева направо.
# Порядок MATR восстановлен по блокам и Flux из genxcros.out.
# Для каждой позиции указаны номера MATR от центра к периферии.
# Например, 306 означает материал MATR306. Номера можно менять прямо здесь.

layout = [
    [                                                                             'K02'],
    [                                                                      'F53', 'E10'],
    [                                                               'F54', 'F44', 'E09'],
    [                                                        'F55', 'F45', 'F35', 'E08'],
    [                                                 'F56', 'F46', 'F36', 'F28', 'E07'],
    [                                          'F57', 'F47', 'F37', 'F29', 'F21', 'E06'],
    [                                   'G04', 'F48', 'F38', 'F30', 'F22', 'F16', 'E05'],
    [                            'F58', 'F49', 'F39', 'F31', 'F23', 'F17', 'F11', 'E04'],
    [                     'F59', 'F50', 'F40', 'G02', 'F24', 'F18', 'F12', 'F07', 'E03'],
    [              'F60', 'G03', 'F41', 'F32', 'F25', 'F19', 'F13', 'F08', 'F04', 'E02'],
    [       'F61', 'F51', 'F42', 'F33', 'F26', 'F20', 'F14', 'F09', 'F05', 'F02', 'E01'],
    ['CTR', 'F52', 'F43', 'F34', 'F27', 'G01', 'F15', 'F10', 'F06', 'F03', 'F01', 'K01'],
]

zones = {
    # C01    Топливо 1–5              Обол.  Вода 7–8
    'F01': (  1,   2,   3,   4,   5, 306, 372, 373),
    'F02': (  6,   7,   8,   9,  10, 307, 374, 375),
    'F03': ( 11,  12,  13,  14,  15, 308, 376, 377),
    'F04': ( 16,  17,  18,  19,  20, 309, 378, 379),
    'F05': ( 21,  22,  23,  24,  25, 310, 380, 381),
    'F06': ( 26,  27,  28,  29,  30, 311, 382, 383),
    'F07': ( 31,  32,  33,  34,  35, 312, 384, 385),
    'F08': ( 36,  37,  38,  39,  40, 313, 386, 387),
    'F09': ( 41,  42,  43,  44,  45, 314, 388, 389),
    'F10': ( 46,  47,  48,  49,  50, 315, 390, 391),
    'F11': ( 51,  52,  53,  54,  55, 316, 392, 393),
    'F12': ( 56,  57,  58,  59,  60, 317, 394, 395),
    'F13': ( 61,  62,  63,  64,  65, 318, 396, 397),
    'F14': ( 66,  67,  68,  69,  70, 319, 398, 399),
    'F15': ( 71,  72,  73,  74,  75, 320, 400, 401),
    'F16': ( 76,  77,  78,  79,  80, 321, 402, 403),
    'F17': ( 81,  82,  83,  84,  85, 322, 404, 405),
    'F18': ( 86,  87,  88,  89,  90, 323, 406, 407),
    'F19': ( 91,  92,  93,  94,  95, 324, 408, 409),
    'F20': ( 96,  97,  98,  99, 100, 325, 410, 411),
    'F21': (101, 102, 103, 104, 105, 326, 412, 413),
    'F22': (106, 107, 108, 109, 110, 327, 414, 415),
    'F23': (111, 112, 113, 114, 115, 328, 416, 417),
    'F24': (116, 117, 118, 119, 120, 329, 418, 419),
    'F25': (121, 122, 123, 124, 125, 330, 420, 421),
    'F26': (126, 127, 128, 129, 130, 331, 422, 423),
    'F27': (131, 132, 133, 134, 135, 332, 424, 425),
    'F28': (136, 137, 138, 139, 140, 333, 426, 427),
    'F29': (141, 142, 143, 144, 145, 334, 428, 429),
    'F30': (146, 147, 148, 149, 150, 335, 430, 431),
    'F31': (151, 152, 153, 154, 155, 336, 432, 433),
    'F32': (156, 157, 158, 159, 160, 337, 434, 435),
    'F33': (161, 162, 163, 164, 165, 338, 436, 437),
    'F34': (166, 167, 168, 169, 170, 339, 438, 439),
    'F35': (171, 172, 173, 174, 175, 340, 440, 441),
    'F36': (176, 177, 178, 179, 180, 341, 442, 443),
    'F37': (181, 182, 183, 184, 185, 342, 444, 445),
    'F38': (186, 187, 188, 189, 190, 343, 446, 447),
    'F39': (191, 192, 193, 194, 195, 344, 448, 449),
    'F40': (196, 197, 198, 199, 200, 345, 450, 451),
    'F41': (201, 202, 203, 204, 205, 346, 452, 453),
    'F42': (206, 207, 208, 209, 210, 347, 454, 455),
    'F43': (211, 212, 213, 214, 215, 348, 456, 457),
    'F44': (216, 217, 218, 219, 220, 349, 458, 459),
    'F45': (221, 222, 223, 224, 225, 350, 460, 461),
    'F46': (226, 227, 228, 229, 230, 351, 462, 463),
    'F47': (231, 232, 233, 234, 235, 352, 464, 465),
    'F48': (236, 237, 238, 239, 240, 353, 466, 467),
    'F49': (241, 242, 243, 244, 245, 354, 468, 469),
    'F50': (246, 247, 248, 249, 250, 355, 470, 471),
    'F51': (251, 252, 253, 254, 255, 356, 472, 473),
    'F52': (256, 257, 258, 259, 260, 357, 474, 475),
    'F53': (261, 262, 263, 264, 265, 358, 476, 477),
    'F54': (266, 267, 268, 269, 270, 359, 478, 479),
    'F55': (271, 272, 273, 274, 275, 360, 480, 481),
    'F56': (276, 277, 278, 279, 280, 361, 482, 483),
    'F57': (281, 282, 283, 284, 285, 362, 484, 485),
    'F58': (286, 287, 288, 289, 290, 363, 486, 487),
    'F59': (291, 292, 293, 294, 295, 364, 488, 489),
    'F60': (296, 297, 298, 299, 300, 365, 490, 491),
    'F61': (301, 302, 303, 304, 305, 366, 492, 493),
    # C02    Вода, вода, металл, вода
    'G01': (494, 495, 367, 498),
    'G02': (499, 500, 368, 503),
    'G03': (504, 505, 369, 508),
    'G04': (509, 510, 370, 513),
    # C03    Вода, вода, металл, вода, вода
    'CTR': (514, 515, 371, 516, 517),
    # C04    Прямые участки грани
    'E01': (518, 519, 520),
    'E02': (521, 522, 523),
    'E03': (524, 525, 526),
    'E04': (527, 528, 529),
    'E05': (530, 531, 532),
    'E06': (533, 534, 535),
    'E07': (536, 537, 538),
    'E08': (539, 540, 541),
    'E09': (542, 543, 544),
    'E10': (545, 546, 547),
    # C05    Углы сектора
    'K01': (548, 549, 550),
    'K02': (551, 552, 553),
}


###############################################################################
#                           Загрузка из HDF5
###############################################################################

def load_materials(path=mgxs, times=None):
    path = Path(path).resolve()
    if path == mgxs and writer.exists() and (
            not path.exists() or writer.stat().st_mtime_ns > path.stat().st_mtime_ns):
        start = time.perf_counter()
        print('Создание sector-mgxs.h5 ...', flush=True)
        runpy.run_path(str(writer))['write_hdf5'](path)
        if times is not None:
            times['write'] = time.perf_counter() - start

    start = time.perf_counter()
    materials = materialize.load_from_hdf5(path.name, str(path.parent))
    if times is not None:
        times['read'] = time.perf_counter() - start
    used = {n for row in layout for label in row for n in zones[label]}
    if not used.issubset(materials):
        raise ValueError('В HDF5 нужны числовые ID зон. Запустите sector-mgxs-hdf5.py.')
    if used.intersection({496, 497, 501, 502, 506, 507, 511, 512}):
        raise ValueError('В карте указана пустая зона genxcros')
    if any(materials[n].getNumEnergyGroups() != 63 for n in used):
        raise ValueError('Ожидается 63 группы')
    # В исходной библиотеке у 18 активных материалов Total[63] равен нулю.
    # OpenMOC подставляет ZERO_SIGMA_T при загрузке, сам HDF5 не меняется.
    for n, material in materials.items():
        material.setName('MATR%d' % n)
    return materials


###############################################################################
#                     Поверхности, ячейки и вселенные
###############################################################################

radii = {
    'F': (0.17262, 0.24413, 0.29899, 0.34525, 0.38600, 0.45820, 0.57362),
    'G': (0.38537, 0.54500, 0.63230),
    'C': (0.33941, 0.48000, 0.56260, 0.61832),
}
depths = {'E': (0.511248, 0.442552), 'K': (0.433620, 0.383981)}


def make_pin(label, materials):
    pin = openmoc.Universe(name=label)
    kind = label[0]
    if kind in radii:
        surfaces = [openmoc.ZCylinder(x=0., y=0., radius=r) for r in radii[kind]]
    else:
        surfaces = [openmoc.Plane(sqrt3 / 2, 0.5, 0., d) for d in depths[kind]]

    if len(zones[label]) != len(surfaces) + 1:
        raise ValueError('Проверьте число зон в ' + label)
    for i, n in enumerate(zones[label]):
        cell = openmoc.Cell(name='%s zone %d MATR%d' % (label, i+1, n))
        cell.setFill(materials[n])
        if i > 0:
            cell.addSurface(+1, surfaces[i-1])
        if i < len(surfaces):
            cell.addSurface(-1, surfaces[i])
        pin.addCell(cell)
    return pin


###############################################################################
#                       Гексагональная решётка
###############################################################################

def make_layout(materials):
    lattice = openmoc.HexLattice(pitch=pitch, orientation=0, name='Sector layout')
    for r, row in enumerate(reversed(layout)):
        for q, label in enumerate(row):
            lattice.setUniverse(q, r, make_pin(label, materials))
    return lattice


###############################################################################
#                       Границы сектора и геометрия
###############################################################################

def build_geometry(outer_boundary=openmoc.REFLECTIVE, h5_path=mgxs, times=None):
    """Вернуть геометрию сектора и список Universe плиток по r, затем q."""
    start = time.perf_counter()
    materials = load_materials(h5_path, times)
    geometry_start = time.perf_counter()
    lattice = make_layout(materials)
    if times is not None:
        times['lattice'] = time.perf_counter() - geometry_start
        times['materials'] = geometry_start - start

    bottom = openmoc.Plane(0., 1., 0., 0.)
    diagonal = openmoc.Plane(sqrt3 / 2, -0.5, 0., 0.)
    outer = openmoc.Plane(sqrt3 / 2, 0.5, 0., -width / 2)
    bottom.setBoundaryType(openmoc.REFLECTIVE)
    diagonal.setBoundaryType(openmoc.REFLECTIVE)
    outer.setBoundaryType(outer_boundary)

    sector = openmoc.Cell(name='Sector 0')
    sector.setFill(lattice)
    sector.addSurface(+1, bottom)
    sector.addSurface(+1, diagonal)
    sector.addSurface(-1, outer)

    root = openmoc.Universe(name='Root')
    root.addCell(sector)
    geometry = openmoc.Geometry()
    geometry.setRootUniverse(root)

    tiles = [lattice.getUniverse(q, r, 0)
             for r, row in enumerate(reversed(layout))
             for q, _ in enumerate(row)]
    if times is not None:
        times['geometry'] = time.perf_counter() - geometry_start
    return geometry, tiles


###############################################################################
#                          Треки и расчёт k_eff
###############################################################################

def print_timing_report(times, timer, iterations, total):
    """Вложенные строки входят в родительский этап. Проценты от всего запуска."""
    split = timer.getSplit
    accounted = 0.

    def row(label, seconds, depth=0):
        nonlocal accounted
        if depth == 0:
            accounted += seconds
        name = '  ' * depth + label
        print(f'{name:<46} {seconds:12.6f} {100 * seconds / total:9.3f}%')

    print('\nTIMING REPORT')
    print(f'{"Этап (отступ — часть этапа выше)":<46} {"Секунды":>12} {"От общего":>10}')
    if 'startup' in times:
        row('Импорт и параметры запуска', times['startup'])
    row('Материалы', times['materials'])
    if 'write' in times:
        row('Создание HDF5', times['write'], 1)
    row('Загрузка из HDF5', times['read'], 1)
    row('Геометрия', times['geometry'])
    row('HexLattice и заполнение ячеек', times['lattice'], 1)
    row('Инициализация FSR', split('FSR initialization'))
    row('Генерация лучей', split('Track Generation Time'))
    row('Создание лучей', split('Track initialization'), 1)
    row('Сегментация', split('Track segmentation'), 1)
    row('Инициализация объёмов', split('Volume initialization'))
    row('Расчёт объёмов FSR', times['volumes'], 1)
    row('Проверка площади и материалов', times['checks'])
    if iterations is not None:
        row('Создание и настройка CPUSolver', times['setup'])
        row('Решение (computeEigenvalue)', split('Total time'))
        row('Инициализация решателя', split('Solver initialization'), 1)
        # getFSRVolumes вызывается ещё раз внутри Solver::initializeFSRs.
        row('Пересчёт объёмов FSR', split('FSR volume calculation') - times['volumes'], 2)
        loop = split('Eigenvalue iterations')
        row('Итерационный цикл', loop, 1)
        row('Транспортные проходы', split('Transport Sweep'), 2)
    if 'plots' in times:
        row('Построение графиков', times['plots'])
    row('Прочие операции', total - accounted)
    print('-' * 70)
    row('Полное время', total)
    if iterations:
        print(f'Среднее время итерации ({iterations} ит.) = {loop / iterations:.9f} с')


def run(args, started=None):
    now = time.perf_counter()
    times = {}
    if started is None:
        started = now
    else:
        times['startup'] = now - started
    timer = openmoc.Timer()
    timer.clearSplits()  # Общая таблица OpenMOC. Один сброс на запуск.
    boundary = openmoc.REFLECTIVE if args.outer_bc == 'reflective' else openmoc.VACUUM
    geometry, _ = build_geometry(boundary, args.h5, times)
    geometry.initializeFlatSourceRegions()
    if not timer.getSplit('FSR initialization'):
        raise RuntimeError('Пересоберите OpenMOC с таймерами и проверьте путь импорта.')

    track_generator = openmoc.TrackGenerator(geometry, args.num_azim, args.spacing)
    track_generator.setNumThreads(1)  # Последовательная трассировка, параллельный решатель
    track_generator.generateTracks()
    track_generator.initializeVolumes()
    times['volumes'] = timer.getSplit('FSR volume calculation')

    start = time.perf_counter()
    count = geometry.getNumFSRs()
    area = sum(track_generator.getFSRVolume(i) for i in range(count))
    if not math.isclose(area, width**2/(4*sqrt3), rel_tol=5.e-6):
        raise RuntimeError('Проверьте площадь модели и шаг треков')
    expected = [n for row in layout for label in row for n in zones[label]]
    actual = [geometry.findFSRMaterial(i).getId() for i in range(count)]
    if sorted(actual) != sorted(expected):
        raise RuntimeError('Номера материалов в FSR расходятся с картой зон')
    print('sector: %d FSR, %.6f cm^2' % (count, area), flush=True)
    times['checks'] = time.perf_counter() - start

    iterations = None
    if args.solve:
        start = time.perf_counter()
        solver = openmoc.CPUSolver(track_generator)
        solver.setNumThreads(args.threads)
        solver.setConvergenceThreshold(tolerance)
        times['setup'] = time.perf_counter() - start
        solver.computeEigenvalue(max_iters)
        iterations = solver.getNumIterations()
        if iterations >= max_iters:
            print_timing_report(times, timer, iterations, time.perf_counter() - started)
            raise RuntimeError('Расчёт не сошёлся')
        print('k_eff = %.8f (%d iterations)' % (solver.getKeff(), iterations))

    if args.plots:
        start = time.perf_counter()
        import openmoc.plotter as plotter
        plotter.plot_materials(geometry, gridsize=700)
        times['plots'] = time.perf_counter() - start

    print_timing_report(times, timer, iterations, time.perf_counter() - started)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--outer-bc', choices=['reflective', 'vacuum'], default='reflective')
    parser.add_argument('--h5', type=Path, default=mgxs)
    parser.add_argument('--num-azim', type=int, default=num_azim)
    parser.add_argument('--spacing', type=float, default=azim_spacing)
    parser.add_argument('--threads', type=int, default=num_threads)
    parser.add_argument('--geometry-only', dest='solve', action='store_false')
    parser.add_argument('--solve', action='store_true')
    parser.add_argument('--plots', action='store_true')
    parser.add_argument('--no-plots', dest='plots', action='store_false')
    parser.set_defaults(solve=True, plots=False)
    args = parser.parse_args()
    if args.num_azim <= 0 or args.num_azim % 12 or args.spacing <= 0 or args.threads < 1:
        parser.error('Число азимутов должно быть кратно 12, шаг и число потоков положительны.')
    run(args, program_start)
