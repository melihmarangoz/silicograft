// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE C] Unit tests of the solver uses that stage C adds (core/SIGNALS.md), no lattice needed:
//   C1  implicit-Euler step of a population on a uniform box (k = 1/dt + d, s = M_old/dt + F): the solver gives the
//       exact recursion M_n = (M_{n-1} + F dt) / (1 + d dt), which tends to F / d
//   C2  M1 -> M2 with a switch, both stepped as in Macrophages.cpp: the sum changes by exactly F dt - d1 M1 dt - d2 M2 dt
//       (the switch conserves cells)
//   C3  a diffusing population with a supply on one side (the wall) and losses everywhere, stepped to its steady
//       state, against the piecewise-exponential steady profile
//   C4  the activity factor A(m) = min(1, m / (m + K) (1 + K / m_ref)): 0 at 0, 1 at m_ref, monotone, at most 1
//   C5  the biphasic TNF factor f(T) = (1 + a T / (T + Ks)) / (1 + (T / Ki)^2): 1 at 0, above 1 at low T, near 0 high
//   C6  implicit debris clearance Db_n = Db_0 / (1 + k dt)^n against the exact exponential for small k dt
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

// one implicit-Euler step of a population x on box b: (x - x_old)/dt = D lap x - d x + F
static void step(const SigBox& b, std::vector<double>& x, const std::vector<double>& F, double D, double d, double dt)
{
	SigCoeffs c; c.resize(b.n());
	for (size_t p = 0; p < b.n(); p++) { c.D[p] = (float)D; c.k[p] = (float)(1.0 / dt + d); c.s[p] = (float)(x[p] / dt + F[p]); }
	Sig_solve(b, c, x, 1e-12, 200000);
}

static double activity(double m, double K, double mref) { return m <= 0 ? 0.0 : std::min(1.0, m / (m + K) * (1.0 + K / mref)); }
static double tnf_factor(double T, double a, double Ks, double Ki) { const double r = T / Ki; return (1.0 + a * T / (T + Ks)) / (1.0 + r * r); }

int main()
{
	// C1: uniform box, no gradients
	{
		SigBox b; b.h = 0.2; b.nx = 4; b.ny = 3; b.nz = 5;
		const double F = 4650, d = 0.42, dt = 2.0;
		std::vector<double> x(b.n(), 0.0), Fv(b.n(), F);
		double ref = 0, emax = 0;
		for (int n = 0; n < 40; n++) {
			step(b, x, Fv, 0.5, d, dt);
			ref = (ref + F * dt) / (1.0 + d * dt);
			for (double v : x) emax = std::max(emax, std::fabs(v - ref) / ref);
		}
		report("C1 implicit population step (uniform box)", emax < 1e-6 && std::fabs(ref - F / d) / (F / d) < 1e-6,
		       "max rel. error %.2e against the recursion, end %.1f vs F/d %.1f", emax, ref, F / d);
	}
	// C2: M1 -> M2, conservation of the switch
	{
		SigBox b; b.h = 0.2; b.nx = 6; b.ny = 1; b.nz = 1;
		const double F = 1000, d1 = 0.42, d2 = 0.1, k12 = 0.37, phi1 = 0.8, dt = 1.0;
		std::vector<double> m1(b.n(), 0.0), m2(b.n(), 0.0);
		double worst = 0;
		for (int n = 0; n < 30; n++) {
			const std::vector<double> o1 = m1, o2 = m2;
			std::vector<double> g1(b.n(), phi1 * F), g2(b.n());
			step(b, m1, g1, 0.5, d1 + k12, dt);
			for (size_t p = 0; p < b.n(); p++) g2[p] = (1 - phi1) * F + k12 * m1[p];
			step(b, m2, g2, 0.5, d2, dt);
			for (size_t p = 0; p < b.n(); p++) {
				const double lhs = (m1[p] + m2[p]) - (o1[p] + o2[p]), rhs = dt * (F - d1 * m1[p] - d2 * m2[p]);
				worst = std::max(worst, std::fabs(lhs - rhs) / F);
			}
		}
		report("C2 M1 -> M2 switch conserves cells", worst < 1e-6, "max imbalance %.2e of F dt", worst);
	}
	// C3: wall supply region (x < 0) and a healing region (x > 0), equal D and loss; stepped to steady state
	for (double h : {0.1, 0.2, 0.4}) {
		const double D = 0.5, d = 0.1, s = 500.0, l = std::sqrt(D / d);
		const int n1 = (int)std::lround(12 * l / h), n2 = n1;
		SigBox b; b.h = h; b.nx = n1 + n2; b.ny = 1; b.nz = 1;
		std::vector<double> x(b.n(), 0.0), Fv(b.n(), 0.0);
		for (int i = 0; i < n1; i++) Fv[i] = s;
		for (int n = 0; n < 400; n++) step(b, x, Fv, D, d, 1.0);
		// exact steady: c1 = s/d - (s/2d) exp(x/l), c2 = (s/2d) exp(-x/l)
		double emax = 0;
		for (int i = 0; i < b.nx; i++) {
			const double xc = (i + 0.5) * h - n1 * h;
			const double ex = xc < 0 ? s / d - 0.5 * s / d * std::exp(xc / l) : 0.5 * s / d * std::exp(-xc / l);
			emax = std::max(emax, std::fabs(x[i] - ex) / (s / d));
		}
		char nm[80]; snprintf(nm, sizeof nm, "C3 wall supply, steady population profile, h=%.1f", h);
		report(nm, emax < (h <= 0.2 ? 0.02 : 0.05), "max error %.4f of s/d (decay length %.2f mm)", emax, l);
	}
	// C4: activity factor
	{
		const double K = 5000, mref = 5000;
		bool mono = true; double prev = -1;
		for (double m = 1; m < 1e6; m *= 1.5) { const double a = activity(m, K, mref); mono = mono && a >= prev && a <= 1.0; prev = a; }
		const bool ok = activity(0, K, mref) == 0 && std::fabs(activity(mref, K, mref) - 1.0) < 1e-12 && mono;
		report("C4 activity factor", ok, "A(0) = %.1f, A(m_ref) = %.3f, A(500) = %.3f", activity(0, K, mref), activity(mref, K, mref), activity(500, K, mref));
	}
	// C5: biphasic TNF factor
	{
		const double a = 0.5, Ks = 0.03, Ki = 3;
		const double f0 = tnf_factor(0, a, Ks, Ki), fl = tnf_factor(0.1, a, Ks, Ki), fh = tnf_factor(30, a, Ks, Ki);
		report("C5 biphasic TNF factor", f0 == 1.0 && fl > 1.2 && fh < 0.05, "f(0) = %.2f, f(0.1) = %.3f, f(30) = %.4f", f0, fl, fh);
	}
	// C6: implicit debris clearance
	{
		const double k = 0.086, dt = 1.0; double Db = 1.0;
		for (int n = 0; n < 28; n++) Db = Db / (1.0 + k * dt);
		const double ex = std::exp(-k * 28);
		report("C6 implicit debris clearance", std::fabs(Db - ex) < 0.05, "Db(28) = %.3f, exact exp %.3f", Db, ex);
	}
	// C7: neutrophil pool (neu_mode): implicit decay at neu_k, never above the clot (core/SIGNALS.md)
	{
		const double k = 0.5, kc = 0.086, dt = 1.0; double Nu = 0.88, Db = 0.88, worst = 0; bool within = true;
		for (int n = 0; n < 14; n++) {
			Db = Db / (1.0 + kc * dt);
			Nu = std::min(Nu / (1.0 + k * dt), Db);
			within = within && Nu <= Db;
			worst = std::max(worst, std::fabs(Nu - 0.88 * std::pow(1.0 + k * dt, -(n + 1))));
		}
		const double half = std::log(2.0) / std::log(1.0 + k * dt);
		double Nf = 0.88, Df = 0.88;
		for (int n = 0; n < 14; n++) { Df = Df / (1.0 + 1.0 * dt); Nf = std::min(Nf / (1.0 + k * dt), Df); within = within && Nf <= Df; }
		within = within && std::fabs(Nf - Df) < 1e-15;
		report("C7 neutrophil pool", within && worst < 1e-12 && half > 1.5 && half < 2.0,
		       "within the clot every day, half-life %.2f days at neu_k %.1f (exact exp: %.2f)", half, k, std::log(2.0) / k);
	}
	// C8: the clot term of the activity: A = min(1, A(M) + c x Db); c = 0 gives A(M) exactly
	{
		const double K = 5000, mref = 5000;
		bool ok = true;
		for (double m : {0.0, 100.0, 1000.0, 5000.0, 20000.0})
			for (double db : {0.0, 0.1, 0.5, 0.9}) {
				const double a0 = activity(m, K, mref), a1 = std::min(1.0, a0 + 1.0 * db), z = std::min(1.0, a0 + 0.0 * db);
				ok = ok && z == a0 && a1 >= a0 && a1 <= 1.0 && (db < 1e-12 || a0 >= 1.0 || a1 > a0);
			}
		report("C8 clot term of the activity", ok, "A(1000) %.3f, with clot 0.5: %.3f, with clot 0.9: %.3f",
		       activity(1000, K, mref), std::min(1.0, activity(1000, K, mref) + 0.5), std::min(1.0, activity(1000, K, mref) + 0.9));
	}
	printf("%s\n", fails ? "stage C tests: FAIL" : "stage C tests: PASS");
	return fails ? 1 : 0;
}
