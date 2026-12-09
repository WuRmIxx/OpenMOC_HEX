#include "TrackGeneratorSector.h"
#include "Universe.h"
#include "Cell.h"
#include "Surface.h"
#include "Region.h"
#include "Quadrature.h"
#include <cmath>
#include <algorithm>
#include <map>

namespace {

struct Poly {
  std::vector<double> x, y;
  std::vector<int> lab;               /* label of edge i -> i+1 */
};

/* Sutherland-Hodgman clipping with edge labels: keeps a*x+b*y+d >= 0 */
void clipHalfPlane(Poly& p, double a, double b, double d, int label) {
  Poly q; size_t n = p.x.size();
  const double eps = 1e-12;
  for (size_t i = 0; i < n; i++) {
    size_t j = (i + 1) % n;
    double fi = a*p.x[i] + b*p.y[i] + d, fj = a*p.x[j] + b*p.y[j] + d;
    bool in_i = fi >= -eps, in_j = fj >= -eps;
    double t = (fi == fj) ? 0.0 : fi / (fi - fj);
    double ix = p.x[i] + t*(p.x[j] - p.x[i]), iy = p.y[i] + t*(p.y[j] - p.y[i]);
    if (in_i && in_j) {
      q.x.push_back(p.x[i]); q.y.push_back(p.y[i]); q.lab.push_back(p.lab[i]);
    } else if (in_i && !in_j) {
      q.x.push_back(p.x[i]); q.y.push_back(p.y[i]); q.lab.push_back(p.lab[i]);
      q.x.push_back(ix);     q.y.push_back(iy);     q.lab.push_back(label);
    } else if (!in_i && in_j) {
      q.x.push_back(ix);     q.y.push_back(iy);     q.lab.push_back(p.lab[i]);
    }
  }
  /* remove duplicate consecutive vertices */
  Poly r; n = q.x.size();
  for (size_t i = 0; i < n; i++) {
    size_t j = (i + 1) % n;
    if (std::hypot(q.x[i]-q.x[j], q.y[i]-q.y[j]) < 1e-10) continue;
    r.x.push_back(q.x[i]); r.y.push_back(q.y[i]); r.lab.push_back(q.lab[i]);
  }
  p = r;
}

struct Orbit { int n1, n2; double phi0, delta; };

int gcd_int(int a, int b) { while (b) { int t = a % b; a = b; b = t; } return a; }

} // namespace


TrackGeneratorSector::TrackGeneratorSector(Geometry* geometry, int num_azim,
                                           double azim_spacing)
    : TrackGenerator(geometry, num_azim, azim_spacing) {
  _reflective_mode = false;
  _E_L = 0; _E_theta = 0; _even_orbits = false;
  _spacing_tol = 0.10;
}


/** Build the polygonal domain from the Planes of the root universe. */
void TrackGeneratorSector::collectPolygon() {

  struct HP { double a, b, d; boundaryType bc; };
  std::vector<HP> hps;

  Universe* root = _geometry->getRootUniverse();
  std::map<int, Cell*> cells = root->getCells();
  for (std::map<int, Cell*>::iterator ci = cells.begin(); ci != cells.end(); ++ci) {
    std::map<int, Halfspace*> surfs = ci->second->getSurfaces();
    for (std::map<int, Halfspace*>::iterator si = surfs.begin();
         si != surfs.end(); ++si) {
      Surface* s = si->second->_surface;
      int h = si->second->_halfspace;
      surfaceType st = s->getSurfaceType();
      if (st != PLANE && st != XPLANE && st != YPLANE) continue;
      if (s->getBoundaryType() == BOUNDARY_NONE) continue;
      Plane* pl = dynamic_cast<Plane*>(s);
      if (pl == NULL) continue;
      HP hp; hp.a = h*pl->getA(); hp.b = h*pl->getB(); hp.d = h*pl->getD();
      hp.bc = s->getBoundaryType();
      hps.push_back(hp);
    }
  }
  if (hps.size() < 3)
    log_printf(ERROR, "TrackGeneratorSector needs >= 3 Planes with a boundary "
               "type (REFLECTIVE/VACUUM) in the root cell, found %d",
               (int)hps.size());

  const double B = 1.0e3;
  Poly p;
  double bx[4] = {-B, B, B, -B}, by[4] = {-B, -B, B, B};
  for (int i = 0; i < 4; i++) { p.x.push_back(bx[i]); p.y.push_back(by[i]); p.lab.push_back(-1); }
  for (size_t k = 0; k < hps.size(); k++)
    clipHalfPlane(p, hps[k].a, hps[k].b, hps[k].d, (int)k);

  size_t n = p.x.size();
  if (n < 3) log_printf(ERROR, "TrackGeneratorSector: empty polygon");
  _sides.clear(); _vx = p.x; _vy = p.y;
  for (size_t i = 0; i < n; i++) {
    size_t j = (i + 1) % n;
    if (p.lab[i] < 0)
      log_printf(ERROR, "TrackGeneratorSector: the domain is unbounded - the "
                 "Planes with boundary types do not enclose a polygon");
    SectorSide s;
    s.x0 = p.x[i]; s.y0 = p.y[i]; s.x1 = p.x[j]; s.y1 = p.y[j];
    double len = std::hypot(s.x1 - s.x0, s.y1 - s.y0);
    s.tx = (s.x1 - s.x0)/len; s.ty = (s.y1 - s.y0)/len;
    s.bc = hps[p.lab[i]].bc;
    if (s.bc != REFLECTIVE && s.bc != VACUUM)
      log_printf(ERROR, "TrackGeneratorSector supports only REFLECTIVE and "
                 "VACUUM sides");
    _sides.push_back(s);
  }
}


/** Find the equilateral "lattice triangle" E whose track set will be clipped. */
void TrackGeneratorSector::detectMotherTriangle() {

  _reflective_mode = false;
  for (size_t i = 0; i < _sides.size(); i++)
    if (_sides[i].bc == REFLECTIVE) _reflective_mode = true;
  if (!_reflective_mode) return;

  if (_sides.size() == 6) {
    /* regular hexagon (e.g. a whole hexagonal cell with reflective faces):
       lattice triangle E = (centre, V0, V1) */
    double l0 = std::hypot(_sides[0].x1-_sides[0].x0, _sides[0].y1-_sides[0].y0);
    for (int i = 0; i < 6; i++) {
      double li = std::hypot(_sides[i].x1-_sides[i].x0, _sides[i].y1-_sides[i].y0);
      const SectorSide& a = _sides[i]; const SectorSide& b = _sides[(i+1) % 6];
      double cr = a.tx*b.ty - a.ty*b.tx, dt = a.tx*b.tx + a.ty*b.ty;
      if (std::fabs(li - l0) > 1e-7*l0 || std::fabs(cr - std::sqrt(3.0)/2) > 1e-7 ||
          std::fabs(dt - 0.5) > 1e-7)
        log_printf(ERROR, "TrackGeneratorSector: a 6-sided reflective domain "
                   "must be a regular hexagon");
    }
    double cxm = 0, cym = 0;
    for (int i = 0; i < 6; i++) { cxm += _vx[i]/6.0; cym += _vy[i]/6.0; }
    _E[0][0] = cxm; _E[0][1] = cym;
    _E[1][0] = _vx[0]; _E[1][1] = _vy[0];
    _E[2][0] = _vx[1]; _E[2][1] = _vy[1];
    _even_orbits = false;
    _E_L = l0;
    _E_theta = std::atan2(_E[1][1]-_E[0][1], _E[1][0]-_E[0][0]);
    return;
  }

  if (_sides.size() != 3)
    log_printf(ERROR, "TrackGeneratorSector: reflective sides are supported only "
               "for a triangular sector (60 deg equilateral or 30-60-90 deg) or "
               "a regular hexagon");

  double len[3];
  for (int i = 0; i < 3; i++)
    len[i] = std::hypot(_sides[i].x1 - _sides[i].x0, _sides[i].y1 - _sides[i].y0);
  double mean = (len[0] + len[1] + len[2]) / 3.0;

  if (std::fabs(len[0]-mean) < 1e-7*mean && std::fabs(len[1]-mean) < 1e-7*mean &&
      std::fabs(len[2]-mean) < 1e-7*mean) {
    /* 60-degree sector: E = D */
    for (int i = 0; i < 3; i++) { _E[i][0] = _vx[i]; _E[i][1] = _vy[i]; }
    _even_orbits = false;
  }
  else {
    /* 30-60-90 sector */
    int ih = 0;
    for (int i = 1; i < 3; i++) if (len[i] > len[ih]) ih = i;
    double hyp = len[ih];
    int im = (ih + 2) % 3;                 /* right-angle vertex */
    int ia = ih, ib = (ih + 1) % 3;
    double ls = hyp/2.0, ll = hyp*std::sqrt(3.0)/2.0;
    double da = std::hypot(_vx[ia]-_vx[im], _vy[ia]-_vy[im]);
    double db = std::hypot(_vx[ib]-_vx[im], _vy[ib]-_vy[im]);
    int iV, iO;
    if (std::fabs(da-ls) < 1e-6*hyp && std::fabs(db-ll) < 1e-6*hyp) { iV = ia; iO = ib; }
    else if (std::fabs(db-ls) < 1e-6*hyp && std::fabs(da-ll) < 1e-6*hyp) { iV = ib; iO = ia; }
    else
      log_printf(ERROR, "TrackGeneratorSector: reflective triangle must be "
                 "equilateral or 30-60-90 degrees");
    double Vpx = 2*_vx[im] - _vx[iV], Vpy = 2*_vy[im] - _vy[iV];
    double P[3][2] = {{_vx[iO], _vy[iO]}, {Vpx, Vpy}, {_vx[iV], _vy[iV]}};
    double cr = (P[1][0]-P[0][0])*(P[2][1]-P[0][1]) - (P[1][1]-P[0][1])*(P[2][0]-P[0][0]);
    if (cr < 0) { std::swap(P[1][0], P[2][0]); std::swap(P[1][1], P[2][1]); }
    for (int i = 0; i < 3; i++) { _E[i][0] = P[i][0]; _E[i][1] = P[i][1]; }
    _even_orbits = true;
  }
  _E_L = std::hypot(_E[1][0]-_E[0][0], _E[1][1]-_E[0][1]);
  _E_theta = std::atan2(_E[1][1]-_E[0][1], _E[1][0]-_E[0][0]);
}


void TrackGeneratorSector::initializeTracks() {

  collectPolygon();
  detectMotherTriangle();

  const int NA = _num_azim, N4 = _num_azim/4, N2 = _num_azim/2;
  if (_num_azim % 4 != 0)
    log_printf(ERROR, "num_azim must be a multiple of 4");

  /* ---------------- 1. azimuthal angles and spacings ---------------------- */
  std::vector<double> phi(N2), delta(N2, 0.0);

  if (_reflective_mode) {
    if (_num_azim % 12 != 0)
      log_printf(ERROR, "For reflective hexagonal sectors num_azim must be a "
                 "multiple of 12 (6 azimuthal angles per orbit, 12 per full "
                 "circle); got %d", _num_azim);
    int K = _num_azim / 12;
    const double s0 = _azim_spacing, tol = _spacing_tol, L = _E_L;
    const double c = std::sqrt(3.0)*L/2.0;
    std::vector<Orbit> cands;
    int Nm = (int)(c/(s0*(1.0 - tol))) + 3;
    for (int n1 = 1; n1 < 2*Nm; n1++) {
      for (int n2 = n1 + 1; n2 < 2*Nm; n2++) {
        if (_even_orbits) { if ((n1 % 2) || (n2 % 2)) continue;
                            if (gcd_int(n1/2, n2/2) != 1) continue; }
        else if (gcd_int(n1, n2) != 1) continue;
        double d = c / std::sqrt((double)n1*n1 + (double)n1*n2 + (double)n2*n2);
        if (std::fabs(d - s0) > tol*s0) continue;
        Orbit o; o.n1 = n1; o.n2 = n2; o.delta = d;
        o.phi0 = std::atan2(std::sqrt(3.0)*n1, 2.0*n2 + n1);
        cands.push_back(o);
      }
    }
    if ((int)cands.size() < K)
      log_printf(ERROR, "Only %d admissible track orbits for spacing %g (tol "
                 "%g) but %d are needed: use a smaller num_azim, a smaller "
                 "spacing or a larger tolerance", (int)cands.size(), s0, tol, K);
    std::vector<bool> used(cands.size(), false);
    std::vector<std::pair<double,double> > all;     /* (angle, delta) */
    for (int i = 0; i < K; i++) {
      double target = (i + 0.5)*(M_PI/6.0)/K;
      int best = -1; double bd = 1e9;
      for (size_t k = 0; k < cands.size(); k++) {
        if (used[k]) continue;
        double dd = std::fabs(cands[k].phi0 - target);
        if (dd < bd) { bd = dd; best = (int)k; }
      }
      used[best] = true;
      double p0 = cands[best].phi0, dl = cands[best].delta;
      double loc[6] = {p0, M_PI/3 - p0, M_PI/3 + p0, 2*M_PI/3 - p0,
                       2*M_PI/3 + p0, M_PI - p0};
      for (int m = 0; m < 6; m++) {
        double a = std::fmod(loc[m] + _E_theta + 4*M_PI, M_PI);
        all.push_back(std::make_pair(a, dl));
      }
    }
    std::sort(all.begin(), all.end());
    for (int a = 0; a < N2; a++) { phi[a] = all[a].first; delta[a] = all[a].second; }
    for (int a = 0; a < N2; a++) {
      int ac = N2 - a - 1;
      if (std::fabs(phi[a] - (M_PI - phi[ac])) > 1e-9 || std::fabs(delta[a]-delta[ac]) > 1e-12)
        log_printf(ERROR, "The azimuthal angle set is not symmetric w.r.t. "
                   "phi -> pi - phi: rotate the model so that a reflective side "
                   "(or the altitude of the sector) is parallel to the x or y axis");
      if (phi[a] < 1e-9 || std::fabs(phi[a] - M_PI_2) < 1e-9 || phi[a] > M_PI - 1e-9)
        log_printf(ERROR, "An azimuthal angle is parallel to a coordinate axis; "
                   "choose other orbits (change num_azim or spacing)");
    }
  }
  else {
    for (int a = 0; a < N4; a++) {
      phi[a] = (a + 0.5)*2.0*M_PI/NA;
      phi[N2 - a - 1] = M_PI - phi[a];
    }
  }

  /* ---------------- 2. lines of every family, clipped to the domain -------- */
  struct TI { double x0, y0, x1, y1; int sin_, sout_; };
  std::vector<std::vector<TI> > fam(N2);
  std::vector<std::vector<int> > kmap(N2);
  std::vector<double> smin(N2, 0.0);
  std::vector<int> kbase(N2, 0);

  size_t ns = _sides.size();
  double Lref = 0;
  for (size_t i = 0; i < ns; i++)
    Lref = std::max(Lref, std::hypot(_sides[i].x1-_sides[i].x0, _sides[i].y1-_sides[i].y0));

  for (int a = 0; a < N2; a++) {
    double ux = std::cos(phi[a]), uy = std::sin(phi[a]);
    double nx = -uy, ny = ux;
    double lo = 1e300, hi = -1e300;
    if (_reflective_mode) {
      for (int v = 0; v < 3; v++) { double s = nx*_E[v][0] + ny*_E[v][1];
                                    lo = std::min(lo, s); hi = std::max(hi, s); }
    } else {
      for (size_t v = 0; v < _vx.size(); v++) { double s = nx*_vx[v] + ny*_vy[v];
                                                lo = std::min(lo, s); hi = std::max(hi, s); }
    }
    int N, mmin = 0;
    if (_reflective_mode) {
      double w = (hi - lo)/delta[a];
      if (std::fabs(w - std::lround(w)) > 1e-6)
        log_printf(ERROR, "internal: lattice width is not a multiple of spacing");
      /* lines s = lo + (m+1/2)*delta covering the width of the domain D */
      double loD = 1e300, hiD = -1e300;
      for (size_t v = 0; v < _vx.size(); v++) { double s = nx*_vx[v] + ny*_vy[v];
                                                loD = std::min(loD, s); hiD = std::max(hiD, s); }
      mmin = (int)std::ceil((loD - lo)/delta[a] - 0.5 - 1e-9);
      int mmax = (int)std::floor((hiD - lo)/delta[a] - 0.5 + 1e-9);
      N = mmax - mmin + 1;
    } else {
      N = (int)std::ceil((hi - lo)/_azim_spacing);
      delta[a] = (hi - lo)/N;
    }
    smin[a] = lo; kbase[a] = mmin;
    kmap[a].assign(N, -1);
    for (int k = 0; k < N; k++) {
      double s = lo + (mmin + k + 0.5)*delta[a];
      double px = nx*s, py = ny*s;
      double tin = -1e300, tout = 1e300; int sin_ = -1, sout_ = -1; bool empty = false;
      for (size_t j = 0; j < ns; j++) {
        const SectorSide& sd = _sides[j];
        double ix = -sd.ty, iy = sd.tx;                 /* inward normal */
        double den = ix*ux + iy*uy, num = ix*(sd.x0 - px) + iy*(sd.y0 - py);
        if (std::fabs(den) < 1e-14) { if (num > 0) { empty = true; break; } continue; }
        double t = num/den;
        if (den > 0) { if (t > tin) { tin = t; sin_ = (int)j; } }
        else         { if (t < tout) { tout = t; sout_ = (int)j; } }
      }
      if (empty || tin >= tout || tout - tin < 1e-10) continue;
      TI ti; ti.x0 = px + tin*ux; ti.y0 = py + tin*uy;
      ti.x1 = px + tout*ux; ti.y1 = py + tout*uy; ti.sin_ = sin_; ti.sout_ = sout_;
      /* a reflective hit exactly on a corner cannot be linked */
      for (int e = 0; e < 2; e++) {
        double ex = e ? ti.x1 : ti.x0, ey = e ? ti.y1 : ti.y0;
        for (size_t v = 0; v < _vx.size(); v++)
          if (std::hypot(ex - _vx[v], ey - _vy[v]) < 1e-9*Lref) {
            size_t sp = (v + ns - 1) % ns;
            if (_sides[v].bc == REFLECTIVE || _sides[sp].bc == REFLECTIVE)
              log_printf(ERROR, "A track hits a corner of the domain "
                         "(azim %d, line %d): choose other num_azim/spacing", a, k);
          }
      }
      kmap[a][k] = (int)fam[a].size();
      fam[a].push_back(ti);
    }
    if (fam[a].empty())
      log_printf(ERROR, "No tracks for azimuthal index %d", a);
  }

  /* ---------------- 3. allocate Track objects ------------------------------ */
  _tracks_2D        = new Track*[N2];
  _num_x            = new int[N2];
  _num_y            = new int[N2];
  _tracks_per_azim  = new long[N2];
  _num_2D_tracks    = 0;
  std::vector<long> offset(N2 + 1, 0);
  for (int a = 0; a < N2; a++) {
    int n = (int)fam[a].size();
    _num_x[a] = n; _num_y[a] = 0; _tracks_per_azim[a] = n;
    _tracks_2D[a] = new Track[n];
    _num_2D_tracks += n;
    offset[a + 1] = offset[a] + n;
  }

  for (int a = 0; a < N4; a++) {
    _quadrature->setPhi(phi[a], a);
    _quadrature->setAzimSpacing(delta[a], a);
  }

  /* ---------------- 4. set Track data and connect by reflection ------------ */
  double maxerr = 0.0; long nlinks = 0;
  for (int a = 0; a < N2; a++) {
    for (size_t i = 0; i < fam[a].size(); i++) {
      Track* tr = &_tracks_2D[a][i];
      const TI& ti = fam[a][i];
      tr->setPhi(phi[a]); tr->setAzimIndex(a); tr->setXYIndex((int)i);
      tr->getStart()->setCoords(ti.x0, ti.y0);
      tr->getEnd()->setCoords(ti.x1, ti.y1);

      for (int e = 0; e < 2; e++) {                /* e=0: forward end, e=1: backward end */
        int side = e ? ti.sin_ : ti.sout_;
        const SectorSide& sd = _sides[side];
        double px = e ? ti.x0 : ti.x1, py = e ? ti.y0 : ti.y1;
        if (e == 0) { tr->setBCFwd(sd.bc); tr->setSurfaceOut(side); }
        else        { tr->setBCBwd(sd.bc); tr->setSurfaceIn(side); }
        if (sd.bc != REFLECTIVE) continue;

        double dx = (e ? -1.0 : 1.0)*std::cos(phi[a]);
        double dy = (e ? -1.0 : 1.0)*std::sin(phi[a]);
        double dot = dx*sd.tx + dy*sd.ty;
        double rx = 2*dot*sd.tx - dx, ry = 2*dot*sd.ty - dy;     /* reflected direction */
        bool partner_fwd = ry > 0;
        double pa = std::fmod(std::atan2(ry, rx) + 2*M_PI, M_PI);
        int ap = -1;
        for (int q = 0; q < N2; q++) {
          double dd = std::fabs(phi[q] - pa);
          if (dd < 1e-8) { ap = q; break; }
        }
        if (ap < 0)
          log_printf(ERROR, "No azimuthal angle %.10f deg to receive the "
                     "reflection of angle %.10f deg", pa*180/M_PI, phi[a]*180/M_PI);

        double nx = -std::sin(phi[ap]), ny = std::cos(phi[ap]);
        double kf = (nx*px + ny*py - smin[ap])/delta[ap] - 0.5;
        long k = std::lround(kf) - kbase[ap];
        if (std::fabs(kf - std::lround(kf)) > 1e-6 || k < 0 || k >= (long)kmap[ap].size() || kmap[ap][k] < 0)
          log_printf(ERROR, "Reflection closure violated: no track of azimuth %d "
                     "passes through the end point (%.8f, %.8f) of track %d/%d "
                     "(offset %.3e spacings)", ap, px, py, a, (int)i, kf - std::lround(kf));
        int idx = kmap[ap][k];
        const TI& pt = fam[ap][idx];
        double ex = partner_fwd ? pt.x0 : pt.x1, ey = partner_fwd ? pt.y0 : pt.y1;
        double err = std::hypot(ex - px, ey - py);
        maxerr = std::max(maxerr, err); nlinks++;
        if (err > 1e-7*Lref)
          log_printf(ERROR, "Partner track end point mismatch %.3e", err);
        long uid = offset[ap] + idx;
        if (e == 0) { tr->setTrackNextFwd(uid); tr->setTrackReflFwd(uid);
                      tr->setTrackPrdcFwd(uid); tr->setNextFwdFwd(partner_fwd); }
        else        { tr->setTrackNextBwd(uid); tr->setTrackReflBwd(uid);
                      tr->setTrackPrdcBwd(uid); tr->setNextBwdFwd(partner_fwd); }
      }
    }
  }
  log_printf(NORMAL, "TrackGeneratorSector: %ld 2D tracks, %ld reflective links, "
             "max link mismatch %.2e cm", (long)_num_2D_tracks, nlinks, maxerr);

  _contains_2D_tracks = true;
  initializeTracksArray();
}
