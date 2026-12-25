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

/*
 The Apple event codes of the AppleScript language: its suites, events,
 classes, properties, record and parameter keys and considerations.
 Sources: Apple's Open Scripting Architecture Reference (2007,
 https://leopard-adc.pepas.com/documentation/Carbon/Reference/Open_Scripti_Architecture/)
 and Inside Macintosh: Interapplication Communication, chapter 10 (1993,
 https://developer.apple.com/library/archive/documentation/mac/IAC/IAC-422.html).
*/

#ifndef __OPENSCRIPTING_ASREGISTRY_H__
#define __OPENSCRIPTING_ASREGISTRY_H__

#include <CoreServices/CoreServices.h>

#ifdef __cplusplus
extern "C" {
#endif

// keys of Apple events and records
enum {
	keyAETarget                = 'targ',
	keySubjectAttr             = 'subj',
	keyASReturning             = 'Krtn',
	kASAppleScriptSuite        = 'ascr',
	kASScriptEditorSuite       = 'ToyS',
	kASTypeNamesSuite          = 'tpnm',
	typeAETE                   = 'aete',
	typeAEUT                   = 'aeut',
	kGetAETE                   = 'gdte',
	kGetAEUT                   = 'gdut',
	kUpdateAETE                = 'udte',
	kUpdateAEUT                = 'udut',
	kCleanUpAEUT               = 'cdut',
	kASComment                 = 'cmnt',
	kASLaunchEvent             = 'noop',
	keyScszResource            = 'scsz',
	typeScszResource           = 'scsz',
	kASSubroutineEvent         = 'psbr',
	keyASSubroutineName        = 'snam',
	kASPrepositionalSubroutine = 'psbr',
	keyASPositionalArgs        = 'parg',
	keyAppHandledCoercion      = 'idas',
	kASStartLogEvent           = 'log1',
	kASStopLogEvent            = 'log0',
	kASCommentEvent            = 'cmnt',
};

// operators
enum {
	kASConcatenate = 'ccat',
	kASQuotient    = 'div ',
	kASRemainder   = 'mod ',
	kASNegate      = 'neg ',
	kASComesBefore = 'cbfr',
	kASComesAfter  = 'cafr',
};

// considerations ("considering" and "ignoring")
enum {
	kAECase            = 'case',
	kAEDiacritic       = 'diac',
	kAEWhiteSpace      = 'whit',
	kAEHyphens         = 'hyph',
	kAEExpansion       = 'expa',
	kAEPunctuation     = 'punc',
	kAEZenkakuHankaku  = 'zkhk',
	kAESmallKana       = 'skna',
	kAEKataHiragana    = 'hika',
	kASConsiderReplies = 'rmte',
	kASNumericStrings  = 'nume',
	enumConsiderations = 'cons',
};

// the considerations of an event as one bit mask: consider bits in the low word,
// ignore bits in the high word
enum {
	kAECaseConsiderMask            = 0x00000001,
	kAEDiacriticConsiderMask       = 0x00000002,
	kAEWhiteSpaceConsiderMask      = 0x00000004,
	kAEHyphensConsiderMask         = 0x00000008,
	kAEExpansionConsiderMask       = 0x00000010,
	kAEPunctuationConsiderMask     = 0x00000020,
	kASConsiderRepliesConsiderMask = 0x00000040,
	kASNumericStringsConsiderMask  = 0x00000080,
	kAECaseIgnoreMask              = 0x00010000,
	kAEDiacriticIgnoreMask         = 0x00020000,
	kAEWhiteSpaceIgnoreMask        = 0x00040000,
	kAEHyphensIgnoreMask           = 0x00080000,
	kAEExpansionIgnoreMask         = 0x00100000,
	kAEPunctuationIgnoreMask       = 0x00200000,
	kASConsiderRepliesIgnoreMask   = 0x00400000,
	kASNumericStringsIgnoreMask    = 0x00800000,
	enumConsidsAndIgnores          = 'csig',
};

// classes
enum {
	cCoercion                 = 'coec',
	cCoerceUpperCase          = 'txup',
	cCoerceLowerCase          = 'txlo',
	cCoerceRemoveDiacriticals = 'txdc',
	cCoerceRemovePunctuation  = 'txpc',
	cCoerceRemoveHyphens      = 'txhy',
	cCoerceOneByteToTwoByte   = 'txex',
	cCoerceRemoveWhiteSpace   = 'txws',
	cCoerceSmallKana          = 'txsk',
	cCoerceZenkakuhankaku     = 'txze',
	cCoerceKataHiragana       = 'txkh',
	cZone                     = 'zone',
	cMachine                  = 'mach',
	cAddress                  = 'addr',
	cRunningAddress           = 'radd',
	cStorage                  = 'stor',
	cJanuary                  = 'jan ',
	cFebruary                 = 'feb ',
	cMarch                    = 'mar ',
	cApril                    = 'apr ',
	cMay                      = 'may ',
	cJune                     = 'jun ',
	cJuly                     = 'jul ',
	cAugust                   = 'aug ',
	cSeptember                = 'sep ',
	cOctober                  = 'oct ',
	cNovember                 = 'nov ',
	cDecember                 = 'dec ',
	cSunday                   = 'sun ',
	cMonday                   = 'mon ',
	cTuesday                  = 'tue ',
	cWednesday                = 'wed ',
	cThursday                 = 'thu ',
	cFriday                   = 'fri ',
	cSaturday                 = 'sat ',
	pASIt                     = 'it  ',
	pASMe                     = 'me  ',
	pASResult                 = 'rslt',
	pASSpace                  = 'spac',
	pASReturn                 = 'ret ',
	pASTab                    = 'tab ',
	pASPi                     = 'pi  ',
	pASParent                 = 'pare',
	kASInitializeEventCode    = 'init',
	pASPrintLength            = 'prln',
	pASPrintDepth             = 'prdp',
	pASTopLevelScript         = 'ascr',
	cClosure                  = 'clsr',
	cRawData                  = 'rdat',
	cNumber                   = 'nmbr',
	cSeconds                  = 'scnd',
	cScript                   = 'scpt',
	cListElement              = 'celm',
	cVector                   = 'vect',
	cLinkedList               = 'llst',
	cProcedure                = 'proc',
	cHandler                  = 'hand',
	cHandleBreakpoint         = 'brak',
	cSymbol                   = 'symb',
	cKeyIdentifier            = 'kyid',
	cEventIdentifier          = 'evnt',
	cUserIdentifier           = 'uid ',
	cPreposition              = 'prep',
	cUndefined                = 'undf',
	cListOrRecord             = 'lr  ',
	cListOrString             = 'ls  ',
	cListRecordOrString       = 'lrs ',
	cNumberOrString           = 'ns  ',
	cNumberOrDateTime         = 'nd  ',
	cNumberDateTimeOrString   = 'nds ',
	cAliasOrString            = 'sf  ',
	cMissingValue             = 'msng',
	pASWeekday                = 'wkdy',
	pASMonth                  = 'mnth',
	pASDay                    = 'day ',
	pASYear                   = 'year',
	pASTime                   = 'time',
	pASDateString             = 'dstr',
	pASTimeString             = 'tstr',
	pASSeconds                = 'secs',
	pASMinutes                = 'min ',
	pASHours                  = 'hour',
	pASDays                   = 'days',
	pASWeeks                  = 'week',
	pASQuote                  = 'quot',
	pInherits                 = 'c@#^',
	pLength                   = 'leng',
	pReverse                  = 'rvse',
	pRest                     = 'rest',
	pProperties               = 'pALL',
	pLangCode                 = 'plcd',
	pScriptCode               = 'pscd',
	cWritingCodeInfo          = 'citl',
	formUserPropertyID        = 'usrp',
	kASMagicTellEvent         = 'tell',
	kASMagicEndTellEvent      = 'tend',
	kASErrorEventCode         = 'err ',
	kASCurrentApplication     = 'cura',
	typeSound                 = 'snd ',
	enumBooleanValues         = 'boov',
	enumMiscValues            = 'misc',
	keyAEErrorObject          = 'erob',
};

// keys of the parameters of AppleScript subroutines
enum {
	keyASArg                  = 'arg ',
	keyASUserRecordFields     = 'usrf',
	keyASPrepositionAt        = 'at  ',
	keyASPrepositionIn        = 'in  ',
	keyASPrepositionFrom      = 'from',
	keyASPrepositionFor       = 'for ',
	keyASPrepositionTo        = 'to  ',
	keyASPrepositionThru      = 'thru',
	keyASPrepositionThrough   = 'thgh',
	keyASPrepositionBy        = 'by  ',
	keyASPrepositionOn        = 'on  ',
	keyASPrepositionInto      = 'into',
	keyASPrepositionOnto      = 'onto',
	keyASPrepositionBetween   = 'btwn',
	keyASPrepositionAgainst   = 'agst',
	keyASPrepositionOutOf     = 'outo',
	keyASPrepositionInsteadOf = 'isto',
	keyASPrepositionAsideFrom = 'asdf',
	keyASPrepositionAround    = 'arnd',
	keyASPrepositionBeside    = 'bsid',
	keyASPrepositionBeneath   = 'bnth',
	keyASPrepositionUnder     = 'undr',
	keyASPrepositionOver      = 'over',
	keyASPrepositionAbove     = 'abve',
	keyASPrepositionBelow     = 'belw',
	keyASPrepositionApartFrom = 'aprt',
	keyASPrepositionGiven     = 'givn',
	keyASPrepositionWith      = 'with',
	keyASPrepositionWithout   = 'wout',
	keyASPrepositionAbout     = 'abou',
	keyASPrepositionSince     = 'snce',
	keyASPrepositionUntil     = 'till',
};

#ifdef __cplusplus
}
#endif

#endif
