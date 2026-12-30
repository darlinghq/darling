/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _LangAnalysis_LanguageAnalysis_H_
#define _LangAnalysis_LanguageAnalysis_H_

#include <LangAnalysis/Dictionary.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueLAEnvironmentRef *LAEnvironmentRef;

OSStatus LAOpenDictionary(LAEnvironmentRef environ, const FSSpec *dictionary);
OSStatus LACloseDictionary(LAEnvironmentRef environ, const FSSpec *dictionary);
OSStatus LAListAvailableDictionaries(LAEnvironmentRef environ, ItemCount maxCount, ItemCount *actualCount, FSSpec dictionaryList[], Boolean opened[]);
OSStatus LAAddNewWord(LAEnvironmentRef environ, const FSSpec *dictionary, const AEDesc *dataList);

#ifdef __cplusplus
}
#endif
#endif
#endif
