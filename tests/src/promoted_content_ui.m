// CFLAGS: -framework Foundation
// PromotedContentUI, which Mac Catalyst applications with ads link: it loads, has the names they bind, its classes
// are views, and Darling's says that there are no ads.
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

static const char *names[] = {
	"$s15PromotedContent7ContextC0aB2UIE11modalAdInfoAA0abG0CSgyF",
	"$s15PromotedContent7ContextC0aB2UIE11modalAdView4infoAD07MetricsG0CSgAA0aB4InfoC_tF",
	"$s15PromotedContent7ContextC0aB2UIE17sponsorshipAdInfoAA0abG0CSgyF",
	"$s15PromotedContent7ContextC0aB2UIE17sponsorshipAdView4infoAD07MetricsG0CSgAA0aB4InfoC_tF",
	"$s15PromotedContent7ContextC0aB2UIE29hasBothSponsorshipAndModalAdsSbyF",
	"$s17PromotedContentUI0aB8UIModuleC5startyyFZ",
	"$s17PromotedContentUI0aB8UIModuleCMa",
	"$s17PromotedContentUI11MetricsViewC013privacyMarkerE0AA07PrivacyG0CSgvgTj",
	"$s17PromotedContentUI11MetricsViewC07metricsE10EdgeInsetsSo06UIEdgeH0VvgTj",
	"$s17PromotedContentUI11MetricsViewC13readyDelegateAA0de5ReadyG0_pSgvgTj",
	"$s17PromotedContentUI11MetricsViewC13readyDelegateAA0de5ReadyG0_pSgvMTj",
	"$s17PromotedContentUI11MetricsViewC13readyDelegateAA0de5ReadyG0_pSgvsTj",
	"$s17PromotedContentUI11MetricsViewC15modalAdDelegateAA05ModalgH0_pSgvgTj",
	"$s17PromotedContentUI11MetricsViewC15modalAdDelegateAA05ModalgH0_pSgvMTj",
	"$s17PromotedContentUI11MetricsViewC15modalAdDelegateAA05ModalgH0_pSgvsTj",
	"$s17PromotedContentUI11MetricsViewC16didBecomeVisibleyyFTj",
	"$s17PromotedContentUI11MetricsViewC17checkAdVisibility06scrollE0ySo08UIScrollE0CSg_tFTj",
	"$s17PromotedContentUI11MetricsViewC18impressionDelegateAA0de10ImpressionG0_pSgvsTj",
	"$s17PromotedContentUI11MetricsViewC22diagnosticMetricHelper0aB0010DiagnosticD7Helping_pvgTj",
	"$s17PromotedContentUI11MetricsViewC31interactionPresentationDelegateAA011InteractiongH0_pSgvgTj",
	"$s17PromotedContentUI11MetricsViewC31interactionPresentationDelegateAA011InteractiongH0_pSgvMTj",
	"$s17PromotedContentUI11MetricsViewC31interactionPresentationDelegateAA011InteractiongH0_pSgvsTj",
	"$s17PromotedContentUI11MetricsViewC4size03forE019contentSizeCategorySo6CGSizeVAC_So09UIContentiJ0atFZ",
	"$s17PromotedContentUI11MetricsViewC6expandyyFTj",
	"$s17PromotedContentUI11MetricsViewCMa",
	"$s17PromotedContentUI11MetricsViewCMn",
	"$s17PromotedContentUI13ModalAdResultO8completeyA2CmFWC",
	"$s17PromotedContentUI13ModalAdResultOMa",
	"$s17PromotedContentUI13PrivacyMarkerC07privacyE4Size4type12sizeCategory015minimumTappableG0So6CGSizeVAA0dE4TypeO_So09UIContentgJ0aAItFZ",
	"$s17PromotedContentUI13PrivacyMarkerCMa",
	"$s17PromotedContentUI13PrivacyMarkerCMn",
	"$s17PromotedContentUI15ModalAdDelegateMp",
	"$s17PromotedContentUI15ModalAdDelegateP05modalE0_19didFinishWithResultySo6UIViewC_AA0deK0OtFTq",
	"$s17PromotedContentUI16MetricsVideoViewC05mediaD6Helper0aB005MediaD7Helping_pSgvgTj",
	"$s17PromotedContentUI16MetricsVideoViewC11beginActionyyFTj",
	"$s17PromotedContentUI16MetricsVideoViewC12isFullScreenSbvsTj",
	"$s17PromotedContentUI16MetricsVideoViewC19privacyMarkerButtonSo8UIButtonCvgTj",
	"$s17PromotedContentUI16MetricsVideoViewC19videoRepresentation10completionyy0aB0010PromotableeH0_pSgc_tFTj",
	"$s17PromotedContentUI16MetricsVideoViewCMa",
	"$s17PromotedContentUI16MetricsVideoViewCMn",
	"$s17PromotedContentUI17PrivacyMarkerTypeO6nativeyA2CmFWC",
	"$s17PromotedContentUI17PrivacyMarkerTypeOMa",
	"$s17PromotedContentUI25MetricsViewImpressionInfoV8durationSdvg",
	"$s17PromotedContentUI25MetricsViewImpressionInfoV9startDate10Foundation0I0Vvg",
	"$s17PromotedContentUI29MetricsViewImpressionDelegateMp",
	"$s17PromotedContentUI29MetricsViewImpressionDelegateP07metricsE9Impressed4infoyAA0deF4InfoV_tFTq",
};

// Methods of PromotedContent.Context, in Swift's calling convention.
typedef __attribute__((swiftcall)) void *(*Info)(__attribute__((swift_context)) void *context);
typedef __attribute__((swiftcall)) void *(*View)(void *info, __attribute__((swift_context)) void *context);
typedef __attribute__((swiftcall)) bool (*Both)(__attribute__((swift_context)) void *context);

int main(void)
{
	int failures = 0;
	void *library = dlopen("/System/iOSSupport/System/Library/PrivateFrameworks/PromotedContentUI.framework/PromotedContentUI", RTLD_NOW);
	if (library == NULL) {
		printf("FAIL %s\n", dlerror());
		return 1;
	}
	for (size_t i = 0; i < sizeof names / sizeof *names; i++)
		if (dlsym(library, names[i]) == NULL) {
			printf("FAIL no %s\n", names[i]);
			failures++;
		}
	const char *views[] = { "PromotedContentUI.MetricsView", "PromotedContentUI.MetricsVideoView", "PromotedContentUI.PrivacyMarker" };
	for (size_t i = 0; i < sizeof views / sizeof *views; i++) {
		Class view = objc_getClass(views[i]);
		while (view != Nil && view != objc_getClass("UIView"))
			view = class_getSuperclass(view);
		printf("%s %s is a view\n", view != Nil ? "PASS" : "FAIL", views[i]);
		failures += view == Nil;
	}
	// Apple's own needs a real context, from a framework that Darling does not have.
	if (dlopen("/System/iOSSupport/System/Library/PrivateFrameworks/PromotedContent.framework/PromotedContent", RTLD_NOW) != NULL) {
		printf("SKIP the answers: PromotedContent is there\n");
	} else if (failures == 0) {
		void *any = (__bridge void *)[NSObject class];
		bool none = ((Info)dlsym(library, "$s15PromotedContent7ContextC0aB2UIE11modalAdInfoAA0abG0CSgyF"))(any) == NULL
			&& ((Info)dlsym(library, "$s15PromotedContent7ContextC0aB2UIE17sponsorshipAdInfoAA0abG0CSgyF"))(any) == NULL
			&& ((View)dlsym(library, "$s15PromotedContent7ContextC0aB2UIE11modalAdView4infoAD07MetricsG0CSgAA0aB4InfoC_tF"))(any, any) == NULL
			&& ((View)dlsym(library, "$s15PromotedContent7ContextC0aB2UIE17sponsorshipAdView4infoAD07MetricsG0CSgAA0aB4InfoC_tF"))(any, any) == NULL
			&& !((Both)dlsym(library, "$s15PromotedContent7ContextC0aB2UIE29hasBothSponsorshipAndModalAdsSbyF"))(any);
		printf("%s there are no ads\n", none ? "PASS" : "FAIL");
		failures += !none;
	}
	printf("%d failures\n", failures);
	return failures != 0;
}
