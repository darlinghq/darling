# AuthKit

Private framework behind "Sign in with your Apple ID" and the requests to Apple's account and developer services. Most of
its classes are placeholders. Implemented are:

- `AKDevice`: the identifier and the description of the device that programs send to these services.
- `AKAppleIDSession`: the Apple ID context of an `NSURLSession`. CFNetwork asks it for header fields before each request
  (`NSURLSessionConfiguration`'s `_appleIDContext`, which is part of CFNetwork).

Without any settings, `AKAppleIDSession` adds the time, the locale and the time zone to a request, as AuthKit on macOS does
for a program that has no access to machine data. Apple's services refuse some requests that have no machine data.

## Machine data

macOS gives each Mac an identity that is registered with Apple, and derives from it the *machine data* (also called
"anisette" data): a machine identifier and a one-time password that changes all the time, in the header fields
`X-Apple-I-MD`, `X-Apple-I-MD-M` and `X-Apple-I-MD-RINFO`. Darling cannot make this data itself. It can get it from an
*anisette server*, a program that several open-source projects use and publish; Darling speaks version 3 of its protocol.

**This is off by default, and there is no default server.** Before you turn it on, consider:

- The identity is sent to the server with every fetch. Whoever runs the server can produce machine data for your identity
  and sees when you use it. Someone else's public server is a third party between you and your Apple account.
- **Running a server of your own is preferable**, for example on the same computer.
- Your Apple ID, password and session tokens are not sent to the server.

Machine data is only added to `https` requests to `apple.com` and its subdomains.

### Settings

1. The base URL of the server:

   ```
   defaults write org.darlinghq.AuthKit AnisetteServerURL https://anisette.example.org
   ```

   It has to be an `https` URL without user name, query and fragment. `http` is accepted only for `localhost`, `127.0.0.1` and
   `[::1]`. To turn the feature off again, run `defaults delete org.darlinghq.AuthKit AnisetteServerURL`.

2. The machine identity. Create one with the server from the first setting:

   ```
   darling-appleid create-identity
   ```

   It is stored in the property list `~/Library/Application Support/org.darlinghq.AuthKit/identity.plist`:

   | Key | Type | Meaning |
   |-----|------|---------|
   | `identifier` | data, 16 bytes | the identifier the identity was created with; written as a UUID, it is the device identifier |
   | `adi_pb` | data, or a string with the same in base64 | the provisioning data that the server returned at that time |
   | `client_info` | string, optional | the client description that belongs to the identity; if missing, the server is asked for its own |
   | `user_agent` | string, optional | the value of the `User-Agent` field that belongs to it; used by `darling-appleid` |

   Treat this file like a password. `darling-appleid` makes it readable only for yourself; if it comes from another program that
   speaks the same protocol, do so with `chmod 600`.

A program reads the settings when it first needs them, so restart it after a change.

While the feature is on, `AKDevice` describes the device of the identity instead of this system.

### Creating a machine identity

`darling-appleid` is Darling's own command line tool; macOS has no counterpart. `darling-appleid create-identity`

1. asks the anisette server for its client description,
2. opens a WebSocket session with it (`/v3/provisioning_session`) and gives it 16 random bytes, the identifier,
3. passes data between the server and two of Apple's services (`midStartProvisioning` and `midFinishProvisioning`, whose
   addresses come from Apple's list at `https://gsa.apple.com/grandslam/GsService2/lookup`),
4. stores the result.

**This registers a new device identity with Apple.** No Apple ID is involved. Apple does not accept every new identity for signing
in, and an accepted one cannot be made again. So an existing identity is not replaced unless you say `--replace`, and then the old
file is kept beside the new one as `identity.plist.backup-<time>`.

The connections to Apple trust the certificates in `/etc/ssl/cert.pem` and, in addition, Apple's own root certificate
(`tool/AppleRootCertificate.h`), below which the certificate of `gsa.apple.com` is issued. Whoever controls one of the generally
trusted authorities could therefore pose as Apple's service, as with other programs; there is no pinning. The tool uses libcurl
for them, because `NSURLSession` in Darling has no way to trust another certificate for one session.

### Messages

If there is no machine data, requests are sent without it, never with made-up values. The program then logs the reason, once per
cause, starting with `AuthKit:`.

| Message | What to check |
|---------|---------------|
| `AnisetteServerURL is not usable` | the rules for the URL above |
| `there is no readable machine identity` | that `identity.plist` exists and is readable |
| `the machine identity (identity.plist) is not valid` | the keys and types in the table above |
| `the anisette server could not be reached` | that the server runs and answers within 10 seconds, and its certificate |
| `the anisette server answered with HTTP status` | the URL; redirects are not followed |
| `the anisette server could not make machine data` | the server's own log |
| `the machine identity is not provisioned` | create a new identity |
| `the anisette server sent a reply that is not valid` | that the URL is that of a server for version 3 of the protocol |
| `the anisette server did not provide a client description` | set `client_info` in `identity.plist` |

After a failure, the server is asked again after 10 seconds at the earliest. Machine data is used for up to 45 seconds.

## Signing in

```
darling-appleid sign-in --output token.plist
```

signs in to **your own** Apple ID and gets the token for the services that Xcode uses (`com.apple.gs.xcode.auth`). It needs the
two settings above. It asks for the Apple ID, the password and, if the account has two-factor authentication, the code on the
terminal. The code comes from a device that is signed in with the same Apple ID, or as a text message.

- The password cannot be given as an argument or in the environment. It is not stored, not logged, and not sent to anyone: Apple
  gets a proof that you know it (SRP).
- The anisette server does not get the Apple ID, the password, the code or the token.
- **The password is tried once.** Any error ends the program, because repeated attempts can lock the account. Only a code that was
  mistyped is asked for again, up to three times.

By default the token is written out (to a file with `--output`, or to the standard output). With `--xcode` instead, the sign-in
stores the account where `xcodebuild` and Xcode look for it, so that they find it with no arguments; see below. The two are
alternatives and cannot be combined.

### The token file

`--output` creates a new file with mode 0600 and never overwrites one. Without it, the same goes to the standard output, unless that
is a terminal. It is a property list:

| Key | Type | Meaning |
|-----|------|---------|
| `user_name` | string | the Apple ID as you typed it |
| `alternate_dsid` | string | the account's identifier (`adsid`) at Apple's account service |
| `application` | string | `com.apple.gs.xcode.auth` |
| `token` | string | the token |
| `expiry`, `duration` | integer | when the token ends and how long it is valid, as Apple sent them; their units are not confirmed |

Whoever has the token can use your account at the services that it is for, until it expires. Delete the file when it is not needed.

### Storing the account for Xcode (`--xcode`)

```
darling-appleid sign-in --xcode
```

signs in and stores the account where `xcodebuild` and Xcode read a developer account from, instead of writing the token out.
Afterwards they find the account with no extra arguments. It writes:

- An entry in the preference `DVTDeveloperAccountManagerAppleIDLists` of the `com.apple.dt.Xcode` suite. The entry is
  `{ identifier = <an opaque id>; username = <your Apple ID>; }`, in the array under the key `IDE.Identifiers.Prod`. The
  identifier is a fresh uppercase UUID. Signing in again with the same Apple ID reuses the existing identifier and updates the
  credential in place instead of adding a second entry; any other entry and any other key of the preference are left as they are.
- Three generic-password items in the keychain, which the entry's identifier and your Apple ID tie together:

  | Service | Account | Data |
  |---------|---------|------|
  | `Xcode-Username` | the identifier | your Apple ID |
  | `Xcode-Token` | your Apple ID | the token |
  | `Xcode-AlternateDSID` | your Apple ID | the account's alternate DSID |

  An item that is already there is replaced, so a later sign-in refreshes the token.

**The token is stored in the keychain as plain text.** This is how `xcodebuild` reads it back, and it is the same as for the token
file above: whoever can read these keychain items can use your account at the services the token is for, until it expires. The tool
does not add its own encryption on top. On Darling the keychain is Darling's own, and the items are not placed in any
code-signing-restricted access group.

### If Apple refuses the machine identity

Error -29004 means that Apple does not accept the machine identity. The password was not checked then. As far as is known, a refused
identity stays refused, and many new ones are: in one trial, four of five. `--new-identity-on-refusal` creates up to 5 new identities
(`--new-identity-on-refusal=N`: up to N, at most 20) until one is accepted. It is off by default, because each one registers another
device identity with Apple. The accepted one is stored, even if the sign-in then fails for another reason, and the old one is
kept as a backup. Refused ones are not stored. Every other error ends the program as usual.

### Other errors

| Message | Meaning |
|---------|---------|
| error -22406 | the Apple ID or the password is wrong |
| errors with another number, for example -20101 or -20970 | Apple's own text is shown. What these numbers mean is not known for certain; see whether you can sign in at <https://account.apple.com>, or, if the account is locked, at <https://iforgot.apple.com> |
| HTTP status 503 or 429 | Apple does not answer this computer at the moment; wait before you try again |
| `The certificate of gsa.apple.com is not trusted` | something intercepts the connection, or the date is wrong |
| `The server could not prove that it is Apple's service` | the connection does not lead to a server that knows your account |
| `Apple asks for the machine identity to be synchronised` | not implemented; create a new identity |

### Remarks on security

- The variant of SRP and the formats are those of Apple's service. The big numbers and AES-GCM come from LibreSSL, everything else
  from CommonCrypto.
- The session data that the service returns is encrypted but not authenticated by the protocol. Like the lookup of the addresses,
  its integrity depends on TLS.
- The password, its hash and the keys are overwritten in memory after use. Copies in Foundation's property lists and strings, such as
  the token, are not.

## Not implemented

- Repairing a machine identity that Apple's services want to be synchronised again.
- Accounts in the framework itself: `darling-appleid sign-in --xcode` makes the account available to `xcodebuild` and Xcode
  through the keychain and the preferences, but the `AuthKit` framework has no account API of its own yet.
- Reacting to a response in which a service refuses the header fields: the program gets the response as it is.

## Sources and tests

The behavior of `AKDevice` and `AKAppleIDSession` comes from black-box observation on macOS 27.3 and is pinned by
`tests/authkit-device.m`, `tests/authkit-appleidsession.m` and `tests/authkit-urlsessionconfiguration-context.m`. The anisette
protocol was learned from the client in [isideload](https://github.com/nab138/isideload) (MIT licence); no code was taken from it.
`tests/authkit-anisette.m` tests Darling's client against a server of its own on 127.0.0.1. `tests/authkit-appleid.py` does the
same for `darling-appleid`, with a server for Apple's side too, whose SRP is that of [pysrp](https://github.com/cocagne/pysrp) (MIT
licence). `tests/authkit-srp.m` checks the cryptography with the vectors of RFC 5054 and with vectors made with pysrp. The sign-in
protocol was also learned from isideload, and observed at Apple's service with a consenting account. Where `--xcode` stores the
account (the preference and the three keychain items) was observed black-box through the public `NSUserDefaults` and Security item
APIs of stock `xcodebuild`; `tests/authkit-xcode-account.m` pins the decision of what to write, and exercises the preferences and
keychain writes against a throwaway suite and a throwaway keychain of its own.

Apple's root certificate is the one that Apple publishes at <https://www.apple.com/certificateauthority/>.
