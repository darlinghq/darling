# Darling

![Darling logo](https://darlinghq.org/img/darling250.png)

**Darling** is a runtime environment for macOS applications on Linux.

[GitHub](https://github.com/darlinghq/darling) · [Documentation](https://docs.darlinghq.org) · [Website](https://darlinghq.org)

---

## !!! Requirements

No kernel module is needed on the host: `darling-mach` was removed in 2023 and its `vchroot` lives
in user space now.

The launcher's default (root) mode mounts an overlay over the prefix and creates mount and PID
namespaces, so the container needs the capability to mount: `--cap-add SYS_ADMIN` is enough, and
`--privileged` also works.

## Usage

```bash
docker run --rm --cap-add SYS_ADMIN \
  darlinghq/darling darling shell echo "Hello from Darling"
```

To run without any added capability, start the container as a non-root user with `--user` and select
an unprivileged mode: `DARLING_ROOTLESS=1` (a user namespace of your own; the host and the container
have to allow unprivileged user namespaces) or `DARLING_NONROOT=1` (no namespaces and no mounts at
all, with the prefix as a plain copy of the system image). A launcher that is root inside the
container always uses the root mode, whatever the environment says, so these modes need `--user` to
take effect. See the [build instructions](https://docs.darlinghq.org/build-instructions.html) and the
launcher's own messages for what a given host allows.

## Tags

The images published here, including `latest`, are from April 2020. They still need the kernel module, so the
instructions above don't apply to them. To run a current Darling, build the image yourself as described below,
and use `darling` instead of `darlinghq/darling` in the commands above.

## Building locally

```bash
git clone --recursive https://github.com/darlinghq/darling.git
cd darling
docker build -f ci/Darling.Dockerfile -t darling .
```

The Dockerfile is based on Ubuntu 22.04, which has FFmpeg 4.4. Darling's CoreAudio uses the channel layout API
from FFmpeg 5.1, so the build is likely to fail until the image moves to a newer base.
