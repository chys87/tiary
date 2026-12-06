// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2009, 2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/

/**
 * @file	common/bzip2.cpp
 * @author	chys <admin@chys.info>
 * @brief	Implements the wrappers of libbz2 declared in common/bzip2.h
 */

#include "common/bzip2.h"
#include "common/algorithm.h"
#include <bzlib.h>

namespace tiary {

std::string bunzip2(const void *data, size_t len) {
	std::string ret;
	int bzret;

	// Nothing to decompress. Returning early also avoids an infinite
	// loop: libbz2 would keep returning BZ_OK forever without input.
	if (len == 0) {
		return ret;
	}

	bz_stream stream = {}; // Initialize with all zeroes
	if (BZ2_bzDecompressInit (&stream, 0, 0) == BZ_OK) {
		size_t size_used = 0;
		// Nonzero initial size, so that avail_out can never be zero
		size_t size_guess = maxSize (len*2, size_t (4096));
		ret.resize (size_guess);
		stream.next_in = (char *)data;
		stream.avail_in = len;
		while (
				stream.next_out = &ret[size_used],
				stream.avail_out = size_guess - size_used,
				(bzret = BZ2_bzDecompress (&stream)) == BZ_OK
				) {
			size_used = stream.total_out_lo32; // Simply ignore high bits, each on 64-bit systems
			size_guess *= 2;
			ret.resize (size_guess);
		}
		ret.resize (bzret == BZ_STREAM_END ? // Success?
				stream.total_out_lo32 :
				0);
		BZ2_bzDecompressEnd (&stream);
	}
	return ret;
}

std::string bzip2(const void *data, size_t len) {
	unsigned destlen = len/64 + len + 650; // ref to libbzip2's documentation

	std::string ret;
	ret.resize(destlen);

	unsigned newsize;

	if (BZ2_bzBuffToBuffCompress (&ret[0], &destlen, (char *)data, len, 9, 0, 0) == BZ_OK) {
		newsize = destlen;
	}
	else {
		newsize = 0;
	}

	ret.resize (newsize);
	return ret;
}

} // namespace tiary
