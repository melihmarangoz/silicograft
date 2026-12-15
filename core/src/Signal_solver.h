// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [SIG] General steady reaction-diffusion solver for the signal-field layer (core/SIGNALS.md, "Solver").
// Independent of the lattice and mesh headers, so that the unit tests (core/tests) build it alone.
//
// Each field c is the steady solution of
//     div(D grad c) - k c + s = 0        (no flux through the box faces and through impermeable cells)
// on a box of nx x ny x nz cubic cells of edge h (mm), discretised with finite volumes (7-point stencil):
//     sum_faces G_f (c_i - c_j) / h^2 + k_i c_i = s_i ,   G_f = harmonic mean of the two cells' D
// A cell with D = 0 is impermeable and excluded. With k >= 0 and s >= 0 the matrix is symmetric positive
// definite (an M-matrix): the solution is non-negative and conjugate gradients converge.
// The solver is preconditioned conjugate gradients (Jacobi), warm-started from the previous day's field.
#pragma once
#include <vector>
#include <cstddef>

struct SigBox {
	int nx = 0, ny = 0, nz = 0;
	double h = 0.2; // cell edge (mm)
	size_t n() const { return (size_t)nx * ny * nz; }
	size_t at(int i, int j, int k) const { return ((size_t)i * ny + j) * nz + k; }
};

struct SigSolveStats {
	int iterations = 0;
	double rel_residual = 0.0; // ||b - A x|| / ||b|| at the end
	bool converged = false;
};

// Coefficients of one field on a box, per cell (all of size box.n()):
//   D  diffusion coefficient (mm^2/day) of the cell's permeable part, volume-averaged (0 = impermeable)
//   k  first-order sink (1/day), volume-averaged over the cell
//   s  source (field units / day), volume-averaged over the cell
struct SigCoeffs {
	std::vector<float> D, k, s;
	void resize(size_t n) { D.assign(n, 0.0f); k.assign(n, 0.0f); s.assign(n, 0.0f); }
};

// Solve A x = s for the coefficients above. x holds the initial guess (warm start) and the result; it is
// resized to box.n() if needed. Inactive cells (D = 0) get x = 0.
SigSolveStats Sig_solve(const SigBox& box, const SigCoeffs& c, std::vector<double>& x, double rel_tol = 1e-6,
                        int max_iter = 5000);

// Steady field with an extra saturable (Michaelis-Menten) sink q c / (Km + c) per cell (q in field units / day),
// solved by Picard iteration: the sink is linearised as k_i = q_i / (Km + c_i) with the last iterate, which keeps
// every iterate non-negative and converges monotonically. Stops when the largest change is below abs_tol (field
// units) or after max_picard sweeps. c.k holds the linear sinks (unchanged on return). Returns the last solve's
// stats; *sweeps (optional) gets the number of Picard sweeps.
SigSolveStats Sig_solve_mm(const SigBox& box, const SigCoeffs& c, const std::vector<float>& q, double Km,
                           std::vector<double>& x, double abs_tol, int max_picard = 30, int* sweeps = nullptr,
                           double rel_tol = 1e-6);

// Residual balance of a solution: total source, total sink (k x) and their relative mismatch,
// integrated over the box (field units x mm^3 / day). With no-flux boundaries they must balance.
struct SigBalance { double source = 0, sink = 0, rel_error = 0; };
SigBalance Sig_balance(const SigBox& box, const SigCoeffs& c, const std::vector<double>& x);
