/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// Number formatting of the Text Utilities (32-bit only): StringToFormatRec, FormatRecToString, StringToExtended and
// ExtendedToString. The format string has up to three portions separated by semicolons (positive, negative, zero), with the
// digit placeholders '#' (a digit only if the number has one), '0' (a zero if it has none) and '^' (a padding space), the
// decimal point, the thousands separator, the percent sign, the exponent marks E+ and E-, the plus and minus signs and quoted
// or plain literals. The characters are those of the caller's number parts table. The canonical record that
// StringToFormatRec makes is private to these four calls and independent of the parts table.
// Reference: Inside Macintosh: Text, chapter 5 (Text Utilities, "Number Formatting").

// The headers hide from 64-bit programs much of what is implemented here and exported to them as well
#define CARBONCORE_IMPLEMENTATION

#include <CarbonCore/NumberFormatting.h>
#include <CarbonCore/fp.h>

#include <math.h>
#include <stdio.h>
#include <string.h>


namespace
{

// Indices of the characters in NumberParts.data (Inside Macintosh: Text, chapter 5, number parts table)
enum
{
	kLeftQuote = 0, kRightQuote = 1, kLeadPlacer = 2, kLeader = 3, kNonLeader = 4, kZeroLead = 5, kPercent = 6, kPlus = 7,
	kMinus = 8, kThousands = 9, kSeparator = 11, kEscape = 12, kDecimal = 13
};

// The codes of the canonical record
enum
{
	opDigitOptional = 1, opDigitZero, opDigitPad, opDecimal, opThousands, opPercent, opPlus, opMinus, opExponentPlus,
	opExponentMinus, opSection, opLiteral   // opLiteral is followed by the byte
};

enum { kCanonicalVersion = 1, kMaxCanonical = 254 };

unsigned char part(const NumberParts* parts, int index)
{
	return (unsigned char) parts->data[index].b;
}

// The characters of one of the exponent arrays (size is the number of characters less one)
size_t exponentText(const WideCharArr& array, unsigned char* out)
{
	int count = array.size + 1;
	if (count < 0 || count > 10)
		count = 0;
	for (int i = 0; i < count; i++)
		out[i] = (unsigned char) array.data[i].b;
	return count;
}

bool matches(const unsigned char* s, size_t len, size_t at, const unsigned char* what, size_t n)
{
	return n > 0 && at + n <= len && memcmp(s + at, what, n) == 0;
}

struct Section
{
	const unsigned char* ops;
	size_t len;
};

// The portions of a canonical record; false if it is not one
bool sectionsOf(const NumFormatStringRec* rec, Section (&sections)[3], int* count)
{
	if (!rec || rec->fVersion != kCanonicalVersion || rec->fLength > kMaxCanonical || rec->fLength == 0)
		return false;

	const unsigned char* data = (const unsigned char*) rec->data;
	size_t start = 0;
	int n = 0;

	for (size_t i = 0; i <= rec->fLength; i++)
	{
		if (i < rec->fLength && data[i] == opLiteral)
		{
			i++;
			continue;
		}
		if (i >= rec->fLength || data[i] == opSection)
		{
			if (n >= 3)
				return false;
			sections[n].ops = data + start;
			sections[n].len = i - start;
			n++;
			start = i + 1;
		}
	}
	*count = n;
	return true;
}

struct Out
{
	unsigned char text[256];
	size_t len = 0;
	bool overflow = false;

	void put(unsigned char c)
	{
		if (len < 255)
			text[len++] = c;
		else
			overflow = true;
	}
	void put(const unsigned char* s, size_t n)
	{
		for (size_t i = 0; i < n; i++)
			put(s[i]);
	}
	void copyTo(Str255 result) const
	{
		result[0] = (unsigned char) len;
		memcpy(result + 1, text, len);
	}
};

bool isDigitOp(unsigned char op)
{
	return op == opDigitOptional || op == opDigitZero || op == opDigitPad;
}

// Where the number is laid out in a section
struct Layout
{
	int integers = 0, fractions = 0, exponentDigits = 0;
	bool decimal = false, percent = false, exponent = false, exponentPlus = false;
};

Layout layoutOf(const Section& s)
{
	Layout l;

	for (size_t i = 0; i < s.len; i++)
	{
		switch (s.ops[i])
		{
			case opLiteral: i++; break;
			case opDecimal: l.decimal = true; break;
			case opPercent: l.percent = true; break;
			case opExponentPlus:
			case opExponentMinus:
				l.exponent = true;
				l.exponentPlus = s.ops[i] == opExponentPlus;
				break;
			default:
				if (isDigitOp(s.ops[i]))
				{
					if (l.exponent)
						l.exponentDigits++;
					else if (l.decimal)
						l.fractions++;
					else
						l.integers++;
				}
		}
	}
	return l;
}

FormatStatus formatSection(const Section& s, long double value, const NumberParts* parts, Out& out)
{
	Layout l = layoutOf(s);
	int exponent = 0;
	char digits[5200];

	if (l.percent)
		value *= 100;
	if (l.fractions > 100)
		return fFormatOverflow;
	if (l.exponent && value != 0)
	{
		// as many integer digits as the format has places for
		int places = l.integers > 0 ? l.integers : 1;
		exponent = (int) floorl(log10l(value)) - (places - 1);
		value /= powl(10, exponent);
		// rounding may have added a digit
		snprintf(digits, sizeof(digits), "%.*Lf", l.fractions, value);
		if ((int) strcspn(digits, ".") > places)
		{
			value /= 10;
			exponent++;
		}
	}
	if (snprintf(digits, sizeof(digits), "%.*Lf", l.fractions, value) >= (int) sizeof(digits))
		return fFormatOverflow;

	int intLen = (int) strcspn(digits, ".");
	const char* frac = digits[intLen] ? digits + intLen + 1 : "";
	if (intLen == 1 && digits[0] == '0')
		intLen = 0;
	if (intLen > l.integers)
		return fFormatOverflow;

	// the last fraction digit that is shown: optional places drop trailing zeros
	int shownFraction = 0;
	{
		int place = 0;
		bool after = false;
		for (size_t i = 0; i < s.len; i++)
		{
			if (s.ops[i] == opLiteral)
				i++;
			else if (s.ops[i] == opDecimal)
				after = true;
			else if (s.ops[i] == opExponentPlus || s.ops[i] == opExponentMinus)
				break;
			else if (after && isDigitOp(s.ops[i]))
			{
				if (s.ops[i] != opDigitOptional || frac[place] != '0')
					shownFraction = place + 1;
				place++;
			}
		}
	}

	char exponentDigits[16];
	int exponentLen = snprintf(exponentDigits, sizeof(exponentDigits), "%d", exponent < 0 ? -exponent : exponent);
	if (l.exponent && exponentLen > (l.exponentDigits > 0 ? l.exponentDigits : 0))
		return fFormatOverflow;

	int intPlace = 0, fracPlace = 0, expPlace = 0;
	bool started = false, inFraction = false, inExponent = false;

	for (size_t i = 0; i < s.len; i++)
	{
		unsigned char op = s.ops[i];

		if (op == opLiteral)
		{
			if (++i < s.len)
				out.put(s.ops[i]);
			continue;
		}
		if (isDigitOp(op))
		{
			const char* source;
			int at, count, places;

			if (inExponent)
				source = exponentDigits, count = exponentLen, places = l.exponentDigits, at = expPlace++;
			else if (!inFraction)
				source = digits, count = intLen, places = l.integers, at = intPlace++;
			else
			{
				if (fracPlace < shownFraction)
					out.put(frac[fracPlace]);
				else if (op == opDigitPad)
					out.put(part(parts, kLeader));
				fracPlace++;
				continue;
			}

			int index = at - (places - count);
			if (index >= 0)
				out.put(source[index]), started = true;
			else if (op == opDigitZero)
				out.put(part(parts, kZeroLead)), started = true;
			else if (op == opDigitPad)
				out.put(part(parts, kLeader)), started = true;
			continue;
		}
		switch (op)
		{
			case opDecimal:
				inFraction = true;
				if (shownFraction > 0)
					out.put(part(parts, kDecimal));
				break;
			case opThousands:
				if (started)
					out.put(part(parts, kThousands));
				break;
			case opPercent: out.put(part(parts, kPercent)); break;
			case opPlus: out.put(part(parts, kPlus)); break;
			case opMinus: out.put(part(parts, kMinus)); break;
			case opExponentPlus:
			case opExponentMinus:
			{
				unsigned char mark[10];
				const WideCharArr& array = op == opExponentPlus
					? (exponent < 0 ? parts->peMinusPlus : parts->pePlus)
					: (exponent < 0 ? parts->peMinus : parts->pePlus);
				size_t n = exponentText(array, mark);
				// E- shows no sign for an exponent that is not negative
				if (op == opExponentMinus && exponent >= 0 && n > 1)
					n--;
				out.put(mark, n);
				inExponent = true;
				started = false;
				break;
			}
		}
	}
	return out.overflow ? fFormatOverflow : fFormatOK;
}

// The number that the text of a section spells: true if the whole text fits the section
bool parseSection(const Section& s, const unsigned char* text, size_t len, const NumberParts* parts, long double* value)
{
	Layout l = layoutOf(s);
	Out prefix, suffix;
	bool numberSeen = false;

	for (size_t i = 0; i < s.len; i++)
	{
		unsigned char op = s.ops[i];
		Out& out = numberSeen ? suffix : prefix;

		if (isDigitOp(op))
		{
			numberSeen = true;
			suffix.len = 0;
		}
		else if (op == opLiteral && i + 1 < s.len)
			out.put(s.ops[++i]);
		else if (op == opPlus)
			out.put(part(parts, kPlus));
		else if (op == opMinus)
			out.put(part(parts, kMinus));
		else if (op == opPercent && numberSeen)
			suffix.put(part(parts, kPercent));
		else if (op == opPercent)
			prefix.put(part(parts, kPercent));
	}

	// a portion without digits is a fixed text
	if (!numberSeen)
	{
		*value = 0;
		return len == prefix.len && memcmp(text, prefix.text, len) == 0;
	}
	if (len < prefix.len + suffix.len || memcmp(text, prefix.text, prefix.len) != 0
		|| memcmp(text + len - suffix.len, suffix.text, suffix.len) != 0)
		return false;

	char number[280];
	size_t n = 0, digits = 0;
	bool point = false;
	unsigned char plusMark[10], minusMark[10], minusPlus[10];
	size_t plusLen = exponentText(parts->pePlus, plusMark), minusLen = exponentText(parts->peMinus, minusMark);
	size_t minusPlusLen = exponentText(parts->peMinusPlus, minusPlus);

	for (size_t i = prefix.len; i < len - suffix.len; i++)
	{
		unsigned char c = text[i];
		size_t end = len - suffix.len;

		if (c >= '0' && c <= '9')
			number[n++] = c, digits++;
		else if (c == part(parts, kDecimal) && !point)
			number[n++] = '.', point = true;
		else if (c == part(parts, kThousands) && !point)
			continue;
		else if (c == part(parts, kLeader) || c == ' ')
			continue;
		else if (l.exponent && digits > 0)
		{
			size_t skip = 0;
			bool negative = false;

			if (matches(text, end, i, minusPlus, minusPlusLen))
				skip = minusPlusLen, negative = true;
			else if (matches(text, end, i, minusMark, minusLen))
				skip = minusLen, negative = true;
			else if (matches(text, end, i, plusMark, plusLen))
				skip = plusLen;
			else if (plusLen > 1 && matches(text, end, i, plusMark, plusLen - 1))
				skip = plusLen - 1;
			else
				return false;
			number[n++] = 'e';
			if (negative)
				number[n++] = '-';
			for (i += skip; i < end; i++)
			{
				if (text[i] < '0' || text[i] > '9')
					return false;
				number[n++] = text[i];
			}
			break;
		}
		else
			return false;
	}
	if (digits == 0)
		return false;
	number[n] = 0;
	long double v = 0;
	sscanf(number, "%Lf", &v);
	*value = l.percent ? v / 100 : v;
	return true;
}

} // namespace

extern "C" FormatStatus StringToFormatRec(ConstStr255Param inString, const NumberParts* partsTable, NumFormatStringRec* outString)
{
	if (!partsTable)
		return fBadPartsTable;
	if (!inString || !outString)
		return fSpuriousChars;
	outString->fLength = 0;
	outString->fVersion = kCanonicalVersion;

	const unsigned char* s = inString + 1;
	size_t len = inString[0];
	if (len == 0)
		return fEmptyFormatString;

	unsigned char plusMark[10], minusMark[10], minusPlus[10];
	size_t plusLen = exponentText(partsTable->pePlus, plusMark), minusLen = exponentText(partsTable->peMinus, minusMark);
	size_t minusPlusLen = exponentText(partsTable->peMinusPlus, minusPlus);
	unsigned char* out = (unsigned char*) outString->data;
	size_t n = 0;
	int sections = 1, decimals = 0, percents = 0, exponents = 0;
	bool full = false;

	auto emit = [&](unsigned char c) {
		if (n < kMaxCanonical)
			out[n++] = c;
		else
			full = true;
	};
	auto literal = [&](unsigned char c) {
		emit(opLiteral);
		emit(c);
	};

	for (size_t i = 0; i < len; i++)
	{
		unsigned char c = s[i];

		if (c == part(partsTable, kLeftQuote))
		{
			size_t j = i + 1;
			while (j < len && s[j] != part(partsTable, kRightQuote))
				literal(s[j++]);
			if (j >= len)
				return fMissingDelimiter;
			i = j;
		}
		else if (c == part(partsTable, kEscape))
		{
			if (++i >= len)
				return fMissingLiteral;
			literal(s[i]);
		}
		else if (matches(s, len, i, plusMark, plusLen))
			emit(opExponentPlus), exponents++, i += plusLen - 1;
		else if (matches(s, len, i, minusMark, minusLen))
			emit(opExponentMinus), exponents++, i += minusLen - 1;
		else if (matches(s, len, i, minusPlus, minusPlusLen))
			emit(opExponentPlus), exponents++, i += minusPlusLen - 1;
		else if (c == part(partsTable, kNonLeader))
			emit(opDigitOptional);
		else if (c == part(partsTable, kZeroLead))
			emit(opDigitZero);
		else if (c == part(partsTable, kLeadPlacer))
			emit(opDigitPad);
		else if (c == part(partsTable, kDecimal))
			emit(opDecimal), decimals++;
		else if (c == part(partsTable, kThousands))
			emit(opThousands);
		else if (c == part(partsTable, kPercent))
			emit(opPercent), percents++;
		else if (c == part(partsTable, kPlus))
			emit(opPlus);
		else if (c == part(partsTable, kMinus))
			emit(opMinus);
		else if (c == part(partsTable, kSeparator))
		{
			if (++sections > 3)
				return fExtraSeparator;
			emit(opSection);
			decimals = percents = exponents = 0;
		}
		else
			literal(c);

		if (decimals > 1)
			return fExtraDecimal;
		if (percents > 1)
			return fExtraPercent;
		if (exponents > 1)
			return fExtraExp;
	}
	if (full)
		return fFormatOverflow;
	outString->fLength = (UInt8) n;
	return fFormatOK;
}

extern "C" FormatStatus FormatRecToString(const NumFormatStringRec* myCanonical, const NumberParts* partsTable, Str255 outString,
	TripleInt positions)
{
	Section sections[3];
	int count;

	if (!partsTable)
		return fBadPartsTable;
	if (!outString || !sectionsOf(myCanonical, sections, &count))
		return fBadFormat;

	Out out;
	short starts[3] = { 0, 0, 0 };
	unsigned char mark[10];

	for (int k = 0; k < count; k++)
	{
		if (k > 0)
			out.put(part(partsTable, kSeparator));
		starts[k] = (short) (out.len + 1);
		for (size_t i = 0; i < sections[k].len; i++)
		{
			unsigned char op = sections[k].ops[i];

			switch (op)
			{
				case opDigitOptional: out.put(part(partsTable, kNonLeader)); break;
				case opDigitZero: out.put(part(partsTable, kZeroLead)); break;
				case opDigitPad: out.put(part(partsTable, kLeadPlacer)); break;
				case opDecimal: out.put(part(partsTable, kDecimal)); break;
				case opThousands: out.put(part(partsTable, kThousands)); break;
				case opPercent: out.put(part(partsTable, kPercent)); break;
				case opPlus: out.put(part(partsTable, kPlus)); break;
				case opMinus: out.put(part(partsTable, kMinus)); break;
				case opExponentPlus: out.put(mark, exponentText(partsTable->pePlus, mark)); break;
				case opExponentMinus: out.put(mark, exponentText(partsTable->peMinus, mark)); break;
				case opLiteral:
				{
					// a run of literals is written as one quoted string
					out.put(part(partsTable, kLeftQuote));
					while (i + 1 < sections[k].len)
					{
						out.put(sections[k].ops[i + 1]);
						if (i + 2 < sections[k].len && sections[k].ops[i + 2] == opLiteral)
							i += 2;
						else
							break;
					}
					i++;
					out.put(part(partsTable, kRightQuote));
					break;
				}
				default: return fBadFormat;
			}
		}
	}
	if (out.overflow)
		return fFormatOverflow;
	out.copyTo(outString);
	if (positions)
		for (int k = 0; k < 3; k++)
			positions[k] = starts[k];
	return fFormatOK;
}

extern "C" FormatStatus ExtendedToString(const extended80* x, const NumFormatStringRec* myCanonical, const NumberParts* partsTable,
	Str255 outString)
{
	Section sections[3];
	int count;

	if (outString)
		outString[0] = 0;
	if (!partsTable)
		return fBadPartsTable;
	if (!x || !outString || !sectionsOf(myCanonical, sections, &count))
		return fBadFormat;

	long double value;
	x80told(x, &value);
	if (isnan(value))
		return fFormStrIsNAN;
	if (isinf(value))
		return fFormatOverflow;

	Out out;
	int index = 0;
	if (value < 0 && count > 1 && sections[1].len > 0)
		index = 1;
	else if (value == 0 && count > 2)
		index = 2;
	else if (value < 0)
		out.put(part(partsTable, kMinus));

	FormatStatus status = formatSection(sections[index], fabsl(value), partsTable, out);
	if (status == fFormatOK)
		out.copyTo(outString);
	return status;
}

extern "C" FormatStatus StringToExtended(ConstStr255Param source, const NumFormatStringRec* myCanonical, const NumberParts* partsTable,
	extended80* x)
{
	Section sections[3];
	int count;

	if (!partsTable)
		return fBadPartsTable;
	if (!source || !x || !sectionsOf(myCanonical, sections, &count))
		return fBadFormat;

	const unsigned char* text = source + 1;
	size_t len = source[0];
	long double value = 0;

	// the zero and negative portions first: they are the more specific ones
	for (int k = count - 1; k >= 0; k--)
		if (sections[k].len > 0 && parseSection(sections[k], text, len, partsTable, &value))
		{
			if (k == 1)
				value = -value;
			ldtox80(&value, x);
			return fFormatOK;
		}

	// a best guess from the sign, the digits and the decimal point
	char number[280];
	size_t n = 0, digits = 0;
	bool point = false, negative = false;

	for (size_t i = 0; i < len; i++)
	{
		unsigned char c = text[i];

		if (c >= '0' && c <= '9')
			number[n++] = c, digits++;
		else if (c == part(partsTable, kDecimal))
		{
			if (point)
				return fExtraDecimal;
			number[n++] = '.';
			point = true;
		}
		else if (c == part(partsTable, kMinus) && digits == 0)
			negative = true;
	}
	if (digits == 0)
		return fSpuriousChars;
	number[n] = 0;
	sscanf(number, "%Lf", &value);
	if (negative)
		value = -value;
	ldtox80(&value, x);
	return fBestGuess;
}

