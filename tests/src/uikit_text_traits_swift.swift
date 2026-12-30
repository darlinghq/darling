/* Copyright (C) 2026 Lubos Dolezel
 *
 * UITextInputTraits members of the text classes as Swift code uses them.  Passes on
 * macOS 26.7.3 (Mac Catalyst).  No display needed.
 *
 * Build like uikit_asset_catalog_swift.swift. */
import Foundation
import UIKit

func check(_ condition: Bool, _ what: String, line: Int = #line) {
    if !condition {
        print("FAIL line \(line): \(what)")
        exit(1)
    }
}

let field = UITextField()
field.inlinePredictionType = .no
field.mathExpressionCompletionType = .yes
field.writingToolsBehavior = .limited
field.allowedWritingToolsResultOptions = [.plainText, .list]
field.textContentType = .telephoneNumber
field.passwordRules = UITextInputPasswordRules(descriptor: "minlength: 8;")
field.keyboardType = .phonePad
field.smartDashesType = .no
field.isSecureTextEntry = true
check(field.inlinePredictionType == .no, "inlinePredictionType")
check(field.textContentType == .telephoneNumber, "textContentType")
check(field.keyboardType == .phonePad, "keyboardType")
check(field.allowedWritingToolsResultOptions.contains(.list), "result options")

let view = UITextView()
view.inlinePredictionType = .yes
view.writingToolsBehavior = .limited
view.smartQuotesType = .no
check(view.inlinePredictionType == .yes && view.writingToolsBehavior == .limited, "text view")

let bar = UISearchBar()
check(bar.returnKeyType == .search, "search bar return key")
bar.inlinePredictionType = .no
bar.textContentType = .name
check(bar.searchTextField.inlinePredictionType == .no, "forwarded")
check(bar.searchTextField.textContentType == .name, "forwarded")
print("PASS")
