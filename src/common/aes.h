// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2018-2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/


#ifndef TIARY_COMMON_AES_H
#define TIARY_COMMON_AES_H

/**
 * @file	common/aes.h
 * @author	chys <admin@chys.info>
 * @brief	Wraps AES encryption and decryption from libcrypto (part of OpenSSL)
 */

#include <optional>
#include <string_view>

namespace tiary {

/**
 * Decrypt a string in the 2018 EVP-AES-256-CBC format.
 *
 * In case of any error, an empty string is returned.
 */
std::string evp_aes_decrypt(std::string_view ciphertext, std::string_view password);

/**
 * Encrypt a series of bytes using scrypt and EVP-AES-256-GCM.
 *
 * The result contains a random scrypt salt, a random nonce, the authentication
 * tag, and the ciphertext, in this order. @p associated_data is authenticated
 * but not encrypted.
 *
 * In case of an error, @c std::nullopt is returned.
 */
std::optional<std::string> evp_aes_gcm_encrypt(
		std::string_view plaintext, std::string_view password, std::string_view associated_data);

/**
 * Decrypt a string encrypted with @c evp_aes_gcm_encrypt.
 *
 * In case of any error, @c std::nullopt is returned.
 */
std::optional<std::string> evp_aes_gcm_decrypt(
		std::string_view encrypted, std::string_view password, std::string_view associated_data);

} // namespace tiary

#endif // Include guard
