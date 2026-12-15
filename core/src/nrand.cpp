// Modified by Melih Marangoz in 2026 for the CalculiX port (changes marked [CCX]; see NOTICE).
// [CCX] nrand.cpp (corrected version)
// Upstream: based on rand(); with RAND_MAX = 32767 on Windows/MinGW the recursive branch runs for n > 32767,
// nrand(0) throws domain_error when n % RAND_MAX == 0, and the distribution is not uniform. random_shuffle
// (Cell_migration) also used rand() on its own.
// Now: one std::mt19937 engine + std::uniform_int_distribution (platform independent, reproducible).
#include <stdexcept>
#include "header.h"

std::mt19937& rng() {
	static std::mt19937 engine(12345u);
	return engine;
}

void seed_rng(unsigned int seed) { rng().seed(seed); }

int nrand(int n) {
	if (n <= 0) {
		throw std::domain_error("nrand: n must be > 0");
	}
	std::uniform_int_distribution<int> dist(0, n - 1);
	return dist(rng());
}
