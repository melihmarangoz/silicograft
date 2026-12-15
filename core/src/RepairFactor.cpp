// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE D] One slow repair factor in place of the activity window (core/SIGNALS.md).
//
// A pooled factor R (PDGF, TGF-beta, BMP-2, OSM taken together), in units of the clot's starting level:
//   day 0      R = gf_clot x (free share of the healing points) + gf_dose
//   each day   the cell rules read A(R) = min(1, (1 + K^n) R^n / (R^n + K^n)), K = gf_K, n = gf_n (gf_activity);
//              then R <- R e^(-gf_k) + S (1 - e^(-gf_k)) / gf_k, the exact step for a source S held over the day,
//              S = gf_r_msc (MSC share + gf_r_ob x osteoblast share + gf_r_m2 x mean M2 / mac_ref), shares at the
//              start of the day over the healing points of day 0 (the M2 term only with stage C on)
// The clock is the iteration (one biological day), the window's clock. gf_mode 1: one value for the whole healing
// region (well mixed). gf_mode 2 (grid test only): one pool per coarse cell of the signal grid,
// exchanging by an implicit diffusion step with gf_D (0: none); an element reads the mean A of its points.
// repair.csv: one line per day (region means; the pool and A are the values the day's rules read).
//
// Nothing here runs, allocates or draws random numbers unless P.gf_mode is set; the rules read A only with
// P.gf_activity (then activity_days, late_factor, tcp_late_mult and tcp_delay_activity are not read).
//
// [STAGE E] gf_form 2 or 3 (needs gf_mode 1; core/SIGNALS.md): the pool R carries no clot pulse (day 0: gf_dose) and
// gives the late term a_L = A(R); a clot term h ends at a lag (form L, gf_lag) or once (form C) when the running
// minimum m of the free share reaches gf_Kc, at the interpolated crossing; the rules read A = 1 - (1 - h)(1 - a_L).
// repair.csv gets five more columns (clot_m, clot_h, late_aL, t_star, g_cross); "pool" is then R, "activity" A.
// gf_form 0 runs stage D's code unchanged.
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <filesystem>
#include "header.h"
#include "Signal_solver.h"
#include "Signals_internal.h"
#include "RepairFactor_math.h"

using namespace std;

static_assert(gf::CODE_BONE == LATTICE_BONE && gf::CODE_IMPLANT == LATTICE_IMPLANT && gf::CODE_COVER == LATTICE_COVER
              && gf::CODE_MARROW == LATTICE_MARROW, "RepairFactor_math.h codes differ from header.h");

namespace {
bool on = false;
int lo[3] = {0, 0, 0}, hi[3] = {-1, -1, -1};  // bounding box of the element points
long H0 = 0;                                 // healing points at day 0
double Rw = 0, Aw = 1, Sw = 0;               // well mixed: pool, response, source of the day
double sh_free = 0, sh_msc = 0, sh_ob = 0, m2_rel = 0;
double in_total = 0, decayed_total = 0;      // ledger: what came in (clot, dose, sources) and what decayed
double t_day = 0;
gf::Trigger trig;                            // [STAGE E] running minimum and the one-time trigger (form C)
double clot_h = 1, late_aL = 0;              // [STAGE E] clot and late terms of the day
// gf_mode 2: per coarse cell
vector<double> Rc, Sc, Ac;
vector<float> Hc, Dc;                        // healing points per coarse cell at day 0 (as a share), diffusion
vector<double> EA;
vector<long> En;
int cg = 0;

template <class F> void each_point(F f)
{
	for (int i = lo[0]; i <= hi[0]; i++)
		for (int j = lo[1]; j <= hi[1]; j++)
			for (int k = lo[2]; k <= hi[2]; k++) f(i, j, k);
}

double r3() { return (double)sig::R * sig::R * sig::R; }
}

double Sigd_activity(int elem)
{
	if (!on || !P.gf_activity) return 1.0;
	if (P.gf_mode == 1) return Aw;
	return (elem >= 0 && elem < (int)EA.size()) ? EA[elem] : Aw;
}

void Sigd_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (!P.gf_mode) return;
	if (P.gf_mode == 2 && !sig::inited) { cerr << "ERROR: gf_mode 2 needs the signal grid" << endl; exit(2); }
	for (int d = 0; d < 3; d++) { lo[d] = (d == 0 ? LATTICE_X : d == 1 ? LATTICE_Y : LATTICE_Z); hi[d] = -1; }
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (lpe[i][j][k] != 0) {
			lo[0] = min(lo[0], i); lo[1] = min(lo[1], j); lo[2] = min(lo[2], k);
			hi[0] = max(hi[0], i); hi[1] = max(hi[1], j); hi[2] = max(hi[2], k);
		}
	gf::Counts c;
	each_point([&](int i, int j, int k) { if (gf::healing_point(lpe[i][j][k], lattice[i][j][k])) c.add(lattice[i][j][k]); });
	H0 = c.heal;
	if (P.gf_form) Rw = gf::initial(c.free, c.heal, 0.0, P.gf_dose);   // [STAGE E] no clot pulse in the late pool
	else Rw = gf::initial(c.free, c.heal, P.gf_clot, P.gf_dose);
	in_total = Rw;
	if (P.gf_mode == 2) {
		const size_t n = sig::G.n();
		vector<long> fr(n, 0);
		Hc.assign(n, 0.0f); Rc.assign(n, 0.0); Sc.assign(n, 0.0); Ac.assign(n, 1.0); Dc.assign(n, 0.0f);
		EA.assign(NUMBER_ELEMS, 1.0); En.assign(NUMBER_ELEMS, 0);
		each_point([&](int i, int j, int k) {
			if (!gf::healing_point(lpe[i][j][k], lattice[i][j][k])) return;
			const size_t p = sig::cell_of(i, j, k);
			Hc[p] += 1.0f;
			if (lattice[i][j][k] == gf::CODE_FREE) fr[p]++;
		});
		for (size_t p = 0; p < n; p++) {
			Rc[p] = gf::initial(fr[p], (long)Hc[p], P.gf_clot, P.gf_dose);
			Hc[p] = (float)(Hc[p] / r3());                 // healing share of the coarse cell
			Dc[p] = (float)(P.gf_D * Hc[p]);
		}
	}
	on = true;
	cout << "  [SIG-D] stage D: repair factor, " << (P.gf_mode == 1 ? "well mixed" : "per coarse cell")
	     << (P.gf_activity ? ", the rates follow it" : ", not read by the rules") << "; healing points " << H0
	     << ", day-0 pool " << Rw << endl;
	if (P.gf_form) // [STAGE E]
		cout << "  [SIG-E] stage E: " << (P.gf_form == 3 ? "form C, clot term ends at free share gf_Kc " : "form L, clot term ends at iteration gf_lag ")
		     << (P.gf_form == 3 ? P.gf_Kc : (double)P.gf_lag) << ", gf_kf " << P.gf_kf << "; late term from the pool above" << endl;
}

void Sigd_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!on) return;
	const auto t0 = chrono::steady_clock::now();
	gf::Counts c;
	if (P.gf_mode == 1) {
		each_point([&](int i, int j, int k) { if (gf::healing_point(lpe[i][j][k], lattice[i][j][k])) c.add(lattice[i][j][k]); });
		const double h = H0 > 0 ? (double)H0 : 1.0;
		sh_free = c.free / h; sh_msc = c.msc / h; sh_ob = c.ob / h;
		m2_rel = (P.gf_r_m2 > 0 && sig::c_on()) ? sig::c_m2_mean() / P.mac_ref : 0.0;
		Sw = gf::source(P.gf_r_msc, P.gf_r_ob, P.gf_r_m2, sh_msc, sh_ob, m2_rel);
		if (P.gf_form) { // [STAGE E] clot term and late term (the share read here is the start of iteration iter)
			gf::trigger_read(trig, sh_free, P.gf_Kc, iter);
			clot_h = P.gf_form == 3 ? gf::clot_c(P.gf_clot, P.gf_kf, iter, trig.t_star, trig.g)
			                        : gf::clot_l(P.gf_clot, P.gf_kf, iter, P.gf_lag);
			late_aL = gf::response(Rw, P.gf_K, P.gf_n);
			Aw = gf::combine(clot_h, late_aL);
		} else
			Aw = gf::response(Rw, P.gf_K, P.gf_n);
	} else {
		const size_t n = sig::G.n();
		vector<double> ms(n, 0.0), ob(n, 0.0), fr(n, 0.0);
		each_point([&](int i, int j, int k) {
			const char v = lattice[i][j][k];
			if (!gf::healing_point(lpe[i][j][k], v)) return;
			c.add(v);
			const size_t p = sig::cell_of(i, j, k);
			if (v == gf::CODE_MSC) ms[p] += 1; else if (v == gf::CODE_OB) ob[p] += 1; else if (v == gf::CODE_FREE) fr[p] += 1;
		});
		const double h = H0 > 0 ? (double)H0 : 1.0;
		sh_free = c.free / h; sh_msc = c.msc / h; sh_ob = c.ob / h;
		double m2w = 0, hw = 0;
		for (size_t p = 0; p < n; p++) {
			const double hp = Hc[p] * r3();
			const double m2 = (P.gf_r_m2 > 0 && sig::c_on()) ? sig::c_m2_tissue(p) / P.mac_ref : 0.0;
			Sc[p] = hp > 0 ? gf::source(P.gf_r_msc, P.gf_r_ob, P.gf_r_m2, ms[p] / hp, ob[p] / hp, m2) : 0.0;
			Ac[p] = gf::response(Rc[p], P.gf_K, P.gf_n);
			m2w += hp * m2; hw += hp;
		}
		m2_rel = hw > 0 ? m2w / hw : 0.0;
		// per element: the mean A of its points (cells outside the healing region give the region mean)
		double rw = 0, sw = 0, aw = 0;
		for (size_t p = 0; p < n; p++) { const double hp = Hc[p]; rw += hp * Rc[p]; sw += hp * Sc[p]; aw += hp * Ac[p]; }
		double hs = 0;
		for (size_t p = 0; p < n; p++) hs += Hc[p];
		Rw = hs > 0 ? rw / hs : 0.0; Sw = hs > 0 ? sw / hs : 0.0; Aw = hs > 0 ? aw / hs : 1.0;
		std::fill(EA.begin(), EA.end(), 0.0); std::fill(En.begin(), En.end(), 0);
		each_point([&](int i, int j, int k) {
			const int e = lpe[i][j][k] - 1;
			if (e < 0 || e >= NUMBER_ELEMS) return;
			const size_t p = sig::cell_of(i, j, k);
			EA[e] += Hc[p] > 0 ? Ac[p] : Aw; En[e]++;
		});
		for (int e = 0; e < NUMBER_ELEMS; e++) EA[e] = En[e] > 0 ? EA[e] / En[e] : Aw;
	}
	t_day = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
}

void Sigd_end_of_day(int iter)
{
	if (!on) return;
	const auto t0 = chrono::steady_clock::now();
	const bool hdr = !std::filesystem::exists("repair.csv");
	ofstream f("repair.csv", ios::app);
	if (hdr) f << "iter,day,pool,activity,source,free_share,msc_share,ob_share,m2_rel,in_total,decayed_total,cg,"
	           << (P.gf_form ? "clot_m,clot_h,late_aL,t_star,g_cross," : "") << "t_d_s\n";   // [STAGE E] five columns with gf_form
	// the step to tomorrow's pool, with the ledger (in: the day's source; decayed: what the step removed)
	if (P.gf_mode == 1) {
		const double Rn = gf::step(Rw, Sw, P.gf_k);
		f << iter << "," << real_day(iter + 1) << "," << Rw << "," << Aw << "," << Sw << "," << sh_free << "," << sh_msc << ","
		  << sh_ob << "," << m2_rel << "," << in_total << "," << decayed_total << "," << 0 << ",";
		if (P.gf_form) // [STAGE E] t_star: the trigger iteration (form C, -1 while not fired) or gf_lag (form L)
			f << trig.m << "," << clot_h << "," << late_aL << "," << (P.gf_form == 3 ? trig.t_star : P.gf_lag) << ","
			  << (P.gf_form == 3 ? trig.g : 0.0) << ",";
		in_total += Sw; decayed_total += Rw + Sw - Rn;
		Rw = Rn;
	} else {
		const size_t n = sig::G.n();
		double tot0 = 0, tot1 = 0, src = 0;
		for (size_t p = 0; p < n; p++) {
			const double Rn = gf::step(Rc[p], Sc[p], P.gf_k);
			tot0 += Hc[p] * Rc[p]; src += Hc[p] * Sc[p];
			Rc[p] = Rn; tot1 += Hc[p] * Rn;
		}
		cg = 0;
		if (P.gf_D > 0) cg = gf::diffuse(sig::G, Dc, Hc, Rc, 1.0, P.sig_tol).iterations;
		double hs = 0;
		for (size_t p = 0; p < n; p++) hs += Hc[p];
		f << iter << "," << real_day(iter + 1) << "," << Rw << "," << Aw << "," << Sw << "," << sh_free << "," << sh_msc << ","
		  << sh_ob << "," << m2_rel << "," << in_total << "," << decayed_total << "," << cg << ",";
		if (hs > 0) { in_total += src / hs; decayed_total += (tot0 + src - tot1) / hs; }
	}
	f << t_day + chrono::duration<double>(chrono::steady_clock::now() - t0).count() << "\n";
}
