/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/

#include <gtest/gtest.h>
#include "common/aes.h"
#include "diary/config.h"
#include "diary/diary.h"
#include "diary/file.h"
#include "common/digest.h"
#include <array>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <string.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

namespace tiary {
namespace {

constexpr std::string_view current_signature{"TiaryEncrypted3\0", 16};
constexpr std::string_view legacy_signature{"TiaryEncrypted2\0", 16};
constexpr std::string_view password{"correct horse battery staple"};

std::string temporary_filename() {
	char filename[] = "/tmp/tiary-encryption-XXXXXX";
	int fd = mkstemp(filename);
	if (fd < 0) {
		return {};
	}
	close(fd);
	unlink(filename);
	return filename;
}

std::optional<std::string> read_file(const std::string &filename) {
	std::ifstream file(filename, std::ios::binary);
	if (!file) {
		return std::nullopt;
	}
	return std::string{std::istreambuf_iterator<char>(file),
			std::istreambuf_iterator<char>()};
}

bool write_file(const std::string &filename, std::string_view contents) {
	std::ofstream file(filename, std::ios::binary | std::ios::trunc);
	if (!file) {
		return false;
	}
	file.write(contents.data(), contents.size());
	return static_cast<bool>(file);
}

std::array<unsigned char, 64> legacy_password_digest(std::string_view pass) {
	constexpr char salt_a[] = "tIaRy, wRiTtEn bY cHyS <aDmIn@cHyS.iNfO>";
	constexpr char salt_b[] = "TIARY, WRITTEN BY CHYS <ADMIN@CHYS.INFO>";
	SHA512 digest;
	digest(salt_a, sizeof(salt_a));
	digest(pass);
	digest(salt_b, sizeof(salt_b));
	return digest.result();
}

std::string legacy_encrypt(std::string_view plaintext, std::string_view pass) {
	constexpr unsigned char key_salt[] = "TIARYEVPAESKEYGENSALT";

	SHA512 key_digest;
	key_digest(pass);
	key_digest(key_salt, sizeof(key_salt));
	auto key_result = key_digest.result();
	std::array<unsigned char, 32> key;
	memcpy(key.data(), key_result.data(), key.size());

	std::string encrypted(16 + plaintext.size() + 16, '\0');
	if (RAND_bytes(reinterpret_cast<unsigned char *>(encrypted.data()), 16) != 1) {
		return {};
	}

	std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)> ctx{
			EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free};
	if (!ctx) {
		return {};
	}

	if (EVP_EncryptInit_ex(ctx.get(), EVP_aes_256_cbc(), nullptr, key.data(),
			reinterpret_cast<const unsigned char *>(encrypted.data())) != 1) {
		return {};
	}

	int length = 0;
	if (EVP_EncryptUpdate(ctx.get(), reinterpret_cast<unsigned char *>(encrypted.data() + 16),
			&length, reinterpret_cast<const unsigned char *>(plaintext.data()),
			plaintext.size()) != 1) {
		return {};
	}
	int total_length = length;

	if (EVP_EncryptFinal_ex(ctx.get(), reinterpret_cast<unsigned char *>(
			encrypted.data() + 16 + total_length), &length) != 1) {
		return {};
	}
	total_length += length;
	encrypted.resize(16 + total_length);
	return encrypted;
}

std::string make_legacy_file(std::string_view compressed, std::string_view pass) {
	auto password_digest = legacy_password_digest(pass);
	std::string encrypted = legacy_encrypt(compressed, pass);
	if (encrypted.empty()) {
		return {};
	}

	std::string file;
	file.reserve(legacy_signature.size() + password_digest.size() + encrypted.size());
	file.append(legacy_signature);
	file.append(reinterpret_cast<const char *>(password_digest.data()),
			password_digest.size());
	file.append(encrypted);
	return file;
}

} // namespace

TEST(AesGcm, RoundTripAndAuthentication) {
	constexpr std::string_view plaintext{"tiary encryption test"};
	auto encrypted = evp_aes_gcm_encrypt(plaintext, password, current_signature);
	ASSERT_TRUE(encrypted.has_value());
	EXPECT_EQ(44 + plaintext.size(), encrypted->size());

	auto decrypted = evp_aes_gcm_decrypt(*encrypted, password, current_signature);
	ASSERT_TRUE(decrypted.has_value());
	EXPECT_EQ(plaintext, *decrypted);

	EXPECT_FALSE(evp_aes_gcm_decrypt(*encrypted, "wrong password", current_signature).has_value());

	std::string tampered = *encrypted;
	tampered.back() ^= 1;
	EXPECT_FALSE(evp_aes_gcm_decrypt(tampered, password, current_signature).has_value());

	EXPECT_FALSE(evp_aes_gcm_decrypt(*encrypted, password, "wrong associated data").has_value());
	EXPECT_FALSE(evp_aes_gcm_decrypt("too short", password, current_signature).has_value());
}

TEST(AesGcm, UsesFreshSaltAndNonce) {
	auto first = evp_aes_gcm_encrypt("plaintext", password, current_signature);
	auto second = evp_aes_gcm_encrypt("plaintext", password, current_signature);
	ASSERT_TRUE(first.has_value());
	ASSERT_TRUE(second.has_value());

	std::string_view first_salt_nonce{first->data(), 28};
	std::string_view second_salt_nonce{second->data(), 28};
	EXPECT_NE(first_salt_nonce, second_salt_nonce);
}

TEST(DiaryFileEncryption, CurrentFormatRoundTrip) {
	std::string filename = temporary_filename();
	ASSERT_FALSE(filename.empty());

	DiaryEntryList entries;
	PerFileOptionGroup options;
	ASSERT_TRUE(save_file(filename.c_str(), entries, options, password));

	auto saved = read_file(filename);
	ASSERT_TRUE(saved.has_value());
	ASSERT_GE(saved->size(), 60);
	EXPECT_EQ(current_signature, std::string_view(saved->data(), current_signature.size()));

	DiaryEntryList loaded_entries;
	PerFileOptionGroup loaded_options;
	std::string loaded_password;
	auto enter_password = []() { return std::string{password}; };
	EXPECT_EQ(LOAD_FILE_SUCCESS, load_file(filename.c_str(), enter_password,
			loaded_entries, loaded_options, loaded_password));
	EXPECT_EQ(password, loaded_password);
	EXPECT_TRUE(loaded_entries.empty());

	auto wrong_password = []() { return std::string{"wrong password"}; };
	loaded_password.clear();
	EXPECT_EQ(LOAD_FILE_DECRYPTION, load_file(filename.c_str(), wrong_password,
			loaded_entries, loaded_options, loaded_password));
	EXPECT_TRUE(loaded_password.empty());

	std::remove(filename.c_str());
}

TEST(DiaryFileEncryption, ReadsAndUpgradesLegacy2018Format) {
	std::string filename = temporary_filename();
	ASSERT_FALSE(filename.empty());

	DiaryEntryList entries;
	PerFileOptionGroup options;
	ASSERT_TRUE(save_file(filename.c_str(), entries, options, {}));

	auto compressed = read_file(filename);
	ASSERT_TRUE(compressed.has_value());
	ASSERT_FALSE(compressed->empty());

	std::string legacy_file = make_legacy_file(*compressed, password);
	ASSERT_FALSE(legacy_file.empty());
	ASSERT_TRUE(write_file(filename, legacy_file));

	DiaryEntryList loaded_entries;
	PerFileOptionGroup loaded_options;
	std::string loaded_password;
	auto enter_password = []() { return std::string{password}; };
	EXPECT_EQ(LOAD_FILE_DEPRECATED, load_file(filename.c_str(), enter_password,
			loaded_entries, loaded_options, loaded_password));
	EXPECT_EQ(password, loaded_password);
	EXPECT_TRUE(loaded_entries.empty());

	auto wrong_password = []() { return std::string{"wrong password"}; };
	loaded_password.clear();
	EXPECT_EQ(LOAD_FILE_PASSWORD, load_file(filename.c_str(), wrong_password,
			loaded_entries, loaded_options, loaded_password));
	EXPECT_TRUE(loaded_password.empty());

	auto enter_correct_password = []() { return std::string{password}; };
	EXPECT_EQ(LOAD_FILE_DEPRECATED, load_file(filename.c_str(), enter_correct_password,
			loaded_entries, loaded_options, loaded_password));
	ASSERT_TRUE(save_file(filename.c_str(), loaded_entries, loaded_options, loaded_password));

	auto upgraded = read_file(filename);
	ASSERT_TRUE(upgraded.has_value());
	EXPECT_EQ(current_signature, std::string_view(upgraded->data(), current_signature.size()));
	EXPECT_EQ(LOAD_FILE_SUCCESS, load_file(filename.c_str(), enter_correct_password,
			loaded_entries, loaded_options, loaded_password));

	std::remove(filename.c_str());
}

} // namespace tiary
