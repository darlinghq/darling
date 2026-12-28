# AGENTS.md

> **Note to human contributors and reviewers.** This document tells an AI
> agent how to behave *if* you use one. It is not permission to submit code
> you do not understand. You are responsible for every line in a PR you open,
> AI-assisted or not: you must be able to explain what it does, why it is
> correct, and why it follows the rules below, in your own words. "The agent
> wrote it and followed AGENTS.md" is not an acceptable answer to a reviewer's
> question, and a PR whose author cannot explain their own change may be
> closed regardless of how it was produced.
>
> When a maintainer asks a question on a PR or issue, we expect a reply from
> you, the human contributor, not from your AI assistant pasted verbatim, and
> not from the AI replying on your behalf. Maintainers are volunteering their
> time to review your contribution; having that time spent talking to a bot
> instead of you is disrespectful and such comments may be disregarded.

This project is a clean-room-style reimplementation of macOS/Apple platform
functionality. The goal is **API compatibility with the publicly documented
contracts**, while avoiding legal risk and low-quality, application-specific
hacks.

These rules apply to every agent and contributor. When a rule conflicts with
making a task "work", the rule wins. If you cannot complete a task without
breaking a rule, stop and say so (see Section 10).

---

## 1. Implement the documented contract, not a particular application

- Target the behavior described in public API documentation, public headers,
  standards, and RFCs. These are the source of truth.
- Never add special cases, bundle-ID checks, app-name checks, version sniffing,
  or "if this app calls it, return X" logic to make one application work.
- If an application fails, find the **general** documented behavior we got
  wrong or haven't implemented, and fix that.
- Where documentation is ambiguous or silent, first prefer the most
  conservative, spec-consistent behavior. If real-world compatibility requires
  more than that, follow Section 3 (Undocumented behavior and quirks). Never
  guess silently.
- Match documented error codes, return values, threading/reentrancy guarantees,
  and nullability contracts, not just the happy path.
- **Do not report success for work that was not done.** A function that
  cannot do its work yet returns a documented error. An application that is
  told a call succeeded misbehaves later, far away from the cause, and that
  is worse than a clear failure. This includes results that only look right,
  such as returning a copy of the first path from an operation that combines
  two. A stub that exists only so that programs can load must not return a
  value that means success, and a comment says that it is a stub. A function
  may do nothing if Darling has nothing for it to act on; say so in a comment.
- Do not use a stub to conceal missing implementation. In particular, do not
  fake successful data or side effects, weaken tests, or leave a TODO-only
  placeholder behind merely to make a build or application pass. Return the
  documented error or unsupported result, and comment that the function is a
  stub and why it cannot perform the operation.
- **Describe the behavior in code comments, not the application.** State the
  call and what the code has to provide, so that the comment holds for any
  caller. The application that led to it belongs in the PR or the issue. Name
  a program only where it is part of the evidence, such as the one that
  defines a file format or wrote a test file.

## 2. Follow the macOS layering and dependency hierarchy

Apple's platform is a stack: higher-level frameworks are built on lower-level
frameworks and libraries. Applications are written against that stack and
implicitly rely on its structure. Our implementation must have the same shape.

- **Mirror the layering.** If framework A sits on top of library B on macOS,
  our A must be implemented on top of our B, through B's interfaces. Do not
  re-implement B's functionality privately inside A.
- **Fix things at the right layer.** A bug or missing behavior belongs in the
  lowest layer where it originates. Do not patch it in a higher layer to hide
  a lower-layer defect, and do not duplicate logic across layers.
- **Preserve the compatibility assumption between layers.** Applications that
  use framework A assume library B is compatible with what A needs, and
  applications may also call B directly alongside A. Changes to B must keep
  both usage patterns working. Behavior, object identity, ownership, error
  propagation, and state shared between layers must be consistent whether an
  application enters through A or through B.
- **No dependency inversions.** Lower layers must not depend on higher layers,
  and no cyclic dependencies may be introduced. Do not make a layer reach
  around the one directly beneath it unless that is how macOS does it.
- **Preserve interposition and substitution points.** Where applications or
  system components can observe or override a lower-level call (callbacks,
  delegates, notifications, dynamic dispatch), the higher layer must go
  through that same path rather than a private shortcut.
- **Establish the hierarchy from evidence.** Use public documentation,
  published architecture overviews, public headers (what imports or wraps
  what), linkage visible via public tooling (e.g. which libraries a public
  binary declares as dependencies), and backtraces provided under Section 7.
  If the correct layer for something is unclear, ask (Section 10).
- **Place quirks at the layer where they originate**, not where they were first
  noticed.

## 3. Undocumented behavior and quirks

Public documentation is incomplete, and real applications sometimes depend on
behavior the original implementation exhibits but never documented. We support
such quirks deliberately and carefully, as a last resort, never casually and
never as a shortcut.

### When a quirk may be implemented

All of the following must hold:

1. **Documented behavior is insufficient.** The public contract, standards, and
   conservative interpretation do not produce correct compatibility.
2. **There is acceptable evidence** that the original behaves this way (see
   "Acceptable evidence").
3. **It is general.** The quirk is a property of the API under certain inputs or
   states, not a reaction to a specific application. Test: would any
   application making the same call get the same result? If the behavior only
   triggers for a given bundle ID, app name, version, or call pattern unique
   to one app, it is a hack and is forbidden (Section 1).
4. **It is the minimal behavior needed.** Replicate the observable effect, not
   guessed internals. Do not speculate about why the original does it.

### Acceptable evidence (strongest first)

- Public, license-clean documentation from other sources: Apple technical
  notes, release notes, WWDC material, published books, reputable third-party
  write-ups of observed behavior (paraphrased, never copied).
- Black-box observation of the original through its public API, captured as a
  reproducible behavioral test (inputs, outputs, error codes, OS version).
- **Backtraces from real macOS** supplied by a human (see Section 7). These are
  evidence of *what called what, in what order, in what context*, which makes
  them especially valuable for layering (Section 2), call ordering, threading
  context, and error propagation. They show behavior, not implementation.
- Multiple independent, credible reports of the same observed behavior from
  public bug trackers, forums, or other open-source compatibility projects,
  cited by link. Summarize them; do not copy code from them.
- A strong inference (e.g. a documented sibling API behaves this way, and
  applications widely rely on it), clearly labeled as inference with the
  reasoning stated. Inference alone is the weakest tier and requires
  maintainer approval.

### Never acceptable evidence

- Disassembly, decompilation, or instruction-level inspection of Apple
  binaries (except Apple code shipped inside an application, inspected for
  diagnosis as Section 7 allows), and leaked or confidential Apple material. (Backtraces supplied
  under Section 7 are not in this category; disassembly listings that
  accompany them are. Neither is inspection of a third-party application's own
  code, which is permitted for diagnosis under Section 7 — but what it yields
  is a lead to confirm, not evidence of how the Apple API behaves.)
- Apple's corecrypto source (see Section 5), or any restricted source.
- Verbatim code from third-party projects with an undeclared or incompatible
  license. Other compatibility projects may inform *what* the quirk is, not
  *how* we write it.

### How to implement a quirk

- **Isolate it.** Put the quirk behind a clearly named helper or branch so it
  can be found, reviewed, and removed. Do not scatter it through mainline
  logic.
- **Mark it in a code comment.** Every quirk carries a comment starting with
  the tag `QUIRK:` placed directly at the quirk. The comment must be
  self-contained and state:
  - the observed behavior, in neutral terms,
  - the evidence and its tier (and a link if public),
  - affected OS versions, if known,
  - the test that pins it.

  Example:
  ```c
  // QUIRK: returns EINVAL instead of success for zero-length input.
  // Not documented. Evidence: black-box observation on macOS 14.x
  // (tier 2); same behavior reported in <public URL>.
  // Test: test_quirk_zero_length_input_returns_einval
  ```
- **Test it.** Add a test that fails without the quirk. The test name or a
  comment must make clear it covers a quirk and reference the same behavior
  the code comment describes.
- **Scope by OS version only if the evidence shows version dependence.** Never
  scope by application.
- **Do not weaken documented behavior** for cases the documentation does cover.
  A quirk applies only to the gap.
- **Security-sensitive quirks** (crypto, authentication, sandboxing, signature
  or certificate validation, memory safety) are never implemented without
  explicit maintainer approval. Compatibility must not silently weaken
  security.

### Distinguishing quirks from hacks

| Quirk (allowed, with evidence) | Hack (forbidden) |
|---|---|
| API returns a specific error code for an undocumented edge-case input, for all callers | Return a canned value when the caller is `com.vendor.App` |
| Preserves an observed ordering or default value that many apps rely on | Skip a failing call because one app crashes on it |
| Marked with a `QUIRK:` comment, evidence stated, and pinned by a test | Explained only by "makes app X work" |

If the real-world trigger was one application, use that only to *discover* the
behavior. Then reproduce the general behavior with a standalone test that does
not involve that application.

## 4. No verbatim copying; use sources for understanding only

- Do not copy code, comments, distinctive structure, or test fixtures verbatim
  (or near-verbatim) from any external source unless its license is explicitly
  declared and permissive **and** compatible with this project's license.
- "Found on the internet / in a repo / in a gist / in a Stack Overflow answer"
  is not a license. No declared license means no permission.
- Third-party code you discover may inform your understanding of *what* needs
  to be done. Close it, then write the implementation independently, in your
  own structure and style.
- If permissively licensed code is genuinely reused, it must be recorded
  (source URL, commit, license, copyright notice) in the PR and in the
  project's third-party notices, and required attribution must be preserved.
- Do not reproduce Apple's documentation prose verbatim in comments or docs.
  Paraphrase and link to the public documentation instead.

## 5. CoreCrypto (and alike): absolute prohibition (highest priority)

- Apple's open-source CoreCrypto (corecrypto) is under a license that is
  incompatible with this project. **No code from it may ever enter this
  codebase under any circumstances**: not copied, not translated to another
  language, not "lightly refactored", not reproduced from memory, not used as
  a line-by-line reference while writing.
- **This extends to any other Apple source we cannot freely use, however it
  became available.** Apple occasionally publishes source for a component
  under terms that make the *source available to read* without it being
  *free/open-source software* we can actually use here (e.g.
  viewing/research-only terms, no-redistribution or no-derivative clauses,
  patent carve-outs, or anything short of a license compatible with this
  project's license). The same is true, with even less ambiguity, of Apple
  source that was *leaked* rather than intentionally released — i.e. it
  became "available" through a breach, an unauthorized dump, or similar,
  with no license from Apple at all. It makes no difference whether such
  source arrived via an official-looking release or a leak, how it was found
  (a public repo, a forum, a pastebin, a torrent, etc.), or whether it
  carries Apple's name or copyright notice: if it is not under a license
  compatible with this project's license, it is restricted material, full
  stop, and every rule in this section that applies to corecrypto applies
  identically to it, whether or not it is named here: no copying,
  translating, "light refactoring", reproduction from memory, or use as a
  line-by-line reference; no pasting it into prompts, tool calls, scratch
  files, or PR text; implementation only from the public API contract,
  published standards, and public test vectors; and the same mandatory human
  review step below before any PR touching a reimplementation of it can be
  merged. If you are unsure whether source you have encountered falls into
  this category, treat it as if it does and ask a maintainer (Section 10)
  before using it for anything beyond understanding the public contract.
- Do not open, quote, summarize, or paste corecrypto source into prompts, tool
  calls, scratch files, or PR text.
- Implement CoreCrypto-compatible APIs from: the public API contract,
  published standards (FIPS, NIST SP, RFCs), and public test vectors (e.g.
  NIST CAVP, Wycheproof, RFC appendices).
- Prefer well-known, permissively licensed, vetted crypto implementations as
  backends over writing primitives from scratch. Do not invent cryptography.
- Treat anything resembling corecrypto's internal structure, naming of
  internals, or algorithms-as-written as a red flag. If you notice that your
  output might be derived from it, discard it and start over from the
  standards, then tell the maintainers.
- Backtraces that pass through corecrypto may be used only to understand which
  public API calls into it and in what order. They must never be used to infer
  or reconstruct anything about corecrypto's internals.
- Quirks in crypto code require explicit maintainer approval (Section 3).
- **Mandatory human review step.** Any PR touching the CoreCrypto
  reimplementation, or the reimplementation of any other component covered by
  the extension above, requires an explicit, separate check — stated by the
  author and verified by the reviewer, not merely assumed because
  "AGENTS.md was followed" — that the diff does not contain verbatim or
  near-verbatim code from Apple's corecrypto (or the other component's)
  source (including variable/field names, comments, or distinctive structure
  copied from it). This check must be performed by reading the actual diff
  side-by-side with knowledge of corecrypto's public layout/API (never its
  source, per above), not by
  asking an AI agent to self-certify its own output. If a reviewer cannot
  confirm this, the PR must not be merged until a maintainer with corecrypto
  familiarity confirms it.

## 6. No leftover runtime validation or debugging code

Debugging aids must never be present in final commits or PRs. This includes:

- Writing to temp files, or dumping buffers/state/arguments to disk or stdout
  when some condition occurs.
- `printf`/`NSLog`/`println!`/`print` debugging, ad-hoc logging, or
  `abort()`/`assert` probes added only to observe application behavior.
- Environment-variable, file-existence, or flag-gated "diagnostic" paths that
  exist only to inspect the behavior of a particular app.
- Commented-out debugging code, `TODO remove`, or `HACK` markers left behind.

Unit tests, integration tests, and *intentional, documented* logging that is
part of the product's design are fine and encouraged. Before finishing any
task, review the full diff specifically for leftover probes.

## 7. Provenance and clean-room hygiene

- **No disassembly or decompilation of Apple binaries**, and no use of leaked
  or confidentially obtained Apple source, internal documents, or NDA-covered
  material. If you suspect something is such material, do not use it. This
  restriction is about Apple's code; third-party applications we are trying to
  run are treated separately below.
- Black-box observation of public API behavior is the primary way we discover
  quirks. Record findings as behavioral specifications and tests (inputs,
  outputs, OS version), not as descriptions of internals.
- Every PR must include a short **Provenance** note: what sources informed the
  change (public docs, standards, test vectors, black-box observations,
  backtraces), and confirmation that no restricted material was used.
- Keep research notes separate from implementation: describe observed behavior
  in neutral terms ("function X returns error E for input class Y"), not in
  terms of someone else's code.

### Backtraces from macOS

Backtraces captured from a real macOS system are permitted evidence and are
part of our clean-room process. They are observations of runtime behavior, not
decompilation.

**Who provides them.** A human contributor captures the backtrace on a
macOS system they are entitled to use (e.g. from a debugger, a crash report,
or a sampling tool) and supplies it as input. Agents must not attempt to
obtain backtraces by disassembling, unpacking, or otherwise inspecting Apple
binaries themselves.

**What they may be used for:**

- Learning the call hierarchy: which framework or library calls which, and
  through which public entry points (feeds Section 2).
- Learning ordering, threading and queue context, callback and delegate
  invocation paths, and where errors originate and propagate.
- Confirming that a public API is implemented on top of another public API.
- Supporting a quirk as evidence (Section 3), together with a reproducible
  test.

**What they must not be used for:**

- Reconstructing function bodies, algorithms, data structures, or control flow
  inside a function. A stack tells you who called whom, not how a function
  works.
- Using instruction offsets, register contents, raw memory dumps, or
  disassembly that may accompany a trace. If a supplied trace contains such
  material, ignore it and ask the contributor to remove it. Do not use it.
- Adding private or undocumented symbols to our public surface merely because
  they appear in a trace. Implement a private symbol only when public-layer
  behavior requires it, it is general, and a maintainer approves.
- Copying symbol names into our code as a way to mimic internal structure.
  Our internals are named and organized by our own design. Only the public API
  and the layering are dictated by compatibility.

**Hygiene for supplied traces:**

- Strip personal data, paths containing usernames, hostnames, tokens, and
  application-private information before sharing.
- State the macOS version and architecture, and how the trace was captured.
- In the PR, summarize what was learned from the trace in neutral terms
  ("API X is entered via Y, then delegates to Z on a background queue"). Do
  not commit raw traces to the repository unless a maintainer agrees.

### Reverse engineering third-party (non-Apple) software

The prohibitions above are about **Apple's** binaries and restricted Apple
source. They do not cover the applications we are trying to run. Inspecting a
third-party, non-Apple application — including disassembling or decompiling it
— is **permitted** when the purpose is to find out why it crashes or
misbehaves under Darling.

The reason is that such an application is not something we reimplement. We
never need its code; we need to know *how it talks to the Apple APIs we
provide*. Looking at the failing call site to see which API was called, with
which arguments, and what it expected back tells us what our implementation
got wrong. That is a diagnostic activity, and its output is a bug report about
Darling, not a transcription of someone else's program.

**What it may be used for:**

- Identifying the API call, selector, argument values, or structure layout
  involved in a crash or misbehavior, and what the application expected.
- Determining which Apple framework or library the application entered, and
  through which public entry point (feeds Section 2).
- Deciding whether our behavior deviates from the documented contract, and if
  the documentation is silent, gathering a lead to confirm by black-box
  observation under Section 3.
- Writing a *standalone* reproducer that makes the same calls, so the fix can
  be tested without the application.

**What it must not be used for:**

- Reproducing the application's own code, algorithms, assets, or data
  structures in Darling, in any form — copied, translated, or paraphrased from
  its disassembly. Section 4 applies in full.
- Circumventing licensing, DRM, copy protection, activation, or anti-tampering
  in the application. We fix compatibility; we do not defeat protection
  mechanisms. If an application only fails because of such a mechanism, stop
  and ask (Section 10).
- Justifying an application-specific hack. Whatever is learned must still
  result in a general fix to the documented or quirk behavior of our API
  (Sections 1 and 3). The application is how the bug was *discovered*, never
  what the fix is keyed on.
- Inspecting Apple frameworks or libraries that the application merely
  carries a copy of, where Darling provides (or intends to provide) its own
  implementation of that framework. Those remain off limits; see "Apple code
  shipped inside an application" below for the narrow exception.

**Apple code shipped inside an application.** Some applications are built on
an Apple runtime that ships inside them rather than with the OS (for example a
classic title that is a HyperCard Player with its stack). When such an
application fails under Darling, that bundled Apple code may be inspected,
including by disassembly, under the same rules as the application's own code,
for one purpose only: to find which Darling API call or result it checks and
what it expects. The reason the general ban exists is to keep us from
reimplementing Apple frameworks from their own disassembly; diagnosing a
bundled runtime reimplements nothing. In addition:

- Never reproduce, translate or paraphrase the bundled code, its structure or
  its internal names, and never use it as a reference for reimplementing that
  runtime or any Apple framework.
- This does not extend to frameworks and libraries that are part of the OS
  Darling implements, to the dyld shared cache, or to Apple standalone
  applications run on their own; those stay under the general ban.
- Record findings in neutral, API-facing terms in research notes, not in the
  repository. The fix must be a general one grounded in the documented
  contract or admissible evidence, pinned by a standalone test.
- The Provenance note must say that bundled Apple code was inspected for
  diagnosis, and which API behavior was identified.

**Hygiene:**

- Only inspect software you are lawfully entitled to possess and run.
- Record findings in neutral, API-facing terms ("the application calls X with
  a NULL second argument and expects errSecParam"), not as a description of
  the application's internals. Do not paste disassembly listings into the PR,
  commit messages, issue comments, or the repository.
- Say in the Provenance note that a third-party application was inspected, and
  name the general behavior that was identified — the fix itself must stand on
  the public contract or on evidence admissible under Section 3.

## 8. Tests

- Every new API behavior needs tests derived from the **documented contract**,
  public standards, or (for quirks) reproducible black-box observation, not
  from one application's traffic.
- Layering-relevant behavior (e.g. a higher-level framework correctly
  delegating to the lower-level library, shared objects behaving identically
  across layers) should be covered by tests that exercise both entry points.
- Include negative and edge-case tests (error codes, invalid arguments,
  nullability, boundary sizes), especially for crypto and parsing code.
- Test vectors must come from public, license-clean sources; cite them.
- Never weaken or delete a failing test to make a change pass. Fix the cause or
  raise it.
- **Run the test on macOS first.** A test that says how macOS behaves has to
  pass natively on a real Mac, on a version that has the API, before Darling is
  changed to match it. If it fails there, find out why first. Usually the test
  is wrong. If macOS really differs from its documentation, or between
  versions, follow Section 3. State the macOS versions in the PR. If you have
  no Mac to run it on, say so in the PR, so that a maintainer knows it still
  has to be done.
- **Show that the test fails without the change.** For a fix or new behavior,
  run the test on current master without your change as well as with it. A test
  that passes both ways does not show that there was a bug or that the change
  fixes it. A PR that only adds tests for existing behavior says so.
- **Initial values are behavior too.** Do not assume that a property of a new
  object starts at `0`, `nil` or the value of a similar property. Create the
  object on a real Mac, read the property through the public API, and pin the
  value in the test. If you could not check it, say in the PR which values are
  unverified (Section 10 applies if applications depend on them).

## 9. Quality and security expectations

- No `unsafe`/unchecked memory handling without justification in a comment.
- Crypto code: constant-time comparisons for secrets, zeroize key material, no
  secrets in logs, no custom primitives.
- Add or update dependencies only if the license is compatible; list new
  dependencies and their licenses in the PR.
- Keep public API signatures binary- and source-compatible with the documented
  Apple API. Don't add public symbols that aren't part of the contract without
  maintainer sign-off.

## 10. When to stop and ask

Stop and ask a maintainer instead of proceeding when:

- Compatibility seems to require behavior that is undocumented, and the only
  way to learn it would be to look at proprietary or restricted code.
- A needed quirk has only inference-tier evidence, is security-sensitive, or
  could only be confirmed by looking at proprietary or restricted code.
- You cannot tell whether observed behavior is general or specific to one
  application.
- You cannot tell which layer a piece of functionality belongs to, or a change
  would require breaking the layering (upward dependency, cycle, or bypassing
  a layer).
- A supplied backtrace includes disassembly, register or memory contents, or
  anything that looks like it came from restricted material.
- You are unsure whether a source's license permits use.
- A fix appears to require an application-specific workaround.
- An application appears to fail because of its licensing, DRM, copy
  protection, activation, or anti-tampering mechanism rather than because of
  an API incompatibility.
- You suspect you have encountered, or produced something derived from,
  Apple's corecrypto or other restricted code.

## 11. PR checklist

- [ ] Behavior follows public documentation/standards; no app-specific hacks
- [ ] No function reports success for work it does not do; code comments
      describe behavior, not the application that led to it (Section 1)
- [ ] Implementation respects the macOS layering: built on the correct lower
      layer, fix placed at the right layer, no upward dependencies or cycles
- [ ] Any undocumented behavior is isolated, marked with a self-contained
      `QUIRK:` comment (behavior, evidence, test), pinned by a test, and not
      application-specific
- [ ] Any backtrace used was human-supplied, sanitized, used only for
      hierarchy/ordering/context, and summarized neutrally in the PR
- [ ] No verbatim third-party code; any reused code is licensed, attributed,
      and listed
- [ ] If a third-party application was reverse engineered to diagnose the
      issue (Section 7): it informed only which API call failed and how, no
      disassembly is included, nothing from it was reproduced in Darling, and
      the fix is general rather than keyed on that application
- [ ] No corecrypto-derived code or reference, nor from any other
      source-available-but-not-free-software Apple release (Section 5)
- [ ] If this PR touches the CoreCrypto reimplementation, or any other
      component covered by Section 5's extension: a human reviewer has
      explicitly checked the diff for verbatim/near-verbatim code from
      Apple's source (not merely assumed compliance)
- [ ] The PR author can explain, in their own words, what this change does
      and why it is correct, and will personally respond (and not AI) to
      maintainer questions on this PR
- [ ] No debugging/probe code left in the diff
- [ ] Tests added from contract/standards/observation; vectors cited
- [ ] Tests of macOS behavior pass natively on a Mac (version stated), or the
      PR says that this was not checked; for a fix or new behavior, the tests
      fail (or do not build) on current master without the change
- [ ] Provenance note included
- [ ] Not already on current master or in another pull request; rebased; no
      unexplained submodule pin changes; one concern only (Section 15)
- [ ] Public headers declare only what the macOS SDK declares, with its
      availability; new SDK header links resolve (Section 16)
- [ ] New dependencies' licenses checked
- [ ] Required packages installed during this task are covered by the
      installation/build documentation for the relevant OS; missing entries
      and newly introduced dependencies are documented in this PR
- [ ] New Blocks usage in code with a ppc slice is guarded, and new
      Objective-C classes compile for the fragile runtime (Section 14)


## 12. Agent skills for working on Darling

How-to guides for agents are kept in a separate repository,
[darlinghq/darling-skills](https://github.com/darlinghq/darling-skills):
building and installing a change, running tests inside the guest (including
GUI tests on X11 and Wayland), debugging with lldb, checking which APIs an
application needs, and contributing AppDB reports. Its README explains how to
install them for Claude Code and other agents.

- If your harness supports skills, install them. Otherwise read the matching
  `SKILL.md` before building, testing or debugging a change at runtime.
- The skills describe *how* to do things. This file describes *what* is
  allowed. Where they conflict, this file wins.
- Improvements to the skills go to the darling-skills repository, not here.

## 13. Keep installation and build documentation current

Users must be able to build the current master branch by following the
installation and build instructions for their operating system.

- When you install an additional package to build, install, or run Darling,
  check whether the instructions for that operating system already list it.
  If it is required and missing, update those instructions.
- This applies both to dependencies introduced by your change and to
  existing dependencies whose omission you discover while working.
- Include the documentation update in the same PR as your changes. Before
  submitting the PR, review the packages installed during the task and
  ensure every required dependency is documented.
- Use the correct package names and installation commands for the relevant
  operating system, distribution, and version. Do not assume package names
  are identical across distributions.
- Distinguish required dependencies from optional feature dependencies.
  Document any additional repository setup or minimum version needed.
- Packages used only for temporary debugging or agent tooling do not belong
  in the general installation instructions.

### What not to do

- Do not install a required package locally and leave the corresponding
  installation or build instructions unchanged.
- Do not defer dependency documentation to a later PR or assume users will
  discover missing packages from build errors.
- Do not record required dependencies only in the PR description, commit
  message, issue, or agent notes. Update the user-facing instructions.
- Do not copy your entire local package list into the documentation.
  Include only dependencies Darling actually needs, with optional ones
  clearly identified.
- Do not guess package names, supported versions, or installation commands
  for operating systems you have not checked.
- Do not remove dependencies from the instructions merely because your
  own machine builds without explicitly installing them; they may already
  be installed or provided transitively.
- Do not change unrelated OS instructions without evidence that the same
  dependency or correction applies there.

### Verification

- State which operating system and version you used to verify the updated
  instructions. Do not claim verification on systems you did not test.

## 14. Code built for the legacy i386 and PowerPC slices

Some frameworks and libraries are also built as 32-bit slices that do not
have the features of the modern 64-bit toolchain and runtime. New code in
them must still compile and work there.

### Blocks in code that has a PowerPC slice

A library or framework has a PowerPC slice when its `CMakeLists.txt` builds
one, either with the `PPC` option of `add_circular()` or with one of the
`darling_ppc_*()` functions from `cmake/darling_ppc.cmake` (usually inside
`if (DARLING_PPC)`). The ppc slice is compiled from the same sources by a GCC
cross toolchain, and GCC has no support for Blocks.

- In such a library, every new use of Blocks must be guarded with
  `#if __BLOCKS__`. This covers block literals (`^{ ... }`), block pointer
  types (`void (^)(void)`), and calls to APIs that take a block.
- Give the `#else` branch the same behavior through a non-block route, such
  as the function-pointer variant of the API (`dispatch_async_f` for
  `dispatch_async`) or a callback that receives a context pointer. See
  `NavDialogRun` in
  `src/frameworks/Carbon/NavigationServices/src/Navigation.m`.
- An API that exists only in a block-taking form is declared and
  implemented under `#if __BLOCKS__` only, in its header as well as in its
  implementation.
- This also applies to shared headers and to code that a library with a ppc
  slice compiles from elsewhere in the tree.

### Objective-C classes and the fragile runtime

The i386 and ppc slices use the legacy ("fragile") Objective-C runtime, where
`__OBJC2__` is not defined. Every new Objective-C class must compile for that
runtime:

- Declare all instance variables in the class's `@interface` block. The
  fragile runtime does not allow instance variables in class extensions or in
  `@implementation`.
- Do not rely on auto-synthesized properties. Back each property with an
  instance variable declared in `@interface` and `@synthesize` it explicitly,
  or write the accessors yourself.
- Use manual retain/release. ARC and `__weak` are not available on the
  legacy runtime.
- On the fragile runtime the instance variable layout of a class is part of
  its binary interface, because subclasses compiled against the header
  contain it. Keep the layout of a public class consistent with the public
  SDK header, and keep extra private state behind one private pointer
  instead of adding instance variables.
- Check this by building the i386 slice, and the ppc slice as well when the
  library has one.

## 15. Before you open a pull request

Darling is spread over many repositories and master moves quickly.

- **Check that it is still missing.** Update to current master, including the
  submodules, and search all of it for the symbol, class or behavior, not only
  the framework you are working in. A class may be provided by another
  framework or by the Swift overlays in `src/external/swift`. Do not add a
  second copy. If it is in the wrong library, move or re-export it.
- **Check the open and closed pull requests** of the repository that owns the
  code. If one already covers the change, build on it. If one was closed, read
  why.
- **Rebase before you submit,** and read the diff against current master. It
  must not undo work that was merged while you were developing.
- **Leave the submodule pins alone** unless a maintainer asks. Send the change
  to the submodule's own repository. The maintainer's "Update submodules"
  action moves the pin after the change is merged. Exceptions are a submodule
  that the action skips and a pin that breaks master. Then move only that pin,
  to a commit that is already merged in the submodule's repository, on the
  branch that `.gitmodules` names (the default branch if it names none), and
  explain why.
- **One concern per pull request.** Unrelated fixes go into separate pull
  requests, so that a finished one does not wait for one that needs work.
  Documentation required by Section 13 stays with the change.

## 16. Public headers

Applications, Darling's own frameworks and the Swift overlays are compiled
against the headers of the SDK and the frameworks.

- **Declare only what the macOS SDK declares,** with the same names, types and
  argument order. Do not add helpers of our own, even if they look like they
  belong there. Put them in a private header, or under `#ifdef DARLING` if
  Darling's own code needs them there.
- **Do not redeclare another framework's protocol.** Import the framework that
  owns it, or, if that would be an upward or cyclic dependency (Section 2),
  forward-declare it with `@protocol Name;`. Without modules, clang ignores
  the second definition, and in SDK headers it does so without a warning. With
  modules, and so in Swift, a copy that differs from the original, such as an
  empty one, fails with "has different definitions in different modules" once
  both frameworks are imported and the protocol is used.
- **Give newer API its availability.** The default deployment target is macOS
  11.0, but Foundation, CoreFoundation and most of Cocotron are compiled for
  10.10. A declaration that uses a type from a later version needs its own
  `API_AVAILABLE`, as in Apple's SDK. Without it, clang warns
  (`-Wunguarded-availability-new`, for types from 10.13 on) in every file that
  includes the header and is compiled for an older version.
- **A header symlink in the SDK must resolve in the same change.** Most
  headers in the SDK's `usr/include` are links into submodules. Add the link
  only when the submodule pin already has the file. The build of the PowerPC
  toolchain stops at a broken link there, and its workflow does not run for
  PRs that only touch `Developer/`, so the failure shows up after the merge.
  With the submodules checked out, `find -L <SDK>/usr/include -type l` must
  not list a link that you added.
