# Mac Catalyst OnBoardingKit provenance

| Fact | Rung | Source |
|---|---|---|
| Names of the classes | 5 | Imports of applications |
| Which UIKit class, and which of these classes, each one inherits from | 4 | `+isSubclassOfClass:` with these names on macOS 26.7.3 (Intel) |
| Size of the buttons, and whether `+buttonWithType:` prepares them for constraints | 4 | A program that uses the public API of `UIButton` there |
| Classes between these and UIKit's | GUESS | None. The measurement cannot tell |
| Look of the buttons and pages | - | Left out: a plain button, an empty page |
| Methods of the classes | - | Left out: not known |
| Version `A` | 5 | The install name in the imports |
| Version `1.0.0` | GUESS | Darling's default |

One measured difference is on purpose (rung 4, macOS 26.7.3, Intel): there, `OBWelcomeController` and its two subclasses raise
`NSInvalidArgumentException` when they were made with `-init` and their view is loaded. Here the view is empty.
