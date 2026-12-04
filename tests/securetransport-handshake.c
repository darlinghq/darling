// SecureTransport client handshake against a TLS 1.2 server with an RSA or an
// ECDSA certificate (RFC 5246 / RFC 8422 ECDHE key exchange). The handshake
// has to complete, the peer's public key is taken from the server certificate
// chain for the key exchange (RSA key transport, or the ECDHE signature
// check), and application data then makes the round trip.
//
// usage: securetransport-handshake <port> <suite hex, e.g. c02f> [protocol: 1.2]
// The test does not evaluate trust (kSSLSessionOptionBreakOnServerAuth, the
// server auth step is then continued); it checks the handshake itself.
//   clang -framework Security -framework CoreFoundation tests/securetransport-handshake.c -o /tmp/securetransport-handshake
// Server (outside the guest; RSA and ECDSA certificates made with "openssl req -x509"):
//   openssl s_server -rev -quiet -accept 46611 -cert rsa.pem -key rsa.key -tls1_2 -cipher ECDHE-RSA-AES128-GCM-SHA256
//   openssl s_server -rev -quiet -accept 46612 -cert ec.pem -key ec.key -tls1_2 -cipher ECDHE-ECDSA-AES128-GCM-SHA256
// then "securetransport-handshake 46611 c02f" and "securetransport-handshake 46612 c02b".
// "-rev" makes the server answer each line reversed.
// Exits non-zero on failure.
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#include <Security/SecureTransport.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static OSStatus readFunc(SSLConnectionRef c, void *data, size_t *len) {
	int fd = (int)(intptr_t)c;
	size_t done = 0;
	while (done < *len) {
		ssize_t n = read(fd, (char *)data + done, *len - done);
		if (n > 0) { done += (size_t)n; continue; }
		*len = done;
		return n == 0 ? errSSLClosedGraceful : errSSLClosedAbort;
	}
	return noErr;
}

static OSStatus writeFunc(SSLConnectionRef c, const void *data, size_t *len) {
	int fd = (int)(intptr_t)c;
	size_t done = 0;
	while (done < *len) {
		ssize_t n = write(fd, (const char *)data + done, *len - done);
		if (n > 0) { done += (size_t)n; continue; }
		*len = done;
		return errSSLClosedAbort;
	}
	return noErr;
}

int main(int argc, char **argv) {
	if (argc < 3) { fprintf(stderr, "usage: %s port suite-hex\n", argv[0]); return 2; }
	int port = atoi(argv[1]);
	SSLCipherSuite suite = (SSLCipherSuite)strtoul(argv[2], NULL, 16);

	int fd = socket(AF_INET, SOCK_STREAM, 0);
	struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons((uint16_t)port) };
	inet_pton(AF_INET, "127.0.0.1", &a.sin_addr);
	if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0) { perror("connect"); return 2; }

	SSLContextRef ctx = SSLCreateContext(NULL, kSSLClientSide, kSSLStreamType);
	SSLSetIOFuncs(ctx, readFunc, writeFunc);
	SSLSetConnection(ctx, (SSLConnectionRef)(intptr_t)fd);
	SSLSetProtocolVersionMin(ctx, kTLSProtocol12);
	SSLSetProtocolVersionMax(ctx, kTLSProtocol12);
	SSLSetSessionOption(ctx, kSSLSessionOptionBreakOnServerAuth, true);
	SSLSetCertificate(ctx, NULL);
	if (SSLSetEnabledCiphers(ctx, &suite, 1) != noErr) { printf("FAIL: cipher suite %04x not supported\n", suite); return 1; }

	OSStatus st;
	do {
		st = SSLHandshake(ctx);
	} while (st == errSSLServerAuthCompleted);
	if (st != noErr) { printf("FAIL: handshake status %d\n", (int)st); return 1; }

	SSLCipherSuite got = 0;
	SSLGetNegotiatedCipher(ctx, &got);
	if (got != suite) { printf("FAIL: negotiated %04x, wanted %04x\n", got, suite); return 1; }

	size_t n = 0;
	st = SSLWrite(ctx, "abcdef\n", 7, &n);
	if (st != noErr || n != 7) { printf("FAIL: SSLWrite %d (%zu)\n", (int)st, n); return 1; }
	char buf[32] = {0};
	size_t total = 0;
	while (total < 7) {
		size_t r = 0;
		st = SSLRead(ctx, buf + total, sizeof buf - 1 - total, &r);
		total += r;
		if (st != noErr && st != errSSLWouldBlock) break;
	}
	if (total < 6 || strncmp(buf, "fedcba", 6) != 0) { printf("FAIL: round trip data \"%s\" (status %d)\n", buf, (int)st); return 1; }
	SSLClose(ctx);
	CFRelease(ctx);
	close(fd);
	printf("PASS suite %04x\n", got);
	return 0;
}
