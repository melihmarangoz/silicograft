// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [STAGE C] Cells and signal fields, stage C: debris (the clot), monocytes, M1 and M2 macrophages, TNF-alpha, IL-1beta,
// IL-6 and foreign-body giant cells on granules (core/SIGNALS.md).
//
// On the coarse box grid of stage A (Signals_internal.h; built when any stage-A, -B or -C switch is on), every day:
//   1. the lattice is aggregated per coarse cell: permeable, soft and mineral points, perfused tissue, vessels, free
//      healing points (where the clot can be), MSCs and the granule surface points (a granule point with a soft
//      6-neighbour, counted in the coarse cell of that neighbour, as stage B counts its surfaces);
//   2. debris: never more than the free share; cleared by phagocytosis, dDb/dt = -mac_phago (M1 + M2) Db (implicit);
//      with neu_mode, a neutrophil pool Nu (fresh damage) starts as the clot, stays within it and decays at neu_k;
//   3. TNF-alpha, IL-1beta and IL-6 as steady linear reaction-diffusion fields (Signal_solver.cpp) from the M1 (as
//      long as debris or a granule surface stimulates them), the debris (and the granule surfaces as persistent
//      debris) and, for IL-6, the MSCs; with neu_mode the neutrophil pool stands for the debris in both;
//   4. the monocyte field (steady): supply through the wall faces (soft healing point next to the perfused tissue
//      around the healing region, not the marrow that turnover makes inside it; counted on the
//      healing side; mono_layer mm of perfused tissue behind each face) and from grown vessels, times the recruitment
//      R = mono_base + (1 - mono_base) I / (I + mono_K), I = mean IL-1 + TNF of the healing region; loss and
//      differentiation into macrophages;
//   5. M1 and M2: one implicit-Euler step of a diffusing population each (a linear problem of the same solver:
//      k = 1/dt + losses, s = M_old/dt + gains); new macrophages are M1 with the share Ip / (Ip + mac_pol_K),
//      Ip = IL-1 + TNF, and M1 switch to M2 at mac_k12 (1 + mac_eff Db) / (1 + Ip / mac_pol_K);
//   6. giant cells (mgc_mode): macrophages on granule surfaces fuse at mgc_k x surface share, mgc_nuclei per cell,
//      mean life mgc_life;
//   7. per element: the activity factor A (mc_activity; plus mc_act_clot x debris, the clot's platelet factors) and the
//      TNF factor of MSC differentiation (mc_msc), read by the cell rules of the day.
// The macrophage clock runs at dt x sp_mac (species tempo); the steady fields do not depend on it.
// Stages A and B read the cells through Signals_internal.h (mc_o2, mc_vegf, mc_rankl, mc_oc, mgc_tcp).
//
// Nothing here runs or allocates unless P.mac_mode is set, and stage C itself draws no random numbers (only the
// granule resorption of mgc_tcp does, inside the stage-B resorption).
#include <cmath>
#include <vector>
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
SigCoeffs C_t, C_i1, C_i6, C_m, C_1, C_2;
vector<double> Tn, I1, I6;    // cytokines per coarse cell (units: a tissue of M1 at mac_ref)
vector<double> Xm;            // monocytes, cells / mm^3 of the permeable volume
vector<double> M1, M2;        // macrophages, cells / mm^3 of the permeable volume
vector<double> Db;            // debris share of the coarse cell
vector<double> Nu;            // neutrophil pool (neu_mode), share of the coarse cell, never above Db
vector<double> Gc;            // giant cells, cells / mm^3 of the coarse cell
vector<double> Rc;            // recruitment factor of the day
vector<float> Heal, Phi, Sg;  // healing points, permeable share, granule surface share per coarse cell
vector<double> EA, ET;        // per element: activity factor, TNF factor (1 when off)
vector<long> En;              // per element: points
bool on = false;

struct Day { int cg_t = 0, cg_1 = 0, cg_6 = 0, cg_m = 0, cg_m1 = 0, cg_m2 = 0; double t = 0; };
Day DC;

inline bool soft(char v) { return v == 0 || v == 1 || v == 4 || v == 5 || (v >= 6 && v <= 10) || v == LATTICE_COVER || v == LATTICE_MARROW; }

// coarse cell of the first soft 6-neighbour of a granule point; -1 if none or outside the box (as stage B)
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

double activity_of(double m) // activity factor A at macrophage density m (core/SIGNALS.md)
{
	if (m <= 0) return 0.0;
	return std::min(1.0, m / (m + P.mc_act_K) * (1.0 + P.mc_act_K / P.mac_ref));
}
double tnf_factor_of(double T) // biphasic TNF factor of osteogenic MSC differentiation
{
	const double r = T / P.tnf_Ki;
	return (1.0 + P.tnf_stim * T / (T + P.tnf_Ks)) / (1.0 + r * r);
}

enum { N_PERM, N_SOFT, N_MIN, N_IF, N_VAS, N_FREE, N_MSC, N_GS, N_HEAL, N_CAT };

void aggregate(char lat[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], vector<float>& cnt)
{
	cnt.assign(G.n() * N_CAT, 0.0f);
	for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++)
		for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
			for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
				const char c = lat[i][j][k];
				if (c == LATTICE_IMPLANT) continue; // plate / implant: impermeable
				const size_t cc = cell_of(i, j, k), f = fidx(i, j, k);
				float* q = &cnt[cc * N_CAT];
				q[N_PERM] += 1;
				const bool mineral = c == 2 || c == LATTICE_LAMELLAR || c == LATTICE_GRANULE; // barrier, as stage B
				q[mineral ? N_MIN : N_SOFT] += 1;
				if (c == LATTICE_GRANULE) {
					const long sc = soft_side_cell(lat, i, j, k);
					if (sc >= 0) cnt[(size_t)sc * N_CAT + N_GS] += 1;
				}
				const int e = lpe[i][j][k];
				if (perfused_outside(e, c)) continue;
				q[N_HEAL] += 1;
				// the wall: faces between a soft healing point and perfused tissue, counted on the healing side (the
				// monocytes enter the soft tissue of the healing region there; a supply spread over the perfused coarse
				// cells, or into new bone along the wall, would depend on the grid, since they decay within about 0.5 mm)
				if (soft(c)) {
					const int di[6] = {1, -1, 0, 0, 0, 0}, dj[6] = {0, 0, 1, -1, 0, 0}, dk[6] = {0, 0, 0, 0, 1, -1};
					for (int t = 0; t < 6; t++) {
						const int a = i + di[t], b = j + dj[t], d = k + dk[t];
						if (a < 0 || b < 0 || d < 0 || a >= LATTICE_X || b >= LATTICE_Y || d >= LATTICE_Z) continue;
						// the wall is the perfused tissue around the healing region; marrow that turnover makes inside the
						// elements is not (it would add wall faces wherever woven bone turns over, all through the socket)
						const int en = lpe[a][b][d];
						if (perfused_outside(en, lat[a][b][d]) && (en == 0 || lat[a][b][d] != LATTICE_MARROW)) q[N_IF] += 1;
					}
				}
				if ((P.ang_mode && Vessel.size() && Vessel[f]) || (P.vessel_mode && vasc_ok(i, j, k))) q[N_VAS] += 1;
				if (c == 0) q[N_FREE] += 1;
				else if (c == 1) q[N_MSC] += 1;
			}
}

void write_fields(int iter)
{
	vector<float> v(G.n());
	auto put = [&](const char* name, const vector<double>& X) {
		for (size_t p = 0; p < G.n(); p++) v[p] = (float)X[p];
		ofstream f(string(name) + "_" + to_string(iter) + ".bin", ios::binary);
		f.write((const char*)v.data(), v.size() * sizeof(float));
	};
	put("sig_db", Db); put("sig_mono", Xm); put("sig_m1", M1); put("sig_m2", M2);
	put("sig_tnf", Tn); put("sig_il1", I1); put("sig_il6", I6);
	if (P.neu_mode) put("sig_neu", Nu);
	if (P.mgc_mode) put("sig_mgc", Gc);
}
}

// ---------------------------------------------------------------------------------------------------------------
// read by stages A and B (Signals_internal.h); neutral values when stage C is off
namespace sig {
bool c_on() { return on; }
double c_mac(size_t p) { return on ? M1[p] + M2[p] : 0.0; }
double c_m1(size_t p) { return on ? M1[p] : 0.0; }
double c_m2(size_t p) { return on ? M2[p] : 0.0; }
double c_debris(size_t p) { return on ? Db[p] : 0.0; }
double c_mgc(size_t p) { return on && P.mgc_mode ? Gc[p] : 0.0; }
double c_m2_tissue(size_t p) { return on ? M2[p] * Phi[p] : 0.0; }   // [STAGE D] M2 per mm^3 of the coarse cell
double c_m2_mean()   // [STAGE D] as m2_mean of macrophages.csv: M2 x permeable share, weighted by healing points
{
	if (!on) return 0.0;
	double w = 0, m = 0;
	for (size_t p = 0; p < G.n(); p++) { w += Heal[p]; m += Heal[p] * M2[p] * Phi[p]; }
	return w > 0 ? m / w : 0.0;
}
double c_oc_factor(size_t p)
{
	if (!on || !P.mc_oc) return 1.0;
	const double C = Tn[p] + I6[p];
	return 1.0 + P.cy_oc_max * C / (C + P.cy_oc_K);
}
}

double Sigc_activity(int elem) { return (on && P.mc_activity && elem >= 0 && elem < (int)EA.size()) ? EA[elem] : 1.0; }
double Sigc_tnf_factor(int elem) { return (on && P.mc_msc && elem >= 0 && elem < (int)ET.size()) ? ET[elem] : 1.0; }

void Sigc_init(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	if (!P.mac_mode || !inited) return;
	const size_t n = G.n();
	C_t.resize(n); C_i1.resize(n); C_i6.resize(n); C_m.resize(n); C_1.resize(n); C_2.resize(n);
	Tn.assign(n, 0.0); I1.assign(n, 0.0); I6.assign(n, 0.0); Xm.assign(n, 0.0); M1.assign(n, 0.0); M2.assign(n, 0.0);
	Db.assign(n, 0.0); Nu.assign(n, 0.0); Gc.assign(n, 0.0); Rc.assign(n, 0.0);
	Heal.assign(n, 0.0f); Phi.assign(n, 0.0f); Sg.assign(n, 0.0f);
	EA.assign(NUMBER_ELEMS, 1.0); ET.assign(NUMBER_ELEMS, 1.0); En.assign(NUMBER_ELEMS, 0);
	// day 0: the free healing points are clot
	vector<float> cnt;
	aggregate(lattice, lpe, cnt);
	const double r3 = (double)R * R * R;
	double db = 0, hw = 0;
	for (size_t p = 0; p < n; p++) { Db[p] = cnt[p * N_CAT + N_FREE] / r3; db += Db[p] * cnt[p * N_CAT + N_HEAL]; hw += cnt[p * N_CAT + N_HEAL]; }
	if (P.neu_mode) Nu = Db; // the clot comes with its neutrophils
	on = true;
	cout << "  [SIG-C] stage C: debris, monocytes, M1/M2, TNF, IL-1, IL-6" << (P.mgc_mode ? ", giant cells" : "")
	     << "; couplings:" << (P.mc_activity ? " activity" : "") << (P.mc_msc ? " tnf-msc" : "") << (P.mc_o2 ? " o2" : "")
	     << (P.mc_vegf ? " vegf" : "") << (P.mc_rankl ? " rankl" : "") << (P.mc_oc ? " oc" : "") << (P.mgc_tcp ? " mgc-tcp" : "")
	     << ((P.mc_activity || P.mc_msc || P.mc_o2 || P.mc_vegf || P.mc_rankl || P.mc_oc || P.mgc_tcp) ? "" : " none")
	     << "; day-0 debris " << (hw > 0 ? db / hw : 0.0) << " of the healing region" << endl;
}

void Sigc_daily(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short /*age*/[LATTICE_X][LATTICE_Y][LATTICE_Z],
                int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!on) return;
	const auto t0 = chrono::steady_clock::now();
	DC = Day();
	const size_t n = G.n();
	const double r3 = (double)R * R * R;
	const double dc = days_per_iter(iter) * P.sp_mac; // the macrophage clock (species tempo)
	vector<float> cnt;
	aggregate(lattice, lpe, cnt);
	// debris: at most the free share (a point a cell or bone takes loses its clot), then phagocytosis (implicit)
	for (size_t p = 0; p < n; p++) {
		const float* q = &cnt[p * N_CAT];
		Heal[p] = q[N_HEAL]; Phi[p] = (float)(q[N_PERM] / r3); Sg[p] = (float)(q[N_GS] / r3);
		Db[p] = std::min(Db[p], (double)q[N_FREE] / r3);
		Db[p] = Db[p] / (1.0 + dc * P.mac_phago * (M1[p] + M2[p]));
		// neutrophils: within the clot, and they die or are eaten within days (implicit, macrophage clock)
		if (P.neu_mode) Nu[p] = std::min(Nu[p] / (1.0 + dc * P.neu_k), Db[p]);
	}
	// cytokines from the M1 (yesterday's), the debris and the granule surfaces (persistent), IL-6 also from MSCs
	for (size_t p = 0; p < n; p++) {
		const float* q = &cnt[p * N_CAT];
		const double phi = Phi[p], dfac = (q[N_SOFT] + P.sig_min_D * q[N_MIN]) / r3;
		// M1 make TNF and IL-1 only while debris or a foreign surface stimulates them (DAMPs, TLR): S / (S + mac_stim_K);
		// with neu_mode the fresh damage (the neutrophil pool) stands for the debris here and in the debris source
		const double dg = (P.neu_mode ? Nu[p] : Db[p]) + P.mac_gran * Sg[p], m1 = M1[p] * phi / P.mac_ref * dg / (dg + P.mac_stim_K);
		C_t.D[p] = C_i1.D[p] = C_i6.D[p] = (float)(P.cyt_D * dfac);
		C_t.k[p] = (float)(P.tnf_k * phi);  C_t.s[p] = (float)(P.tnf_k * (m1 + P.tnf_r_db * dg));
		C_i1.k[p] = (float)(P.il1_k * phi); C_i1.s[p] = (float)(P.il1_k * (m1 + P.il1_r_db * dg));
		C_i6.k[p] = (float)(P.il6_k * phi); C_i6.s[p] = (float)(P.il6_k * (m1 + P.il6_r_msc * q[N_MSC] / r3));
	}
	DC.cg_t = Sig_solve(G, C_t, Tn, P.sig_tol).iterations;
	DC.cg_1 = Sig_solve(G, C_i1, I1, P.sig_tol).iterations;
	DC.cg_6 = Sig_solve(G, C_i6, I6, P.sig_tol).iterations;
	// monocytes: supply through the wall (mono_layer mm of perfused tissue behind each wall face) and from grown
	// vessels, times the recruitment by IL-1 + TNF. The recruitment follows the mean IL-1 + TNF of the healing region
	// (the wound's call on the circulation, as the region totals of the ODE models): a local value at the wall would
	// depend on how a coarse cell cuts the thin MSC lining along it, and so on the grid
	double Iw = 0, hw0 = 0;
	for (size_t p = 0; p < n; p++) { Iw += Heal[p] * (I1[p] + Tn[p]); hw0 += Heal[p]; }
	const double Imean = hw0 > 0 ? Iw / hw0 : 0.0, Rday = P.mono_base + (1.0 - P.mono_base) * Imean / (Imean + P.mono_K);
	for (size_t p = 0; p < n; p++) {
		const float* q = &cnt[p * N_CAT];
		const double phi = Phi[p], dfac = (q[N_SOFT] + P.sig_min_D * q[N_MIN]) / r3;
		Rc[p] = Rday;
		C_m.D[p] = (float)(P.mac_D * dfac);
		C_m.k[p] = (float)((P.mono_k + P.mono_kd) * phi);
		C_m.s[p] = (float)(P.mono_supply * Rc[p] * (P.mono_layer / CELL_DIAMETER * q[N_IF] + P.mono_vessel * q[N_VAS]) / r3);
	}
	DC.cg_m = Sig_solve(G, C_m, Xm, P.sig_tol).iterations;
	// M1 then M2: one implicit-Euler step each, with motility; the switch uses the new M1 (mass conserving)
	vector<double> k12(n, 0.0), ph1(n, 0.0), fus(n, 0.0);
	for (size_t p = 0; p < n; p++) {
		const float* q = &cnt[p * N_CAT];
		const double phi = Phi[p], dfac = (q[N_SOFT] + P.sig_min_D * q[N_MIN]) / r3;
		const double Ip = I1[p] + Tn[p];
		ph1[p] = Ip / (Ip + P.mac_pol_K);
		k12[p] = P.mac_k12 * (1.0 + P.mac_eff * Db[p]) / (1.0 + Ip / P.mac_pol_K);
		fus[p] = P.mgc_mode ? P.mgc_k * P.sp_mgc * Sg[p] : 0.0;
		const double F = P.mono_kd * Xm[p];
		C_1.D[p] = C_2.D[p] = (float)(P.mac_D * dfac);
		C_1.k[p] = (float)((1.0 / dc + P.mac_d1 + k12[p] + fus[p]) * phi);
		C_1.s[p] = (float)((M1[p] / dc + ph1[p] * F) * phi);
		C_2.k[p] = (float)((1.0 / dc + P.mac_d2 + fus[p]) * phi);
		C_2.s[p] = (float)((M2[p] / dc + (1.0 - ph1[p]) * F) * phi); // + the switch, after the M1 solve
	}
	DC.cg_m1 = Sig_solve(G, C_1, M1, P.sig_tol).iterations;
	for (size_t p = 0; p < n; p++) C_2.s[p] = (float)(C_2.s[p] + k12[p] * M1[p] * Phi[p]);
	DC.cg_m2 = Sig_solve(G, C_2, M2, P.sig_tol).iterations;
	// giant cells (fused from the new macrophages on granule surfaces)
	if (P.mgc_mode)
		for (size_t p = 0; p < n; p++)
			Gc[p] = (Gc[p] + dc * fus[p] * (M1[p] + M2[p]) * Phi[p] / P.mgc_nuclei) / (1.0 + dc / P.mgc_life);
	// per element: activity factor and TNF factor, means over the element's points (computed and reported also with
	// the couplings off; the cell rules read them only with mc_activity / mc_msc)
	{
		std::fill(EA.begin(), EA.end(), 0.0); std::fill(ET.begin(), ET.end(), 0.0); std::fill(En.begin(), En.end(), 0);
		vector<double> Ac(n), Tc(n);
		for (size_t p = 0; p < n; p++) { Ac[p] = activity_of(M1[p] + M2[p]); Tc[p] = tnf_factor_of(Tn[p]); }
		// the clot's own share of the activity (platelet factors), as long as the clot lasts
		if (P.mc_act_clot > 0) for (size_t p = 0; p < n; p++) Ac[p] = std::min(1.0, Ac[p] + P.mc_act_clot * Db[p]);
		for (int i = I0; i < std::min(LATTICE_X, I0 + G.nx * R); i++)
			for (int j = J0; j < std::min(LATTICE_Y, J0 + G.ny * R); j++)
				for (int k = K0; k < std::min(LATTICE_Z, K0 + G.nz * R); k++) {
					const int e = lpe[i][j][k] - 1;
					if (e < 0 || e >= NUMBER_ELEMS) continue;
					const size_t cc = cell_of(i, j, k);
					EA[e] += Ac[cc]; ET[e] += Tc[cc]; En[e]++;
				}
		for (int e = 0; e < NUMBER_ELEMS; e++) {
			if (En[e] > 0) { EA[e] /= En[e]; ET[e] /= En[e]; } else { EA[e] = 1.0; ET[e] = 1.0; }
		}
	}
	DC.t = chrono::duration<double>(chrono::steady_clock::now() - t0).count();
	const bool dump = P.raw_daily ? (iter % P.raw_interval == 0 || iter == P.iterations - 1) : (iter == 13 || iter == 27 || iter == 55);
	if (dump) write_fields(iter);
}

void Sigc_end_of_day(char /*lattice*/[LATTICE_X][LATTICE_Y][LATTICE_Z], int /*lpe*/[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	if (!on) return;
	// means over the healing points (each coarse cell weighted by its healing points); totals in cells
	const double vc = G.h * G.h * G.h;
	double hw = 0, db = 0, xm = 0, m1 = 0, m2 = 0, tn = 0, i1 = 0, i6 = 0, gc = 0, tmax = 0, rc = 0, rw = 0;
	double m1c = 0, m2c = 0, gcc = 0, sg = 0, nu = 0;
	for (size_t p = 0; p < G.n(); p++) {
		const double w = Heal[p];
		hw += w; db += w * Db[p]; xm += w * Xm[p]; m1 += w * M1[p] * Phi[p]; m2 += w * M2[p] * Phi[p];
		tn += w * Tn[p]; i1 += w * I1[p]; i6 += w * I6[p]; gc += w * Gc[p];
		if (P.neu_mode) nu += w * Nu[p];
		if (w > 0) tmax = std::max(tmax, Tn[p]);
		m1c += M1[p] * Phi[p] * vc; m2c += M2[p] * Phi[p] * vc; gcc += Gc[p] * vc; sg += Sg[p] * vc;
		if (C_m.s[p] > 0) { rc += C_m.s[p] * Rc[p]; rw += C_m.s[p]; } // recruitment, weighted by the supply
	}
	double ea = 0, et = 0; long en = 0;
	for (int e = 0; e < NUMBER_ELEMS; e++) if (En.size() && En[e] > 0) { ea += EA[e] * En[e]; et += ET[e] * En[e]; en += En[e]; }
	hw = std::max(hw, 1.0);
	// granule volume the giant cells could resorb today (lattice points; resorbed only with mgc_tcp and a surface)
	const double um = CELL_DIAMETER * 1000.0, cap_pts = gcc * P.mgc_res * days_per_iter(iter) / (um * um * um);
	const bool hdr = !std::filesystem::exists("macrophages.csv");
	ofstream f("macrophages.csv", ios::app);
	if (hdr) f << "iter,day,debris_mean,mono_mean,m1_mean,m2_mean,m1_share,tnf_mean,tnf_max,il1_mean,il6_mean,recruit_mean,"
	              "m1_cells,m2_cells,mgc_mean,mgc_cells,mgc_capacity_pts,granule_surface_mm3,activity_mean,tnf_factor_mean,"
	              "cg_tnf,cg_il1,cg_il6,cg_mono,cg_m1,cg_m2,t_c_s" << (P.neu_mode ? ",neu_mean" : "") << "\n";
	f << iter << "," << real_day(iter + 1) << "," << db / hw << "," << xm / hw << "," << m1 / hw << "," << m2 / hw << ","
	  << (m1 + m2 > 0 ? m1 / (m1 + m2) : 0.0) << "," << tn / hw << "," << tmax << "," << i1 / hw << "," << i6 / hw << ","
	  << (rw > 0 ? rc / rw : 0.0) << "," << m1c << "," << m2c << "," << gc / hw << "," << gcc << "," << cap_pts << "," << sg << ","
	  << (en ? ea / en : 1.0) << "," << (en ? et / en : 1.0) << "," << DC.cg_t << "," << DC.cg_1 << "," << DC.cg_6 << ","
	  << DC.cg_m << "," << DC.cg_m1 << "," << DC.cg_m2 << "," << DC.t;
	if (P.neu_mode) f << "," << nu / hw;
	f << "\n";
}
