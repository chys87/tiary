# /***********************************************************************
#  *
#  * Tiary, a terminal-based diary keeping system for Unix-like systems
#  * Copyright (C) 2019, 2026, chys <admin@CHYS.INFO>
#  *
#  * This software is licensed under the 3-clause BSD license.
#  * See LICENSE in the source package and/or online info for details.
#  *
#  **********************************************************************/


AM_CPPFLAGS = @CONF_CPPFLAGS@
LDADD = ../src/common/libcommon.a -lgtest_main -lgtest
check_PROGRAMS = datetime.out encryption.out string.out unicode.out
TESTS = $(check_PROGRAMS)
datetime_out_SOURCES = datetime.cpp
encryption_out_SOURCES = encryption.cpp
encryption_out_LDADD = ../src/diary/libdiary.a ../src/common/libcommon.a @CONF_LIBS@ \
	-lgtest_main -lgtest
string_out_SOURCES = string.cpp
unicode_out_SOURCES = unicode.cpp
