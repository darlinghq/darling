// Copyright (C) 2026 Lubos Dolezel
//
// The stream operators for a 64-bit long double, the only long double before Mac OS X 10.4; compiled with
// -mlong-double-64 for Mac OS X 10.4 (see build.sh), where the headers leave operator<<(long double) to the library.
#include <sstream>

#ifdef __LONG_DOUBLE_128__
#error "compile with -mlong-double-64"
#endif

// istream::operator>>(long double&) under its name in the library, as programs built with older headers, which
// did not define it, call it.
extern "C" std::istream& extractLongDouble(std::istream* stream, long double& value) __asm__("__ZNSirsERe");

bool longDouble64Streams()
{
	std::ostringstream out;
	long double in = 0;
	short s = -7;

	out << static_cast<long double>(2.5) << " " << s;
	std::istringstream from(out.str());
	extractLongDouble(&from, in);
	return out.str() == "2.5 -7" && in == 2.5;
}
