/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <CarbonCore/Script.h>
#include <cstring>

#if !__LP64__
namespace
{
struct Punctuation {
	UInt8 byte;
	ScriptTokenType type;
};

const Punctuation punctuation[] = {
	{'(', tokenLeftParen}, {')', tokenRightParen}, {'[', tokenLeftBracket}, {']', tokenRightBracket},
	{'{', tokenLeftCurly}, {'}', tokenRightCurly}, {'+', tokenPlus}, {'-', tokenMinus},
	{'*', tokenAsterisk}, {'/', tokenSlash}, {'\\', tokenBackSlash}, {'<', tokenLess}, {'>', tokenGreat},
	{'=', tokenEqual}, {'!', tokenExclam}, {'~', tokenTilde}, {',', tokenComma}, {'.', tokenPeriod},
	{'"', token2Quote}, {'\'', token1Quote}, {';', tokenSemicolon}, {'%', tokenPercent}, {'^', tokenCaret},
	{'_', tokenUnderline}, {'&', tokenAmpersand}, {'@', tokenAtSign}, {'|', tokenBar}, {'?', tokenQuestion},
	{':', tokenColon}, {'#', tokenHash}, {'$', tokenDollar}, {0xCA, tokenNoBreakSpace},
	{0xB9, tokenPi}, {0xC3, tokenRoot}, {0xB7, tokenSigma}, {0xBA, tokenIntegral}, {0xB5, tokenMicro},
	{0xB8, tokenCapPi}, {0xB0, tokenInfinity}, {0xB1, tokenPlusMinus}, {0xD6, tokenDivide}, {0xAD, tokenNotEqual},
	{0xB2, tokenLessEqual1}, {0xB3, tokenGreatEqual1}, {0xD2, tokenLeft2Quote}, {0xD3, tokenRight2Quote},
	{0xD4, tokenLeft1Quote}, {0xD5, tokenRight1Quote}, {0xDC, tokenLeftSingGuillemet}, {0xDD, tokenRightSingGuillemet},
	{0xE4, tokenPerThousand}, {0xC9, tokenEllipsis}, {0xE1, tokenCenterDot}, {0xDA, tokenFraction},
	{0xDB, tokenIntlCurrency}, {0xC7, tokenLeftEnclose}, {0xC8, tokenRightEnclose}
};

ScriptTokenType singleToken(Ptr byte)
{
	switch (*byte)
	{
		case '\r': case '\n': return tokenNewLine;
		case ' ': case '\t': return tokenWhite;
	}
	for (const Punctuation& entry : punctuation)
		if (entry.byte == static_cast<UInt8>(*byte))
			return entry.type;
	UInt16 type = CharacterType(byte, 0, smRoman);
	if ((type & 0x0F00) == smPunctNumber)
		return tokenNumeric;
	UInt16 letter = type & 0x000F;
	if (letter == smCharAscii || letter == smCharEuro)
		return tokenAlpha;
	return tokenUnknown;
}

ScriptTokenType doubleToken(ScriptTokenType first, ScriptTokenType second)
{
	if (second == tokenEqual)
	{
		switch (first)
		{
			case tokenLess: return tokenLessEqual2;
			case tokenGreat: return tokenGreatEqual2;
			case tokenEqual: return token2Equal;
			case tokenExclam: return tokenExclamEqual;
		}
	}
	return first == tokenLess && second == tokenGreat ? (ScriptTokenType) tokenLessGreat : tokenUnknown;
}

long commentLength(Ptr position, Ptr end, const ScriptTokenType* pair)
{
	if (pair[0] <= tokenUnknown || position == end || singleToken(position) != pair[0])
		return 0;
	if (pair[1] == delimPad || pair[1] == tokenEmpty || pair[1] == tokenNil)
		return 1;
	return position + 1 < end && singleToken(position + 1) == pair[1] ? 2 : 0;
}

TokenResults saveToken(TokenBlock& block, ScriptTokenType type, Ptr first, Ptr last)
{
	if (block.tokenCount >= block.tokenLength)
		return tokenOverflow;
	long length = last - first;
	StringPtr string = nullptr;
	if (block.doString)
	{
		if (length > 255 || length >= block.stringLength - block.stringCount)
		{
			// the token without room for its string is counted all the same
			TokenRec token = {type, first, length, nullptr};
			memcpy(block.tokenList + block.tokenCount++ * sizeof(token), &token, sizeof(token));
			return stringOverflow;
		}
		string = reinterpret_cast<StringPtr>(block.stringList + block.stringCount);
		string[0] = length;
		memcpy(string + 1, first, length);
		block.stringCount += length + 1;
	}
	TokenRec token = {type, first, length, string};
	memcpy(block.tokenList + block.tokenCount * sizeof(token), &token, sizeof(token));
	++block.tokenCount;
	return tokenOK;
}

TokenResults scanDelimited(TokenBlock& block, Ptr& position, Ptr end, int which, long opening)
{
	Ptr first = position;
	position += opening;
	if (which < 0)
	{
		// The two literal slots select alternative one-token delimiter pairs.
		ScriptTokenType stop = block.rightDelims[-which - 1];
		if (stop <= tokenUnknown || stop == tokenNil)
			return badDelim;
		// QUIRK: a literal is three tokens, the delimiters and what is between them, and one that does not end is badDelim after
		// its left delimiter. Observed on Mac OS X 10.14.4 (i386, tier 2). Test: carboncore_classic_records.
		TokenResults result = saveToken(block, tokenLeftLit, first, position);
		if (result != tokenOK)
			return result;
		Ptr text = position;
		while (position != end)
		{
			Ptr here = position;
			ScriptTokenType type = singleToken(position++);
			if (type == stop)
			{
				result = saveToken(block, tokenLiteral, text, here);
				return result != tokenOK ? result : saveToken(block, tokenRightLit, here, position);
			}
			if (type == block.escapeCode && position != end)
				++position;
		}
		return badDelim;
	}
	const ScriptTokenType* left = block.leftComment + which;
	const ScriptTokenType* right = block.rightComment + which;
	if (right[0] <= tokenUnknown || right[0] == tokenNil)
		return badDelim;
	long depth = 1;
	while (position != end)
	{
		long length = commentLength(position, end, right);
		if (length)
		{
			position += length;
			if (--depth == 0)
				return saveToken(block, tokenLeftComment, first, position);
		}
		else if (block.doNest && (length = commentLength(position, end, left)) != 0)
		{
			position += length;
			++depth;
		}
		else
			++position;
	}
	if (right[0] == tokenNewLine)
		return saveToken(block, tokenLeftComment, first, position);
	return badEnding;
}

// QUIRK: without a decimal code digits are a number; with one, digits that the decimal mark follows are a real number, which
// takes the mark when more digits come after it. Exponents are not read. Observed on Mac OS X 10.14.4 (i386, tier 2).
// Test: carboncore_classic_records.
Ptr scanNumber(Ptr position, Ptr end, ScriptTokenType decimal, ScriptTokenType& type)
{
	while (position != end && singleToken(position) == tokenNumeric)
		++position;
	if (decimal > tokenUnknown && position != end && singleToken(position) == decimal)
	{
		type = tokenRealNum;
		if (end - position >= 2 && singleToken(position + 1) == tokenNumeric)
		{
			++position;
			while (position != end && singleToken(position) == tokenNumeric)
				++position;
		}
	}
	return position;
}
}

TokenResults IntlTokenize(TokenBlockPtr tokenParam)
{
	if (!tokenParam || tokenParam->sourceLength < 0 || tokenParam->tokenLength < 0 || tokenParam->stringLength < 0
		|| (!tokenParam->source && tokenParam->sourceLength) || (!tokenParam->tokenList && tokenParam->tokenLength)
		|| (tokenParam->doString && !tokenParam->stringList && tokenParam->stringLength))
		return crash;
	TokenBlock& block = *tokenParam;
	if (!block.doAppend)
		block.tokenCount = block.stringCount = 0;
	// tokenLength and tokenCount count records, stringLength and stringCount bytes
	if (block.tokenCount < 0 || block.tokenCount > block.tokenLength)
		return tokenOverflow;
	if (block.doString && (block.stringCount < 0 || block.stringCount > block.stringLength))
		return stringOverflow;
	// The Roman token rules apply whatever itlResource holds: there are no international tables to read. Mac OS X refuses a
	// block without one, but GetIntlResource has no 'itl4' to give here, so none is asked for.
	if (!block.sourceLength)
		return tokenOK;

	Ptr end = block.source + block.sourceLength;
	for (Ptr position = block.source; position != end;)
	{
		Ptr first = position;
		ScriptTokenType type = singleToken(first);
		int delimiter = 0;
		long opening = 0;
		for (int i = 0; i < 2 && !opening; ++i)
		{
			opening = commentLength(first, end, block.leftComment + i * 2);
			delimiter = i * 2;
		}
		for (int i = 0; i < 2 && !opening && type > tokenUnknown && type != tokenNil; ++i)
		{
			if (type == block.leftDelims[i])
			{
				delimiter = -i - 1;
				opening = 1;
			}
		}
		if (opening)
		{
			TokenResults result = scanDelimited(block, position, end, delimiter, opening);
			if (result != tokenOK)
				return result;
			continue;
		}

		++position;
		if (type == tokenNumeric)
			position = scanNumber(position, end, block.decimalCode, type);
		else if (type == tokenAlpha || (block.doAlphanumeric && type == tokenUnderline))
		{
			type = tokenAlpha;
			while (position != end)
			{
				ScriptTokenType next = singleToken(position);
				if (next != tokenAlpha && (!block.doAlphanumeric || (next != tokenNumeric && next != tokenUnderline)))
					break;
				++position;
			}
		}
		else if (type == tokenWhite)
		{
			while (position != end && singleToken(position) == tokenWhite)
				++position;
		}
		else if (position != end)
		{
			ScriptTokenType combined = doubleToken(type, singleToken(position));
			if (combined != tokenUnknown)
			{
				type = combined;
				++position;
			}
		}
		TokenResults result = saveToken(block, type, first, position);
		if (result != tokenOK)
			return result;
	}
	return tokenOK;
}
#endif
