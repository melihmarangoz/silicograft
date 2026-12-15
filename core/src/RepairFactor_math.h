// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE D] The arithmetic of the repair factor (core/SIGNALS.md), free of the lattice and mesh headers so that the
// unit tests (core/tests/test_stageD.cpp) run the same code as the model (src/RepairFactor.cpp).
//   step       exact step of dR/dt = -k R + S over one iteration with S held constant
//   response   A(R) = min(1, (1 + K^n) R^n / (R^n + K^n)): 0 at 0, 1 at R = 1, saturating
//   source     S = r_msc (MSC share + r_ob x osteoblast share + r_m2 x M2 / mac_ref)
//   count      healing, free, MSC and osteoblast points of a flat lattice (codes of src/header.h)
//   diffuse    one implicit diffusion step of a per-coarse-cell pool weighted by its healing share (gf_mode 2);
//              conserves sum(phi R) up to the solver tolerance
#pragma once
#include <cmath>
#include <vector>
#include <cstddef>
#include <algorithm>
#include "Signal_solver.h"

namespace gf {

// lattice codes this file needs (src/header.h; RepairFactor.cpp checks they agree)
constexpr char CODE_FREE = 0, CODE_MSC = 1, CODE_OB = 2;
constexpr char CODE_BONE = 11, CODE_IMPLANT = 13, CODE_COVER = 14, CODE_MARROW = 16;

inline double step(double R, double S, double k)
{
	if (k <= 0) return R + S;
	const double e = std::exp(-k);
	return R * e + S * (1.0 - e) / k;
}

inline double response(double R, double K, double n)
{
	if (R <= 0) return 0.0;
	const double rn = std::pow(R, n), kn = std::pow(K, n);
	return std::min(1.0, (1.0 + kn) * rn / (rn + kn));
}

inline double source(double r_msc, double r_ob, double r_m2, double msc_share, double ob_share, double m2_rel)
{
	return r_msc * (msc_share + r_ob * ob_share + r_m2 * m2_rel);
}

// a point of the healing region: inside an element, not native bone, cover, implant or marrow (as sig::healing)
inline bool healing_point(int lpe, char c)
{
	return lpe != 0 && c != CODE_BONE && c != CODE_COVER && c != CODE_IMPLANT && c != CODE_MARROW;
}

struct Counts {
	long heal = 0, free = 0, msc = 0, ob = 0;
	void add(char c) { heal++; if (c == CODE_FREE) free++; else if (c == CODE_MSC) msc++; else if (c == CODE_OB) ob++; }
};

// counts over a flat array of n points (codes c, element labels lpe)
inline Counts count(const char* c, const int* lpe, size_t n)
{
	Counts k;
	for (size_t p = 0; p < n; p++)
		if (healing_point(lpe[p], c[p])) k.add(c[p]);
	return k;
}

// day-0 pool: gf_clot x free share + gf_dose (0 for an empty region)
inline double initial(long free, long heal, double clot, double dose)
{
	return heal > 0 ? clot * (double)free / (double)heal + dose : 0.0;
}

// implicit diffusion step on box b: phi (R - R_old) / dt = div(D grad R); D = 0 marks a cell outside the healing
// region (impermeable, R kept). Returns the solver's statistics.
inline SigSolveStats diffuse(const SigBox& b, const std::vector<float>& D, const std::vector<float>& phi,
                             std::vector<double>& R, double dt, double tol)
{
	SigCoeffs c;
	c.resize(b.n());
	std::vector<double> keep(R);
	for (size_t p = 0; p < b.n(); p++) {
		c.D[p] = D[p];
		c.k[p] = (float)(phi[p] / dt);
		c.s[p] = (float)(phi[p] * R[p] / dt);
	}
	SigSolveStats st = Sig_solve(b, c, R, tol, 20000);
	for (size_t p = 0; p < b.n(); p++)
		if (D[p] <= 0) R[p] = keep[p];   // the solver zeroes inactive cells
	return st;
}

// ---- [STAGE E] the clot term h and the combination with the late term a_L (core/SIGNALS.md; tests in
// core/tests/test_stageE.cpp). Iterations t are the model's iteration index (0 first), the clock of activity_days.
//   trigger_read  m_t = running minimum of the free share read at the start of iteration t; t* = the first t with
//                 m_t <= Kc; g = (m_(t*-1) - Kc) / (m_(t*-1) - m_t*) in [0, 1), 0 if t* is the first iteration read.
//                 Fires once: a later rise of the share neither raises m nor re-arms the trigger.
//   clot_c        form C: clamp(clot, 0, 1) before t*, clamp(clot exp(-kf (t - t* + 1 - g)), 0, 1) from t* on
//   clot_l        form L: 1 before lag, clamp(clot exp(-kf (t - lag + 1)), 0, 1) from lag on
//   combine       A = 1 - (1 - h)(1 - a_L)

inline double clamp01(double x) { return std::min(1.0, std::max(0.0, x)); }

struct Trigger {
	bool read = false;    // a share has been read (m is set)
	double m = 0.0;       // running minimum of the free share
	int t_star = -1;      // trigger iteration, -1 while not fired
	double g = 0.0;       // crossing fraction
	bool fired() const { return t_star >= 0; }
};

// read the free share of the start of iteration t; fire the trigger once the running minimum reaches Kc
inline void trigger_read(Trigger& tr, double share, double Kc, int t)
{
	const bool first = !tr.read;
	const double m_prev = tr.m;
	tr.m = first ? share : std::min(tr.m, share);
	tr.read = true;
	if (tr.fired() || tr.m > Kc) return;
	tr.t_star = t;
	// here m_prev > Kc >= m (not fired at t - 1), so the denominator is positive; the cap keeps g below 1 as the
	// forecast script of the plan does (the formula gives 1 only when m_t* equals Kc exactly)
	tr.g = first ? 0.0 : std::min(std::max((m_prev - Kc) / (m_prev - tr.m), 0.0), 1.0 - 1e-12);
}

inline double clot_c(double clot, double kf, int t, int t_star, double g)
{
	if (t_star < 0 || t < t_star) return clamp01(clot);
	return clamp01(clot * std::exp(-kf * (t - t_star + 1 - g)));
}

inline double clot_l(double clot, double kf, int t, int lag)
{
	if (t < lag) return 1.0;
	return clamp01(clot * std::exp(-kf * (t - lag + 1)));
}

inline double combine(double h, double aL) { return 1.0 - (1.0 - h) * (1.0 - aL); }

}
