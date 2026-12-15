// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [SIG] Internals of the signal-field layer shared by stage A (Signals.cpp), stage B (Osteoclasts.cpp) and stage C
// (Macrophages.cpp): the
// coarse box grid, the fine-lattice vessel state and the point classes. Not part of the model's interface
// (header.h); include it only in the signal module's own files.
#pragma once
#include <cmath>
#include <vector>
#include "header.h"
#include "Signal_solver.h"

namespace sig {
extern SigBox G;                         // coarse box (edge G.h mm)
extern int R;                            // fine points per coarse edge
extern int I0, J0, K0;                   // fine index of the coarse box's lower corner
extern std::vector<unsigned char> Vessel; // fine: 1 perfused / vascularised (stage A; perfused tissue only without ang_mode)
extern bool inited;                      // the coarse grid exists (Sig_grid_on at Sig_init)

inline size_t fidx(int i, int j, int k) { return ((size_t)i * LATTICE_Y + j) * LATTICE_Z + k; }

inline bool healing(int lpe, char c) { return lpe != 0 && c != LATTICE_BONE && c != LATTICE_COVER && c != LATTICE_IMPLANT && c != LATTICE_MARROW; }
// perfused tissue around the healing region: native bone (11), cover (14), marrow (16) and, outside the elements,
// every point that is not plate / implant (13): the long bone's marrow cavity and the surrounding soft tissue
inline bool perfused_outside(int lpe, char c)
{
	if (c == LATTICE_IMPLANT) return false;
	if (lpe == 0) return true;
	return c == LATTICE_BONE || c == LATTICE_COVER || c == LATTICE_MARROW;
}

// coarse cell of a fine point
inline size_t cell_of(int i, int j, int k)
{
	return G.at(std::min(G.nx - 1, (i - I0) / R), std::min(G.ny - 1, (j - J0) / R), std::min(G.nz - 1, (k - K0) / R));
}

// trilinear interpolation of a coarse field X between coarse cell centres at a fine point; cells with D <= 0 are
// impermeable and carry no value (no-flux wall, not zero); off when no permeable cell is near
inline double interp_on(const std::vector<double>& X, const std::vector<float>& D, int i, int j, int k, double off)
{
	const double fx = (i - I0 + 0.5) / R - 0.5, fy = (j - J0 + 0.5) / R - 0.5, fz = (k - K0 + 0.5) / R - 0.5;
	int ax = (int)floor(fx), ay = (int)floor(fy), az = (int)floor(fz);
	const double tx = fx - ax, ty = fy - ay, tz = fz - az;
	double sw = 0, sv = 0;
	for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) for (int c = 0; c < 2; c++) {
		const int x = ax + a, y = ay + b, z = az + c;
		if (x < 0 || y < 0 || z < 0 || x >= G.nx || y >= G.ny || z >= G.nz) continue;
		const size_t p = G.at(x, y, z);
		if (D[p] <= 0) continue;
		const double w = (a ? tx : 1 - tx) * (b ? ty : 1 - ty) * (c ? tz : 1 - tz);
		sw += w; sv += w * X[p];
	}
	return sw > 1e-12 ? sv / sw : off;
}

double days_per_iter(int iter); // real days of iteration iter (time_scale, ts_ratio)

// [STAGE C] the cells of stage C per coarse cell, read by stages A and B (Macrophages.cpp); neutral when it is off
bool c_on();
double c_mac(size_t p);       // M1 + M2, cells / mm^3 of the permeable volume (0 when off)
double c_m1(size_t p);
double c_m2(size_t p);
double c_debris(size_t p);    // debris share of the coarse cell (0 when off)
double c_mgc(size_t p);       // giant cells / mm^3 of the coarse cell (0 when off)
double c_oc_factor(size_t p); // osteoclast formation factor of TNF + IL-6 (mc_oc; 1 when off)
double c_m2_tissue(size_t p); // [STAGE D] M2 per mm^3 of the coarse cell (M2 x permeable share; 0 when off)
double c_m2_mean();           // [STAGE D] M2 per mm^3 of tissue, mean over the healing points (0 when off)
}
