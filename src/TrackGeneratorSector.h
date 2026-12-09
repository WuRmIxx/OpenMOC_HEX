/**
 * @file TrackGeneratorSector.h
 * @brief Cyclic 2D track laydown for convex polygonal domains bounded by
 *        arbitrarily oriented Planes (hexagonal-core sectors of 60 and 30 deg).
 *
 * The domain is read from the root Universe: every Plane/XPlane/YPlane that has
 * a boundary type != BOUNDARY_NONE contributes one half-plane; their
 * intersection must be a bounded convex polygon.  Per-side boundary conditions
 * are REFLECTIVE or VACUUM.
 *
 * Supported reflective sectors (all of them are kaleidoscope cells of the
 * hexagonal D6 symmetry group):
 *   - equilateral triangle  (60 deg wedge of a hexagon, vertices at 0/60 deg)
 *   - 30-60-90 triangle     (30 deg wedge, D6 fundamental domain)
 *   - regular hexagon       (a whole hexagonal cell, all faces may be reflective)
 * If no side is reflective, any convex polygon is allowed (uniform angles).
 */
#ifndef TRACKGENERATORSECTOR_H_
#define TRACKGENERATORSECTOR_H_

#include "TrackGenerator.h"
#include <vector>

class TrackGeneratorSector : public TrackGenerator {

protected:

  /** One side of the polygonal domain (counter-clockwise order) */
  struct SectorSide {
    double x0, y0, x1, y1;   /* end points */
    double tx, ty;           /* unit tangent */
    boundaryType bc;
  };

  std::vector<SectorSide> _sides;
  std::vector<double> _vx, _vy;      /* polygon vertices (CCW) */

  /* mother equilateral triangle (lattice of the track set), reflective mode */
  bool _reflective_mode;
  double _E[3][2];
  double _E_L, _E_theta;
  bool _even_orbits;

  double _spacing_tol;               /* allowed relative deviation of spacing */

  void collectPolygon();
  void detectMotherTriangle();
  void initializeTracks();

public:
  TrackGeneratorSector(Geometry* geometry, int num_azim, double azim_spacing);
  virtual ~TrackGeneratorSector() {}

  void setSpacingTolerance(double tol) { _spacing_tol = tol; }
};

#endif /* TRACKGENERATORSECTOR_H_ */
