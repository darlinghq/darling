// SPDX-License-Identifier: GPL-3.0-only
// strerror for the Darwin errno numbers 0 to 107. Own wording; the texts in strerror_kept.tsv are the common POSIX phrases (see PROVENANCE.md).
// Fixed-width rows, not a pointer table: pointers would need rebase opcodes.
#include <stdio.h>

#define WIDTH 48

static const char table[][WIDTH] = {
	[0] = "No error",
	[1] = "Operation not permitted", /* EPERM */
	[2] = "No such file or directory", /* ENOENT */
	[3] = "No such process", /* ESRCH */
	[4] = "Interrupted system call", /* EINTR */
	[5] = "Input/output error", /* EIO */
	[6] = "Device not present", /* ENXIO */
	[7] = "Argument list too long", /* E2BIG */
	[8] = "Exec format error", /* ENOEXEC */
	[9] = "Bad file descriptor", /* EBADF */
	[10] = "No child processes", /* ECHILD */
	[11] = "Resource deadlock avoided", /* EDEADLK */
	[12] = "Cannot allocate memory", /* ENOMEM */
	[13] = "Permission denied", /* EACCES */
	[14] = "Bad address", /* EFAULT */
	[15] = "Not a block device", /* ENOTBLK */
	[16] = "Resource is busy", /* EBUSY */
	[17] = "File exists", /* EEXIST */
	[18] = "Cross-device link", /* EXDEV */
	[19] = "Device does not support the operation", /* ENODEV */
	[20] = "Not a directory", /* ENOTDIR */
	[21] = "Is a directory", /* EISDIR */
	[22] = "Invalid argument", /* EINVAL */
	[23] = "Too many open files in system", /* ENFILE */
	[24] = "Too many open files", /* EMFILE */
	[25] = "Inappropriate ioctl for device", /* ENOTTY */
	[26] = "Text file busy", /* ETXTBSY */
	[27] = "File too large", /* EFBIG */
	[28] = "No space left on device", /* ENOSPC */
	[29] = "Illegal seek", /* ESPIPE */
	[30] = "Read-only file system", /* EROFS */
	[31] = "Too many links", /* EMLINK */
	[32] = "Broken pipe", /* EPIPE */
	[33] = "Numerical argument out of domain", /* EDOM */
	[34] = "Result too large", /* ERANGE */
	[35] = "Resource temporarily unavailable", /* EAGAIN */
	[36] = "Operation now in progress", /* EINPROGRESS */
	[37] = "Operation already in progress", /* EALREADY */
	[38] = "Socket operation on non-socket", /* ENOTSOCK */
	[39] = "Destination address missing", /* EDESTADDRREQ */
	[40] = "Message too long", /* EMSGSIZE */
	[41] = "Wrong protocol type for this socket", /* EPROTOTYPE */
	[42] = "Protocol option unavailable", /* ENOPROTOOPT */
	[43] = "Protocol unsupported", /* EPROTONOSUPPORT */
	[44] = "Socket type unsupported", /* ESOCKTNOSUPPORT */
	[45] = "Operation not supported", /* ENOTSUP */
	[46] = "Protocol family unsupported", /* EPFNOSUPPORT */
	[47] = "Address family unsupported", /* EAFNOSUPPORT */
	[48] = "Address already in use", /* EADDRINUSE */
	[49] = "Address not available", /* EADDRNOTAVAIL */
	[50] = "Network is down", /* ENETDOWN */
	[51] = "Network is unreachable", /* ENETUNREACH */
	[52] = "Connection dropped by network reset", /* ENETRESET */
	[53] = "Connection aborted locally", /* ECONNABORTED */
	[54] = "Connection reset by peer", /* ECONNRESET */
	[55] = "No buffer space available", /* ENOBUFS */
	[56] = "Socket is already connected", /* EISCONN */
	[57] = "Socket is not connected", /* ENOTCONN */
	[58] = "Socket was shut down for sending", /* ESHUTDOWN */
	[59] = "Too many references to splice", /* ETOOMANYREFS */
	[60] = "Operation timed out", /* ETIMEDOUT */
	[61] = "Connection refused", /* ECONNREFUSED */
	[62] = "Too many levels of symbolic links", /* ELOOP */
	[63] = "File name too long", /* ENAMETOOLONG */
	[64] = "Host is down", /* EHOSTDOWN */
	[65] = "No route to host", /* EHOSTUNREACH */
	[66] = "Directory not empty", /* ENOTEMPTY */
	[67] = "Process limit reached", /* EPROCLIM */
	[68] = "User limit reached", /* EUSERS */
	[69] = "Disk quota exceeded", /* EDQUOT */
	[70] = "Stale NFS file handle", /* ESTALE */
	[71] = "Remote path nested too deeply", /* EREMOTE */
	[72] = "Malformed RPC request", /* EBADRPC */
	[73] = "RPC version mismatch", /* ERPCMISMATCH */
	[74] = "RPC program unavailable", /* EPROGUNAVAIL */
	[75] = "RPC program version mismatch", /* EPROGMISMATCH */
	[76] = "RPC procedure unavailable", /* EPROCUNAVAIL */
	[77] = "No locks available", /* ENOLCK */
	[78] = "Function not implemented", /* ENOSYS */
	[79] = "Wrong file type or format", /* EFTYPE */
	[80] = "Authentication failed", /* EAUTH */
	[81] = "Authenticator required", /* ENEEDAUTH */
	[82] = "Device is powered off", /* EPWROFF */
	[83] = "Device reported an error", /* EDEVERR */
	[84] = "Value too large to be stored in data type", /* EOVERFLOW */
	[85] = "Invalid executable or library", /* EBADEXEC */
	[86] = "Executable built for another CPU type", /* EBADARCH */
	[87] = "Incompatible shared library version", /* ESHLIBVERS */
	[88] = "Corrupt Mach-O file", /* EBADMACHO */
	[89] = "Operation canceled", /* ECANCELED */
	[90] = "Identifier was removed", /* EIDRM */
	[91] = "No message of the requested type", /* ENOMSG */
	[92] = "Illegal byte sequence", /* EILSEQ */
	[93] = "Extended attribute not found", /* ENOATTR */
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
	[104] = "State cannot be recovered", /* ENOTRECOVERABLE */
	[105] = "Lock owner terminated", /* EOWNERDEAD */
	[106] = "Interface queue is full", /* EQFULL */
	[107] = "Insufficient capabilities", /* ENOTCAPABLE */
};

char *strerror(int e)
{
	static char unknown[32];
	if (e >= 0 && e < (int)(sizeof table / sizeof *table)) return (char *)table[e];
	snprintf(unknown, sizeof unknown, "Unknown error: %d", e);
	return unknown;
}
