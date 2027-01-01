/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <LangAnalysis/LanguageAnalysis.h>
#include <CarbonCore/MacErrors.h>

// Darling has no dictionary access methods or analysis environments. Mac OS X 10.14.4 refuses a NULL
// analysis environment with paramErr.
OSStatus DCMNewDictionary(DCMAccessMethodID accessMethodID, const FSSpec *newDictionaryFile,
        ScriptCode scriptTag, const AEDesc *listOfFieldInfoRecords, Boolean invisible,
        ItemCount recordCapacity, DCMDictionaryID *newDictionary)
{
    if (!newDictionaryFile || !newDictionary)
        return dcmParamErr;
    return dcmNoAccessMethodErr;
}

OSStatus DCMDeriveNewDictionary(DCMDictionaryID srcDictionary, const FSSpec *newDictionaryFile,
        ScriptCode scriptTag, Boolean invisible, ItemCount recordCapacity, DCMDictionaryID *newDictionary)
{
    if (!newDictionaryFile || !newDictionary)
        return dcmParamErr;
    return dcmNotDictionaryErr;
}

OSStatus DCMRegisterDictionaryFile(const FSSpec *dictionaryFile, DCMDictionaryID *dictionaryID)
{
    if (!dictionaryFile || !dictionaryID)
        return dcmParamErr;
    FSRef reference;
    OSErr error = FSpMakeFSRef(dictionaryFile, &reference);
    return error ? error : dcmNotDictionaryErr;
}

OSStatus DCMGetFileFromDictionaryID(DCMDictionaryID dictionaryID, FSSpec *fileRef)
{
    if (!fileRef)
        return dcmParamErr;
    // Mac OS X 10.14.4 answers for a NULL dictionary that it is not open.
    return dictionaryID ? dcmNotDictionaryErr : dcmDictionaryNotOpenErr;
}

OSStatus DCMGetDictionaryIDFromFile(const FSSpec *fileRef, DCMDictionaryID *dictionaryID)
{
    return fileRef && dictionaryID ? dcmNotDictionaryErr : dcmParamErr;
}

OSStatus LAOpenDictionary(LAEnvironmentRef environ, const FSSpec *dictionary)
{
    return environ && dictionary ? laEnvironmentNotFoundErr : paramErr;
}

OSStatus LACloseDictionary(LAEnvironmentRef environ, const FSSpec *dictionary)
{
    return environ && dictionary ? laEnvironmentNotFoundErr : paramErr;
}

OSStatus LAListAvailableDictionaries(LAEnvironmentRef environ, ItemCount maxCount,
        ItemCount *actualCount, FSSpec dictionaryList[], Boolean opened[])
{
    if (!environ || !actualCount || (maxCount && !dictionaryList))
        return paramErr;
    return laEnvironmentNotFoundErr;
}

OSStatus LAAddNewWord(LAEnvironmentRef environ, const FSSpec *dictionary, const AEDesc *dataList)
{
    return environ && dictionary && dataList ? laEnvironmentNotFoundErr : paramErr;
}
#endif
