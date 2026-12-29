// WebKit's deprecated WKPreferencesSetRestrictedHTTPResponseAccess does nothing, whatever it gets.
#include <stdbool.h>
#include <stdio.h>

void WKPreferencesSetRestrictedHTTPResponseAccess(const void *preferences, bool enabled);

int main(void)
{
	WKPreferencesSetRestrictedHTTPResponseAccess(NULL, true);
	WKPreferencesSetRestrictedHTTPResponseAccess(NULL, false);
	puts("PASS");
	return 0;
}
