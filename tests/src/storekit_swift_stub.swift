// Copyright (C) 2026 Lubos Dolezel
//
// Contract checks for StoreKit 2 on Darling (no App Store backend):
// AppStore.sync() and AppTransaction.shared throw StoreKitError,
// Transaction async sequences yield no entries, and Product.products(for:) returns [].
// Only public StoreKit 2 API is used, so this also compiles against the real framework.
// 64-bit only: the Swift runtime has no i386 slice.

import Darwin
import Foundation
import StoreKit
#if canImport(UIKit)
import UIKit
#elseif TEST_AS_CATALYST
#error("the Mac Catalyst build of this test cannot import UIKit")
#endif

private func fail(_ message: String) -> Never {
    fputs("FAIL: \(message)\n", stderr)
    exit(1)
}

private func requireSendable<T: Sendable>(_: T.Type) {}

@inline(never)
private func inspectError(_ error: any Error) -> String {
    String(describing: error)
}

@inline(never)
private func inspectVerificationError<T>(_ error: VerificationResult<T>.VerificationError) -> String {
    inspectError(error)
}

@inline(never)
private func inspectTransaction(_ tx: Transaction) async -> String {
    await tx.finish()
    let rev = tx.revocationDate.map { "\($0.timeIntervalSince1970)" } ?? "nil"
    return "\(tx.originalID):\(tx.productID):\(rev)"
}

@inline(never)
private func inspectAppTransaction(_ appTx: AppTransaction) -> String {
    "\(appTx.originalAppVersion):\(appTx.appVersion):\(appTx.signedDate.timeIntervalSince1970):\(appTx.originalPurchaseDate.timeIntervalSince1970)"
}

@inline(never)
private func inspectPurchaseResult(_ result: Product.PurchaseResult) async -> String {
    switch result {
    case .success(let verification):
        switch verification {
        case .verified(let tx):
            return await inspectTransaction(tx)
        case .unverified(let tx, let error):
            let txDesc = await inspectTransaction(tx)
            return "\(txDesc):\(inspectVerificationError(error))"
        }
    case .userCancelled:
        return "cancelled"
    case .pending:
        return "pending"
    @unknown default:
        return "unknown"
    }
}

@inline(never)
private func inspectProduct(_ product: Product) async throws -> String {
    let result = try await product.purchase(options: Set<Product.PurchaseOption>())
    let resultDesc = await inspectPurchaseResult(result)
    return "\(product.id):\(product.displayName):\(product.price):\(resultDesc)"
}

@inline(never)
private func drain(_ sequence: Transaction.Transactions, name: String) async {
    var iterator = sequence.makeAsyncIterator()
    while let item = await iterator.next() {
        switch item {
        case .verified(let tx):
            fail("\(name) yielded verified transaction \(tx.productID)")
        case .unverified(let tx, let error):
            fail("\(name) yielded unverified transaction \(tx.productID): \(inspectVerificationError(error))")
        }
    }
}

@main
struct StoreKitSwiftStubTest {
    static func main() async {
        requireSendable(StoreKitError.self)
        requireSendable(Transaction.self)
        requireSendable(Transaction.Transactions.self)
        requireSendable(AppTransaction.self)
        requireSendable(Product.self)
        requireSendable(Product.PurchaseOption.self)
        requireSendable(VerificationResult<Transaction>.self)
        requireSendable(VerificationResult<AppTransaction>.self)
        requireSendable(VerificationResult<Transaction>.VerificationError.self)

        do {
            try await AppStore.sync()
            fail("AppStore.sync() should throw without an App Store backend")
        } catch is StoreKitError {
            // Expected.
        } catch {
            fail("AppStore.sync() threw unexpected error: \(error)")
        }

        do {
            let shared = try await AppTransaction.shared
            switch shared {
            case .verified(let appTx):
                fail("AppTransaction.shared unexpectedly succeeded: \(inspectAppTransaction(appTx))")
            case .unverified(let appTx, let error):
                fail("AppTransaction.shared unexpectedly returned unverified: \(inspectAppTransaction(appTx)): \(inspectVerificationError(error))")
            }
        } catch is StoreKitError {
            // Expected.
        } catch {
            fail("AppTransaction.shared threw unexpected error: \(error)")
        }

#if canImport(UIKit)
        // Mac Catalyst only. There is no scene to pass here, so this covers linking and loading: the reference
        // is kept by a branch that the optimizer cannot prove dead.
        if CommandLine.arguments.contains("--never-run-instance-helpers") {
            let review: @MainActor (UIWindowScene) -> Void = AppStore.requestReview(in:)
            print(String(describing: review))
        }
#endif

        await drain(Transaction.unfinished, name: "Transaction.unfinished")
        await drain(Transaction.currentEntitlements, name: "Transaction.currentEntitlements")
        await drain(Transaction.updates, name: "Transaction.updates")

        do {
            let products = try await Product.products(for: ["com.example.dlc"])
            if !products.isEmpty {
                let first = try await inspectProduct(products[0])
                fail("Product.products(for:) should be empty, got \(products.count) starting with \(first)")
            }
        } catch {
            fail("Product.products(for:) threw unexpected error: \(error)")
        }

        // Keep helper references reachable without executing purchase paths.
        if CommandLine.arguments.contains("--never-run-instance-helpers") {
            let sampleResult: Product.PurchaseResult = .userCancelled
            _ = await inspectPurchaseResult(sampleResult)
            _ = await inspectPurchaseResult(.pending)
            _ = inspectProduct
        }

        print("PASS")
    }
}
