// The TWAIN Data Source Manager: session states, condition codes for calls out of order, and source
// enumeration. Passes with no data source installed, and also opens and closes the first one if there is one.
// cc -arch i386 twain_dsm.c -framework TWAIN -framework CoreServices -o twain_dsm

#include <TWAIN/TWAIN.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

_Static_assert(sizeof(TW_IDENTITY) == 156, "TW_IDENTITY has 68K alignment");
_Static_assert(offsetof(TW_IDENTITY, SupportedGroups) == 50, "TW_IDENTITY has 68K alignment");
_Static_assert(offsetof(TW_ENUMERATION, ItemList) == 14, "TW_ENUMERATION has 68K alignment");
_Static_assert(offsetof(TW_ONEVALUE, Item) == 2, "TW_ONEVALUE has 68K alignment");

static int failures;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            printf("FAIL: line %d: %s\n", __LINE__, #condition); \
            failures++; \
        } \
    } while (0)

static TW_IDENTITY app;

static TW_UINT16 manager(TW_UINT16 dat, TW_UINT16 msg, void *data)
{
    return DSM_Entry(&app, NULL, DG_CONTROL, dat, msg, (TW_MEMREF)data);
}

static TW_UINT16 conditionOf(TW_IDENTITY *destination)
{
    TW_STATUS status = { 0xffff, 0 };
    CHECK(DSM_Entry(&app, destination, DG_CONTROL, DAT_STATUS, MSG_GET, (TW_MEMREF)&status) == TWRC_SUCCESS);
    return status.ConditionCode;
}

int main(void)
{
    TW_IDENTITY identity;
    memset(&app, 0, sizeof(app));
    memset(&identity, 0, sizeof(identity));
    app.ProtocolMajor = TWON_PROTOCOLMAJOR;
    app.ProtocolMinor = TWON_PROTOCOLMINOR;
    app.SupportedGroups = DG_CONTROL | DG_IMAGE;
    memcpy(app.ProductName, "\011twain_dsm", 10);

    // State 2: only MSG_OPENDSM and DAT_STATUS are valid.
    CHECK(manager(DAT_IDENTITY, MSG_GETFIRST, &identity) == TWRC_FAILURE);
    CHECK(conditionOf(NULL) == TWCC_SEQERROR);
    CHECK(conditionOf(NULL) == TWCC_SUCCESS);    // reading the status clears it
    CHECK(manager(DAT_PARENT, MSG_CLOSEDSM, NULL) == TWRC_FAILURE);
    CHECK(conditionOf(NULL) == TWCC_SEQERROR);

    CHECK(manager(DAT_PARENT, MSG_OPENDSM, NULL) == TWRC_SUCCESS);
    CHECK(app.Id != 0);
    CHECK(manager(DAT_PARENT, MSG_OPENDSM, NULL) == TWRC_FAILURE);
    CHECK(conditionOf(NULL) == TWCC_SEQERROR);

    // A source that was never opened.
    memset(&identity, 0, sizeof(identity));
    identity.Id = 0x7fffffff;
    TW_UINT32 group = 0;
    CHECK(DSM_Entry(&app, &identity, DG_CONTROL, DAT_XFERGROUP, MSG_GET, (TW_MEMREF)&group) == TWRC_FAILURE);
    CHECK(conditionOf(NULL) == TWCC_BADDEST);
    CHECK(manager(DAT_IDENTITY, MSG_CLOSEDS, &identity) == TWRC_FAILURE);
    CHECK(conditionOf(NULL) == TWCC_SEQERROR);

    memset(&identity, 0, sizeof(identity));
    TW_UINT16 result = manager(DAT_IDENTITY, MSG_GETFIRST, &identity);
    int count = 0;
    if (result == TWRC_SUCCESS) {
        TW_IDENTITY first = identity;
        do {
            printf("source: %.*s\n", identity.ProductName[0], identity.ProductName + 1);
            count++;
        } while (manager(DAT_IDENTITY, MSG_GETNEXT, &identity) == TWRC_SUCCESS);
        CHECK(manager(DAT_IDENTITY, MSG_GETNEXT, &identity) == TWRC_ENDOFLIST);
        CHECK(manager(DAT_IDENTITY, MSG_GETDEFAULT, &identity) == TWRC_SUCCESS);

        // Opening needs a scanner; without one the failure has a condition code.
        identity = first;
        if (manager(DAT_IDENTITY, MSG_OPENDS, &identity) == TWRC_SUCCESS) {
            CHECK(manager(DAT_PARENT, MSG_CLOSEDSM, NULL) == TWRC_FAILURE);
            CHECK(conditionOf(NULL) == TWCC_SEQERROR);
            TW_IMAGEINFO info;
            CHECK(DSM_Entry(&app, &identity, DG_IMAGE, DAT_IMAGEINFO, MSG_GET, (TW_MEMREF)&info) == TWRC_FAILURE);
            CHECK(conditionOf(&identity) == TWCC_SEQERROR);
            TW_PENDINGXFERS pending;
            CHECK(DSM_Entry(&app, &identity, DG_CONTROL, DAT_PENDINGXFERS, MSG_ENDXFER, (TW_MEMREF)&pending)
                == TWRC_FAILURE);
            CHECK(conditionOf(&identity) == TWCC_SEQERROR);
            CHECK(manager(DAT_IDENTITY, MSG_CLOSEDS, &identity) == TWRC_SUCCESS);
        } else {
            CHECK(conditionOf(NULL) != TWCC_SUCCESS);
        }
    } else {
        CHECK(result == TWRC_FAILURE);
        CHECK(conditionOf(NULL) == TWCC_NODS);
        CHECK(manager(DAT_IDENTITY, MSG_GETDEFAULT, &identity) == TWRC_FAILURE);
        CHECK(conditionOf(NULL) == TWCC_NODS);
    }

    CHECK(manager(DAT_PARENT, MSG_CLOSEDSM, NULL) == TWRC_SUCCESS);
    CHECK(manager(DAT_IDENTITY, MSG_GETFIRST, &identity) == TWRC_FAILURE);
    CHECK(conditionOf(NULL) == TWCC_SEQERROR);

    printf("%d source(s), %s\n", count, failures ? "FAILED" : "PASSED");
    return failures != 0;
}
