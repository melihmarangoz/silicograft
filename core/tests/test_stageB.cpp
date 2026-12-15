// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE B] Unit tests of the solver uses that stage B adds (core/SIGNALS.md), no lattice needed:
//   B1  precursor field: a source region (supply s, loss k1) next to a sink region (loss + fusion sink k2), equal D:
//       piecewise exponential profile c1 = s/k1 + A exp((x-a)/l1), c2 = B exp(-(x-a)/l2)
//   B2  the same with a 100x lower D in the sink region (mineral: sig_min_D = 0.01): flux continuity across the
//       harmonic-mean face, checked on the soft side
//   B3  RANKL activation with OPG as a decoy: pi(R, O) = Ra / (Ra + K), Ra = R / (1 + O / K_O); limits and monotony
//   B4  first-order granule dissolution plus a constant osteoclast route: the effective rate is their sum
// Build and run: core/tests/run_tests.sh   (prints one PASS/FAIL line per test, exit 1 on any FAIL)
#include "../src/Signal_solver.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

static int fails = 0;
static void report(const char* name, bool ok, const char* fmt, double a, double b = 0, double c = 0)
{
	printf("%s %s: ", ok ? "PASS" : "FAIL", name);
	printf(fmt, a, b, c);
	printf("\n");
	if (!ok) fails++;
}

// 1D column, cells 0..N-1 of edge h; interface at x = a (a cell face); region 1 (x < a): D1, k1, source s;
// region 2: D2, k2. Both ends lie > 10 decay lengths away (no flux). Returns max |c - exact| / max(exact), over both
// regions or (soft_only) over region 1 only: the mineral side of B2 decays within 0.01 mm, below any grid used.
static double slab(double h, double D1, double D2, double k1, double k2, double s, bool soft_only = false)
{
	const double l1 = std::sqrt(D1 / k1), l2 = std::sqrt(D2 / k2);
	const double L1 = 12 * l1, L2 = 12 * l2;
	const int n1 = (int)std::lround(L1 / h), n2 = (int)std::lround(L2 / h);
	SigBox b; b.h = h; b.nx = n1 + n2; b.ny = 1; b.nz = 1;
	SigCoeffs c; c.resize(b.n());
	for (int i = 0; i < b.nx; i++) {
		const bool one = i < n1;
		c.D[i] = (float)(one ? D1 : D2); c.k[i] = (float)(one ? k1 : k2); c.s[i] = (float)(one ? s : 0.0);
	}
	std::vector<double> x;
	SigSolveStats st = Sig_solve(b, c, x, 1e-12, 200000);
	if (!st.converged) return 1e9;
	// exact (semi-infinite sides): continuity of c and of the flux D dc/dx at x = a
	const double B = (s / k1) / (1.0 + (D2 / l2) / (D1 / l1)), A = -B * (D2 / l2) / (D1 / l1);
	double emax = 0, cmax = 0;
	for (int i = 0; i < b.nx; i++) {
		const double xc = (i + 0.5) * h - n1 * h; // cell centre relative to the interface
		const double ex = xc < 0 ? s / k1 + A * std::exp(xc / l1) : B * std::exp(-xc / l2);
		cmax = std::max(cmax, ex);
		if (!soft_only || xc < 0) emax = std::max(emax, std::fabs(x[i] - ex));
	}
	return emax / cmax;
}

static double activation(double R, double O, double K, double KO) { const double ra = R / (1.0 + O / KO); return ra / (ra + K); }

int main()
{
	// B1: precursor-like numbers: D 0.1 mm^2/day, loss 0.45 /day; sink region adds fusion 2.1 x 0.5 x 0.3
	for (double h : {0.05, 0.1, 0.2}) {
		const double e = slab(h, 0.1, 0.1, 0.45, 0.45 + 0.315, 1000.0);
		char nm[64]; snprintf(nm, sizeof nm, "B1 source/sink slab, equal D, h=%.2f", h);
		report(nm, e < (h <= 0.1 ? 0.03 : 0.08), "max error %.4f of the peak", e);
	}
	// B2: RANKL-like numbers into mineral: D 0.1 vs 0.001 mm^2/day, k 10 /day; error on the soft side
	for (double h : {0.02, 0.05, 0.1}) {
		const double e = slab(h, 0.1, 0.001, 10.0, 10.0, 10.0, true);
		char nm[64]; snprintf(nm, sizeof nm, "B2 slab into mineral (D x 0.01), h=%.2f", h);
		report(nm, e < 0.05, "max error %.4f of the peak (soft side)", e);
	}
	// B3: activation
	{
		const double K = 0.5, KO = 5;
		bool ok = activation(0, 1, K, KO) == 0 && std::fabs(activation(K, 0, K, KO) - 0.5) < 1e-12
		       && std::fabs(activation(2 * K, KO, K, KO) - 0.5) < 1e-12 && activation(1e9, 0, K, KO) > 0.999;
		double prev = 0; bool mono = true;
		for (double R = 0.01; R < 100; R *= 1.3) { const double a = activation(R, 1, K, KO); mono = mono && a > prev; prev = a; }
		double prevo = 1; for (double O = 0.01; O < 1e4; O *= 1.3) { const double a = activation(1, O, K, KO); mono = mono && a < prevo; prevo = a; }
		report("B3 RANKL activation with OPG decoy", ok && mono, "pi(K,0) = %.3f, pi(2K,K_O) = %.3f, pi(1,1000 K_O) = %.2e",
		       activation(K, 0, K, KO), activation(2 * K, KO, K, KO), activation(1, 1000 * KO, K, KO));
	}
	// B4: dissolution k_d plus a constant relative osteoclast removal k_o -> V(t) = V0 exp(-(k_d + k_o) t), daily steps
	{
		const double kd = 0.02, ko = 0.011; double V = 1.0;
		for (int d = 0; d < 100; d++) { V *= std::exp(-kd); V *= std::exp(-ko); }
		const double keff = -std::log(V) / 100.0;
		report("B4 dissolution + osteoclast route", std::fabs(keff - (kd + ko)) < 1e-12, "k_eff %.4f vs %.4f", keff, kd + ko);
	}
	printf("%s\n", fails ? "stage B tests: FAIL" : "stage B tests: PASS");
	return fails ? 1 : 0;
}
