// CFLAGS: -Isrc/private-frameworks/ExchangeWebServices/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework ExchangeWebServices -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* Checks the one constant of the ExchangeWebServices stub, and that this library provides it. */

#import <ExchangeWebServices/ExchangeWebServices.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
	@autoreleasepool {
		static const char tail[] = "/ExchangeWebServices.framework/Versions/A/ExchangeWebServices";
		Dl_info di;
		if (!dladdr(&EWSExchangeWebServicesErrorDomain, &di) || !di.dli_fname || strlen(di.dli_fname) < sizeof(tail) - 1 ||
		    strcmp(di.dli_fname + strlen(di.dli_fname) - (sizeof(tail) - 1), tail) != 0) {
			fprintf(stderr, "FAIL owner\n");
			return 1;
		}
		if (![EWSExchangeWebServicesErrorDomain isEqualToString:@"EWSExchangeWebServicesErrorDomain"]) {
			fprintf(stderr, "FAIL value\n");
			return 1;
		}
		printf("PASS: exchangewebservices_test\n");
		return 0;
	}
}
