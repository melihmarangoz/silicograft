// Copyright 2026 Melih Marangoz. Part of SilicoGraft; GNU AGPL-3.0 (see LICENSE and NOTICE).
// [CORE] Harness of core/tests/test_params.py: links only Params.cpp (an old one or the current one) and loads a
// list of params.txt decks one after the other, as a fresh process would (P reset to a default Params first).
// No mesh, no model run. For each deck it writes one record: verdict, stdout, stderr, params_used.txt and the
// values of every field named in SG_DUMP_FIELDS (fields.h, written by the test from the OLD reader's keys), with
// the type and the exact bits, so that two builds can be compared byte for byte.
//   params_harness <deck_list> <records_out> [roundtrip]
// deck_list: one path per line ("-" = no params.txt at all, as a run folder without one). With "roundtrip" (the
// current Params.cpp only) every accepted deck's params_full.txt is loaded again and must give the same fields
// and the same params_full.txt.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "header.h"
#include "fields.h"

using namespace std;

static void dump(ostream& o, const char* k, int v) { o << k << " i " << v << "\n"; }
static void dump(ostream& o, const char* k, double v) { char b[64]; snprintf(b, sizeof b, "%a", v); o << k << " d " << b << "\n"; }
static void dump(ostream& o, const char* k, const string& v) { o << k << " s " << v.size() << ":" << v << "\n"; }

static string fields()
{
	ostringstream o;
#define X(name) dump(o, #name, P.name);
	SG_DUMP_FIELDS
#undef X
	return o.str();
}

static string slurp(const char* path, bool& found)
{
	ifstream f(path, ios::binary);
	found = (bool)f;
	if (!found) return "";
	ostringstream s; s << f.rdbuf(); return s.str();
}

struct Load { bool ok; string out, err, used, full, vals; bool has_used, has_full; };

static Load load(const string& deck)
{
	remove("params_used.txt"); remove("params_full.txt");
	P = Params();
	ostringstream out, err;
	streambuf* ob = cout.rdbuf(out.rdbuf());
	streambuf* eb = cerr.rdbuf(err.rdbuf());
	Load r;
	r.ok = Load_params(deck == "-" ? "params.txt" : deck.c_str()); // "-": the cwd has no params.txt
	cout.rdbuf(ob); cerr.rdbuf(eb);
	r.out = out.str(); r.err = err.str();
	r.used = slurp("params_used.txt", r.has_used);
	r.full = slurp("params_full.txt", r.has_full);
	r.vals = fields();
	return r;
}

int main(int argc, char** argv)
{
	if (argc < 3) { cerr << "usage: params_harness <deck_list> <records_out> [roundtrip]" << endl; return 2; }
	const bool roundtrip = argc > 3 && string(argv[3]) == "roundtrip";
	remove("params.txt");
	ifstream list(argv[1]);
	ofstream rec(argv[2], ios::binary);
	string deck;
	int n = 0, bad_roundtrip = 0;
	while (getline(list, deck)) {
		if (deck.empty()) continue;
		Load r = load(deck);
		rec << "### " << deck << "\nverdict " << (r.ok ? "accept" : "reject") << "\n--- stdout\n" << r.out << "--- stderr\n"
		    << r.err << "--- params_used.txt " << (r.has_used ? "" : "(none)") << "\n" << r.used << "--- fields\n" << r.vals;
		if (roundtrip) {
			rec << "--- params_full.txt " << (r.has_full ? "" : "(none)") << "\n" << r.full;
			if (r.ok) { // params_full.txt as a deck: the same fields, accepted, and the same params_full.txt again
				{ ofstream t("roundtrip_deck.txt", ios::binary); t << r.full; }
				Load q = load("roundtrip_deck.txt");
				const bool same = q.ok && q.vals == r.vals && q.full == r.full;
				rec << "--- roundtrip " << (same ? "same" : "DIFFERS") << "\n";
				if (!same) bad_roundtrip++;
			}
		}
		rec << "### end\n";
		n++;
	}
	cout << n << " decks" << (roundtrip ? ", round trip of params_full.txt differs for " + to_string(bad_roundtrip) : string()) << endl;
	return bad_roundtrip ? 1 : 0;
}
