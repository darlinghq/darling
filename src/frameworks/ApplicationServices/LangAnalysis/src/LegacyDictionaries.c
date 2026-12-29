/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include <LangAnalysis/LanguageAnalysis.h>
#include <CarbonCore/MacErrors.h>

// Darling has no dictionary access methods or analysis environments.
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
    return fileRef ? dcmNotDictionaryErr : dcmParamErr;
}

OSStatus DCMGetDictionaryIDFromFile(const FSSpec *fileRef, DCMDictionaryID *dictionaryID)
{
    return fileRef && dictionaryID ? dcmNotDictionaryErr : dcmParamErr;
}

OSStatus LAOpenDictionary(LAEnvironmentRef environ, const FSSpec *dictionary)
{
    return dictionary ? laEnvironmentNotFoundErr : paramErr;
}

OSStatus LACloseDictionary(LAEnvironmentRef environ, const FSSpec *dictionary)
{
    return dictionary ? laEnvironmentNotFoundErr : paramErr;
}

OSStatus LAListAvailableDictionaries(LAEnvironmentRef environ, ItemCount maxCount,
        ItemCount *actualCount, FSSpec dictionaryList[], Boolean opened[])
{
    if (!actualCount || (maxCount && !dictionaryList))
        return paramErr;
    return laEnvironmentNotFoundErr;
}

OSStatus LAAddNewWord(LAEnvironmentRef environ, const FSSpec *dictionary, const AEDesc *dataList)
{
    return dictionary && dataList ? laEnvironmentNotFoundErr : paramErr;
}
#endif
