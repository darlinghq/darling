# ContactsUICore.framework provenance

The seven names that the Contacts app imports from ContactsUICore, and what they need.

| Fact | Source |
|---|---|
| The seven names and their signatures | the imports of the Contacts app, demangled; all are also in the SDK's `ContactsUICore.tbd` |
| `current_version` `3683.255.31`, bundle version `A` | the SDK's `ContactsUICore.tbd` |
| `AvatarViewRenderingEventListener` has one method, `avatarViewDidFinishRendering()`; the query is named `ContactEntityQuery` and also searches by text | the names in the `.tbd` |
| The listener is bound to classes | a probe in a Darling guest: the listener type is 16 bytes, by its name in the `.tbd`; an open protocol is 40 |
| The listener is told when the view appears | GUESS |
| Photo, else initials, else a drawing of a person or a building, in a circle; sizes and colors | Darling's own design |
| What a contact is and how it is found | Darling's Contacts, through its public API |
| "Contact" and "No Name" | Own text |
| The two Objective-C classes: superclass `NSObject`, and an unknown message is logged and returns zero | GUESS; Darling's stub convention |

The size of the listener type is the only thing that was asked of Apple's library. The `.tbd` lists many more names, which none of the checked apps imports.
