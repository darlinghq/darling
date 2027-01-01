/*
 * hw.product (also CTL_HW.HW_PRODUCT) is the model identifier that hw.model gives, and hw.target exists. On an Intel Mac
 * hw.target is empty and hw.targettype is "Mac". The same results on macOS 26.7.3. Prints PASS and exits 0.
 *
 * Copyright (C) 2026 Lubos Dolezel
 */
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/sysctl.h>

static int failures;

static void check(int good, const char *what)
{
	if (!good)
	{
		failures++;
		printf("FAIL: %s\n", what);
	}
}

int main(void)
{
	char model[128] = "", product[128] = "", target[128] = "x", type[128] = "";
	size_t modelLen = sizeof(model), len = sizeof(product);
	int mib[2] = { CTL_HW, 27 /* HW_PRODUCT */ };

	check(sysctlbyname("hw.model", model, &modelLen, NULL, 0) == 0 && model[0] != '\0', "hw.model");
	check(sysctlbyname("hw.product", product, &len, NULL, 0) == 0 && strcmp(product, model) == 0 && len == modelLen, "hw.product");
	memset(product, 0, sizeof(product));
	len = sizeof(product);
	check(sysctl(mib, 2, product, &len, NULL, 0) == 0 && strcmp(product, model) == 0, "HW_PRODUCT");
	len = 0;
	check(sysctlbyname("hw.product", NULL, &len, NULL, 0) == 0 && len == modelLen, "the size of hw.product");
	len = 2;
	check(sysctlbyname("hw.product", product, &len, NULL, 0) == -1 && errno == ENOMEM, "hw.product in a short buffer");
	len = sizeof(target);
	check(sysctlbyname("hw.target", target, &len, NULL, 0) == 0, "hw.target");
#if defined(__i386__) || defined(__x86_64__)
	check(target[0] == '\0' && len == 1, "hw.target being empty");
	len = sizeof(type);
	check(sysctlbyname("hw.targettype", type, &len, NULL, 0) == 0 && strcmp(type, "Mac") == 0, "hw.targettype");
#endif
	printf(failures ? "FAIL\n" : "PASS\n");
	return failures != 0;
}
