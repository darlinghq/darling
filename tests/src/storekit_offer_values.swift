// Copyright (C) 2026 Lubos Dolezel
//
// The raw values of StoreKit 2's offer types, payment modes and renewal states, as observed on macOS 26.7.3 through
// the public API.

import Darwin
import StoreKit

var failures = 0

func check(_ ok: Bool, _ what: String) {
    if !ok {
        print("FAIL: \(what)")
        failures += 1
    }
}

typealias Offer = Product.SubscriptionOffer.OfferType
check(Offer.introductory.rawValue == "IntroOffer", "introductory offer")
check(Offer.promotional.rawValue == "AdhocOffer", "promotional offer")
check(Offer.winBack.rawValue == "Winback", "win-back offer")

typealias Mode = Product.SubscriptionOffer.PaymentMode
check(Mode.payAsYouGo.rawValue == "PayAsYouGo", "pay as you go")
check(Mode.payUpFront.rawValue == "PayUpFront", "pay up front")
check(Mode.freeTrial.rawValue == "FreeTrial", "free trial")

typealias State = Product.SubscriptionInfo.RenewalState
check([State.subscribed, .expired, .inBillingRetryPeriod, .inGracePeriod, .revoked].map { $0.rawValue }
    == [1, 2, 3, 4, 5], "renewal states")

typealias Expiration = Product.SubscriptionInfo.RenewalInfo.ExpirationReason
check([Expiration.autoRenewDisabled, .billingError, .didNotConsentToPriceIncrease, .productUnavailable, .unknown]
    .map { $0.rawValue } == [1, 2, 3, 4, 5], "expiration reasons")

// observed with Mac Catalyst; macOS itself has no Message
check([Message.Reason.generic, .priceIncreaseConsent, .billingIssue, .winBackOffer].map { $0.rawValue }
    == [1, 2, 4, 5], "message reasons")

if failures == 0 {
    print("PASS")
}
exit(failures == 0 ? 0 : 1)
