// -*- mode:c++; tab-width:4; -*-
// vim:ft=cpp ts=4

/***************************************************************************
 *
 * Tiary, a terminal-based diary keeping system for Unix-like systems
 * Copyright (C) 2009, 2019, 2022, 2026, chys <admin@CHYS.INFO>
 *
 * This software is licensed under the 3-clause BSD license.
 * See LICENSE in the source package and/or online info for details.
 *
 **************************************************************************/


#include "common/misc.h"
#include "common/containers.h"
#include "common/string.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <memory>

namespace tiary {

bool read_whole_file(FILE *fp, std::string *ret, size_t estimated_size) {
	if (estimated_size < 128) {
		estimated_size = 128;
	}

	ret->clear();
	std::unique_ptr<char[]> buf{new char[estimated_size]};

	size_t l;
	while ((l = fread_unlocked(buf.get(), 1, estimated_size, fp)) != 0) {
		ret->append(buf.get(), l);
	}
	if (ferror_unlocked(fp)) {
		return false;
	}
	return true;
}

bool read_whole_file(int fd, std::string *ret, size_t estimated_size) {
	if (estimated_size < 128) {
		estimated_size = 128;
	}

	ret->clear();
	std::unique_ptr<char[]> buf{new char[estimated_size]};

	for (;;) {
		ssize_t l = read(fd, buf.get(), estimated_size);
		if (l > 0) {
			ret->append(buf.get(), l);
		} else if (l == 0) {
			break;
		} else if (errno == EINTR) {
			// Interrupted by a signal. Retry.
			// Otherwise, we may report a spurious read error
			// (and lose the data the user edited in an editor).
			continue;
		} else {
			return false;
		}
	}
	return true;
}

#ifndef S_ISREG
# if defined S_IFMT && defined S_IFREG
#  define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
# else
#  error "What funny system are you using?"
# endif
#endif

namespace {

// Write the whole buffer. Retry on partial writes and EINTR
bool write_all(int fd, const void *data, size_t len) {
	const char *p = static_cast<const char *>(data);
	while (len) {
		ssize_t l = write(fd, p, len);
		if (l > 0) {
			p += l;
			len -= static_cast<size_t>(l);
		} else if (l < 0 && errno == EINTR) {
			continue;
		} else {
			return false;
		}
	}
	return true;
}

bool write_file_contents(int fd, std::string_view data, std::string_view data2) {
	bool ret = write_all(fd, data.data(), data.size()) &&
			write_all(fd, data2.data(), data2.size());
	close(fd);
	return ret;
}

// Overwrite the file, creating it (mode 0600) if it does not exist
bool direct_write(const char *filename, std::string_view data, std::string_view data2) {
	int fd = open(filename, O_WRONLY|O_CREAT|O_TRUNC, S_IRUSR|S_IWUSR);
	if (fd < 0) {
		return false;
	}
	return write_file_contents(fd, data, data2);
}

// Create a new file (exclusively, mode 0600 - this is a diary) and write to it.
// Used for the temporary file, whose name is predictable: unlink first, so
// that files (e.g. symlinks) pre-created by someone else can never be
// followed or overwritten; O_EXCL then guards the unlink-open window.
bool create_and_write(const char *filename, std::string_view data, std::string_view data2) {
	unlink(filename);
	int fd = open(filename, O_WRONLY|O_CREAT|O_EXCL, S_IRUSR|S_IWUSR);
	if (fd < 0) {
		return false;
	}
	return write_file_contents(fd, data, data2);
}

inline bool must_direct_write(const char *filename) {
	struct stat st;
	return (lstat(filename, &st) == 0 && (!S_ISREG(st.st_mode) || st.st_nlink != 1));
}

} // namespace

bool safe_write_file(const char *filename, std::string_view data, std::string_view data2) {
	if (must_direct_write(filename)) {
		// If filename is not a regular file, or has multiple links, there is only one choice
		return direct_write(filename, data, data2);
	} else {
		// Otherwise, write to a temporary file and rename it
		std::string tmp_name = filename;
		tmp_name += ".tiary.tmp";
		if (!create_and_write(tmp_name.c_str(), data, data2)) {
			unlink(tmp_name.c_str());
			return false;
		}
		if (rename(tmp_name.c_str(), filename) != 0) {
			unlink(tmp_name.c_str());
			return false;
		}
		return true;
	}
}


std::string environment_expand(std::string_view s) {
	std::string r;
	size_t start_pos = 0;
	size_t dollar_pos;
	while ((dollar_pos = s.find('$', start_pos)) != s.npos) {
		r += s.substr(start_pos, dollar_pos - start_pos);
		std::string varname;
		if (dollar_pos + 1 < s.length() && s[dollar_pos + 1] == '{') {
			size_t dollar_end = s.find('}', dollar_pos + 2);
			if (dollar_end == s.npos) {
				break;
			}
			varname = s.substr(dollar_pos + 2, dollar_end - (dollar_pos + 2));
			start_pos = dollar_end + 1;
		} else {
			size_t dollar_end = s.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz_"sv, dollar_pos + 1);
			varname = s.substr(dollar_pos + 1, dollar_end - (dollar_pos + 1));
			start_pos = dollar_end;
		}
		if (const char *varval = getenv (varname.c_str ())) {
			r += varval;
		}
	}
	if (start_pos < s.length()) {
		r += s.substr(start_pos);
	}
	return r;
}

} // namespace tiary
