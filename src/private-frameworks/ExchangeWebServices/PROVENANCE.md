# ExchangeWebServices.framework Clean-Room Provenance

Minimal LP64 Darling stub with one constant. It gives link and load compatibility only, not ExchangeWebServices functionality.

| Fact | Rung | Source |
|---|---|---|
| Framework name `ExchangeWebServices`, bundle version `A` | Rung 5 | The SDK's `ExchangeWebServices.tbd` |
| `compatibility_version 1.0.0`, `current_version 1.0.0` | GUESS | Darling's default; not a claim about Apple's version |
| Exported name `EWSExchangeWebServicesErrorDomain` | Rung 5 | The SDK's `ExchangeWebServices.tbd` |
| Its value, an `NSString` with the same text as its name | Rung 4 | Darling guest black-box runtime probe |
| Linked libraries: `libSystem`, `libobjc`, `Foundation` (`NSString`) | Own code | What this stub links |

This is the only name that Calendar imports. The other names of the `.tbd`, among them 481 classes, are left out; no app that was checked imports them.
