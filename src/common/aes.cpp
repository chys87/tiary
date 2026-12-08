// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2018, 2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/

#include "common/aes.h"
#include "common/digest.h"
#include <array>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <cstdint>
#include <string.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

// Reference:
// https://wiki.openssl.org/index.php/EVP_Symmetric_Encryption_and_Decryption

namespace tiary {
namespace {

using EvpAesKey = std::array<unsigned char, 32>;

constexpr size_t kSaltLength = 16;
constexpr size_t kNonceLength = 12;
constexpr size_t kTagLength = 16;
constexpr size_t kGcmPrefixLength = kSaltLength + kNonceLength + kTagLength;
constexpr size_t kLegacyIvLength = 16;

constexpr uint64_t kScryptN = 1ULL << 16;
constexpr uint64_t kScryptR = 8;
constexpr uint64_t kScryptP = 1;
constexpr uint64_t kScryptMaxMem = 128ULL << 20;

const unsigned char kLegacyKeyGenSalt[] = "TIARYEVPAESKEYGENSALT";

struct EvpCipherCtxDeleter {
	void operator ()(EVP_CIPHER_CTX *ctx) const noexcept {
		EVP_CIPHER_CTX_free(ctx);
	}
};

class SensitiveKey {
public:
	SensitiveKey() = default;
	~SensitiveKey() {
		OPENSSL_cleanse(key_.data(), key_.size());
	}

	SensitiveKey(const SensitiveKey &) = delete;
	SensitiveKey &operator =(const SensitiveKey &) = delete;

	unsigned char *data() noexcept { return key_.data(); }
	size_t size() const noexcept { return key_.size(); }

private:
	EvpAesKey key_ {};
};

bool legacy_key_gen(std::string_view password, SensitiveKey &key) {
	SHA512 digest;
	digest(password)(kLegacyKeyGenSalt, sizeof(kLegacyKeyGenSalt));
	if (!digest.ok()) {
		return false;
	}
	auto key_material = digest.result();
	memcpy(key.data(), key_material.data(), key.size());
	OPENSSL_cleanse(key_material.data(), key_material.size());
	return true;
}

bool scrypt_key_gen(std::string_view password, std::string_view salt, SensitiveKey &key) {
	const char *password_data = password.empty () ? "" : password.data ();
	int ret = EVP_PBE_scrypt(password_data, password.size (),
			reinterpret_cast<const unsigned char *>(salt.data ()), salt.size (),
			kScryptN, kScryptR, kScryptP, kScryptMaxMem,
			key.data (), key.size ());
	return ret == 1;
}

bool update_encryption_aad(EVP_CIPHER_CTX *ctx, std::string_view associated_data) {
	if (associated_data.empty ()) {
		return true;
	}
	if (associated_data.size () > static_cast<size_t>(std::numeric_limits<int>::max ())) {
		return false;
	}
	int length;
	return EVP_EncryptUpdate(ctx, nullptr, &length,
			reinterpret_cast<const unsigned char *>(associated_data.data ()),
			static_cast<int>(associated_data.size ())) == 1;
}

bool update_decryption_aad(EVP_CIPHER_CTX *ctx, std::string_view associated_data) {
	if (associated_data.empty ()) {
		return true;
	}
	if (associated_data.size () > static_cast<size_t>(std::numeric_limits<int>::max ())) {
		return false;
	}
	int length;
	return EVP_DecryptUpdate(ctx, nullptr, &length,
			reinterpret_cast<const unsigned char *>(associated_data.data ()),
			static_cast<int>(associated_data.size ())) == 1;
}

std::unique_ptr<EVP_CIPHER_CTX, EvpCipherCtxDeleter> new_cipher_ctx() {
	return std::unique_ptr<EVP_CIPHER_CTX, EvpCipherCtxDeleter>(EVP_CIPHER_CTX_new ());
}

} // namespace

std::string evp_aes_decrypt(std::string_view ciphertext, std::string_view password) {
	SensitiveKey key;
	if (!legacy_key_gen(password, key)) {
		return {};
	}

	if (ciphertext.size() < kLegacyIvLength) {
		return {};
	}
	std::string_view real_ciphertext = {ciphertext.data() + kLegacyIvLength,
			ciphertext.size() - kLegacyIvLength};

	auto ctx = new_cipher_ctx();
	if (!ctx) {
		return {};
	}

	if (EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, key.data (),
			reinterpret_cast<const unsigned char *>(ciphertext.data())) != 1) {
		return {};
	}

	int block_size = EVP_CIPHER_CTX_block_size(ctx.get());
	std::string plaintext(real_ciphertext.size() + block_size, '\0');
	int len;

	if (EVP_DecryptUpdate(ctx.get(), reinterpret_cast<unsigned char *>(&plaintext[0]), &len,
			reinterpret_cast<const unsigned char *>(real_ciphertext.data()),
			real_ciphertext.size()) != 1) {
		return {};
	}
	int plaintext_len = len;

	if (EVP_DecryptFinal_ex(ctx.get(), reinterpret_cast<unsigned char *>(&plaintext[plaintext_len]), &len) != 1) {
		return {};
	}
	plaintext_len += len;

	plaintext.resize(plaintext_len);
	return plaintext;
}

std::optional<std::string> evp_aes_gcm_encrypt(
		std::string_view plaintext, std::string_view password, std::string_view associated_data) {
	if (plaintext.size () > static_cast<size_t>(std::numeric_limits<int>::max ())) {
		return std::nullopt;
	}

	std::string encrypted(kGcmPrefixLength + plaintext.size () + kTagLength, '\0');
	if (RAND_bytes(reinterpret_cast<unsigned char *>(&encrypted[0]),
			static_cast<int>(kSaltLength + kNonceLength)) != 1) {
		return std::nullopt;
	}

	std::string_view salt{encrypted.data (), kSaltLength};
	std::string_view nonce{encrypted.data () + kSaltLength, kNonceLength};

	SensitiveKey key;
	if (!scrypt_key_gen(password, salt, key)) {
		return std::nullopt;
	}

	auto ctx = new_cipher_ctx();
	if (!ctx) {
		return std::nullopt;
	}

	if (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
			EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(kNonceLength), nullptr) != 1 ||
			EVP_EncryptInit_ex(ctx.get(), nullptr, nullptr, key.data (),
					reinterpret_cast<const unsigned char *>(nonce.data ())) != 1 ||
			!update_encryption_aad(ctx.get(), associated_data)) {
		return std::nullopt;
	}

	int length;
	if (EVP_EncryptUpdate(ctx.get(), reinterpret_cast<unsigned char *>(&encrypted[kGcmPrefixLength]), &length,
			reinterpret_cast<const unsigned char *>(plaintext.data ()),
			static_cast<int>(plaintext.size ())) != 1) {
		return std::nullopt;
	}
	size_t ciphertext_length = static_cast<size_t>(length);

	if (EVP_EncryptFinal_ex(ctx.get(), reinterpret_cast<unsigned char *>(&encrypted[kGcmPrefixLength + ciphertext_length]), &length) != 1) {
		return std::nullopt;
	}
	ciphertext_length += static_cast<size_t>(length);

	if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_GET_TAG, static_cast<int>(kTagLength),
			&encrypted[kSaltLength + kNonceLength]) != 1) {
		return std::nullopt;
	}

	encrypted.resize(kGcmPrefixLength + ciphertext_length);
	return encrypted;
}

std::optional<std::string> evp_aes_gcm_decrypt(
		std::string_view encrypted, std::string_view password, std::string_view associated_data) {
	if (encrypted.size() < kGcmPrefixLength) {
		return std::nullopt;
	}

	std::string_view salt{encrypted.data (), kSaltLength};
	std::string_view nonce{encrypted.data () + kSaltLength, kNonceLength};
	std::string_view tag{encrypted.data () + kSaltLength + kNonceLength, kTagLength};
	std::string_view ciphertext{encrypted.data () + kGcmPrefixLength,
			encrypted.size() - kGcmPrefixLength};

	if (ciphertext.size () > static_cast<size_t>(std::numeric_limits<int>::max ())) {
		return std::nullopt;
	}

	SensitiveKey key;
	if (!scrypt_key_gen(password, salt, key)) {
		return std::nullopt;
	}

	auto ctx = new_cipher_ctx();
	if (!ctx) {
		return std::nullopt;
	}

	if (EVP_DecryptInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, nullptr, nullptr) != 1 ||
			EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(kNonceLength), nullptr) != 1 ||
			EVP_DecryptInit_ex(ctx.get(), nullptr, nullptr, key.data (),
					reinterpret_cast<const unsigned char *>(nonce.data ())) != 1 ||
			!update_decryption_aad(ctx.get(), associated_data)) {
		return std::nullopt;
	}

	std::string plaintext(ciphertext.size () + kTagLength, '\0');
	int length;
	if (EVP_DecryptUpdate(ctx.get(), reinterpret_cast<unsigned char *>(&plaintext[0]), &length,
			reinterpret_cast<const unsigned char *>(ciphertext.data ()),
			static_cast<int>(ciphertext.size ())) != 1) {
		return std::nullopt;
	}
	size_t plaintext_length = static_cast<size_t>(length);

	std::array<unsigned char, kTagLength> tag_copy;
	memcpy(tag_copy.data(), tag.data(), tag_copy.size());
	if (EVP_CIPHER_CTX_ctrl(ctx.get(), EVP_CTRL_GCM_SET_TAG, static_cast<int>(kTagLength), tag_copy.data()) != 1 ||
			EVP_DecryptFinal_ex(ctx.get(), reinterpret_cast<unsigned char *>(&plaintext[plaintext_length]), &length) != 1) {
		return std::nullopt;
	}
	plaintext_length += static_cast<size_t>(length);

	plaintext.resize(plaintext_length);
	return plaintext;
}


} // namespace tiary
