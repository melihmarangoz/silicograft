// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [SIG] Signal-field layer, stage A: oxygen, VEGF and the vessel state (core/SIGNALS.md).
//
// Every day (Daily_hook) the fields are solved as steady reaction-diffusion problems on a coarse box grid
// (edge P.sig_h, default 0.2 mm dental, 0.4 mm long bone) that covers the healing region (socket or callus
// elements) plus a margin of two coarse cells. The lattice is aggregated per coarse cell (counts of each cell type,
// perfused tissue and impermeable points), the fields are solved (Signal_solver.cpp), and the cell rules read them
// back on the 0.1 mm lattice by trilinear interpolation between coarse cell centres (Sig_o2, Sig_vegf).
// The vessel state lives on the fine lattice (one byte per point).
//
// Nothing here runs, allocates or draws random numbers unless P.sig_o2 is set; with all stage-A switches off
// (the default) every output of both models is bit-identical to the core without this file.
#include <cmath>
#include <vector>
#include <queue>
#include <random>
#include <chrono>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <filesystem>
#include "header.h"
#include "Signal_solver.h"
#include "Signals_internal.h"

using namespace std;

// [SIG] [STAGE B] the coarse grid and the vessel state are shared with stage B (Signals_internal.h)
namespace sig {
SigBox G;                 // coarse box
int R = 2;                // fine points per coarse edge
int I0 = 0, J0 = 0, K0 = 0; // fine index of the coarse box's lower corner
vector<unsigned char> Vessel;  // fine: 1 perfused / vascularised
bool inited = false;
double days_per_iter(int iter) { return real_day(iter + 1) - real_day(iter); }
}
using namespace sig;

namespace {
constexpr double MMHG_PER_PCT = 7.5;     // 1 % O2 ~ 7.5 mmHg (37 C, humidified; SIGNALS.md)
constexpr double O2_SOLUBILITY = 1.3e-12; // mol O2 / (mm^3 mmHg), plasma at 37 C (0.003 mL O2 / dL / mmHg)

SigCoeffs C_o2, C_vegf;
vector<float> Q_o2;       // Michaelis-Menten consumption per coarse cell (mmHg/day)
vector<double> X_o2, X_vegf;
vector<float> Heal;       // healing points per coarse cell (statistics weights)
vector<float> Depth;      // fine: distance (mm) of a healing point from the nearest perfused point at day 0
vector<float> Arrive;     // fine: scratch for the vessel front (arrival time, days)
vector<float> Prog;       // fine: partial progress of the front into a not yet reached point (share of the step
                          // length already grown, 0..1), carried from day to day (see grow_vessels)
vector<float> Best;       // fine: scratch, the best progress of the day per point (negative: not touched)

inline bool vessel_permeable(char c, short age)
{
	switch (c) {
	case 0: case 1: case 2: case 5: case LATTICE_LAMELLAR: return true;
	case 4: return age >= P.vegf_hyper_age; // cartilage is avascular until hypertrophic
	default: return false;                  // granules, plate / implant
	}
}

// trilinear weights between coarse cell centres (O2 and VEGF share the O2 permeability)
inline double interp(const vector<double>& X, int i, int j, int k, double off) { return interp_on(X, C_o2.D, i, j, k, off); }

double hif(double p) { const double K = P.vegf_hif; return K * K * K / (K * K * K + p * p * p); }

// chamfer distance (26-neighbour, 3-4-5 like weights 1, sqrt2, sqrt3 x CELL_DIAMETER) from perfused points over
// healing points, two passes; used for the statistics by depth and the front position
void compute_depth(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	const float INF = 1e9f, h = CELL_DIAMETER, w2 = h * sqrtf(2.f), w3 = h * sqrtf(3.f);
	Depth.assign((size_t)LATTICE_X * LATTICE_Y * LATTICE_Z, INF);
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (perfused_outside(lpe[i][j][k], lat[i][j][k])) Depth[fidx(i, j, k)] = 0;
	auto relax = [&](int i, int j, int k, int sgn) {
		const size_t p = fidx(i, j, k);
		if (Depth[p] == 0 || !healing(lpe[i][j][k], lat[i][j][k])) return;
		float d = Depth[p];
		for (int di = -1; di <= 1; di++) for (int dj = -1; dj <= 1; dj++) for (int dk = -1; dk <= 1; dk++) {
			// half of the 26-neighbourhood per pass (the already visited side)
			const int o = di * 9 + dj * 3 + dk;
			if (sgn > 0 ? o >= 0 : o <= 0) continue;
			const int a = i + di, b = j + dj, c = k + dk;
			if (a < 0 || b < 0 || c < 0 || a >= LATTICE_X || b >= LATTICE_Y || c >= LATTICE_Z) continue;
			const int m = abs(di) + abs(dj) + abs(dk);
			const float v = Depth[fidx(a, b, c)] + (m == 1 ? h : m == 2 ? w2 : w3);
			if (v < d) d = v;
		}
		Depth[p] = d;
	};
	for (int pass = 0; pass < 2; pass++) {
		for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++) relax(i, j, k, 1);
		for (int i = LATTICE_X - 1; i >= 0; i--) for (int j = LATTICE_Y - 1; j >= 0; j--) for (int k = LATTICE_Z - 1; k >= 0; k--) relax(i, j, k, -1);
	}
}

// per-coarse-cell coefficients of both fields from the lattice of the day
void assemble(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
              int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	const size_t n = G.n();
	enum { N_PERM, N_SRC, N_CLOT, N_MSC, N_OB, N_CH, N_HYP, N_FIB, N_VAS, N_HEAL, N_CAT };
	vector<float> cnt(n * N_CAT, 0.0f);
	for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++)
		for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
			for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
				const char c = lat[i][j][k];
				if (c == LATTICE_IMPLANT) continue; // plate / implant: impermeable
				float* q = &cnt[cell_of(i, j, k) * N_CAT];
				q[N_PERM] += 1;
				const int e = lpe[i][j][k];
				if (perfused_outside(e, c)) { q[N_SRC] += (c == LATTICE_COVER || c == LATTICE_MARROW || e == 0) ? 1.0f : (float)P.o2_bone; continue; }
				q[N_HEAL] += 1;
				if (Vessel.size() && Vessel[fidx(i, j, k)]) q[N_VAS] += 1;
				switch (c) {
				case 0: q[N_CLOT] += 1; break;
				case 1: q[N_MSC] += 1; break;
				case 2: q[N_OB] += 1; break;
				case 4: if (age[i][j][k] >= P.vegf_hyper_age) q[N_HYP] += 1; else q[N_CH] += 1; break;
				case 5: q[N_FIB] += 1; break;
				default: break; // granule, lamellar bone: no consumption, no source
				}
			}
	const double r3 = (double)R * R * R;
	const double clot = std::exp(-P.clot_decay * real_day(iter)); // clot / inflammatory activity, fades with time
	// per point of a cell type: consumption (mmHg/day) = q (fmol/cell/h) x 1e-15 x 24 x density (cells/mm^3) / solubility
	const double qf = 1e-15 * 24.0 * P.o2_density / O2_SOLUBILITY;
	for (size_t p = 0; p < n; p++) {
		const float* q = &cnt[p * N_CAT];
		Heal[p] = q[N_HEAL];
		const double phi = q[N_PERM] / r3;
		C_o2.D[p] = (float)(P.o2_D * phi);
		const double ex = P.o2_kv * (q[N_SRC] + q[N_VAS]) / r3; // exchange with perfused tissue and vessels
		C_o2.k[p] = (float)ex;
		C_o2.s[p] = (float)(ex * P.o2_pv);
		const double clot_o = P.mc_o2 ? 0.0 : clot; // [STAGE C] mc_o2: macrophages in place of the clot term
		Q_o2[p] = (float)(qf * (q[N_CLOT] * clot_o * P.o2_q_clot + q[N_MSC] * P.o2_q_msc + q[N_OB] * P.o2_q_ob
		                        + (q[N_CH] + q[N_HYP]) * P.o2_q_ch + q[N_FIB] * P.o2_q_fib) / r3);
		if (P.mc_o2) Q_o2[p] = (float)(Q_o2[p] + P.mac_q_o2 * 1e-15 * 24.0 / O2_SOLUBILITY * c_mac(p) * phi);
		if (P.sig_vegf) {
			C_vegf.D[p] = (float)(P.vegf_D * phi);
			C_vegf.k[p] = (float)(P.vegf_k * phi);
			const double clot_v = P.mc_vegf ? 0.0 : clot; // [STAGE C] mc_vegf: macrophages in place of the clot term
			double src = q[N_CLOT] * clot_v * P.vegf_r_clot + q[N_MSC] * P.vegf_r_msc + q[N_OB] * P.vegf_r_ob
			           + q[N_CH] * P.vegf_r_ch + q[N_HYP] * P.vegf_r_hyper + q[N_FIB] * P.vegf_r_fib;
			if (P.mc_vegf) src += (P.vegf_r_m1 * c_m1(p) + P.vegf_r_m2 * c_m2(p)) * phi / P.mac_ref * r3; // in points
			// VEGF unit: the level of a tissue made only of normoxic MSCs (source P.vegf_k per point, no diffusion);
			// the hypoxia factor is applied in Sig_daily after the O2 solve
			C_vegf.s[p] = (float)(P.vegf_k * src / r3);
		}
	}
}

struct DayStats { int it_o2 = 0, sweeps = 0, it_vegf = 0; double t_asm = 0, t_o2 = 0, t_vegf = 0, t_ves = 0, t_rest = 0;
                  double supply = 0, consumption = 0; long died = 0, vas_new = 0; };
DayStats DS;
long g_switched = 0, g_gated_cells = 0; double g_gate_sum = 0; // coupling counters of the day (cell rules)

void write_grid_info()
{
	ofstream f("sig_grid.txt");
	f << "# coarse signal grid (core/SIGNALS.md): fine index of the lower corner, fine points per edge, cells\n"
	  << "i0 " << I0 << "\nj0 " << J0 << "\nk0 " << K0 << "\nratio " << R << "\nh_mm " << G.h
	  << "\nnx " << G.nx << "\nny " << G.ny << "\nnz " << G.nz << "\n"
	  << "# sig_o2_<it>.bin, sig_vegf_<it>.bin: float32 [nx][ny][nz] (C order); sig_vessel_<it>.bin: float32 vascular share\n";
}

void dump_fields(int iter)
{
	vector<float> v(G.n());
	auto put = [&](const char* name, const vector<double>& X) {
		for (size_t p = 0; p < G.n(); p++) v[p] = (float)X[p];
		ofstream f(string(name) + "_" + to_string(iter) + ".bin", ios::binary);
		f.write((const char*)v.data(), v.size() * sizeof(float));
	};
	put("sig_o2", X_o2);
	if (P.sig_vegf) put("sig_vegf", X_vegf);
}
}

// ---------------------------------------------------------------------------------------------------------------
bool Sig_on() { return P.sig_o2 != 0; }
// [STAGE B] the coarse grid is needed by stage A (sig_o2), stage B (RANKL, OPG, osteoclasts) or stage C (macrophages)
bool Sig_grid_on() { return P.sig_o2 || P.sig_rankl || P.sig_opg || P.oc_mode || P.mac_mode || P.gf_mode == 2; } // [STAGE C] mac_mode [STAGE D] local pool

double Sig_o2(int i, int j, int k) { return (inited && P.sig_o2) ? interp(X_o2, i, j, k, P.o2_pv) : P.o2_pv; }
double Sig_vegf(int i, int j, int k) { return (inited && P.sig_vegf) ? interp(X_vegf, i, j, k, 0.0) : 0.0; }
bool Sig_vascular(int i, int j, int k) { return P.ang_mode && inited && Vessel[fidx(i, j, k)]; }

// osteogenic factor of the O2 gate: Hill(2) on p, normalised to 1 at the vessel level
double Sig_osteo_factor(double p)
{
	const double K2 = P.o2_ob_k * P.o2_ob_k, pv2 = P.o2_pv * P.o2_pv;
	const double f = (p * p / (p * p + K2)) / (pv2 / (pv2 + K2));
	return std::min(1.0, std::max(0.0, f));
}

void Sig_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (!Sig_grid_on()) return;
	const double h = P.sig_h > 0 ? P.sig_h : (P.model == MODEL_DENTAL ? 0.2 : 0.4);
	R = std::max(1, (int)std::lround(h / CELL_DIAMETER));
	G.h = R * CELL_DIAMETER;
	int lo[3] = {LATTICE_X, LATTICE_Y, LATTICE_Z}, hi[3] = {-1, -1, -1};
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (lpe[i][j][k] != 0) { lo[0] = min(lo[0], i); lo[1] = min(lo[1], j); lo[2] = min(lo[2], k);
		                        hi[0] = max(hi[0], i); hi[1] = max(hi[1], j); hi[2] = max(hi[2], k); }
	const int dims[3] = {LATTICE_X, LATTICE_Y, LATTICE_Z};
	int org[3], nc[3];
	// margin around the healing elements: two coarse cells, or sig_margin mm (stage B: the outer wall surfaces)
	const int mg = P.sig_margin > 0 ? (int)std::lround(P.sig_margin / G.h) * R : 2 * R;
	for (int d = 0; d < 3; d++) {
		org[d] = std::max(0, lo[d] - mg);
		const int end = std::min(dims[d], hi[d] + 1 + mg);
		nc[d] = (end - org[d] + R - 1) / R;
	}
	I0 = org[0]; J0 = org[1]; K0 = org[2]; G.nx = nc[0]; G.ny = nc[1]; G.nz = nc[2];
	const size_t n = G.n();
	C_o2.resize(n); C_vegf.resize(n); Q_o2.assign(n, 0.0f); Heal.assign(n, 0.0f);
	X_o2.assign(n, P.o2_pv); X_vegf.assign(n, 0.0);
	// perfused tissue starts vascular; the healing region starts avascular (the vessels grow in with P.ang_mode)
	Vessel.assign((size_t)LATTICE_X * LATTICE_Y * LATTICE_Z, 0);
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (perfused_outside(lpe[i][j][k], lattice[i][j][k])) Vessel[fidx(i, j, k)] = 1;
	if (P.sig_o2) compute_depth(lattice, lpe); // stage A statistics by depth
	inited = true;
	write_grid_info();
	cout << "  [SIG] signal grid " << G.nx << " x " << G.ny << " x " << G.nz << " cells of " << G.h << " mm (fine corner "
	     << I0 << "," << J0 << "," << K0 << "); " << (P.sig_o2 ? "O2" : "no O2") << (P.sig_vegf ? " + VEGF" : "") << (P.ang_mode ? " + vessels" : "") << endl;
	Sigb_init(lattice, lpe); // [STAGE B] RANKL, OPG, osteoclast lineage (no-op unless switched on)
	Sigc_init(lattice, lpe); // [STAGE C] macrophages and cytokines (no-op unless mac_mode)
}

// vessel front: from every vascular point next to an avascular permeable healing point, a Dijkstra on the fine
// lattice (26 neighbours) with the local speed v = ang_vmax x V / (V + ang_ec50) (V the VEGF field) and a time
// budget of one iteration's real days; every point reached is vascularised. A step the front cannot finish within
// the day keeps the share of its length already grown (Prog) for the next day; without this, any speed below one
// lattice spacing per iteration (0.1 mm/day, i.e. V < ang_ec50 x 2 at the default vmax 0.15) never advanced.
static long grow_vessels(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
                         int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	const double T = days_per_iter(iter);
	if (real_day(iter) < P.ang_lag || P.ang_vmax <= 0) return 0;
	if (Arrive.empty()) { Arrive.assign(Vessel.size(), 1e30f); Prog.assign(Vessel.size(), 0.0f); Best.assign(Vessel.size(), -1.0f); }
	typedef pair<float, size_t> QE;
	priority_queue<QE, vector<QE>, greater<QE>> q;
	vector<size_t> touched;
	auto open_site = [&](int a, int b, int c) {
		return a >= 0 && b >= 0 && c >= 0 && a < LATTICE_X && b < LATTICE_Y && c < LATTICE_Z && !Vessel[fidx(a, b, c)]
		    && healing(lpe[a][b][c], lat[a][b][c]) && vessel_permeable(lat[a][b][c], age[a][b][c]);
	};
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++) {
		const size_t p = fidx(i, j, k);
		if (!Vessel[p]) continue;
		bool front = false;
		for (int d = 0; d < 6 && !front; d++) {
			const int a = i + (d == 0) - (d == 1), b = j + (d == 2) - (d == 3), c = k + (d == 4) - (d == 5);
			front = open_site(a, b, c);
		}
		if (front) { Arrive[p] = 0; touched.push_back(p); q.push({0.f, p}); }
	}
	long added = 0;
	vector<size_t> reached;
	vector<size_t> partial;
	while (!q.empty()) {
		const QE e = q.top(); q.pop();
		if (e.first > Arrive[e.second]) continue;
		const int i = (int)(e.second / ((size_t)LATTICE_Y * LATTICE_Z)), j = (int)((e.second / LATTICE_Z) % LATTICE_Y), k = (int)(e.second % LATTICE_Z);
		for (int di = -1; di <= 1; di++) for (int dj = -1; dj <= 1; dj++) for (int dk = -1; dk <= 1; dk++) {
			if (!di && !dj && !dk) continue;
			const int a = i + di, b = j + dj, c = k + dk;
			if (!open_site(a, b, c)) continue;
			const size_t p = fidx(a, b, c);
			const double V = Sig_vegf(a, b, c);
			const double v = P.ang_vmax * V / (V + P.ang_ec50);
			if (v <= 1e-9) continue;
			const double len = CELL_DIAMETER * sqrt((double)(di * di + dj * dj + dk * dk));
			const double done = Prog[p];
			const float t = e.first + (float)((1.0 - done) * len / v);
			if (t > T) { // not reached today: remember how far this step got (the best over all parents)
				const double got = std::min(0.999, done + (T - e.first) * v / len);
				if (Best[p] < 0) partial.push_back(p);
				if (got > Best[p]) Best[p] = (float)got;
			}
			if (t <= T && t < Arrive[p]) {
				if (Arrive[p] > 1e29f) { touched.push_back(p); reached.push_back(p); }
				Arrive[p] = t; q.push({t, p});
			}
		}
	}
	for (size_t p : reached) if (!Vessel[p]) { Vessel[p] = 1; added++; }
	for (size_t p : touched) Arrive[p] = 1e30f;
	for (size_t p : reached) Prog[p] = 0.0f;
	for (size_t p : partial) { if (!Vessel[p] && Best[p] > Prog[p]) Prog[p] = Best[p]; Best[p] = -1.0f; }
	return added;
}

// cells die under severe hypoxia (P.o2_death): daily chance o2_death_rate below o2_death_p
static long hypoxic_death(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
                          int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	double pmin = 1e30;
	for (size_t p = 0; p < G.n(); p++) if (Heal[p] > 0) pmin = std::min(pmin, X_o2[p]);
	if (pmin >= P.o2_death_p) return 0; // nowhere severe: no draw
	std::uniform_real_distribution<double> u01(0.0, 1.0);
	long died = 0;
	for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++)
		for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
			for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
				const char c = lat[i][j][k];
				if (lpe[i][j][k] == 0 || !(c == 1 || c == 2 || c == 4 || c == 5)) continue;
				if (Sig_o2(i, j, k) >= P.o2_death_p) continue;
				if (u01(rng()) < P.o2_death_rate) { lat[i][j][k] = 0; age[i][j][k] = 0; died++; }
			}
	return died;
}

// statistics by depth from the perfused tissue (shells of 0.1 mm up to 40 mm) and the daily summary
static void write_stats(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	static const double edges[] = {0, 0.5, 1, 1.5, 2, 3, 4, 6, 8, 12, 1e9};
	constexpr int NB = 10, NS = 400;
	enum { B_N, B_O2, B_H1, B_H3, B_VEGF, B_VAS, B_BONE, B_CART, B_FIB, B_MSC, B_FREE, B_K };
	vector<double> bin(NB * B_K, 0.0), shell_n(NS, 0), shell_v(NS, 0);
	double n = 0, o2 = 0, h1 = 0, h3 = 0, vg = 0, vmax = 0, vas = 0, o2min = 1e30;
	for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++)
		for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
			for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
				const char c = lat[i][j][k];
				if (!healing(lpe[i][j][k], c)) continue;
				const size_t f = fidx(i, j, k), cc = cell_of(i, j, k);
				const double p = X_o2[cc], v = P.sig_vegf ? X_vegf[cc] : 0.0;
				const bool vs = Vessel[f] != 0;
				const double d = Depth[f];
				int b = 0; while (b < NB - 1 && d >= edges[b + 1]) b++;
				double* q = &bin[b * B_K];
				q[B_N] += 1; q[B_O2] += p; q[B_H1] += p < 1 * MMHG_PER_PCT; q[B_H3] += p < 3 * MMHG_PER_PCT; q[B_VEGF] += v; q[B_VAS] += vs;
				q[B_BONE] += (c == 2 || c == LATTICE_LAMELLAR); q[B_CART] += c == 4; q[B_FIB] += c == 5; q[B_MSC] += c == 1; q[B_FREE] += c == 0;
				const int s = std::min(NS - 1, (int)(d / 0.1)); shell_n[s] += 1; shell_v[s] += vs;
				n += 1; o2 += p; h1 += p < 1 * MMHG_PER_PCT; h3 += p < 3 * MMHG_PER_PCT; vg += v; vmax = std::max(vmax, v); vas += vs; o2min = std::min(o2min, p);
			}
	// front: the deepest 0.1 mm shell (with points) whose vascular share is >= 0.5, scanning out from the walls
	double front = 0;
	for (int s = 0; s < NS; s++) { if (shell_n[s] < 1) continue; if (shell_v[s] / shell_n[s] >= 0.5) front = 0.1 * (s + 1); else break; }
	const bool hdr = !std::filesystem::exists("signals.csv");
	ofstream f("signals.csv", ios::app);
	if (hdr) f << "iter,day,o2_mean_mmHg,o2_min_mmHg,frac_below_1pct,frac_below_3pct,vegf_mean,vegf_max,vascular_frac,front_mm,"
	              "o2_supply,o2_consumption,o2_balance_err,cg_o2,picard,cg_vegf,vessels_new,died,switched_chondro,gated_osteo_mean,"
	              "t_assemble_s,t_o2_s,t_vegf_s,t_vessels_s,t_rest_s\n";
	const double bal = DS.supply > 0 ? std::fabs(DS.supply - DS.consumption) / DS.supply : 0.0;
	f << iter << "," << real_day(iter + 1) << "," << o2 / max(1.0, n) << "," << o2min << "," << h1 / max(1.0, n) << "," << h3 / max(1.0, n)
	  << "," << vg / max(1.0, n) << "," << vmax << "," << vas / max(1.0, n) << "," << front << "," << DS.supply << "," << DS.consumption
	  << "," << bal << "," << DS.it_o2 << "," << DS.sweeps << "," << DS.it_vegf << "," << DS.vas_new << "," << DS.died
	  << "," << g_switched << "," << (g_gated_cells ? g_gate_sum / g_gated_cells : 1.0)
	  << "," << DS.t_asm << "," << DS.t_o2 << "," << DS.t_vegf << "," << DS.t_ves << "," << DS.t_rest << "\n";
	const bool hdr2 = !std::filesystem::exists("signals_depth.csv");
	ofstream g("signals_depth.csv", ios::app);
	if (hdr2) g << "iter,day,depth_lo_mm,depth_hi_mm,points,o2_mean_mmHg,frac_below_1pct,frac_below_3pct,vegf_mean,vascular_frac,"
	               "bone_frac,cartilage_frac,fibrous_frac,msc_frac,free_frac\n";
	for (int b = 0; b < NB; b++) {
		const double* q = &bin[b * B_K];
		if (q[B_N] < 1) continue;
		const double m = q[B_N];
		g << iter << "," << real_day(iter + 1) << "," << edges[b] << "," << (edges[b + 1] > 1e8 ? -1 : edges[b + 1]) << "," << m
		  << "," << q[B_O2] / m << "," << q[B_H1] / m << "," << q[B_H3] / m << "," << q[B_VEGF] / m << "," << q[B_VAS] / m
		  << "," << q[B_BONE] / m << "," << q[B_CART] / m << "," << q[B_FIB] / m << "," << q[B_MSC] / m << "," << q[B_FREE] / m << "\n";
	}
}

static void stageA_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
               int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!Sig_on() || !inited) return;
	using clk = chrono::steady_clock;
	auto sec = [](clk::time_point a, clk::time_point b) { return chrono::duration<double>(b - a).count(); };
	DS = DayStats();
	auto t0 = clk::now();
	assemble(lattice, age, lpe, iter);
	auto t1 = clk::now();
	SigSolveStats so = Sig_solve_mm(G, C_o2, Q_o2, P.o2_km, X_o2, P.sig_tol_o2, 50, &DS.sweeps, P.sig_tol);
	DS.it_o2 = so.iterations; // last sweep's CG iterations
	{   // supply (exchange with perfused tissue and vessels) and consumption, mmHg mm^3 / day
		const double v = G.h * G.h * G.h;
		for (size_t p = 0; p < G.n(); p++) {
			if (C_o2.D[p] <= 0) continue;
			DS.supply += (C_o2.s[p] - C_o2.k[p] * X_o2[p]) * v;
			DS.consumption += Q_o2[p] * X_o2[p] / (P.o2_km + X_o2[p]) * v;
		}
	}
	auto t2 = clk::now();
	if (P.sig_vegf) {
		for (size_t p = 0; p < G.n(); p++) C_vegf.s[p] = (float)(C_vegf.s[p] * (1.0 + (P.vegf_fold - 1.0) * hif(X_o2[p])));
		SigSolveStats sv = Sig_solve(G, C_vegf, X_vegf, P.sig_tol);
		DS.it_vegf = sv.iterations;
	}
	auto t3 = clk::now();
	if (P.ang_mode) DS.vas_new = grow_vessels(lattice, age, lpe, iter);
	auto t4 = clk::now();
	if (P.o2_death) DS.died = hypoxic_death(lattice, age, lpe);
	DS.t_asm = sec(t0, t1); DS.t_o2 = sec(t1, t2); DS.t_vegf = sec(t2, t3); DS.t_ves = sec(t3, t4);
	DS.t_rest = sec(t4, clk::now());
	g_switched = 0; g_gated_cells = 0; g_gate_sum = 0;
	const bool dump = P.raw_daily ? (iter % P.raw_interval == 0 || iter == P.iterations - 1) : (iter == 13 || iter == 27 || iter == 55);
	if (dump) dump_fields(iter);
}

// the day's fields: stage C (macrophages, cytokines; Macrophages.cpp), stage A (O2, VEGF, vessels, hypoxic death),
// then stage B (RANKL, OPG, osteoclasts, resorption; Osteoclasts.cpp), all before the cell rules
void Sig_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
               int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!inited) return;
	Sigc_daily(lattice, age, lpe, iter); // [STAGE C] first: stages A and B read its cells (mc_o2, mc_vegf, mc_rankl, mc_oc)
	stageA_daily(lattice, age, lpe, iter);
	Sigb_daily(lattice, age, lpe, iter);
}

// end of the day's cell rules: statistics with the couplings' counters (called from Daily_end)
void Sig_end_of_day(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!inited) return;
	if (Sig_on()) write_stats(lattice, lpe, iter);
	Sigb_end_of_day(lattice, lpe, iter); // [STAGE B] osteoclasts.csv, walls.csv
	Sigc_end_of_day(lattice, lpe, iter); // [STAGE C] macrophages.csv
}

// ---------------------------------------------------------------------------------------------------------------
// Couplings to the cell rules (called from Cell_differentiation / Cell_proliferation only when switched on)

// Weighted sampling without replacement (Efraimidis-Spirakis): the m points with the largest u^(1/w)
static vector<size_t> weighted_pick(const vector<double>& w, int m)
{
	std::uniform_real_distribution<double> u01(0.0, 1.0);
	vector<pair<double, size_t>> key;
	for (size_t q = 0; q < w.size(); q++) {
		const double u = u01(rng());
		if (w[q] > 0) key.push_back({std::log(std::max(u, 1e-300)) / w[q], q});
	}
	m = std::min<int>(m, (int)key.size());
	std::partial_sort(key.begin(), key.begin() + m, key.end(), [](const pair<double, size_t>& a, const pair<double, size_t>& b) { return a.first > b.first; });
	vector<size_t> out;
	for (int q = 0; q < m; q++) out.push_back(key[q].second);
	return out;
}

// Differentiation of an element under the bone stimulus with the O2 couplings (P.o2_osteo_gate, P.o2_chondro):
// the eligible MSCs (as in count_eligible) below o2_ch_p become chondrocytes at the element's rate (o2_chondro);
// the others become osteoblasts at the rate x their osteogenic factor (o2_osteo_gate), picked with that weight.
void Sig_bone_differentiation(char cells[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int elem, int imin, int imax, int jmin, int jmax, int kmin, int kmax,
	int age_mature, double rate, int& to_bone, int& to_cart)
{
	vector<Point> ob, ch; vector<double> w;
	for (int i = imin; i <= imax; i++) for (int j = jmin; j <= jmax; j++) for (int k = kmin; k <= kmax; k++) {
		if (lpe[i][j][k] != elem + 1 || cells[i][j][k] != 1 || age[i][j][k] < age_mature) continue;
		if (!((Neighbour_presence(cells, i, j, k, i, j, k) || vasc_guides(i, j, k)) && vasc_ok(i, j, k))) continue;
		const double p = Sig_o2(i, j, k);
		if (P.o2_chondro && p < P.o2_ch_p) { ch.push_back({i, j, k}); continue; }
		ob.push_back({i, j, k});
		w.push_back(P.o2_osteo_gate ? Sig_osteo_factor(p) : 1.0);
	}
	to_bone = to_cart = 0;
	if (!ch.empty()) {
		const int m = std::min((int)ch.size(), sg_count((int)ch.size(), rate));
		std::shuffle(ch.begin(), ch.end(), rng());
		for (int q = 0; q < m; q++) { cells[ch[q].x][ch[q].y][ch[q].z] = 4; age[ch[q].x][ch[q].y][ch[q].z] = 1; }
		to_cart = m; g_switched += m;
	}
	if (!ob.empty()) {
		double ws = 0; for (double x : w) ws += x;
		g_gated_cells += (long)ob.size(); g_gate_sum += ws;
		const int m = sg_count((int)ob.size(), std::min(1.0, rate * ws / ob.size()));
		for (size_t q : weighted_pick(w, m)) { cells[ob[q].x][ob[q].y][ob[q].z] = 2; age[ob[q].x][ob[q].y][ob[q].z] = 1; to_bone++; }
	}
}

// Osteoblast proliferation of an element under the bone stimulus with the O2 gate: rate x the mean osteogenic
// factor of its osteoblasts, dividing cells picked with that weight
int Sig_osteoblast_proliferation(char cells[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
	int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int elem, int imin, int imax, int jmin, int jmax, int kmin, int kmax, double rate)
{
	vector<Point> ob; vector<double> w;
	for (int i = imin; i <= imax; i++) for (int j = jmin; j <= jmax; j++) for (int k = kmin; k <= kmax; k++)
		if (lpe[i][j][k] == elem + 1 && cells[i][j][k] == 2) { ob.push_back({i, j, k}); w.push_back(Sig_osteo_factor(Sig_o2(i, j, k))); }
	if (ob.empty()) return 0;
	double ws = 0; for (double x : w) ws += x;
	const int m = sg_count((int)ob.size(), std::min(1.0, rate * ws / ob.size()));
	int done = 0;
	for (size_t q : weighted_pick(w, m)) { Cell_mitosis(cells, ob[q].x, ob[q].y, ob[q].z, 2, age); done++; }
	return done;
}
