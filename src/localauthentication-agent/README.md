<!-- Copyright (C) 2027 Lubos Dolezel -->

# Local authentication agent

LAContext asks this agent, and the agent asks the Linux host: fprintd for a
fingerprint, polkit for "fingerprint or password".

## What it is, and what it is not

It confirms that the user is present, as far as the host's own services can
tell. There is no Secure Enclave, and there is no protection against other
programs of the same user: they can send the same requests to the host, or
change the program that asked. Authorization Services, the installer, sudo and
the keychain do not use the agent.

## How it works

launchd starts the agent for the first request of a session, and the agent
ends after two minutes without one. LocalAuthentication is its XPC client and
does not load AppKit. The name and the icon in the window belong to the process
that sent the message. One window is open at a time; other requests wait.

`canEvaluatePolicy:error:` blocks its caller, for at most three seconds. The
host starts fprintd on demand, so a service without an answer in that time
counts as silent, not as missing: later calls wait for it only for a moment
until it has answered. An evaluation blocks nobody and waits longer.

The password dialog belongs to the desktop's polkit agent. polkit takes the text
of a request only from privileged callers, so the dialog shows the fixed text of
Darling's action, and the agent's own window stays open beside it with the
program's name and reason.

`evaluatedPolicyDomainState` is a hash of the reader's name and the names of the
enrolled fingers. It stays the same when the agent or the host restarts.
fprintd does not tell whether a finger was enrolled anew under the same name, or
two readers of the same model apart, so such a change is not noticed.

polkit does not tell either whether the desktop has a polkit agent. Without one,
`canEvaluatePolicy:error:` says that the password is available and the
evaluation then fails with "not available".

Nothing is written to disk or to a log.

The host's polkit must find the action, see "Optional: fingerprint and password
prompts" in the README at the top.

## Tests

- `tests/src/localauthentication_request.c`: scan results, lockout and choices,
  on the host.
- `tests/localauthentication-host.py`: the whole path with stand-ins for both
  services on a private bus. Its head says what it needs.
