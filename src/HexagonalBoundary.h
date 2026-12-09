#ifndef HEXAGONALBOUNDARY_H_
#define HEXAGONALBOUNDARY_H_

#include "Point.h"
#include "boundary_type.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

class Universe;

/* Ordered outward unit normals, also the directions to the six neighbors. */
inline std::array<std::array<double, 2>, 6> hexFaceNormals(int orientation) {
  const double s = std::sqrt(3.0) / 2.0;
  if (orientation == 0)
    return {{{1.0, 0.0}, {0.5, s}, {-0.5, s}, {-1.0, 0.0}, {-0.5, -s}, {0.5, -s}}};
  return {{{s, 0.5}, {0.0, 1.0}, {-s, 0.5}, {-s, -0.5}, {0.0, -1.0}, {s, -0.5}}};
}

inline bool isFiniteHexParameter(double value) {
  /* The default build uses -ffast-math, which can fold std::isfinite away. */
  static_assert(std::numeric_limits<double>::is_iec559 &&
                sizeof(double) == sizeof(std::uint64_t),
                "Expected IEEE-754 binary64 coordinates");
  std::uint64_t bits;
  std::memcpy(&bits, &value, sizeof(bits));
  constexpr std::uint64_t exponent = 0x7ff0000000000000ULL;
  return (bits & exponent) != exponent;
}

/** Lateral faces of a triangular or hexagonal prism enclosing a root cell. */
struct PlanarPolygonBoundary {
  struct Face {
    double nx, ny;  /* Unit outward normal */
    double offset;  /* Plane equation: nx*x + ny*y = offset */
    boundaryType boundary;
  };

  Point origin;
  int num_faces;
  double side_length;
  std::array<Face, 6> faces;
  /* Counterclockwise vertices relative to origin. Face i begins at vertex i. */
  std::array<Point, 6> vertices;

  boundaryType axisBoundary(int axis, bool maximum, double& extent) const;
};

bool getHexagonalBoundary(const Universe& universe, PlanarPolygonBoundary& boundary);
bool getEquilateralBoundary(const Universe& universe, PlanarPolygonBoundary& boundary);

#endif /* HEXAGONALBOUNDARY_H_ */
