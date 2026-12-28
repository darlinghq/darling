// SPDX-License-Identifier: GPL-3.0-only
// strerror for the Darwin errno numbers 0 to 107. Own wording; the texts in strerror_kept.tsv are the common POSIX phrases (see PROVENANCE.md).
// Fixed-width rows, not a pointer table: pointers would need rebase opcodes.
#include <errno.h>
#include <stdio.h>
#include <string.h>

#define WIDTH 48

static const char table[][WIDTH] = {
	[0] = "No error",
	[1] = "Operation not permitted", /* EPERM */
	[2] = "No such file or directory", /* ENOENT */
	[3] = "No such process", /* ESRCH */
	[4] = "A signal ended the call early", /* EINTR */
	[5] = "Input/output error", /* EIO */
	[6] = "Device not present", /* ENXIO */
	[7] = "Argument list too long", /* E2BIG */
	[8] = "Exec format error", /* ENOEXEC */
	[9] = "Bad file descriptor", /* EBADF */
	[10] = "Process has no children to wait for", /* ECHILD */
	[11] = "Locking would deadlock", /* EDEADLK */
	[12] = "Cannot allocate memory", /* ENOMEM */
	[13] = "Permission denied", /* EACCES */
	[14] = "Pointer outside the process address space", /* EFAULT */
	[15] = "Not a block device", /* ENOTBLK */
	[16] = "Target is in use by something else", /* EBUSY */
	[17] = "File exists", /* EEXIST */
	[18] = "Rename or link across filesystems", /* EXDEV */
	[19] = "Device does not support the operation", /* ENODEV */
	[20] = "Not a directory", /* ENOTDIR */
	[21] = "Is a directory", /* EISDIR */
	[22] = "Invalid argument", /* EINVAL */
	[23] = "System-wide open file table is full", /* ENFILE */
	[24] = "Too many open files", /* EMFILE */
	[25] = "Inappropriate ioctl for device", /* ENOTTY */
	[26] = "Program file is being executed", /* ETXTBSY */
	[27] = "Exceeds maximum file size", /* EFBIG */
	[28] = "No space left on device", /* ENOSPC */
	[29] = "Cannot seek on a pipe or terminal", /* ESPIPE */
	[30] = "Read-only file system", /* EROFS */
	[31] = "Link count limit reached", /* EMLINK */
	[32] = "Broken pipe", /* EPIPE */
	[33] = "Input outside the function's domain", /* EDOM */
	[34] = "Result does not fit the range", /* ERANGE */
	[35] = "Resource temporarily unavailable", /* EAGAIN */
	[36] = "Operation has started and not finished", /* EINPROGRESS */
	[37] = "An operation is already underway", /* EALREADY */
	[38] = "Descriptor is not a socket", /* ENOTSOCK */
	[39] = "No peer address given", /* EDESTADDRREQ */
	[40] = "Datagram larger than the protocol allows", /* EMSGSIZE */
	[41] = "Socket type does not match the protocol", /* EPROTOTYPE */
	[42] = "Unknown option for this protocol level", /* ENOPROTOOPT */
	[43] = "No implementation of that protocol", /* EPROTONOSUPPORT */
	[44] = "No implementation of that socket type", /* ESOCKTNOSUPPORT */
	[45] = "Not supported here", /* ENOTSUP */
	[46] = "No implementation of that protocol family", /* EPFNOSUPPORT */
	[47] = "Address family unsupported", /* EAFNOSUPPORT */
	[48] = "Local address is taken", /* EADDRINUSE */
	[49] = "Address not available", /* EADDRNOTAVAIL */
	[50] = "Network interface is down", /* ENETDOWN */
	[51] = "No path to that network", /* ENETUNREACH */
	[52] = "Connection dropped by network reset", /* ENETRESET */
	[53] = "Connection aborted locally", /* ECONNABORTED */
	[54] = "Connection reset by peer", /* ECONNRESET */
	[55] = "Kernel network buffers exhausted", /* ENOBUFS */
	[56] = "Socket already has a peer", /* EISCONN */
	[57] = "Socket has no peer", /* ENOTCONN */
	[58] = "Socket was shut down for sending", /* ESHUTDOWN */
	[59] = "Reference limit for passing descriptors", /* ETOOMANYREFS */
	[60] = "Operation timed out", /* ETIMEDOUT */
	[61] = "Connection refused", /* ECONNREFUSED */
	[62] = "Too many levels of symbolic links", /* ELOOP */
	[63] = "File name too long", /* ENAMETOOLONG */
	[64] = "Remote host not responding", /* EHOSTDOWN */
	[65] = "No route to host", /* EHOSTUNREACH */
	[66] = "Directory not empty", /* ENOTEMPTY */
	[67] = "Process limit reached", /* EPROCLIM */
	[68] = "User limit reached", /* EUSERS */
	[69] = "Usage limit for the user or group reached", /* EDQUOT */
	[70] = "NFS handle no longer valid", /* ESTALE */
	[71] = "Remote path nested too deeply", /* EREMOTE */
	[72] = "Malformed RPC request", /* EBADRPC */
	[73] = "RPC version mismatch", /* ERPCMISMATCH */
	[74] = "RPC program unavailable", /* EPROGUNAVAIL */
	[75] = "RPC program version mismatch", /* EPROGMISMATCH */
	[76] = "RPC procedure unavailable", /* EPROCUNAVAIL */
	[77] = "Lock table exhausted", /* ENOLCK */
	[78] = "Call not implemented by this system", /* ENOSYS */
	[79] = "File kind not accepted for this use", /* EFTYPE */
	[80] = "Credentials rejected", /* EAUTH */
	[81] = "Credentials must be supplied first", /* ENEEDAUTH */
	[82] = "Device has no power", /* EPWROFF */
	[83] = "Device reported an error", /* EDEVERR */
	[84] = "Value does not fit the target type", /* EOVERFLOW */
	[85] = "Invalid executable or library", /* EBADEXEC */
	[86] = "Executable built for another CPU type", /* EBADARCH */
	[87] = "Incompatible shared library version", /* ESHLIBVERS */
	[88] = "Corrupt Mach-O file", /* EBADMACHO */
	[89] = "Cancelled before completion", /* ECANCELED */
	[90] = "IPC object no longer exists", /* EIDRM */
	[91] = "Queue holds no message of that type", /* ENOMSG */
	[92] = "Illegal byte sequence", /* EILSEQ */
	[93] = "Attribute is not set on this file", /* ENOATTR */
	[94] = "Corrupt message", /* EBADMSG */
	[95] = "Multihop not supported", /* EMULTIHOP */
	[96] = "No data available on stream", /* ENODATA */
	[97] = "Link has been severed", /* ENOLINK */
	[98] = "Out of stream resources", /* ENOSR */
	[99] = "Not a stream device", /* ENOSTR */
	[100] = "Protocol failure", /* EPROTO */
	[101] = "Stream ioctl timed out", /* ETIME */
	[102] = "Socket operation not supported", /* EOPNOTSUPP */
	[103] = "No matching policy", /* ENOPOLICY */
	[104] = "Protected state is permanently unusable", /* ENOTRECOVERABLE */
	[105] = "Lock owner terminated", /* EOWNERDEAD */
	[106] = "Send queue has no room", /* EQFULL */
	[107] = "Insufficient capabilities", /* ENOTCAPABLE */
};

#define KNOWN(e) ((e) >= 0 && (e) < (int)(sizeof table / sizeof *table))

// XSI form: 0, or ERANGE when the text was cut (the buffer holds the cut, NUL-ended text), or EINVAL with "Unknown error: N" for a number outside the table.
int strerror_r(int e, char *buf, size_t n)
{
	// QUIRK: for a number outside the table the answer is EINVAL even when the text is cut too, where POSIX offers ERANGE.
	// Evidence: black-box on macOS 26.1 (tier 2). Test: libc.sh strerr_probe, the strerror_r(9999, n) rows.
	char unknown[32];
	const char *s = table[KNOWN(e) ? e : 0];
	int r = KNOWN(e) ? 0 : EINVAL;
	if (!KNOWN(e)) { snprintf(unknown, sizeof unknown, "Unknown error: %d", e); s = unknown; }
	size_t len = strlen(s);
	if (!buf) n = 0;
	if (n == 0) return r ? r : ERANGE;
	if (len >= n) { memcpy(buf, s, n - 1); buf[n - 1] = 0; return r ? r : ERANGE; }
	memcpy(buf, s, len + 1);
	return r;
}

char *strerror(int e)
{
	static char unknown[32];
	if (KNOWN(e)) return (char *)table[e];
	strerror_r(e, unknown, sizeof unknown);
	return unknown;
}
