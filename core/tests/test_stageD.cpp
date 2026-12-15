// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE D] Unit tests of the repair factor's arithmetic (core/SIGNALS.md). They call
// the functions src/RepairFactor.cpp uses (src/RepairFactor_math.h), no lattice or mesh needed:
//   D1  day-0 pool = gf_clot x free share of the healing points (native bone, cover, implant, marrow and points
//       outside the elements left out; granule points counted), + gf_dose
//   D2  decay alone and a constant source: the step against the closed form R(t) = S/k + (R0 - S/k) e^(-k t)
//   D3  ledger: pool = everything that came in - everything that decayed, to round-off (as RepairFactor.cpp keeps it)
//   D4  one clot dose: without a source the pool only falls, R_n = R_0 e^(-k n)
//   D5  response: A(0) = 0, A(1) = 1, A <= 1 above 1 (cap), A(K) = (1 + K^n) / 2, monotone
//   D6  the plateau: K 0.014, k 0.154, n 1, full clot, no source: A >= 0.9 through day 14, below on day 15
//   D7  the per-cell pools (gf_mode 2): an implicit diffusion step keeps sum(phi R); cells outside keep their value
//   D8  the late pool tends to S / k with a constant source
// Build and run: core/tests/run_tests.sh   (prints one PASS/FAIL line per test, exit 1 on any FAIL)
#include "../src/RepairFactor_math.h"
#include <cstdio>
#include <cmath>
#include <vector>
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

int main()
{
	// D1: a small lattice: element points with each code, plus points outside the elements
	{
		std::vector<char> c;
		std::vector<int> e;
		auto put = [&](char code, int elem, int n) { for (int i = 0; i < n; i++) { c.push_back(code); e.push_back(elem); } };
		put(0, 1, 70);    // free (clot)
		put(1, 1, 10);    // MSC lining
		put(2, 2, 5);     // woven bone
		put(12, 2, 15);   // granules: healing volume, no clot
		put(11, 1, 30);   // native bone in an element: not healing
		put(14, 1, 4);    // cover
		put(16, 1, 3);    // marrow
		put(13, 1, 2);    // implant
		put(0, 0, 50);    // free points outside the elements
		const gf::Counts k = gf::count(c.data(), e.data(), c.size());
		const double R0 = gf::initial(k.free, k.heal, 1.0, 0.0), R0d = gf::initial(k.free, k.heal, 2.0, 0.3);
		report("D1 day-0 pool = free share (granules count, wall and outside do not)",
		       k.heal == 100 && k.free == 70 && k.msc == 10 && k.ob == 5 && std::fabs(R0 - 0.70) < 1e-15
		       && std::fabs(R0d - 1.70) < 1e-15 && gf::initial(0, 0, 1.0, 0.0) == 0.0,
		       "healing %.0f points, pool %.3f (x2 clot + 0.3 dose: %.3f)", (double)k.heal, R0, R0d);
	}
	// D2: closed forms
	{
		const double k = 0.154, S = 0.0012, R0 = 0.83;
		double R = R0, emax = 0;
		for (int n = 1; n <= 200; n++) {
			R = gf::step(R, S, k);
			const double ref = S / k + (R0 - S / k) * std::exp(-k * n);
			emax = std::max(emax, std::fabs(R - ref) / ref);
		}
		double Rd = 1.0, ed = 0;
		for (int n = 1; n <= 60; n++) { Rd = gf::step(Rd, 0.0, k); ed = std::max(ed, std::fabs(Rd - std::exp(-k * n)) / std::exp(-k * n)); }
		report("D2 step against the closed form (decay alone; constant source)", emax < 0.02 && ed < 0.02 && emax < 1e-12 && ed < 1e-12,
		       "max rel. error %.1e (source), %.1e (decay alone); limit 2 %%, here round-off", emax, ed);
	}
	// D3: ledger with a varying source, kept as RepairFactor.cpp keeps it
	{
		std::mt19937 g(7);
		std::uniform_real_distribution<double> u(0.0, 0.01);
		double R = 0.9, in = R, dec = 0, worst = 0;
		for (int n = 0; n < 400; n++) {
			const double S = u(g), Rn = gf::step(R, S, 0.154);
			in += S; dec += R + S - Rn; R = Rn;
			worst = std::max(worst, std::fabs(R - (in - dec)));
		}
		report("D3 ledger: pool = in - decayed", worst < 1e-12, "largest |pool - (in - decayed)| %.1e over 400 days", worst);
	}
	// D4: one dose, then only decay
	{
		const double R0 = 0.7, k = 0.154;
		double R = R0, worst = 0;
		bool falls = true;
		for (int n = 1; n <= 120; n++) {
			const double Rn = gf::step(R, 0.0, k);
			falls = falls && Rn < R;
			R = Rn;
			worst = std::max(worst, std::fabs(R / (R0 * std::exp(-k * n)) - 1.0));
		}
		report("D4 one clot dose: no source, the pool only falls", falls && worst < 1e-12, "falls every day: %.0f, rel. error %.1e",
		       falls ? 1.0 : 0.0, worst);
	}
	// D5: response
	{
		bool ok = true;
		double worst_mono = 1e9;
		for (double n : {1.0, 2.0}) {
			const double K = 0.014;
			ok = ok && gf::response(0.0, K, n) == 0.0 && std::fabs(gf::response(1.0, K, n) - 1.0) < 1e-15;
			ok = ok && gf::response(5.0, K, n) == 1.0 && gf::response(1.0 + 1e-9, K, n) == 1.0;
			ok = ok && std::fabs(gf::response(K, K, n) - (1.0 + std::pow(K, n)) / 2.0) < 1e-15;
			double prev = 0;
			for (int i = 1; i <= 1000; i++) {
				const double a = gf::response(i * 1e-3, K, n);
				worst_mono = std::min(worst_mono, a - prev);
				prev = a;
			}
		}
		report("D5 response: A(0) = 0, A(1) = 1, capped, A(K) = (1 + K^n)/2, monotone", ok && worst_mono >= 0,
		       "identities hold: %.0f; smallest step of A over R in (0, 1] %.1e", ok ? 1.0 : 0.0, worst_mono);
	}
	// D6: the plateau: ln(1 / 0.1105) / 0.154 = 14.3 days
	{
		const double K = 0.014, k = 0.154;
		double R = 1.0;
		int last = -1;
		for (int d = 0; d <= 40; d++) {
			if (gf::response(R, K, 1.0) >= 0.9) last = d;
			R = gf::step(R, 0.0, k);
		}
		report("D6 plateau: A >= 0.9 through day 14 (n 1, K 0.014, k 0.154, no source)", last == 14,
		       "last day with A >= 0.9: %.0f (derived 14.3)", (double)last);
	}
	// D7: diffusion of per-cell pools conserves sum(phi R)
	{
		SigBox b; b.h = 0.2; b.nx = 7; b.ny = 5; b.nz = 6;
		std::mt19937 g(11);
		std::uniform_real_distribution<double> u(0.0, 1.0);
		std::vector<float> phi(b.n()), D(b.n());
		std::vector<double> R(b.n());
		for (size_t p = 0; p < b.n(); p++) {
			const bool in = u(g) > 0.2;
			phi[p] = in ? (float)(0.3 + 0.7 * u(g)) : 0.0f;
			D[p] = (float)(0.2 * phi[p]);
			R[p] = in ? u(g) : 5.0;     // outside: a value that must stay
		}
		double t0 = 0;
		for (size_t p = 0; p < b.n(); p++) t0 += phi[p] * R[p];
		std::vector<double> R0(R);
		gf::diffuse(b, D, phi, R, 1.0, 1e-12);
		double t1 = 0, spread0 = 0, spread1 = 0, mean = 0, w = 0;
		bool outside = true;
		for (size_t p = 0; p < b.n(); p++) {
			t1 += phi[p] * R[p];
			if (D[p] <= 0) outside = outside && R[p] == R0[p];
			else { mean += phi[p] * R0[p]; w += phi[p]; }
		}
		mean /= w;
		for (size_t p = 0; p < b.n(); p++)
			if (D[p] > 0) { spread0 += phi[p] * std::fabs(R0[p] - mean); spread1 += phi[p] * std::fabs(R[p] - mean); }
		report("D7 per-cell pools: diffusion keeps sum(phi R), smooths, leaves outside cells", std::fabs(t1 / t0 - 1.0) < 1e-5 && outside
		       && spread1 < spread0, "rel. change of the total %.1e (float coefficients), spread %.3f -> %.3f", std::fabs(t1 / t0 - 1.0),
		       spread0, spread1);
	}
	// D8: the late pool
	{
		const double k = 0.154, S = gf::source(0.005, 0.2, 0.0, 0.05, 0.6, 0.0);
		double R = 1.0;
		for (int n = 0; n < 400; n++) R = gf::step(R, S, k);
		report("D8 late pool tends to S/k", std::fabs(R / (S / k) - 1.0) < 1e-9 && std::fabs(S - 0.005 * 0.17) < 1e-15,
		       "pool %.6f, S/k %.6f (S = r_msc (MSC + r_ob OB) = %.6f)", R, S / k, S);
	}
	printf("%s: %d failed\n", fails ? "FAIL" : "PASS", fails);
	return fails ? 1 : 0;
}
