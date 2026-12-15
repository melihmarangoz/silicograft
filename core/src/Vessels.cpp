// Copyright 2026 Melih Marangoz. Part of SilicoGraft's dental socket model; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [L2B] Vascular front, continuous cell supply and the two-phase time scale.
// Nothing here runs or touches the random stream unless P.vessel_mode, P.wall_supply or P.ts_ratio is set.
// [SIG] stage A reuses vasc_ok, vasc_guides and Cell_supply with its own vessels (ang_gate, ang_guides, ang_msc).
#include <cmath>
#include <queue>
#include <vector>
#include <random>
#include <algorithm>
#include "header.h"

static std::vector<float> g_wall_dist; // distance (mm) of each socket point from the bony wall or base (Dijkstra, 26-neighbour)

static inline size_t idx(int i, int j, int k) { return ((size_t)i * LATTICE_Y + j) * LATTICE_Z + k; }

double real_day(int n)
{
	if (P.ts_ratio == 1.0) return (double)n * P.time_scale;
	const int sw = P.activity_days;   // the formation phase keeps time_scale, later days run ts_ratio times faster or slower
	return P.time_scale * std::min(n, sw) + P.time_scale * P.ts_ratio * std::max(0, n - sw);
}

void Init_vessels(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z])
{
	const float INF = 1e9f;
	g_wall_dist.assign((size_t)LATTICE_X * LATTICE_Y * LATTICE_Z, INF);
	typedef std::pair<float, size_t> QE;
	std::priority_queue<QE, std::vector<QE>, std::greater<QE>> q;
	auto sock = [&](int i, int j, int k) { return lpe[i][j][k] != 0 && is_socket_point(lattice[i][j][k]); };
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++)
		if (lattice[i][j][k] == LATTICE_BONE) { g_wall_dist[idx(i, j, k)] = 0.0f; q.push({0.0f, idx(i, j, k)}); }
	while (!q.empty()) {
		const QE e = q.top(); q.pop();
		if (e.first > g_wall_dist[e.second]) continue;
		const int i = e.second / ((size_t)LATTICE_Y * LATTICE_Z), j = (e.second / LATTICE_Z) % LATTICE_Y, k = e.second % LATTICE_Z;
		for (int di = -1; di <= 1; di++) for (int dj = -1; dj <= 1; dj++) for (int dk = -1; dk <= 1; dk++) {
			if (!di && !dj && !dk) continue;
			const int a = i + di, b = j + dj, c = k + dk;
			if (a < 0 || b < 0 || c < 0 || a >= LATTICE_X || b >= LATTICE_Y || c >= LATTICE_Z || !sock(a, b, c)) continue;
			const float d = e.first + CELL_DIAMETER * std::sqrt((float)(di * di + dj * dj + dk * dk));
			if (d < g_wall_dist[idx(a, b, c)]) { g_wall_dist[idx(a, b, c)] = d; q.push({d, idx(a, b, c)}); }
		}
	}
}

bool vasc_ok(int i, int j, int k)
{
	if (P.ang_gate) return Sig_vascular(i, j, k); // [SIG] gate on the grown vessels (ang_mode)
	if (!P.vessel_mode) return true;
	return g_wall_dist[idx(i, j, k)] <= P.vessel_speed * std::max(0.0, (double)g_iter + 1.0 - P.vessel_lag);
}

bool vasc_guides(int i, int j, int k)
{
	if (P.ang_guides) return Sig_vascular(i, j, k); // [SIG] grown vessels guide differentiation (ang_mode)
	return P.vessel_mode && P.vessel_guides && vasc_ok(i, j, k);
}

void Cell_supply(char lattice[LATTICE_X][LATTICE_Y][LATTICE_Z], short age[LATTICE_X][LATTICE_Y][LATTICE_Z],
                 int lpe[LATTICE_X][LATTICE_Y][LATTICE_Z], int iter)
{
	std::uniform_real_distribution<double> u01(0.0, 1.0);
	const double pw = P.wall_supply * std::exp(-P.wall_supply_decay * iter);
	const float lining = P.lining_voxels * CELL_DIAMETER + 1e-4f;
	for (int i = 0; i < LATTICE_X; i++) for (int j = 0; j < LATTICE_Y; j++) for (int k = 0; k < LATTICE_Z; k++) {
		if (lattice[i][j][k] != 0 || lpe[i][j][k] == 0) continue;
		double p = 0.0;
		if (P.vessel_mode && P.vessel_msc > 0 && vasc_ok(i, j, k)) p = P.vessel_msc;      // perivascular progenitors
		if (pw > 0 && g_wall_dist[idx(i, j, k)] <= lining) p = 1.0 - (1.0 - p) * (1.0 - pw); // wall marrow openings
		if (P.ang_msc > 0 && Sig_vascular(i, j, k)) p = 1.0 - (1.0 - p) * (1.0 - P.ang_msc); // [SIG] perivascular, grown vessels
		if (p > 0 && u01(rng()) < p) { lattice[i][j][k] = 1; age[i][j][k] = 0; }
	}
}
