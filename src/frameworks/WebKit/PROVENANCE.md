# WebKit.framework stub: provenance

Only what this file lists is covered.

## Messages that stock Mail sends (`src/WKMailMessages.m`)

Rung 4 for the messages (seen in a Darling guest). The argument and result types are those of the headers in WebKit's own open source. The behaviour is our own.

- Kept and read back, GUESS: `-[WKWebView _observedRenderingProgressEvents]` and its setter. No event ever happens.
- Stubs that log that they are not implemented, GUESS for the results:
  - ignored: `_setPunchOutWhiteBackgroundsInDarkMode:` and `_setEditableLinkBehavior:` of `WKPreferences`; `_setGroupIdentifier:`, `_setAttachmentElementEnabled:`, `_setAttachmentFileWrapperClass:`, `_setImageControlsEnabled:`, `_setColorFilterEnabled:`, `_setUndoManagerAPIEnabled:` and `_setAdditionalSupportedImageTypes:` of `WKWebViewConfiguration`; `-[WKWebpagePreferences _setNetworkConnectionIntegrityPolicy:]`; `_addUserStyleSheet:` and `_removeUserStyleSheet:` of `WKUserContentController`; `_setUseSystemAppearance:`, `_setUsePlatformFindUI:` and `_setAlwaysShowsVerticalScroller:` of `WKWebView`.
  - answered: `-[WKPreferences _defaultFontSize]` is 16, WebKit's default; `_webProcessIdentifier` and `_spellCheckerDocumentTag` of `WKWebView` are 0 and `_remoteObjectRegistry` is `nil`.
- Left to the forwarder of their classes, which logs them and answers `nil`: the two initializers of `_WKUserStyleSheet` (`initWithSource:forMainFrameOnly:` and the one with `forWKWebView:`) and `+[_WKRemoteObjectInterface remoteObjectInterfaceWithProtocol:]`.
