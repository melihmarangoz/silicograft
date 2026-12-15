// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [SIG] Steady reaction-diffusion solver (Signal_solver.h): finite volumes on a box, Jacobi-preconditioned
// conjugate gradients. Deterministic (fixed summation order, no threads), draws no random numbers.
#include "Signal_solver.h"
#include <cmath>
#include <algorithm>

namespace {
// A tiny sink on every active cell keeps a pocket without sink (e.g. a closed granule pore with no cells)
// from making the matrix singular. 1e-9 /day is far below every physical rate of the module (>= 0.1 /day).
constexpr double K_EPS = 1e-9;

struct Op {
	const SigBox& b;
	std::vector<double> gx, gy, gz, diag; // face conductance to the +x/+y/+z neighbour (1/day), diagonal
	std::vector<unsigned char> act;
	Op(const SigBox& box, const SigCoeffs& c) : b(box)
	{
		const size_t n = b.n();
		gx.assign(n, 0); gy.assign(n, 0); gz.assign(n, 0); diag.assign(n, 0); act.assign(n, 0);
		const double ih2 = 1.0 / (b.h * b.h);
		auto hm = [](double a, double d) { return (a > 0 && d > 0) ? 2.0 * a * d / (a + d) : 0.0; };
		for (int i = 0; i < b.nx; i++) for (int j = 0; j < b.ny; j++) for (int k = 0; k < b.nz; k++) {
			const size_t p = b.at(i, j, k);
			if (c.D[p] <= 0) continue;
			act[p] = 1;
			if (i + 1 < b.nx) gx[p] = hm(c.D[p], c.D[b.at(i + 1, j, k)]) * ih2;
			if (j + 1 < b.ny) gy[p] = hm(c.D[p], c.D[b.at(i, j + 1, k)]) * ih2;
			if (k + 1 < b.nz) gz[p] = hm(c.D[p], c.D[b.at(i, j, k + 1)]) * ih2;
		}
		const size_t sx = (size_t)b.ny * b.nz, sy = b.nz;
		for (size_t p = 0; p < n; p++) {
			if (!act[p]) continue;
			double d = c.k[p] + K_EPS + gx[p] + gy[p] + gz[p];
			const int i = (int)(p / sx), j = (int)((p / sy) % b.ny), k = (int)(p % b.nz);
			if (i > 0) d += gx[p - sx];
			if (j > 0) d += gy[p - sy];
			if (k > 0) d += gz[p - 1];
			diag[p] = d;
		}
	}
	// y = A x on the active cells
	void apply(const std::vector<double>& x, std::vector<double>& y) const
	{
		const size_t sx = (size_t)b.ny * b.nz, sy = b.nz;
		for (int i = 0; i < b.nx; i++) for (int j = 0; j < b.ny; j++) {
			size_t p = b.at(i, j, 0);
			for (int k = 0; k < b.nz; k++, p++) {
				if (!act[p]) { y[p] = 0; continue; }
				double v = diag[p] * x[p];
				if (i + 1 < b.nx) v -= gx[p] * x[p + sx];
				if (j + 1 < b.ny) v -= gy[p] * x[p + sy];
				if (k + 1 < b.nz) v -= gz[p] * x[p + 1];
				if (i > 0) v -= gx[p - sx] * x[p - sx];
				if (j > 0) v -= gy[p - sy] * x[p - sy];
				if (k > 0) v -= gz[p - 1] * x[p - 1];
				y[p] = v;
			}
		}
	}
};
}

SigSolveStats Sig_solve(const SigBox& box, const SigCoeffs& c, std::vector<double>& x, double rel_tol, int max_iter)
{
	SigSolveStats st;
	const size_t n = box.n();
	if (x.size() != n) x.assign(n, 0.0);
	Op A(box, c);
	std::vector<double> r(n, 0.0), z(n, 0.0), p(n, 0.0), q(n, 0.0);
	double bnorm = 0;
	for (size_t i = 0; i < n; i++) {
		if (!A.act[i]) { x[i] = 0; continue; }
		bnorm += (double)c.s[i] * c.s[i];
	}
	bnorm = std::sqrt(bnorm);
	A.apply(x, q);
	double rr = 0;
	for (size_t i = 0; i < n; i++) if (A.act[i]) { r[i] = c.s[i] - q[i]; rr += r[i] * r[i]; }
	if (bnorm == 0) { // no source: the solution is 0
		for (size_t i = 0; i < n; i++) x[i] = 0;
		st.converged = true; return st;
	}
	if (std::sqrt(rr) <= rel_tol * bnorm) { st.converged = true; st.rel_residual = std::sqrt(rr) / bnorm; return st; }
	double rz = 0;
	for (size_t i = 0; i < n; i++) if (A.act[i]) { z[i] = r[i] / A.diag[i]; p[i] = z[i]; rz += r[i] * z[i]; }
	int it = 0;
	for (; it < max_iter; it++) {
		A.apply(p, q);
		double pq = 0;
		for (size_t i = 0; i < n; i++) if (A.act[i]) pq += p[i] * q[i];
		if (pq <= 0) break;
		const double alpha = rz / pq;
		rr = 0;
		for (size_t i = 0; i < n; i++) if (A.act[i]) { x[i] += alpha * p[i]; r[i] -= alpha * q[i]; rr += r[i] * r[i]; }
		if (std::sqrt(rr) <= rel_tol * bnorm) { it++; st.converged = true; break; }
		double rz2 = 0;
		for (size_t i = 0; i < n; i++) if (A.act[i]) { z[i] = r[i] / A.diag[i]; rz2 += r[i] * z[i]; }
		const double beta = rz2 / rz; rz = rz2;
		for (size_t i = 0; i < n; i++) if (A.act[i]) p[i] = z[i] + beta * p[i];
	}
	st.iterations = it;
	st.rel_residual = std::sqrt(rr) / bnorm;
	for (size_t i = 0; i < n; i++) if (x[i] < 0) x[i] = 0; // round-off below zero (the exact solution is >= 0)
	return st;
}

SigSolveStats Sig_solve_mm(const SigBox& box, const SigCoeffs& c, const std::vector<float>& q, double Km,
                           std::vector<double>& x, double abs_tol, int max_picard, int* sweeps, double rel_tol)
{
	const size_t n = box.n();
	if (x.size() != n) x.assign(n, 0.0);
	SigCoeffs w = c;
	SigSolveStats st;
	std::vector<double> prev;
	int s = 0;
	for (; s < max_picard; s++) {
		for (size_t i = 0; i < n; i++) w.k[i] = c.k[i] + (q[i] > 0 ? (float)(q[i] / (Km + std::max(0.0, x[i]))) : 0.0f);
		prev = x;
		st = Sig_solve(box, w, x, rel_tol);
		double dmax = 0;
		for (size_t i = 0; i < n; i++) dmax = std::max(dmax, std::fabs(x[i] - prev[i]));
		if (dmax < abs_tol) { s++; break; }
	}
	if (sweeps) *sweeps = s;
	return st;
}

SigBalance Sig_balance(const SigBox& box, const SigCoeffs& c, const std::vector<double>& x)
{
	SigBalance b;
	const double v = box.h * box.h * box.h;
	for (size_t i = 0; i < box.n(); i++) {
		if (c.D[i] <= 0) continue;
		b.source += c.s[i] * v;
		b.sink += c.k[i] * x[i] * v;
	}
	b.rel_error = b.source > 0 ? std::fabs(b.source - b.sink) / b.source : 0.0;
	return b;
}
