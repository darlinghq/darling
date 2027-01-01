# Network state seen by guest programs

`network-state.sh` builds these darling-xnu guest tests (in `src/external/xnu/darling/tests`) for x86_64 and i386
with the darling-skills guest toolchain and runs each one in a running Darling. Each `.c` file has a `.md` next to
it that says what it checks and that it passes on macOS.

| Test | What it covers |
|---|---|
| `route-socket-get` | `PF_ROUTE` `RTM_GET` and `RTM_GET_SILENT` answers, read right after the write |
| `getifaddrs-ipv6` | `NET_RT_IFLIST` lists IPv6 addresses and one interface record per interface |
| `ifreq-path-properties` | `SIOCGIFFUNCTIONALTYPE`, `SIOCGIFEXPENSIVE`, `SIOCGIFCONSTRAINED` and related ioctls |
| `necp-client` | `necp_open` and `necp_client_action`: path results, parameters, interface details |
| `kevent-sock` | `EVFILT_SOCK` events on a TCP connection |
| `so-nread` | `SO_NREAD` and `SO_NWRITE` on TCP and UDP sockets |
| `netsrc-control` | the `com.apple.netsrc` kernel control's source address answers |

The Network framework evaluates paths from the route socket, the interface list and these ioctls, and waits for
`EVFILT_SOCK` before a connection becomes ready, so these are what a program's `nw_path` and `nw_connection` state
depend on.

The script is not registered with ctest: ctest runs host-side tests only, and these need a running Darling. The
NECP evaluator itself has a host unit test in darlingserver (`darlingserver_necp_evaluator`), which ctest runs.

Run it with `DARLING_SKILLS=<checkout> sh tests/network-state.sh`; it prints `PASS:` or `FAIL:` per program and
architecture and exits 0 when all pass.
