// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import AppleMediaServicesUIKitInternal
import Darwin
import SwiftUI

private var passed = 0
private var failures = 0

private func check(_ condition: Bool, _ label: String) {
	if condition {
		passed += 1
	} else {
		fputs("FAIL: \(label)\n", stderr)
		failures += 1
	}
}

private func isView<V: View>(_: V) -> Bool { true }

@main
struct AppleMediaServicesUIKitInternalAPITest {
	static func main() {
		// 1. OnBoardingActionButton stores title and executes action closure
		var primaryCount = 0
		var secondaryCount = 0
		let primary = OnBoardingActionButton(Text("Continue")) {
			primaryCount += 1
		}
		let secondary = OnBoardingActionButton(Text("Not Now")) {
			secondaryCount += 1
		}
		primary.action()
		secondary.action()
		secondary.action()
		check(primary.title == Text("Continue") && secondary.title == Text("Not Now"), "OnBoardingActionButton stores titles")
		check(primaryCount == 1 && secondaryCount == 2, "OnBoardingActionButton invokes primary and secondary closures")

		// 2. OnBoardingContent.TitleStyle.corpId and OnBoardingContent defaults/overrides
		let style = OnBoardingContent.TitleStyle.corpId(Image(systemName: "star"), Text("Welcome"))
		let contentDefault = OnBoardingContent(style)
		check(contentDefault.alternateCaption == nil && contentDefault.hideBackground == false, "OnBoardingContent default args")

		let contentHidden = OnBoardingContent(style, alternateCaption: Text("Details"), hideBackground: true)
		check(contentHidden.alternateCaption == Text("Details") && contentHidden.hideBackground == true, "OnBoardingContent explicit args")

		switch contentHidden.titleStyle {
		case let .corpId(_, title):
			check(title == Text("Welcome"), "OnBoardingContent.titleStyle preserves .corpId title")
		@unknown default:
			check(false, "Unexpected OnBoardingContent.TitleStyle case")
		}

		// 3. OnBoardingView conforms to SwiftUI.View and evaluates body & background closure
		var bgVisibleCalls = 0
		let viewVisible = OnBoardingView(
			content: contentDefault,
			bundleIdentifier: "com.example.app",
			primaryButton: primary,
			secondaryButton: secondary
		) {
			bgVisibleCalls += 1
			return Color.blue
		}
		check(isView(viewVisible), "OnBoardingView conforms to SwiftUI.View")
		check(viewVisible.bundleIdentifier == "com.example.app", "OnBoardingView stores bundleIdentifier")
		check(viewVisible.secondaryButton != nil, "OnBoardingView stores secondaryButton")
		_ = viewVisible.body
		check(bgVisibleCalls == 1, "OnBoardingView.body invokes background builder when hideBackground == false")

		var bgDefaultSecCalls = 0
		let viewDefaultSec = OnBoardingView(
			content: contentDefault,
			bundleIdentifier: "com.example.defaultsec",
			primaryButton: primary
		) {
			bgDefaultSecCalls += 1
			return Color.green
		}
		check(viewDefaultSec.secondaryButton == nil && viewDefaultSec.content.hideBackground == false,
			"OnBoardingView default secondaryButton is nil")
		_ = viewDefaultSec.body
		check(bgDefaultSecCalls == 1, "OnBoardingView default secondaryButton body invokes background builder")

		var bgHiddenCalls = 0
		let viewHidden = OnBoardingView(
			content: contentHidden,
			bundleIdentifier: "com.example.hidden",
			primaryButton: primary,
			secondaryButton: nil
		) {
			bgHiddenCalls += 1
			return Color.red
		}
		check(viewHidden.secondaryButton == nil, "OnBoardingView accepts nil secondaryButton")
		_ = viewHidden.body
		check(bgHiddenCalls == 0, "OnBoardingView.body skips background builder when hideBackground == true")

		// 4. Verify all 10 exported Swift symbols via dlsym on the framework image
		let fwPath = "/System/Library/PrivateFrameworks/AppleMediaServicesUIKitInternal.framework/Versions/A/AppleMediaServicesUIKitInternal"
		let handle = dlopen(fwPath, RTLD_NOW)
		check(handle != nil, "dlopen(AppleMediaServicesUIKitInternal) succeeded")
		if let handle {
			let requiredSymbols = [
				"$s31AppleMediaServicesUIKitInternal14OnBoardingViewV7content16bundleIdentifier13primaryButton09secondaryM010backgroundACyxGAA0fG7ContentV_SSAA0fg6ActionM0VAMSgxyctcfC",
				"$s31AppleMediaServicesUIKitInternal14OnBoardingViewVMn",
				"$s31AppleMediaServicesUIKitInternal14OnBoardingViewVyxG7SwiftUI0H0AAMc",
				"$s31AppleMediaServicesUIKitInternal17OnBoardingContentV10TitleStyleO6corpIdyAE7SwiftUI5ImageV_AG4TextVtcAEmFWC",
				"$s31AppleMediaServicesUIKitInternal17OnBoardingContentV10TitleStyleOMa",
				"$s31AppleMediaServicesUIKitInternal17OnBoardingContentVMa",
				"$s31AppleMediaServicesUIKitInternal17OnBoardingContentV_16alternateCaption14hideBackgroundA2C10TitleStyleO_7SwiftUI4TextVSgSbtcfC",
				"$s31AppleMediaServicesUIKitInternal22OnBoardingActionButtonVMa",
				"$s31AppleMediaServicesUIKitInternal22OnBoardingActionButtonVMn",
				"$s31AppleMediaServicesUIKitInternal22OnBoardingActionButtonV_6actionAC7SwiftUI4TextV_yyctcfC",
			]
			for sym in requiredSymbols {
				check(dlsym(handle, sym) != nil, "dlsym(\(sym))")
			}
			dlclose(handle)
		}

		if failures == 0 {
			print("PASS: amsuikitinternal_api (\(passed)/\(passed) checks)")
			exit(0)
		} else {
			fputs("FAIL: amsuikitinternal_api (\(passed) passed, \(failures) failed)\n", stderr)
			exit(1)
		}
	}
}
