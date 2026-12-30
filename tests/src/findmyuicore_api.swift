// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// Regression test for Mac Catalyst FindMyUICore.framework Swift APIs.
// Prints PASS when all checks succeed; exit code is the number of failed checks.

import Contacts
import Darwin
import FindMyCore
import FindMyUICore
import Foundation
import SwiftUI
import UIKit

@main
struct FindMyUICoreAPITest {
	static func main() async {
		var failures: Int32 = 0
		var passed: Int32 = 0
		func check(_ condition: Bool, _ label: String, _ line: Int = #line) {
			if !condition {
				print("FAIL line \(line): \(label)")
				failures += 1
			} else {
				passed += 1
			}
		}

		// 1. FindMyRelativeDateFormatStyle
		let anchor = Date(timeIntervalSince1970: 1_700_000_000)
		let liveKey = FindMyRelativeDate.RecencyKey.live(
			recencyDuration: .seconds(60),
			isNewDuration: .seconds(60),
			isOldDuration: .seconds(3600)
		)
		let nowKey = FindMyRelativeDate.RecencyKey.now(
			recencyDuration: .seconds(60),
			isNewDuration: .seconds(60),
			isOldDuration: .seconds(3600)
		)
		let conciseLive = FindMyRelativeDateFormatStyle(
			anchor: anchor,
			displayStyle: .concise,
			capitalizationContext: .standalone,
			recencyKey: liveKey,
			locale: Locale(identifier: "en_US_POSIX"),
			calendar: Calendar(identifier: .gregorian)
		)
		check(conciseLive.format(anchor.addingTimeInterval(-30)) == "Live", "recency live within threshold")
		check(conciseLive.format(anchor.addingTimeInterval(-300)) == "5m ago", "concise minutes formatting")
		check(conciseLive.format(anchor.addingTimeInterval(-7200)) == "2h ago", "concise hours formatting")

		let detailedNow = FindMyRelativeDateFormatStyle(
			anchor: anchor,
			displayStyle: .detailed,
			capitalizationContext: .middleOfSentence,
			recencyKey: nowKey,
			locale: Locale(identifier: "en_US_POSIX"),
			calendar: Calendar(identifier: .gregorian)
		)
		check(detailedNow.format(anchor.addingTimeInterval(-10)) == "now", "middleOfSentence recency now")
		check(detailedNow.format(anchor.addingTimeInterval(-120)) == "2 minutes ago", "detailed minutes formatting")

		let noRecency = FindMyRelativeDateFormatStyle(
			anchor: anchor,
			displayStyle: .detailed,
			capitalizationContext: .standalone,
			recencyKey: nil,
			locale: Locale(identifier: "en_US_POSIX"),
			calendar: Calendar(identifier: .gregorian)
		)
		check(noRecency.format(anchor.addingTimeInterval(-10)) == "Just now", "nil recency <60s")
		check(noRecency.format(anchor.addingTimeInterval(-60)) == "1 minute ago", "exact 60s boundary")
		check(noRecency.format(anchor.addingTimeInterval(-3600)) == "1 hour ago", "exact 3600s boundary")
		check(noRecency.format(anchor.addingTimeInterval(-86400)) == "1 day ago", "exact 86400s boundary")
		check(noRecency.format(anchor.addingTimeInterval(-172800)) == "2 days ago", "multi-day formatting")
		check(noRecency.format(anchor.addingTimeInterval(300)) == "In 5 minutes", "future date formatting")
		check(!noRecency.format(Date(timeIntervalSinceReferenceDate: .nan)).isEmpty, "non-finite date safe")
		check(!noRecency.format(.distantPast).isEmpty, "distantPast overflow safe")
		check(!noRecency.format(Date(timeIntervalSinceReferenceDate: 1e25)).isEmpty, "extreme finite overflow date safe")

		let relText = RelativeDateText(
			forcingPastDate: FindMyRelativeDate(date: anchor, recencyKey: liveKey),
			displayStyle: .concise,
			capitalizationContext: .standalone,
			wantsColoredText: true,
			localizerContainer: { $0 }
		)
		_ = relText.body
		check(relText.wantsColoredText, "RelativeDateText init and body")

		// 2. BadgeStyle, SymbolView, View.badge
		let border = BadgeStyle.Border(color: .gray, additionalWidth: 1.5, shadow: BadgeStyle.Shadow())
		let badgeStyle = BadgeStyle(
			badgeIconFont: .caption,
			supportsDynamicSize: true,
			placement: .anchored(.topTrailing),
			border: border
		)
		check(badgeStyle.supportsDynamicSize && badgeStyle.border?.additionalWidth == 1.5, "BadgeStyle init")
		let symStyle = SymbolView.Style(
			badgeIconFont: .body,
			prefersCircleVariant: true,
			supportsDynamicSize: true,
			isMonochrome: false,
			forcedColor: nil
		)
		let symView = SymbolView(info: .info, style: symStyle)
		_ = symView.body
		_ = Text("Item").badge(.favorite, style: badgeStyle)
		check(symView.info == .info, "SymbolView and View.badge")

		// 3. AsyncButton, GenericControl, DynamicControlsStack, PlatterWithIcon
		let asyncBtn = AsyncButton(
			role: .destructive,
			action: {},
			label: { Text("Go") },
			forceInProgressState: false,
			wantsDefaultProgressView: true
		)
		_ = asyncBtn.body

		let lbl1 = GenericControl.Info.Label(
			title: "Ping",
			symbol: "bell",
			forceStyleProminent: true,
			forceInProgressState: false,
			forceDisabledState: false
		)
		let info1 = GenericControl.Info.button(lbl1, {})
		let info2 = GenericControl.Info.button(lbl1, {})
		let menuInfo = GenericControl.Info.offerLocationMenu(
			compactTitleOnly: true,
			fromEmailDescription: "test@example.com",
			forceInProgressState: false,
			forceDisabledState: false,
			action: { _ in }
		)
		check(info1 == info2 && info1.hashValue == info2.hashValue && info1 != menuInfo, "GenericControl.Info Hashable/Equatable")
		let durations: [OfferLocationDuration] = [.indefinitely, .pin, .oneHour, .endOfDay]
		check(Set(durations).count == 4, "OfferLocationDuration cases")
		let ctrl = GenericControl(info: info1, matchingSizeOfInfos: [info1, menuInfo])
		let stack = DynamicControlsStack(controls: [info1, menuInfo], isSameWidthWhenHorizontal: true, isSameWidthWhenVertical: false)
		_ = ctrl.body
		_ = stack.body
		check(stack.controls.count == 2, "DynamicControlsStack init")

		let contact = CNContact()
		let platter = PlatterWithIcon(icon: .avatar(contact), style: .listLeadingIcon())
		let emptyPlatter = PlatterWithIcon(icon: .avatar(nil), style: .listLeadingIcon())
		_ = platter.body
		_ = emptyPlatter.body
		check(platter.style == .listLeadingIcon(), "PlatterWithIcon avatar and style")

		// 4. Onboarding types & TheftAndLossModalBuilder
		let tray = OnboardingTrayAction(title: "Continue", state: .enabled, style: .bold, actionHandler: { _ in })
		let trayStates: [OnboardingTrayAction.State] = [.enabled, .loading, .disabled]
		let trayStyles: [OnboardingTrayAction.Style] = [.bold, .link]
		check(Set(trayStates).count == 3 && Set(trayStyles).count == 2, "OnboardingTrayAction enums")
		let bullet = OnboardingBulletedListItem(title: "Feature", detailText: "Details", symbolName: "star")
		let anySecondary: () -> AnyView? = { AnyView(Text("Secondary")) }
		let welcome1 = OnboardingWelcomeView(
			title: "Welcome",
			detailText: "Intro",
			headerColor: nil,
			bulletedListItems: [bullet],
			primaryContent: { Text("Primary") },
			secondaryContent: anySecondary,
			captionText: "Caption",
			trayActions: [tray]
		)
		let welcome2 = OnboardingWelcomeView(
			title: "Welcome 2",
			detailText: nil,
			headerColor: nil,
			bulletedListItems: [bullet],
			primaryContent: { Text("Primary") },
			secondaryContent: { Text("Secondary") },
			captionText: nil,
			trayActions: nil
		)
		_ = welcome1.body
		_ = welcome2.body
		check(welcome1.title == "Welcome" && welcome2.title == "Welcome 2", "OnboardingWelcomeView both initializers")

		let deviceCases: [DeviceUseCase] = [.mac, .iPad, .watch, .iPhone]
		check(Set(deviceCases).count == 4, "DeviceUseCase cases")
		let tlContext = TheftAndLossDisclaimerContext(useCase: .findMyApp(.iPhone), serialNumber: "SN12345")
		do {
			let vc = try await TheftAndLossModalBuilder.disclaimerViewController(
				context: tlContext,
				confirmActionHandler: {},
				cancelActionHandler: nil
			)
			let title = await MainActor.run { vc.title }
			check(title?.contains("SN12345") == true, "TheftAndLossModalBuilder.disclaimerViewController")
		} catch {
			check(false, "TheftAndLossModalBuilder threw: \(error)")
		}

		// 5. AlertInfo & CheckedContinuation resolution (including double-invoke guard)
		check(AlertInfo<Bool>.ActionInfo.cancelAction.style == .cancel, "AlertInfo cancelAction")
		check(AlertInfo<Bool>.ActionInfo.cancelAction.style?.role == .cancel, "AlertInfo cancel role")
		check(AlertInfo<Bool>.ActionInfo.Style.destructive.role == .destructive, "AlertInfo destructive role")
		check(AlertInfo<Bool>.ActionInfo.continueAction.value == true, "AlertInfo continueAction")
		let voidOk = AlertInfo<Void>.ActionInfo.okAction
		check(voidOk.title == "OK", "AlertInfo Void okAction")
		let customOk = AlertInfo<Int>.ActionInfo.okAction(withValue: 42)
		check(customOk.value == 42, "AlertInfo okAction(withValue:)")

		let boolAlert = AlertInfo<Bool>(
			title: "Confirm",
			message: "Proceed?",
			actions: [.cancelAction, .continueAction]
		)
		let chosen: Bool = await withCheckedContinuation { continuation in
			let resolved = boolAlert.resolved(with: continuation)
			Task { @MainActor in
				resolved.actions[1].value()
				// Second invocation must be a safe no-op, not a double-resume trap.
				resolved.actions[0].value()
			}
		}
		check(chosen == true, "AlertInfo.resolved(with:) resumes once with chosen action value")

		// 6. SwiftUI EnvironmentValues, Text, and String extensions
		var env = EnvironmentValues()
		check(env.externalIsLoading == false, "externalIsLoading default false")
		env.externalIsLoading = true
		check(env.externalIsLoading == true, "externalIsLoading setter/getter")

		let table = FindMyLocalizationTable(tableName: "Localizable", tableBundle: .main)
		_ = Text(LocalizedStringKey("hello"), localizationTable: table)
		check(String.systemImage(for: .done) == "checkmark" && String.systemImage(for: .cancel) == "xmark", "String.ButtonType systemImage")

		// 7. Verify dlsym of core FindMyUICore ABI exports
		let handle = dlopen("/System/iOSSupport/System/Library/PrivateFrameworks/FindMyUICore.framework/FindMyUICore", RTLD_NOW)
		check(handle != nil, "dlopen FindMyUICore")
		if let handle {
			let required = [
				"$s12FindMyUICore0aB23RelativeDateFormatStyleVMa",
				"$s12FindMyUICore11AsyncButtonVMn",
				"$s12FindMyUICore14GenericControlVMn",
				"$s12FindMyUICore21OnboardingWelcomeViewVMn",
				"$s12FindMyUICore24TheftAndLossModalBuilderCMa",
				"$s12FindMyUICore9AlertInfoVMn",
				"$s7SwiftUI17EnvironmentValuesV12FindMyUICoreE17externalIsLoadingSbvg",
				"$s7SwiftUI4ViewP12FindMyUICoreE5badge_5styleQr0dE4Core6SymbolVSg_AD10BadgeStyleVtF",
			]
			for sym in required {
				check(dlsym(handle, sym) != nil, "dlsym \(sym)")
			}
			dlclose(handle)
		}

		check(passed >= 37 && failures == 0, "sanity check count")
		if failures == 0 {
			print("PASS \(passed) checks")
		}
		exit(failures)
	}
}
