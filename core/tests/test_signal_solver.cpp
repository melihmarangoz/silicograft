// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [SIG] Unit tests of the steady reaction-diffusion solver (core/src/Signal_solver.cpp), no lattice needed:
//   T1  1D diffusion-decay from a fixed-value end (VEGF-like, lambda = 0.5 mm) against c0 cosh((L-x)/l)/cosh(L/l)
//   T2  radial: uniform ball source with decay in 3D, against the exact spherical solution
//   T3  oxygen, zero-order limit of the Michaelis-Menten sink in 1D: penetration depth sqrt(2 D p0 / Q)
//   T4  mass balance on a random heterogeneous box (impermeable cells, mixed sinks and sources)
// Build and run: core/tests/run_tests.sh   (prints one PASS/FAIL line per test, exit 1 on any FAIL)
#include "../src/Signal_solver.h"
#include <cstdio>
#include <cmath>
#include <random>
#include <algorithm>

static int fails = 0;
static void report(const char* name, bool ok, const char* fmt, double a, double b = 0, double c = 0)
{
	printf("%s %s: ", ok ? "PASS" : "FAIL", name);
	printf(fmt, a, b, c);
	printf("\n");
	if (!ok) fails++;
}

// 1D column of N cells along x (1 x 1 cross-section). Cell 0 is a fixed-value cell (strong exchange), cells
// 1..N-1 decay at k. Dirichlet point at the centre of cell 0 (x = 0), no flux at the far face x = (N-1)h + h/2.
static double t1(double h, double D, double k, double Lmm)
{
	SigBox b; b.h = h; b.nx = (int)std::lround(Lmm / h) + 1; b.ny = 1; b.nz = 1;
	SigCoeffs c; c.resize(b.n());
	const double c0 = 1.0, kv = 1e12;
	for (int i = 0; i < b.nx; i++) { c.D[i] = D; c.k[i] = k; }
	c.k[0] = kv; c.s[0] = kv * c0;
	std::vector<double> x;
	SigSolveStats st = Sig_solve(b, c, x, 1e-12, 100000);
	const double l = std::sqrt(D / k), L = (b.nx - 1) * h + h / 2;
	double emax = 0;
	for (int i = 0; i < b.nx; i++) {
		const double xi = i * h, a = c0 * std::cosh((L - xi) / l) / std::cosh(L / l);
		emax = std::max(emax, std::fabs(x[i] - a) / c0);
	}
	if (!st.converged) return 1e9;
	return emax;
}

// radial: a uniform source s0 in a ball of radius a (cell source weighted by the cell's volume share in the ball,
// 4^3 sub-points), decay k everywhere, no-flux faces more than 6 lambda away. Exact solution, with u = r / lambda,
// A = a / lambda:  r < a: c = (s0/k) [1 - (1 + A) exp(-A) sinh(u) / u];  r > a: c = (s0/k) [A cosh A - sinh A] exp(-u) / u.
// Returns max |c - exact| / max(exact).
static double t2(double h, double D, double k, double a)
{
	const double l = std::sqrt(D / k), s0 = 1.0, A = a / l;
	SigBox b; b.h = h; const int n = 2 * (int)std::ceil((a + 6 * l) / h) + 1; b.nx = b.ny = b.nz = n;
	SigCoeffs c; c.resize(b.n());
	const int m = n / 2;
	for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) for (int q = 0; q < n; q++) {
		const size_t p = b.at(i, j, q);
		c.D[p] = D; c.k[p] = k;
		const double r0 = h * std::sqrt(double((i - m) * (i - m) + (j - m) * (j - m) + (q - m) * (q - m)));
		if (r0 > a + h || r0 < a - h) { if (r0 < a) c.s[p] = s0; continue; }
		int in = 0;
		for (int u = 0; u < 4; u++) for (int v = 0; v < 4; v++) for (int w = 0; w < 4; w++) {
			const double x = h * (i - m + (u + 0.5) / 4 - 0.5), y = h * (j - m + (v + 0.5) / 4 - 0.5), z = h * (q - m + (w + 0.5) / 4 - 0.5);
			if (x * x + y * y + z * z < a * a) in++;
		}
		c.s[p] = s0 * in / 64.0;
	}
	std::vector<double> x;
	Sig_solve(b, c, x, 1e-10, 100000);
	auto exact = [&](double r) {
		const double u = std::max(r, 1e-9) / l;
		return r < a ? (s0 / k) * (1 - (1 + A) * std::exp(-A) * std::sinh(u) / u)
		             : (s0 / k) * (A * std::cosh(A) - std::sinh(A)) * std::exp(-u) / u;
	};
	double emax = 0, cmax = exact(0);
	for (int i = m; i < n; i++) for (int j = m; j < n; j++) for (int q = m; q < n; q++) {
		const double r = h * std::sqrt(double((i - m) * (i - m) + (j - m) * (j - m) + (q - m) * (q - m)));
		emax = std::max(emax, std::fabs(x[b.at(i, j, q)] - exact(r)));
	}
	return emax / cmax;
}

// oxygen column: Dirichlet p0 at x = 0, Michaelis-Menten sink Q p / (Km + p) with Km -> small; the zero-order
// solution is p0 (1 - x / Lp)^2 for x < Lp = sqrt(2 D p0 / Q), 0 beyond. Returns the depth where the computed p
// first drops below 1 % of p0 (exact: 0.9 Lp) and, in *emax, the largest |p - exact| / p0.
static double t3(double h, double D, double p0, double Q, double Km, int& sweeps, double* emax = nullptr)
{
	SigBox b; b.h = h; b.nx = (int)std::lround(4.0 / h) + 1; b.ny = 1; b.nz = 1;
	SigCoeffs c; c.resize(b.n());
	std::vector<float> q(b.n(), 0.0f);
	const double kv = 1e12;
	for (int i = 0; i < b.nx; i++) { c.D[i] = D; q[i] = (float)Q; }
	c.k[0] = kv; c.s[0] = kv * p0; q[0] = 0;
	std::vector<double> x(b.n(), p0);
	Sig_solve_mm(b, c, q, Km, x, 1e-4, 400, &sweeps, 1e-12);
	const double thr = 0.01 * p0, Lp = std::sqrt(2 * D * p0 / Q);
	if (emax) { *emax = 0; for (int i = 0; i < b.nx; i++) { const double xi = i * h, a = xi < Lp ? p0 * (1 - xi / Lp) * (1 - xi / Lp) : 0.0;
		*emax = std::max(*emax, std::fabs(x[i] - a) / p0); } }
	for (int i = 1; i < b.nx; i++)
		if (x[i] < thr) return h * (i - 1 + (x[i - 1] - thr) / (x[i - 1] - x[i]));
	return 1e9;
}

int main()
{
	setvbuf(stdout, nullptr, _IONBF, 0);
	// T1: VEGF defaults D = 5 mm^2/day, k = 20 /day (lambda 0.5 mm), 3 mm column
	for (double h : {0.1, 0.2, 0.4}) {
		const double e = t1(h, 5.0, 20.0, 3.0);
		char nm[64]; snprintf(nm, sizeof nm, "T1 1D diffusion-decay h=%.1f", h);
		report(nm, e < 0.02, "max |c - exact| / c0 = %.4f (lambda 0.5 mm, limit 0.02)", e);
	}
	// T1b: oxygen-like lambda (D 170, k 18 -> 3.1 mm) on a 10 mm column
	{ const double e = t1(0.4, 170.0, 18.0, 10.0); report("T1b 1D, lambda 3.1 mm, h=0.4", e < 0.02, "max |c - exact| / c0 = %.4f", e); }
	// T2: uniform ball source a = 1 mm, lambda 0.5 and 1.0 mm
	for (double h : {0.1, 0.2}) for (double l : {0.5, 1.0}) {
		const double e = t2(h, l * l * 20.0, 20.0, 1.0);
		char nm[96]; snprintf(nm, sizeof nm, "T2 radial ball source a=1 h=%.1f lambda=%.1f", h, l);
		report(nm, e < 0.02, "max |c - exact| / max(exact) = %.4f", e);
	}
	// T3: oxygen at the defaults: D 170 mm^2/day, p0 74 mmHg, Q = 98 fmol/cell/h x 5 cells per 0.001 mm^3 site
	// / solubility 1.3e-12 mol/(mm^3 mmHg) = 9046 mmHg/day; zero-order penetration sqrt(2 D p0 / Q) = 1.67 mm
	{
		const double Q = 98e-15 * 24 * 5 / 1e-3 / 1.3e-12, D = 170, p0 = 74;
		const double Lp = std::sqrt(2 * D * p0 / Q);
		for (double h : {0.05, 0.1, 0.2}) {
			int sw = 0; double em = 0; const double d = t3(h, D, p0, Q, 0.01, sw, &em);
			char nm[64]; snprintf(nm, sizeof nm, "T3 O2 zero-order profile h=%.2f", h);
			report(nm, std::fabs(d - 0.9 * Lp) / (0.9 * Lp) < 0.02 && em < 0.02, "depth to 1%% of p0 %.3f mm vs exact %.3f mm, max |p - exact| / p0 = %.4f", d, 0.9 * Lp, em);
			printf("     (%d Picard sweeps; penetration Lp = %.3f mm)\n", sw, Lp);
		}
		int sw = 0; const double d = t3(0.1, D, p0, Q, 15.0, sw);
		report("T3b O2 with Km 15 mmHg ", d > Lp, "depth to 1%% of p0 %.3f mm (> zero-order %.3f; %.0f sweeps)", d, Lp, sw);
	}
	// T4: mass balance on a random box
	{
		SigBox b; b.h = 0.2; b.nx = 30; b.ny = 25; b.nz = 20;
		SigCoeffs c; c.resize(b.n());
		std::mt19937 g(7); std::uniform_real_distribution<double> u(0, 1);
		for (size_t p = 0; p < b.n(); p++) {
			if (u(g) < 0.1) continue; // impermeable
			c.D[p] = 1 + 10 * u(g); c.k[p] = 0.5 + 30 * u(g); c.s[p] = u(g) < 0.2 ? 100 * u(g) : 0;
		}
		std::vector<double> x;
		SigSolveStats st = Sig_solve(b, c, x, 1e-10);
		SigBalance bl = Sig_balance(b, c, x);
		report("T4 mass balance (random box)", bl.rel_error < 1e-6, "sources %.6g, sinks %.6g, relative mismatch %.2e", bl.source, bl.sink, bl.rel_error);
		printf("     (%d CG iterations, residual %.1e)\n", st.iterations, st.rel_residual);
	}
	printf(fails ? "%d test(s) FAILED\n" : "all tests passed\n", fails);
	return fails ? 1 : 0;
}
