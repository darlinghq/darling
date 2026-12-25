// Guest test (i386): the universal procedure pointers of the QuickDraw bottlenecks call the routine they were made
// from (QuickDraw reference).
//
// Build: clang -arch i386 quickdraw_bottleneck_upps.c -framework ApplicationServices
#include <ApplicationServices/ApplicationServices.h>
#include <stdio.h>

static int called;
static int failures;

static void text(short n, const void *buf, Point numer, Point denom) { called += n == 3; }
static void rrect(GrafVerb v, const Rect *r, short w, short h) { called += w == 4 && h == 5; }
static void oval(GrafVerb v, const Rect *r) { called += v == 1; }
static void arc(GrafVerb v, const Rect *r, short s, short a) { called += s == 10 && a == 20; }
static void comment(short kind, short size, Handle h) { called += kind == 7; }
static void put(const void *p, short n) { called += n == 2; }

static void report(const char *name)
{
    printf("%s: %s\n", called == 1 ? "PASS" : "FAIL", name);
    failures += called != 1;
    called = 0;
}

int main(void)
{
    Rect r = { 0, 0, 1, 1 };
    Point p = { 1, 1 };
    QDTextUPP t = NewQDTextUPP(text);
    QDRRectUPP rr = NewQDRRectUPP(rrect);
    QDOvalUPP o = NewQDOvalUPP(oval);
    QDArcUPP a = NewQDArcUPP(arc);
    QDCommentUPP c = NewQDCommentUPP(comment);
    QDPutPicUPP pp = NewQDPutPicUPP(put);

    InvokeQDTextUPP(3, "abc", p, p, t); report("text");
    InvokeQDRRectUPP(1, &r, 4, 5, rr); report("round rectangle");
    InvokeQDOvalUPP(1, &r, o); report("oval");
    InvokeQDArcUPP(1, &r, 10, 20, a); report("arc");
    InvokeQDCommentUPP(7, 0, NULL, c); report("comment");
    InvokeQDPutPicUPP("ab", 2, pp); report("put picture data");

    DisposeQDTextUPP(t);
    DisposeQDRRectUPP(rr);
    DisposeQDOvalUPP(o);
    DisposeQDArcUPP(a);
    DisposeQDCommentUPP(c);
    DisposeQDPutPicUPP(pp);
    return failures != 0;
}
