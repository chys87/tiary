// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2009-2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/


#ifndef TIARY_COMMON_DIGEST_H
#define TIARY_COMMON_DIGEST_H

/**
 * @file	common/digest.h
 * @author	chys <admin@chys.info>
 * @brief	Wraps digest routines from libcrypto (part of OpenSSL)
 */

#include <stddef.h> // ::size_t
#include <stdint.h>
#include <array>
#include <string.h>
#include <string>
#include <string_view>
#include <openssl/evp.h>

namespace tiary {
namespace digest_detail {

/**
 * @brief	Descriptor of a digest algorithm
 *
 * A descriptor specifies an EVP message digest function (md) and the
 * length of the resulting digest (DIGEST_LENGTH).
 *
 * To support another algorithm, add another descriptor here, e.g.
 * SHA256Desc, with md = EVP_sha256 and DIGEST_LENGTH = 32.
 */
struct SHA512Desc {
	static constexpr auto md = EVP_sha512;
	static constexpr unsigned DIGEST_LENGTH = 64; // Number of bytes
};

/**
 * @brief	Incremental computation of a digest, using the EVP interface of libcrypto
 *
 * The EVP interface is the recommended replacement of the low-level
 * (and deprecated in OpenSSL 3) functions such as SHA512_Init.
 *
 * Return values of the EVP functions are checked. On any error, the
 * context is released and ctx_ becomes null, which then represents the
 * error state: further updates are ignored, and result() returns an
 * all-zero digest. ok() reports the status.
 */
template <typename Desc>
class Digest
{
public:
	static constexpr unsigned DIGEST_LENGTH = Desc::DIGEST_LENGTH;

	Digest() : ctx_(EVP_MD_CTX_new()) {
		if (ctx_ && EVP_DigestInit_ex(ctx_, Desc::md(), nullptr) != 1) {
			reset();
		}
	}
	Digest(const void *data, size_t len) : Digest() {
		update(data, len);
	}
	explicit Digest(std::string_view s) : Digest() {
		update(s.data(), s.length());
	}

	Digest(const Digest &) = delete;
	Digest &operator = (const Digest &) = delete;

	~Digest() {
		EVP_MD_CTX_free(ctx_);
	}

	bool update(const void *data, size_t len) {
		if (ctx_ && EVP_DigestUpdate(ctx_, data, len) != 1) {
			reset();
		}
		return ctx_ != nullptr;
	}

	Digest &operator () (const void *data, size_t len) {
		update(data, len);
		return *this;
	}
	Digest &operator()(std::string_view s) {
		update(s.data(), s.length());
		return *this;
	}

	std::array<unsigned char, DIGEST_LENGTH> result() {
		std::array<unsigned char, DIGEST_LENGTH> res {};
		if (ctx_) {
			unsigned int outlen = 0;
			if (EVP_DigestFinal_ex(ctx_, res.data(), &outlen) != 1 || outlen != DIGEST_LENGTH) {
				reset();
			}
		}
		if (!ctx_) {
			res.fill(0);
		}
		return res;
	}

	void result(void *buffer) {
		auto res = result();
		memcpy(buffer, res.data(), res.size());
	}

	bool ok() const { return ctx_ != nullptr; }
	explicit operator bool () const { return ctx_ != nullptr; }

private:
	// Release the context on error. A null ctx_ is the error state.
	void reset() {
		EVP_MD_CTX_free(ctx_);
		ctx_ = nullptr;
	}

	EVP_MD_CTX *ctx_;
};

} // namespace digest_detail

using SHA512 = digest_detail::Digest<digest_detail::SHA512Desc>;

} // namespace tiary

#endif // Include guard
