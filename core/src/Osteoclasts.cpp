// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE B] Signal fields and cells, stage B: RANKL, OPG and the osteoclast lineage (core/SIGNALS.md).
//
// On the coarse box grid of stage A (Signals_internal.h; built when any stage-A or stage-B switch is on), every day:
//   1. the lattice is aggregated per coarse cell: cell types, perfused tissue, vessels, bundle bone, soft and mineral
//      points, and the mineral surface points (a bone or granule point with a soft 6-neighbour), each counted in the
//      coarse cell of its soft neighbour, where its osteoclasts sit;
//   2. RANKL and OPG are solved as steady linear reaction-diffusion fields (Signal_solver.cpp), each switchable;
//   3. the RANKL activation pi = Ra / (Ra + rankl_K) with Ra = RANKL / (1 + OPG / opg_K) (OPG as a decoy);
//   4. the precursor (monocyte) field: supply at perfused tissue and vessels, motility, loss, and a sink where
//      precursors fuse into osteoclasts (rate oc_k_form x pi x mineral surface share);
//   5. osteoclasts per coarse cell (cells/mm^3): those of a cell left without a surface move to the neighbouring
//      cells with surfaces (they stay on the bone they resorb); formed from the fused precursors (oc_nuclei per
//      cell), removed with the mean life span oc_life (implicit Euler over the iteration's real days);
//   6. resorption: each osteoclast resorbs oc_res um^3 of bone per day (x oc_tcp_rel on granules); the day's volume
//      of a coarse cell is shared over its surface points by type (formation weight x points) and removed as whole
//      lattice points, picked at random among that type's surface points of the cell.
// Bundle bone (native points next to the day-0 healing region, and in the dental model the crestal wall band) is a
// RANKL source as long as it exists, so its resorption limits itself. The dental model also writes walls.csv: the
// crest height and wall widths of the buccal and lingual wall in the central bucco-lingual section.
//
// Nothing here runs, allocates or draws random numbers unless P.sig_rankl, P.sig_opg or P.oc_mode is set, and
// resorption draws only with oc_mode and a resorption target (oc_bone, oc_native, oc_tcp) on.
#include <cmath>
#include <cstdint>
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
using namespace sig;

namespace {
enum { T_WOVEN, T_LAM, T_NAT, T_GRAN, T_N }; // resorbable substrate types
SigCoeffs C_r, C_o, C_p;       // RANKL, OPG, precursors
vector<double> X_r, X_o, X_p;  // fields per coarse cell
vector<double> Oc;             // osteoclasts per coarse cell (cells / mm^3 of the coarse cell)
vector<double> Pi;             // RANKL activation per coarse cell
vector<float> Sw;              // weighted mineral surface share per coarse cell
vector<float> Heal;            // healing points per coarse cell (statistics weights)
vector<float> BBs;             // bundle-bone share per coarse cell (recruitment, oc_recruit)
vector<int> Nsurf;             // surface points per coarse cell and type (T_N per cell)
vector<unsigned char> BB;      // fine: bundle bone (1) at day 0
bool on = false;
struct Surf { uint32_t cell; uint8_t type; size_t f; };
vector<Surf> surf;

struct Day {
	long res[T_N] = {0, 0, 0, 0}; long res_nat_out = 0, coupled = 0;
	int cg_r = 0, cg_o = 0, cg_p = 0; double t = 0;
};
Day DB;
long cum_res[T_N] = {0, 0, 0, 0};

inline bool soft(char v) { return v == 0 || v == 1 || v == 4 || v == 5 || (v >= 6 && v <= 10) || v == LATTICE_COVER || v == LATTICE_MARROW; }

inline int substrate(char c)
{
	if (!P.oc_mode) return -1;
	if (c == 2 && P.oc_bone) return T_WOVEN;
	if (c == LATTICE_LAMELLAR && P.oc_bone) return T_LAM;
	if (c == LATTICE_BONE && P.oc_native) return T_NAT;
	if (c == LATTICE_GRANULE && P.oc_tcp) return T_GRAN;
	return -1;
}

// the coarse cell of the first soft 6-neighbour of a mineral surface point (where its osteoclasts sit and fuse from the
// precursors of the soft tissue); -1 if none, or if that neighbour lies outside the coarse box
long soft_side_cell(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int i, int j, int k)
{
	const int di[6] = {1, -1, 0, 0, 0, 0}, dj[6] = {0, 0, 1, -1, 0, 0}, dk[6] = {0, 0, 0, 0, 1, -1};
	for (int q = 0; q < 6; q++) {
		const int a = i + di[q], b = j + dj[q], c = k + dk[q];
		if (a < I0 || b < J0 || c < K0 || a >= std::min(LATTICE_X, I0 + G.nx * R) || b >= std::min(LATTICE_Y, J0 + G.ny * R)
		    || c >= std::min(LATTICE_Z, K0 + G.nz * R)) continue;
		if (soft(lat[a][b][c])) return (long)cell_of(a, b, c);
	}
	return -1;
}

bool touches(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int i, int j, int k, bool (*pred)(char))
{
	const int di[6] = {1, -1, 0, 0, 0, 0}, dj[6] = {0, 0, 1, -1, 0, 0}, dk[6] = {0, 0, 0, 0, 1, -1};
	for (int q = 0; q < 6; q++) {
		const int a = i + di[q], b = j + dj[q], c = k + dk[q];
		if (a < 0 || b < 0 || c < 0 || a >= LATTICE_X || b >= LATTICE_Y || c >= LATTICE_Z) continue;
		if (pred(lat[a][b][c])) return true;
	}
	return false;
}
bool is_native(char v) { return v == LATTICE_BONE; }

double activation(double R, double O)
{
	const double ra = R / (1.0 + O / P.opg_K);
	return ra / (ra + P.rankl_K);
}

// ---- bundle bone at day 0: native points within bb_thick of the healing region (26-neighbour Dijkstra from the
// healing points into native bone), and in the dental model the crestal band of the wall (whole wall down to
// bb_crest_b below z = 0 in the buccal sector, bb_crest_l elsewhere, up to bb_crest_d from the socket)
void init_bundle_bone(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	const bool dental = P.model == MODEL_DENTAL;
	const double dmax = std::max(P.bb_thick, dental ? P.bb_crest_d : 0.0);
	BB.assign((size_t)LATTICE_X * LATTICE_Y * LATTICE_Z, 0);
	if (dmax <= 0) return;
	vector<float> d((size_t)LATTICE_X * LATTICE_Y * LATTICE_Z, 1e9f);
	typedef pair<float, size_t> QE;
	priority_queue<QE, vector<QE>, greater<QE>> q;
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (healing(lpe[i][j][k], lat[i][j][k]) && touches(lat, i, j, k, is_native)) { d[fidx(i, j, k)] = 0; q.push({0.f, fidx(i, j, k)}); }
	while (!q.empty()) {
		const QE e = q.top(); q.pop();
		if (e.first > d[e.second]) continue;
		const int i = (int)(e.second / ((size_t)LATTICE_Y * LATTICE_Z)), j = (int)((e.second / LATTICE_Z) % LATTICE_Y), k = (int)(e.second % LATTICE_Z);
		for (int di = -1; di <= 1; di++) for (int dj = -1; dj <= 1; dj++) for (int dk = -1; dk <= 1; dk++) {
			if (!di && !dj && !dk) continue;
			const int a = i + di, b = j + dj, c = k + dk;
			if (a < 0 || b < 0 || c < 0 || a >= LATTICE_X || b >= LATTICE_Y || c >= LATTICE_Z || lat[a][b][c] != LATTICE_BONE) continue;
			const float v = e.first + CELL_DIAMETER * std::sqrt((float)(di * di + dj * dj + dk * dk));
			if (v <= dmax + 1e-4f && v < d[fidx(a, b, c)]) { d[fidx(a, b, c)] = v; q.push({v, fidx(a, b, c)}); }
		}
	}
	long n = 0, ncrest = 0;
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++) {
		const size_t f = fidx(i, j, k);
		if (lat[i][j][k] != LATTICE_BONE || d[f] > 1e8f) continue;
		bool bb = d[f] <= P.bb_thick + 1e-4f;
		if (!bb && dental) {
			const double x = LATTICE_ORIGIN_X + i * CELL_DIAMETER, y = LATTICE_ORIGIN_Y + j * CELL_DIAMETER, z = LATTICE_ORIGIN_Z + k * CELL_DIAMETER;
			const double band = (y < -std::fabs(x)) ? P.bb_crest_b : P.bb_crest_l; // y < 0 is buccal (socket_geometry.py)
			if (z > -band && d[f] <= P.bb_crest_d + 1e-4f) { bb = true; ncrest++; }
		}
		if (bb) { BB[f] = 1; n++; }
	}
	cout << "  [SIG-B] bundle bone: " << n << " points (" << ncrest << " of them in the crestal band)" << endl;
}

// ---- walls.csv (dental): crest and widths of the buccal (y < 0) and lingual (y > 0) wall in the central
// bucco-lingual section, x = 0 +- 0.2 mm (five lattice planes)
struct Walls { int ic = 0, jc = 0; vector<int> planes; double k0[2] = {0, 0}; bool ok = false; };
Walls W;
// highest row (k) of a side of plane i that holds at least two native points; -1 if none
int crest_row(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int i, int side)
{
	for (int k = LATTICE_Z - 1; k >= 0; k--) {
		int n = 0;
		for (int j = 0; j < LATTICE_Y; j++) {
			if (side == 0 ? j >= W.jc : j <= W.jc) continue;
			if (lat[i][j][k] == LATTICE_BONE && ++n >= 2) return k;
		}
	}
	return -1;
}
double mean_crest(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int side)
{
	double s = 0; int n = 0;
	for (int i : W.planes) { const int k = crest_row(lat, i, side); if (k >= 0) { s += k; n++; } }
	return n ? s / n : -1;
}
double width_at(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int side, double depth_mm)
{
	const int k = (int)std::lround((-depth_mm - LATTICE_ORIGIN_Z) / CELL_DIAMETER);
	if (k < 0 || k >= LATTICE_Z) return -1;
	double s = 0;
	for (int i : W.planes) for (int j = 0; j < LATTICE_Y; j++) {
		if (side == 0 ? j >= W.jc : j <= W.jc) continue;
		if (lat[i][j][k] == LATTICE_BONE) s += CELL_DIAMETER;
	}
	return s / W.planes.size();
}
void init_walls(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (P.model != MODEL_DENTAL) return;
	W.ic = (int)std::lround(-LATTICE_ORIGIN_X / CELL_DIAMETER);
	W.jc = (int)std::lround(-LATTICE_ORIGIN_Y / CELL_DIAMETER);
	for (int i = W.ic - 2; i <= W.ic + 2; i++) if (i >= 0 && i < LATTICE_X) W.planes.push_back(i);
	if (W.planes.empty()) return;
	W.k0[0] = mean_crest(lat, 0); W.k0[1] = mean_crest(lat, 1);
	W.ok = W.k0[0] >= 0 && W.k0[1] >= 0;
}

// ---- the day's aggregation, fields, osteoclasts and resorption
void assemble_b(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
                int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	const size_t n = G.n();
	enum { N_PERM, N_SOFT, N_MIN, N_SRC, N_VAS, N_CLOT, N_MSC, N_OB, N_CH, N_HYP, N_FIB, N_BB, N_PERI, N_HEAL, N_CAT };
	vector<float> cnt(n * N_CAT, 0.0f);
	Nsurf.assign(n * T_N, 0);
	surf.clear();
	const bool peri = P.rankl_r_peri > 0;
	for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++)
		for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
			for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
				const char c = lat[i][j][k];
				if (c == LATTICE_IMPLANT) continue; // plate / implant: impermeable
				const size_t cc = cell_of(i, j, k), f = fidx(i, j, k);
				float* q = &cnt[cc * N_CAT];
				q[N_PERM] += 1;
				// diffusion barrier: new bone and granules (sig_min_D). Native bone is perfused tissue here as in stage A
				// (marrow spaces and vessels; it is where the precursors come from), so it is permeable like soft tissue
				const bool mineral = c == 2 || c == LATTICE_LAMELLAR || c == LATTICE_GRANULE;
				q[mineral ? N_MIN : N_SOFT] += 1;
				const int t = substrate(c);
				if (t >= 0) { // a resorbable surface point belongs to the coarse cell of its soft side (grid-independent sink)
					const long sc = soft_side_cell(lat, i, j, k);
					if (sc >= 0) { surf.push_back({(uint32_t)sc, (uint8_t)t, f}); Nsurf[(size_t)sc * T_N + t]++; }
				}
				const int e = lpe[i][j][k];
				if (perfused_outside(e, c)) {
					q[N_SRC] += 1;
					if (c == LATTICE_BONE && BB.size() && BB[f]) q[N_BB] += 1;
					if (peri && c == LATTICE_COVER && touches(lat, i, j, k, is_native)) q[N_PERI] += 1;
					continue;
				}
				q[N_HEAL] += 1;
				if ((P.ang_mode && Vessel.size() && Vessel[f]) || (P.vessel_mode && vasc_ok(i, j, k))) q[N_VAS] += 1;
				switch (c) {
				case 0: q[N_CLOT] += 1; break;
				case 1: q[N_MSC] += 1; break;
				case 2: q[N_OB] += 1; break;
				case 4: if (age[i][j][k] >= P.vegf_hyper_age) q[N_HYP] += 1; else q[N_CH] += 1; break;
				case 5: q[N_FIB] += 1; break;
				default: break; // granule, lamellar bone: no source
				}
			}
	const double r3 = (double)R * R * R;
	const double clot = std::exp(-P.clot_decay * real_day(iter));
	for (size_t p = 0; p < n; p++) {
		const float* q = &cnt[p * N_CAT];
		Heal[p] = q[N_HEAL];
		const double phi = q[N_PERM] / r3, dfac = (q[N_SOFT] + P.sig_min_D * q[N_MIN]) / r3;
		const double clot_r = P.mc_rankl ? 0.0 : clot; // [STAGE C] mc_rankl: the clot source follows the debris
		double src_r = clot_r * P.rankl_r_clot * q[N_CLOT] + P.rankl_r_msc * q[N_MSC] + P.rankl_r_ob * q[N_OB]
		             + P.rankl_r_ch * q[N_CH] + P.rankl_r_hyper * q[N_HYP] + P.rankl_r_fib * q[N_FIB]
		             + P.rankl_r_bb * q[N_BB] + clot * P.rankl_r_peri * q[N_PERI];
		if (P.mc_rankl) src_r += P.rankl_r_clot * c_debris(p) * r3;
		// RANKL unit: the level of a tissue made only of MSCs (source rankl_k per point, no diffusion); OPG likewise
		C_r.D[p] = (float)(P.rankl_D * dfac); C_r.k[p] = (float)(P.rankl_k * phi); C_r.s[p] = (float)(P.rankl_k * src_r / r3);
		C_o.D[p] = (float)(P.opg_D * dfac); C_o.k[p] = (float)(P.opg_k * phi);
		C_o.s[p] = (float)(P.opg_k * (P.opg_r_ob * q[N_OB] + P.opg_r_msc * q[N_MSC]) / r3);
		const int* ns = &Nsurf[p * T_N];
		Sw[p] = (float)((ns[T_WOVEN] + ns[T_LAM] + ns[T_NAT] + P.oc_tcp_form * ns[T_GRAN]) / r3);
		C_p.D[p] = (float)(P.oc_p_D * dfac);
		C_p.k[p] = (float)(P.oc_p_k * phi); // + the fusion sink, after the activation is known
		// supply of perfused tissue and vessels (new vessels weighted by oc_p_vessel), times the species multiplier
		C_p.s[p] = (float)(P.oc_p_supply * P.sp_oc_supply * (q[N_SRC] + P.oc_p_vessel * q[N_VAS]) / r3);
		BBs[p] = (float)(q[N_BB] / r3);
	}
}

void resorb(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
            int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], double dt)
{
	if (surf.empty()) return;
	std::stable_sort(surf.begin(), surf.end(), [](const Surf& a, const Surf& b) { return a.cell != b.cell ? a.cell < b.cell : a.type < b.type; });
	std::uniform_real_distribution<double> u01(0.0, 1.0);
	const double vc = G.h * G.h * G.h;                                   // mm^3 per coarse cell
	const double um = CELL_DIAMETER * 1000.0, vpt = um * um * um;         // um^3 per lattice point
	const double wf[T_N] = {1.0, 1.0, 1.0, P.oc_tcp_form}, eff[T_N] = {1.0, 1.0, 1.0, P.oc_tcp_rel};
	size_t a = 0;
	while (a < surf.size()) {
		const uint32_t cc = surf[a].cell;
		size_t b = a; while (b < surf.size() && surf[b].cell == cc) b++;
		const double cap = Oc[cc] * vc * P.oc_res * P.sp_oc_res * dt / vpt; // lattice points of bone this cell's osteoclasts resorb today
		// [STAGE C] mgc_tcp: the giant cells of the cell resorb granule points (beside the osteoclasts)
		const double capg = P.mgc_tcp ? c_mgc(cc) * vc * P.mgc_res * dt / vpt : 0.0;
		if (cap > 0 || capg > 0) {
			const int* ns = &Nsurf[(size_t)cc * T_N];
			double ws = 0; for (int t = 0; t < T_N; t++) ws += wf[t] * ns[t];
			size_t s = a;
			while (s < b) {
				const int t = surf[s].type;
				size_t e = s; while (e < b && surf[e].type == t) e++;
				const int nt = (int)(e - s);
				double x = cap * wf[t] * nt / ws * eff[t];
				if (t == T_GRAN) x += capg; // [STAGE C] 0 unless mgc_tcp
				int m = (int)std::floor(x);
				if (x - m > 1e-12 && u01(rng()) < x - m) m++;
				m = std::min(m, nt);
				for (int r = 0; r < m; r++) { // partial Fisher-Yates over this type's surface points of the cell
					const size_t pick = s + r + (size_t)(u01(rng()) * (nt - r));
					std::swap(surf[s + r], surf[std::min(pick, e - 1)]);
					const size_t f = surf[s + r].f;
					const int i = (int)(f / ((size_t)LATTICE_Y * LATTICE_Z)), j = (int)((f / LATTICE_Z) % LATTICE_Y), k = (int)(f % LATTICE_Z);
					const bool inside = lpe[i][j][k] != 0;
					if (t == T_GRAN) { lat[i][j][k] = 0; age[i][j][k] = 0; }
					else if (!inside) { lat[i][j][k] = LATTICE_MARROW; age[i][j][k] = 0; DB.res_nat_out++; }
					else if (P.oc_couple > 0 && u01(rng()) < P.oc_couple) { lat[i][j][k] = 1; age[i][j][k] = 1; DB.coupled++; }
					else { lat[i][j][k] = P.oc_product ? LATTICE_MARROW : 0; age[i][j][k] = 0; }
					DB.res[t]++; cum_res[t]++;
				}
				s = e;
			}
		}
		a = b;
	}
}

// osteoclasts stay on the mineral surface they resorb: the osteoclasts of a coarse cell that has no surface left (it
// was resorbed, or the next surface lies in the next cell) move to its 26 neighbours that have surfaces, in
// proportion to their surface share; with no such neighbour they stay (and die out). Totals are kept.
void follow_surfaces()
{
	vector<double> add(G.n(), 0.0);
	for (int x = 0; x < G.nx; x++) for (int y = 0; y < G.ny; y++) for (int z = 0; z < G.nz; z++) {
		const size_t p = G.at(x, y, z);
		if (Oc[p] <= 0 || Sw[p] > 0) continue;
		double ws = 0;
		for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) for (int c = -1; c <= 1; c++) {
			const int u = x + a, v = y + b, w = z + c;
			if ((a || b || c) && u >= 0 && v >= 0 && w >= 0 && u < G.nx && v < G.ny && w < G.nz) ws += Sw[G.at(u, v, w)];
		}
		if (ws <= 0) continue;
		for (int a = -1; a <= 1; a++) for (int b = -1; b <= 1; b++) for (int c = -1; c <= 1; c++) {
			const int u = x + a, v = y + b, w = z + c;
			if ((a || b || c) && u >= 0 && v >= 0 && w >= 0 && u < G.nx && v < G.ny && w < G.nz) {
				const size_t q = G.at(u, v, w);
				add[q] += Oc[p] * Sw[q] / ws;
			}
		}
		add[p] -= Oc[p];
	}
	for (size_t p = 0; p < G.n(); p++) Oc[p] = std::max(0.0, Oc[p] + add[p]);
}

void dump_b(int iter)
{
	vector<float> v(G.n());
	auto put = [&](const char* name, const vector<double>& X) {
		for (size_t p = 0; p < G.n(); p++) v[p] = (float)X[p];
		ofstream f(string(name) + "_" + to_string(iter) + ".bin", ios::binary);
		f.write((const char*)v.data(), v.size() * sizeof(float));
	};
	if (P.sig_rankl) put("sig_rankl", X_r);
	if (P.sig_opg) put("sig_opg", X_o);
	if (P.oc_mode) { put("sig_ocp", X_p); put("sig_oc", Oc); put("sig_pi", Pi); }
}
}

// ---------------------------------------------------------------------------------------------------------------
bool Sigb_tcp_route() { return P.oc_mode && P.oc_tcp; }

void Sigb_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (!(P.sig_rankl || P.sig_opg || P.oc_mode) || !inited) return;
	const size_t n = G.n();
	C_r.resize(n); C_o.resize(n); C_p.resize(n);
	X_r.assign(n, 0.0); X_o.assign(n, 0.0); X_p.assign(n, 0.0); Oc.assign(n, 0.0); Pi.assign(n, 0.0);
	Sw.assign(n, 0.0f); Heal.assign(n, 0.0f); BBs.assign(n, 0.0f);
	init_bundle_bone(lattice, lpe);
	init_walls(lattice);
	on = true;
	cout << "  [SIG-B] stage B:" << (P.sig_rankl ? " RANKL" : "") << (P.sig_opg ? " OPG" : "") << (P.oc_mode ? " osteoclasts" : "")
	     << (P.oc_mode ? (string(" (resorbing") + (P.oc_bone ? " bone" : "") + (P.oc_native ? " native" : "") + (P.oc_tcp ? " granules" : "") + ")") : string())
	     << (Sigb_tcp_route() ? ", granule dissolution tcp_dis_k " + to_string(P.tcp_dis_k) : string()) << endl;
}

void Sigb_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
                int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!on) return;
	const auto t0 = chrono::steady_clock::now();
	DB = Day();
	const double dt = days_per_iter(iter);
	assemble_b(lattice, age, lpe, iter);
	if (P.sig_rankl) DB.cg_r = Sig_solve(G, C_r, X_r, P.sig_tol).iterations;
	if (P.sig_opg) DB.cg_o = Sig_solve(G, C_o, X_o, P.sig_tol).iterations;
	for (size_t p = 0; p < G.n(); p++)
		Pi[p] = P.sig_rankl ? activation(X_r[p], (P.sig_opg ? X_o[p] : 0.0) + P.opg_ext) : 0.0;
	if (P.oc_mode) {
		// [STAGE C] mc_oc: TNF + IL-6 raise the fusion (factor 1 when off)
		for (size_t p = 0; p < G.n(); p++) C_p.k[p] = (float)(C_p.k[p] + (P.mc_oc ? P.oc_k_form * c_oc_factor(p) : P.oc_k_form) * Pi[p] * Sw[p]);
		// [STAGE B] oc_recruit: RANKL and bundle bone recruit precursors (an assumption: core/SIGNALS.md); an extra
		// source in every permeable cell, oc_rec_rankl per RANKL unit and oc_rec_bb per bundle-bone share
		if (P.oc_recruit)
			for (size_t p = 0; p < G.n(); p++)
				if (C_p.D[p] > 0)
					C_p.s[p] = (float)(C_p.s[p] + P.sp_oc_supply * (P.oc_rec_rankl * (P.sig_rankl ? X_r[p] : 0.0) + P.oc_rec_bb * BBs[p]));
		DB.cg_p = Sig_solve(G, C_p, X_p, P.sig_tol).iterations;
		follow_surfaces(); // yesterday's osteoclasts onto today's surfaces
		for (size_t p = 0; p < G.n(); p++) {
			const double kf = P.mc_oc ? P.oc_k_form * c_oc_factor(p) : P.oc_k_form; // [STAGE C]
			const double form = kf * Pi[p] * Sw[p] * X_p[p] / P.oc_nuclei; // osteoclasts / mm^3 / day
			Oc[p] = (Oc[p] + dt * form) / (1.0 + dt / P.oc_life);
		}
		resorb(lattice, age, lpe, dt);
	}
	DB.t = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
	const bool dump = P.raw_daily ? (iter % P.raw_interval == 0 || iter == P.iterations - 1) : (iter == 13 || iter == 27 || iter == 55);
	if (dump) dump_b(iter);
}

void Sigb_end_of_day(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!on) return;
	// means over the healing points (each coarse cell weighted by its healing points)
	double hw = 0, rm = 0, om = 0, pm = 0, ppm = 0, ocm = 0, ocells = 0, owall = 0, swn = 0;
	const double vc = G.h * G.h * G.h;
	vector<double> pis;
	for (size_t p = 0; p < G.n(); p++) {
		const double w = Heal[p];
		hw += w; rm += w * X_r[p]; om += w * X_o[p]; pm += w * Pi[p]; ppm += w * X_p[p]; ocm += w * Oc[p];
		ocells += Oc[p] * vc;
		if (Nsurf.size() && Nsurf[p * T_N + T_NAT] > 0) owall += Oc[p] * vc;
		if (Sw[p] > 0) { pis.push_back(Pi[p]); swn += 1; }
	}
	// osteoclasts where the activation is high: mean density of the surface cells above / at most the median activation
	double hilo = -1;
	if (pis.size() > 1) {
		vector<double> s = pis; std::nth_element(s.begin(), s.begin() + s.size() / 2, s.end());
		const double med = s[s.size() / 2];
		double a = 0, na = 0, b = 0, nb = 0;
		for (size_t p = 0; p < G.n(); p++) if (Sw[p] > 0) { if (Pi[p] > med) { a += Oc[p]; na++; } else { b += Oc[p]; nb++; } }
		if (na > 0 && nb > 0 && b > 0) hilo = (a / na) / (b / nb);
	}
	long bb_left = 0, gran = 0;
	if (BB.size()) for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++) for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
	for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
		const char c = lattice[i][j][k];
		if (c == LATTICE_BONE && BB[fidx(i, j, k)]) bb_left++;
		if (c == LATTICE_GRANULE) gran++;
	}
	hw = std::max(hw, 1.0);
	const bool hdr = !std::filesystem::exists("osteoclasts.csv");
	ofstream f("osteoclasts.csv", ios::app);
	if (hdr) f << "iter,day,rankl_mean,opg_mean,pi_mean,ocp_mean,oc_mean,oc_cells,oc_cells_native,surface_cells,res_woven,res_lamellar,"
	              "res_native,res_native_outside,res_granule,cum_woven,cum_lamellar,cum_native,cum_granule,coupled,bundle_left,granule_points,"
	              "oc_hi_lo,cg_rankl,cg_opg,cg_ocp,t_b_s\n";
	f << iter << "," << real_day(iter + 1) << "," << rm / hw << "," << om / hw << "," << pm / hw << "," << ppm / hw << "," << ocm / hw
	  << "," << ocells << "," << owall << "," << swn << "," << DB.res[T_WOVEN] << "," << DB.res[T_LAM] << "," << DB.res[T_NAT] << ","
	  << DB.res_nat_out << "," << DB.res[T_GRAN] << "," << cum_res[T_WOVEN] << "," << cum_res[T_LAM] << "," << cum_res[T_NAT] << ","
	  << cum_res[T_GRAN] << "," << DB.coupled << "," << bb_left << "," << gran << "," << hilo << "," << DB.cg_r << "," << DB.cg_o
	  << "," << DB.cg_p << "," << DB.t << "\n";
	if (!W.ok) return;
	long bbs[2] = {0, 0};
	if (BB.size()) for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (lattice[i][j][k] == LATTICE_BONE && BB[fidx(i, j, k)] && j != W.jc) bbs[j < W.jc ? 0 : 1]++;
	const double kb = mean_crest(lattice, 0), kl = mean_crest(lattice, 1);
	const bool hdr2 = !std::filesystem::exists("walls.csv");
	ofstream g("walls.csv", ios::app);
	if (hdr2) g << "iter,day,buccal_crest_z_mm,lingual_crest_z_mm,buccal_loss_mm,lingual_loss_mm,buccal_below_lingual_mm,"
	               "buccal_w1_mm,buccal_w3_mm,buccal_w5_mm,lingual_w1_mm,lingual_w3_mm,lingual_w5_mm,bundle_left_buccal,bundle_left_lingual\n";
	auto ztop = [](double k) { return k < 0 ? -99.0 : LATTICE_ORIGIN_Z + (k + 0.5) * CELL_DIAMETER; };
	g << iter << "," << real_day(iter + 1) << "," << ztop(kb) << "," << ztop(kl) << "," << (W.k0[0] - kb) * CELL_DIAMETER << ","
	  << (W.k0[1] - kl) * CELL_DIAMETER << "," << (kl - kb) * CELL_DIAMETER << "," << width_at(lattice, 0, 1) << "," << width_at(lattice, 0, 3)
	  << "," << width_at(lattice, 0, 5) << "," << width_at(lattice, 1, 1) << "," << width_at(lattice, 1, 3) << "," << width_at(lattice, 1, 5)
	  << "," << bbs[0] << "," << bbs[1] << "\n";
	(void)lpe;
}
