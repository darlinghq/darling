// SPDX-License-Identifier: GPL-3.0-only
// strerror with the platform's message texts for errno 0 to 107 (observed by calling the host's strerror: texts are facts of the interface).
// One string blob and an offset table: a table of pointers would need rebase opcodes.
#include <stdio.h>
#include <string.h>

static const char blob[] =
	"Undefined error: 0\0"
	"Operation not permitted\0"
	"No such file or directory\0"
	"No such process\0"
	"Interrupted system call\0"
	"Input/output error\0"
	"Device not configured\0"
	"Argument list too long\0"
	"Exec format error\0"
	"Bad file descriptor\0"
	"No child processes\0"
	"Resource deadlock avoided\0"
	"Cannot allocate memory\0"
	"Permission denied\0"
	"Bad address\0"
	"Block device required\0"
	"Resource busy\0"
	"File exists\0"
	"Cross-device link\0"
	"Operation not supported by device\0"
	"Not a directory\0"
	"Is a directory\0"
	"Invalid argument\0"
	"Too many open files in system\0"
	"Too many open files\0"
	"Inappropriate ioctl for device\0"
	"Text file busy\0"
	"File too large\0"
	"No space left on device\0"
	"Illegal seek\0"
	"Read-only file system\0"
	"Too many links\0"
	"Broken pipe\0"
	"Numerical argument out of domain\0"
	"Result too large\0"
	"Resource temporarily unavailable\0"
	"Operation now in progress\0"
	"Operation already in progress\0"
	"Socket operation on non-socket\0"
	"Destination address required\0"
	"Message too long\0"
	"Protocol wrong type for socket\0"
	"Protocol not available\0"
	"Protocol not supported\0"
	"Socket type not supported\0"
	"Operation not supported\0"
	"Protocol family not supported\0"
	"Address family not supported by protocol family\0"
	"Address already in use\0"
	"Can't assign requested address\0"
	"Network is down\0"
	"Network is unreachable\0"
	"Network dropped connection on reset\0"
	"Software caused connection abort\0"
	"Connection reset by peer\0"
	"No buffer space available\0"
	"Socket is already connected\0"
	"Socket is not connected\0"
	"Can't send after socket shutdown\0"
	"Too many references: can't splice\0"
	"Operation timed out\0"
	"Connection refused\0"
	"Too many levels of symbolic links\0"
	"File name too long\0"
	"Host is down\0"
	"No route to host\0"
	"Directory not empty\0"
	"Too many processes\0"
	"Too many users\0"
	"Disc quota exceeded\0"
	"Stale NFS file handle\0"
	"Too many levels of remote in path\0"
	"RPC struct is bad\0"
	"RPC version wrong\0"
	"RPC prog. not avail\0"
	"Program version wrong\0"
	"Bad procedure for program\0"
	"No locks available\0"
	"Function not implemented\0"
	"Inappropriate file type or format\0"
	"Authentication error\0"
	"Need authenticator\0"
	"Device power is off\0"
	"Device error\0"
	"Value too large to be stored in data type\0"
	"Bad executable (or shared library)\0"
	"Bad CPU type in executable\0"
	"Shared library version mismatch\0"
	"Malformed Mach-o file\0"
	"Operation canceled\0"
	"Identifier removed\0"
	"No message of desired type\0"
	"Illegal byte sequence\0"
	"Attribute not found\0"
	"Bad message\0"
	"EMULTIHOP (Reserved)\0"
	"No message available on STREAM\0"
	"ENOLINK (Reserved)\0"
	"No STREAM resources\0"
	"Not a STREAM\0"
	"Protocol error\0"
	"STREAM ioctl timeout\0"
	"Operation not supported on socket\0"
	"Policy not found\0"
	"State not recoverable\0"
	"Previous owner died\0"
	"Interface output queue is full\0"
	"Capabilities insufficient\0"
;
static const unsigned short offsets[] = {
	0, 19, 43, 69, 85, 109, 128, 150, 173, 191, 211, 230,
	256, 279, 297, 309, 331, 345, 357, 375, 409, 425, 440, 457,
	487, 507, 538, 553, 568, 592, 605, 627, 642, 654, 687, 704,
	737, 763, 793, 824, 853, 870, 901, 924, 947, 973, 997, 1027,
	1075, 1098, 1129, 1145, 1168, 1204, 1237, 1262, 1288, 1316, 1340, 1373,
	1407, 1427, 1446, 1480, 1499, 1512, 1529, 1549, 1568, 1583, 1603, 1625,
	1659, 1677, 1695, 1715, 1737, 1763, 1782, 1807, 1841, 1862, 1881, 1901,
	1914, 1956, 1991, 2018, 2050, 2072, 2091, 2110, 2137, 2159, 2179, 2191,
	2212, 2243, 2262, 2282, 2295, 2310, 2331, 2365, 2382, 2404, 2424, 2455,
};

char *strerror(int e)
{
	static char unknown[32];
	if (e >= 0 && e < (int)(sizeof offsets / sizeof *offsets)) return (char *)blob + offsets[e];
	snprintf(unknown, sizeof unknown, "Unknown error: %d", e);
	return unknown;
}
