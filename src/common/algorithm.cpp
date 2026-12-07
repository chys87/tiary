// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2009, 2018, 2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/

/**
 * @file	common/algorithm.cpp
 * @author	chys <admin@chys.info>
 * @brief	Implements non-template non-inline functions declared in common/algorithm.h
 */

#include "common/algorithm.h"
#include <algorithm>
#include <functional>
#include <memory>
#include <string.h> // memcpy
#include <assert.h>
#include <stdint.h>

namespace tiary {

namespace {

struct UIntInd
{
	uint64_t val;
	unsigned *ptr;
};

inline bool operator > (const UIntInd &a, const UIntInd &b)
{
	return (a.val > b.val);
}

} // anonymous namespace

void min_max_programming (unsigned *result, const unsigned *min, const unsigned *max, unsigned n, unsigned S)
{
	/*
	 * Although it seems everything here is in unsigned, we allow sum (max, n) to be larger than UINT_MAX
	 * Actually this happens in our program.
	 */
	if (n == 0) {
		return;
	}

	unsigned minsum = 0;
	uint64_t maxsum = 0;
	for (unsigned i=0; i<n; ++i) {
		minsum += min[i];
		maxsum += max[i];
	}

	if (minsum >= maxsum || S >= maxsum) {
		memcpy (result, max, n * sizeof (unsigned));
		return;
	}
	uint64_t diffsum = maxsum - minsum;
	if (minsum >= S) {
		memcpy (result, min, n * sizeof (unsigned));
		return;
	}
	unsigned left = S -= minsum;

	// Now use "Largest remainder method"
	std::unique_ptr<UIntInd[]> rem{new UIntInd[n]};
	for (unsigned i=0; i<n; ++i) {
		unsigned quotient = unsigned (left * uint64_t (max[i] - min[i]) / diffsum);
		uint64_t remainder = left * uint64_t (max[i] - min[i]) % diffsum;
		S -= quotient;
		result[i] = min[i] + quotient;
		rem[i].val = remainder;
		rem[i].ptr = &result[i];
	}
	assert (S < n);
	UIntInd *first = &rem[0];
	UIntInd *middle = &rem[S];
	UIntInd *last = &rem[n];
	std::partial_sort (first, middle, last, std::greater<UIntInd>());
	for (UIntInd *p=first; p!=middle; ++p) {
		++*p->ptr;
	}
}







} // namespace tiary
