/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#import <Calculate/CalculateObjC.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>
#include <dlfcn.h>
#import "calculate_surface_expected.h"
#import "calculate_surface_properties.h"

static int failures = 0;

#define FAIL(...) do { printf("FAIL: " __VA_ARGS__); printf("\n"); failures++; } while (0)
#define CHECK(cond) do { if (!(cond)) FAIL("line %d: %s", __LINE__, #cond); } while (0)

// The tables come from an arm64 probe: BOOL is spelled B there and offsets are arm64 offsets. Substitute the
// local BOOL encoding and, off arm64, drop offsets (digits outside array brackets). With stopAtComma only the
// property type (the part before the first attribute) is adapted.
static char *adapt(const char *enc, BOOL stopAtComma) {
    char *out = malloc(strlen(enc) + 1), *o = out;
    BOOL quoted = NO;
    int depth = 0;
    for (const char *c = enc; *c; c++) {
        if (*c == '"') quoted = !quoted;
        if (!quoted) {
            if (*c == ',' && stopAtComma) { strcpy(o, c); return out; }
            if (*c == '[') depth++;
            if (*c == ']') depth--;
            if (*c == 'B') { *o++ = @encode(BOOL)[0]; continue; }
#ifndef __arm64__
            if (*c >= '0' && *c <= '9' && depth == 0) continue;
#endif
        }
        *o++ = *c;
    }
    *o = 0;
    return out;
}

static BOOL sameEncoding(const char *actual, const char *expected, BOOL stopAtComma) {
    char *want = adapt(expected, stopAtComma);
    BOOL same;
#ifdef __arm64__
    same = !strcmp(actual, want);
#else
    char *have = adapt(actual, stopAtComma);
    same = !strcmp(have, want);
    free(have);
#endif
    free(want);
    return same;
}

static void checkKeys(void) {
    for (size_t i = 0; i < sizeof kExpectedKeys / sizeof *kExpectedKeys; i++) {
        NSString *__unsafe_unretained *symbol = (NSString *__unsafe_unretained *)dlsym(RTLD_DEFAULT, kExpectedKeys[i].name);
        if (!symbol || !*symbol) { FAIL("constant %s missing", kExpectedKeys[i].name); continue; }
        if (![*symbol isEqualToString:@(kExpectedKeys[i].value)]) FAIL("constant %s has value %s", kExpectedKeys[i].name, [*symbol UTF8String]);
    }
}

static void checkClasses(void) {
    for (size_t i = 0; i < sizeof kExpectedClasses / sizeof *kExpectedClasses; i++) {
        Class cls = objc_getClass(kExpectedClasses[i].name);
        if (!cls) { FAIL("class %s missing", kExpectedClasses[i].name); continue; }
        Class parent = class_getSuperclass(cls);
        if (!parent || strcmp(class_getName(parent), kExpectedClasses[i].super)) FAIL("class %s has wrong superclass", kExpectedClasses[i].name);
    }
    CHECK(class_conformsToProtocol(objc_getClass("CalculateCurrencyCache"), @protocol(NSXMLParserDelegate)));
}

// Ivars must appear in the probe's order, with the probe's type encodings.
static void checkIvars(void) {
    for (size_t i = 0; i < sizeof kExpectedClasses / sizeof *kExpectedClasses; i++) {
        Class cls = objc_getClass(kExpectedClasses[i].name);
        if (!cls) continue;
        unsigned count = 0;
        Ivar *list = class_copyIvarList(cls, &count);
        unsigned at = 0;
        for (size_t j = 0; j < sizeof kExpectedIvars / sizeof *kExpectedIvars; j++) {
            if (strcmp(kExpectedIvars[j].cls, kExpectedClasses[i].name)) continue;
            if (at >= count || strcmp(ivar_getName(list[at]), kExpectedIvars[j].name)) {
                FAIL("%s ivar %u is not %s", kExpectedClasses[i].name, at, kExpectedIvars[j].name);
            } else if (!sameEncoding(ivar_getTypeEncoding(list[at]), kExpectedIvars[j].type, NO)) {
                FAIL("%s.%s encoding %s, expected %s", kExpectedClasses[i].name, kExpectedIvars[j].name, ivar_getTypeEncoding(list[at]), kExpectedIvars[j].type);
            }
            at++;
        }
        if (at != count) FAIL("%s has %u ivars, expected %u", kExpectedClasses[i].name, count, at);
        free(list);
    }
}

// Looked up in the class's own method list: class_getInstanceMethod would also find inherited NSObject methods.
static void checkMethods(void) {
    for (size_t i = 0; i < sizeof kExpectedMethods / sizeof *kExpectedMethods; i++) {
        Class cls = objc_getClass(kExpectedMethods[i].cls);
        const char *want = kExpectedMethods[i].sel;
        unsigned count = 0;
        Method *list = cls ? class_copyMethodList(kExpectedMethods[i].kind == '+' ? object_getClass(cls) : cls, &count) : NULL;
        Method found = NULL;
        for (unsigned j = 0; j < count && !found; j++) {
            if (!strcmp(sel_getName(method_getName(list[j])), want)) found = list[j];
        }
        if (!found) FAIL("%c[%s %s] not implemented by the class itself", kExpectedMethods[i].kind, kExpectedMethods[i].cls, want);
        else if (!sameEncoding(method_getTypeEncoding(found), kExpectedMethods[i].type, NO)) {
            FAIL("%c[%s %s] encoding %s, expected %s", kExpectedMethods[i].kind, kExpectedMethods[i].cls, want,
                 method_getTypeEncoding(found), kExpectedMethods[i].type);
        }
        free(list);
    }
}

static void checkProperties(void) {
    for (size_t i = 0; i < sizeof kExpectedClasses / sizeof *kExpectedClasses; i++) {
        Class cls = objc_getClass(kExpectedClasses[i].name);
        if (!cls) continue;
        unsigned count = 0, expected = 0;
        objc_property_t *list = class_copyPropertyList(cls, &count);
        for (size_t j = 0; j < sizeof kExpectedProperties / sizeof *kExpectedProperties; j++) {
            if (strcmp(kExpectedProperties[j].cls, kExpectedClasses[i].name)) continue;
            expected++;
            objc_property_t property = NULL;
            for (unsigned k = 0; k < count && !property; k++) {
                if (!strcmp(property_getName(list[k]), kExpectedProperties[j].name)) property = list[k];
            }
            if (!property) FAIL("%s property %s missing", kExpectedClasses[i].name, kExpectedProperties[j].name);
            else if (!sameEncoding(property_getAttributes(property), kExpectedProperties[j].attributes, YES)) {
                FAIL("%s.%s attributes %s, expected %s", kExpectedClasses[i].name, kExpectedProperties[j].name,
                     property_getAttributes(property), kExpectedProperties[j].attributes);
            }
        }
        if (count != expected) FAIL("%s has %u properties, expected %u", kExpectedClasses[i].name, count, expected);
        free(list);
    }
}

static void checkRoundTrip(void) {
    NSLocale *en = [NSLocale localeWithLocaleIdentifier:@"en_US"];
    CalculateResult *result = [[CalculateResult alloc] initWithDouble:3.5];
    result.locales = @[ en ];
    CHECK(result.resultTree && result.resultTree->value == 3.5);
    CHECK([result.formattedResult isEqualToString:@"3.5"]);
    CHECK(!result.isNaN);
    CalculateResult *nanResult = [[CalculateResult alloc] init];
    [nanResult _setExpression:@"sqrt(-1)"];
    CHECK(nanResult.isNaN);
    CHECK([[[CalculateResult alloc] initWithDouble:NAN] isNaN]);

    CalculateResult *larger = [[CalculateResult alloc] initWithDouble:7];
    CHECK([result compare:larger] == NSOrderedAscending);
    CHECK([larger compare:result] == NSOrderedDescending);
    CHECK([result isEqual:[[CalculateResult alloc] initWithDouble:3.5]]);
    CHECK(![result isEqual:larger]);

    CalculateResult *expr = [[CalculateResult alloc] init];
    [expr _setExpression:@"2+3*4"];
    expr.locales = @[ en ];
    CHECK([expr.expression isEqualToString:@"2+3*4"]);
    CHECK([expr.formattedResult isEqualToString:@"14"]);

    expr.minimumFractionDigits = 2;
    expr.synchronous = YES;
    expr.matchLocale = YES;
    expr.singleUnitID = 9;
    CHECK(expr.minimumFractionDigits == 2 && expr.synchronous && expr.matchLocale && expr.singleUnitID == 9);
    CHECK(!expr.isTrivial && !expr.isPartialExpression && !expr.hasStaleCurrencyData);

    NSMutableDictionary *vars = [NSMutableDictionary dictionary];
    TreeObject tree = { .value = 1 };
    CalculateUnitFormats formats = { .formats = { 5 } };
    CalculateResult *built = [CalculateResult resultWithResultTree:&tree parseTree:NULL locales:@[ en ] numberFormatter:nil unitsInfo:nil
        unitType:4 unitExponent:2 expression:@"x" isTrivial:YES isPartialExpression:YES variableLookups:vars variableResultTrees:NULL
        variableResultTreesCount:3 resolvedUnitFormats:formats forceResult:NO assumeDegrees:YES localizeUnit:YES unitFormat:6 matchLocale:YES
        numberingSystem:nil autoScientificNotation:YES scientificNotationFormat:8 flexibleFractionDigits:YES isSimpleVerticalMath:YES
        minimumFractionDigits:1 hasStaleCurrencyData:YES];
    CHECK(built.resultTree == &tree && built.unitType == 4 && built.unitExponent == 2 && built.isTrivial && built.isPartialExpression);
    CHECK(built.variableLookups == vars && built.variableResultTreesCount == 3 && built.resolvedUnitFormats.formats[0] == 5);
    CHECK(built.assumeDegrees && built.localizeUnit && built.unitFormat == 6 && built.matchLocale && built.autoScientificNotation);
    CHECK(built.scientificNotationFormat == 8 && built.flexibleFractionDigits && built.isSimpleVerticalMath);
    CHECK(built.minimumFractionDigits == 1 && built.hasStaleCurrencyData);

    CalculateTerm *empty = [CalculateTerm termWithValue:nil units:@[] result:nil];
    CHECK([empty compare:[CalculateTerm termWithValue:@1 units:@[] result:nil]] == NSOrderedAscending);
    CHECK([empty compare:empty] == NSOrderedSame);
    TreeObject borrowed = { .value = 2 };
    CalculateResult *swapped = [[CalculateResult alloc] initWithDouble:1];
    swapped.resultTree = &borrowed;
    CHECK(swapped.resultTree == &borrowed);
    swapped = nil; // dealloc must free only the tree it allocated, not the caller's
    CalculateTerm *term = [CalculateTerm termWithValue:@12 units:@[] result:result];
    CHECK([term.value isEqual:@12] && term.result == result && [term.formattedValue isEqualToString:@"12"]);
    CHECK([term isEqual:[CalculateTerm termWithValue:@12 units:@[] result:nil]]);

    CalculateUnitCollection *collection = [CalculateUnitCollection collectionWithLocales:@[ en ]];
    CHECK([collection.locales isEqual:@[ en ]] && collection.categories.count == 0);
    CHECK([CalculateCurrencyCache shared] == [CalculateCurrencyCache shared]);
}

int main(void) {
    @autoreleasepool {
        checkKeys();
        checkClasses();
        checkIvars();
        checkMethods();
        checkProperties();
        checkRoundTrip();
    }
    if (failures) { printf("%d failure(s)\n", failures); return 1; }
    printf("PASS: calculate-objc-surface\n");
    return 0;
}
