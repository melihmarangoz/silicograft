// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE E] Unit tests of the clot term and its combination with the late term (core/SIGNALS.md). They call the functions src/RepairFactor.cpp uses (src/RepairFactor_math.h), iteration by
// iteration as the model does (trigger_read, then the clot term of the same iteration). The case with numbers:
// gf_kf 1.65, gf_Kc 0.19, free share read at iterations 10-14 = 0.25, 0.20, 0.18, 0.22, 0.17. Every hand-computed
// number is checked to 1e-5.
//   E1  trigger: t* = 12, g = 0.5
//   E2  interpolated rule: h(11) = 1, h(12) = e^(-0.825) = 0.43823, h(13) = e^(-2.475) = 0.08416
//   E3  integer rule (g = 0): h(12) = 0.19205, h(13) = 0.03688
//   E4  no re-arm: the 0.22 at iteration 13 neither raises the running minimum nor moves t*; nor does 0.17 at 14
//   E5  gf_clot 2: h(11) = 1 (clamped), h(12) = 0.87647
//   E6  gf_clot 0: h = 0 throughout
//   E7  A = 1 - (1 - h)(1 - a_L): A(12) = 0.60676 at a_L 0.3; A = 1 at h 1, A = a_L at h 0
//   E8  form L at gf_lag 14: h(13) = 1, h(14) = 0.19205
//   E9  g = 0 when t* is the first iteration read
//   E10 h continuous in gf_Kc across a measure value (0.20 +- 1e-9)
//   E11 a trigger that never fires keeps h = clamp(gf_clot, 0, 1)
//   E12 the late term at the pool R* = 0.0058824 (gf_K 0.014, n 1): a_L = 0.30
// Build and run: core/tests/run_tests.sh   (prints one PASS/FAIL line per test, exit 1 on any FAIL)
#include "../src/RepairFactor_math.h"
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
static bool near(double a, double b, double tol = 1e-5) { return std::fabs(a - b) < tol; }

// the free share read at the start of iterations 0-20: falling to iteration 9, the case at 10-14, then a rise and a fall
static const std::vector<double> SHARE = {0.86, 0.80, 0.72, 0.64, 0.56, 0.48, 0.41, 0.36, 0.31, 0.28,
                                          0.25, 0.20, 0.18, 0.22, 0.17, 0.30, 0.12, 0.10, 0.40, 0.09, 0.08};

struct Run { std::vector<double> h, m; std::vector<int> ts; gf::Trigger tr; };

// the model's order per iteration: read the share (trigger), then the clot term of the same iteration
static Run run_c(double Kc, double kf, double clot, bool integer_rule = false, const std::vector<double>& share = SHARE)
{
	Run r;
	for (int t = 0; t < (int)share.size(); t++) {
		gf::trigger_read(r.tr, share[t], Kc, t);
		r.h.push_back(gf::clot_c(clot, kf, t, r.tr.t_star, integer_rule ? 0.0 : r.tr.g));
		r.m.push_back(r.tr.m);
		r.ts.push_back(r.tr.t_star);
	}
	return r;
}

int main()
{
	const double KF = 1.65, KC = 0.19;
	const Run c = run_c(KC, KF, 1.0);
	// E1
	report("E1 trigger: t* = 12, g = (0.20 - 0.19) / (0.20 - 0.18) = 0.5", c.tr.t_star == 12 && near(c.tr.g, 0.5, 1e-12)
	       && c.ts[11] == -1 && c.ts[12] == 12, "t* %.0f, g %.12f, t* seen at iteration 11: %.0f", (double)c.tr.t_star, c.tr.g,
	       (double)c.ts[11]);
	// E2
	report("E2 interpolated: h(11) = 1, h(12) = 0.43823, h(13) = 0.08416",
	       c.h[11] == 1.0 && near(c.h[12], 0.43823) && near(c.h[13], 0.08416) && std::fabs(c.h[12] - std::exp(-0.825)) < 1e-15,
	       "h(11) %.5f, h(12) %.5f, h(13) %.5f", c.h[11], c.h[12], c.h[13]);
	// E3
	{
		const Run i = run_c(KC, KF, 1.0, true);
		report("E3 integer rule (g = 0): h(12) = 0.19205, h(13) = 0.03688", i.h[11] == 1.0 && near(i.h[12], 0.19205)
		       && near(i.h[13], 0.03688), "h(12) %.5f, h(13) %.5f (h(11) %.0f)", i.h[12], i.h[13], i.h[11]);
	}
	// E4
	{
		bool m_never_rises = true;
		for (size_t t = 1; t < c.m.size(); t++) m_never_rises = m_never_rises && c.m[t] <= c.m[t - 1];
		bool ts_fixed = true;
		for (size_t t = 12; t < c.ts.size(); t++) ts_fixed = ts_fixed && c.ts[t] == 12;
		bool falls = true;
		for (size_t t = 12; t + 1 < c.h.size(); t++) falls = falls && c.h[t + 1] < c.h[t];
		report("E4 no re-arm: 0.22 at iteration 13 keeps m 0.18 and t* 12; h falls on (0.17, 0.30, 0.40 later)",
		       near(c.m[13], 0.18, 1e-15) && near(c.m[14], 0.17, 1e-15) && m_never_rises && ts_fixed && falls
		       && std::fabs(c.h[14] - std::exp(-KF * 2.5)) < 1e-15,
		       "m(13) %.2f, m(14) %.2f, h(14) %.6f", c.m[13], c.m[14], c.h[14]);
	}
	// E5
	{
		const Run d = run_c(KC, KF, 2.0);
		report("E5 gf_clot 2: h(11) = 1 (clamped), h(12) = 0.87647", d.h[11] == 1.0 && d.h[0] == 1.0 && near(d.h[12], 0.87647),
		       "h(11) %.5f, h(12) %.5f", d.h[11], d.h[12]);
	}
	// E6
	{
		const Run z = run_c(KC, KF, 0.0);
		double hmax = 0;
		for (double v : z.h) hmax = std::max(hmax, v);
		report("E6 gf_clot 0: h = 0 throughout", hmax == 0.0 && z.tr.t_star == 12, "largest h %.1f over %.0f iterations", hmax,
		       (double)z.h.size());
	}
	// E7
	report("E7 A = 1 - (1 - h)(1 - a_L): A(12) = 0.60676 at a_L 0.3; A(h 1) = 1, A(h 0) = a_L",
	       near(gf::combine(c.h[12], 0.3), 0.60676) && gf::combine(1.0, 0.3) == 1.0 && near(gf::combine(0.0, 0.3), 0.3, 1e-15)
	       && near(gf::combine(0.25, 0.0), 0.25, 1e-15), "A(12) %.5f, A(h 1) %.1f, A(h 0) %.1f", gf::combine(c.h[12], 0.3),
	       gf::combine(1.0, 0.3), gf::combine(0.0, 0.3));
	// E8
	{
		const double h13 = gf::clot_l(1.0, KF, 13, 14), h14 = gf::clot_l(1.0, KF, 14, 14), h0 = gf::clot_l(1.0, KF, 0, 14);
		report("E8 form L at gf_lag 14: h(13) = 1, h(14) = 0.19205", h13 == 1.0 && h0 == 1.0 && near(h14, 0.19205)
		       && near(gf::clot_l(1.0, KF, 15, 14), 0.03688), "h(13) %.5f, h(14) %.5f, h(15) %.5f", h13, h14,
		       gf::clot_l(1.0, KF, 15, 14));
	}
	// E9
	{
		const Run f = run_c(0.90, KF, 1.0);
		report("E9 trigger at the first iteration read: t* 0, g 0, h(0) = e^(-1.65)", f.tr.t_star == 0 && f.tr.g == 0.0
		       && near(f.h[0], 0.19205), "t* %.0f, g %.1f, h(0) %.5f", (double)f.tr.t_star, f.tr.g, f.h[0]);
	}
	// E10
	{
		const Run lo = run_c(0.20 - 1e-9, KF, 1.0), hi = run_c(0.20 + 1e-9, KF, 1.0);
		double worst = 0;
		for (size_t t = 0; t < lo.h.size(); t++) worst = std::max(worst, std::fabs(lo.h[t] - hi.h[t]));
		report("E10 h continuous in gf_Kc: Kc 0.20 -+ 1e-9 switch at 12 and 11, h differs by < 1e-6", lo.tr.t_star == 12
		       && hi.tr.t_star == 11 && worst < 1e-6, "t* %.0f and %.0f, largest |h difference| %.1e", (double)lo.tr.t_star,
		       (double)hi.tr.t_star, worst);
	}
	// E11
	{
		const Run n = run_c(0.05, KF, 1.0), n2 = run_c(0.05, KF, 2.0), n0 = run_c(0.05, KF, 0.0);
		bool ok = n.tr.t_star == -1;
		for (size_t t = 0; t < n.h.size(); t++) ok = ok && n.h[t] == 1.0 && n2.h[t] == 1.0 && n0.h[t] == 0.0;
		report("E11 never fired (Kc 0.05): h = clamp(gf_clot, 0, 1) at every iteration", ok, "t* %.0f, m at the end %.2f",
		       (double)n.tr.t_star, n.tr.m);
	}
	// E12
	{
		const double Rs = 0.30 * 0.014 / (1.014 - 0.30);
		report("E12 late term: a_L(R* = 0.0058824) = 0.30 at gf_K 0.014, n 1", near(Rs, 0.0058824, 1e-7)
		       && near(gf::response(Rs, 0.014, 1.0), 0.30, 1e-12) && gf::response(0.0, 0.014, 1.0) == 0.0,
		       "R* %.7f, a_L %.6f", Rs, gf::response(Rs, 0.014, 1.0));
	}
	printf("%s: %d failed\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}
