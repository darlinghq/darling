/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

// The decision handlers answer the runner's question; the block keeps the view alive until then.

- (void)backendDecidePolicyForNavigationAction:(WKNavigationAction *)action question:(uint32_t)question {
    id delegate = [self navigationDelegate];
#ifdef DARLING_WEBKIT_UIKIT
    // The variant with page preferences replaces the plain one when the delegate has both. The
    // runner takes only the policy: changed preferences are not sent to it.
    if ([delegate respondsToSelector:@selector(webView:decidePolicyForNavigationAction:preferences:decisionHandler:)]) {
        [delegate webView:self decidePolicyForNavigationAction:action
              preferences:[[[self configuration] defaultWebpagePreferences] copy]
          decisionHandler:^(WKNavigationActionPolicy policy, WKWebpagePreferences *preferences) {
            [[self _wkr_backend] answerPolicyQuestion:question allow:(policy == WKNavigationActionPolicyAllow)];
        }];
        return;
    }
#endif
    if ([delegate respondsToSelector:@selector(webView:decidePolicyForNavigationAction:decisionHandler:)]) {
        [delegate webView:self decidePolicyForNavigationAction:action decisionHandler:^(WKNavigationActionPolicy policy) {
            [[self _wkr_backend] answerPolicyQuestion:question allow:(policy == WKNavigationActionPolicyAllow)];
        }];
    } else {
        [[self _wkr_backend] answerPolicyQuestion:question allow:YES];
    }
}

- (void)backendDecidePolicyForNavigationResponse:(WKNavigationResponse *)response canShowMIMEType:(BOOL)canShow question:(uint32_t)question {
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webView:decidePolicyForNavigationResponse:decisionHandler:)]) {
        [delegate webView:self decidePolicyForNavigationResponse:response decisionHandler:^(WKNavigationResponsePolicy policy) {
            [[self _wkr_backend] answerPolicyQuestion:question allow:(policy == WKNavigationResponsePolicyAllow)];
        }];
    } else {
        [[self _wkr_backend] answerPolicyQuestion:question allow:canShow];
    }
}

- (void)backendRunPanel:(uint32_t)kind message:(NSString *)message defaultText:(NSString *)defaultText
                  frame:(WKFrameInfo *)frame question:(uint32_t)question {
    id delegate = [self UIDelegate];
    if (kind == WKR_PANEL_ALERT
        && [delegate respondsToSelector:@selector(webView:runJavaScriptAlertPanelWithMessage:initiatedByFrame:completionHandler:)]) {
        [delegate webView:self runJavaScriptAlertPanelWithMessage:message initiatedByFrame:frame completionHandler:^{
            [[self _wkr_backend] answerPanelQuestion:question ok:YES text:nil];
        }];
    } else if (kind == WKR_PANEL_CONFIRM
        && [delegate respondsToSelector:@selector(webView:runJavaScriptConfirmPanelWithMessage:initiatedByFrame:completionHandler:)]) {
        [delegate webView:self runJavaScriptConfirmPanelWithMessage:message initiatedByFrame:frame completionHandler:^(BOOL result) {
            [[self _wkr_backend] answerPanelQuestion:question ok:result text:nil];
        }];
    } else if (kind == WKR_PANEL_PROMPT
        && [delegate respondsToSelector:@selector(webView:runJavaScriptTextInputPanelWithPrompt:defaultText:initiatedByFrame:completionHandler:)]) {
        [delegate webView:self runJavaScriptTextInputPanelWithPrompt:message defaultText:defaultText initiatedByFrame:frame
              completionHandler:^(NSString *result) {
            [[self _wkr_backend] answerPanelQuestion:question ok:(result != nil) text:result];
        }];
    } else {
        // without the delegate method: an alert is dismissed, a confirm or prompt cancelled
        [[self _wkr_backend] answerPanelQuestion:question ok:NO text:nil];
    }
}

- (WKWebView *)backendCreateWebViewForNavigationAction:(WKNavigationAction *)action windowFeatures:(WKWindowFeatures *)features {
    id delegate = [self UIDelegate];
    if (![delegate respondsToSelector:@selector(webView:createWebViewWithConfiguration:forNavigationAction:windowFeatures:)]) {
        return nil;
    }
    return [delegate webView:self createWebViewWithConfiguration:[self configuration]
         forNavigationAction:action windowFeatures:features];
}

- (void)backendDidClose {
    id delegate = [self UIDelegate];
    if ([delegate respondsToSelector:@selector(webViewDidClose:)]) {
        [delegate webViewDidClose:self];
    }
}

- (void)backendWebContentProcessDidTerminate {
#ifdef DARLING_WEBKIT_UIKIT
    _pendingNavigationCount = 0;
    [_pendingHistoryItems removeAllObjects];
    [self _updateLoading:NO];
#endif
    id delegate = [self navigationDelegate];
    if ([delegate respondsToSelector:@selector(webViewWebContentProcessDidTerminate:)]) {
        [delegate webViewWebContentProcessDidTerminate:self];
    }
}

