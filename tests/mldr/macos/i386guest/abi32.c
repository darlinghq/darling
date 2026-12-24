// SPDX-License-Identifier: GPL-3.0-only
// Freestanding i386 guest testing 32-bit struct-layout BSD syscalls via raw int $0x80:
// getrusage (117), readv (120), writev (121), utimes (138), futimes (139),
// getrlimit (194), and getdirentries64 (344). Returns 0 on success or a unique error code.

#include <stdint.h>

#define SYS_WRITE 4
#define SYS_OPEN 5
#define SYS_CLOSE 6
#define SYS_GETRUSAGE 117
#define SYS_READV 120
#define SYS_WRITEV 121
#define SYS_UTIMES 138
#define SYS_FUTIMES 139
#define SYS_GETRLIMIT 194
#define SYS_MMAP 197
#define SYS_MPROTECT 74
#define SYS_LSEEK 199
#define SYS_STAT 338
#define SYS_FSTAT 339
#define SYS_GETDIRENTRIES64 344

#define O_RDONLY 0
#define O_RDWR 2
#define O_CREAT 0x0200
#define O_TRUNC 0x0400

#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_PRIVATE 0x0002
#define MAP_FIXED 0x0010
#define MAP_ANON 0x1000

#define EBADF 9
#define EFAULT 14
#define EINVAL 22
#define ENOTDIR 20

#define RUSAGE_SELF 0
#define RLIMIT_NOFILE 8
#define HOLE_4K 0x40001000u /* PROT_NONE 4K page inside the populated 16K host page at 0x40000000 */

struct tv32 {
  int32_t sec;
  int32_t usec;
};

struct iov32 {
  uint32_t base;
  uint32_t len;
};

static inline int32_t sc(uint32_t nr, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t *err) {
  int32_t ret;
  uint8_t cf = 0;
  uint32_t clob_d = a3, clob_c = a2;
  __asm__ volatile(
      "pushl %2\n\t"
      "pushl %3\n\t"
      "pushl %4\n\t"
      "pushl %5\n\t"
      "pushl $0\n\t"
      "int $0x80\n\t"
      "leal 20(%%esp), %%esp\n\t"
      "setc %1\n\t"
      : "=a"(ret), "=m"(cf), "+d"(clob_d), "+c"(clob_c)
      : "r"(a1), "r"(a0), "0"(nr)
      : "cc", "memory");
  *err = cf;
  return ret;
}

static inline int32_t sc_lseek0(int32_t fd, uint32_t *err) {
  int32_t ret;
  uint8_t cf = 0;
  __asm__ volatile(
      "pushl $0\n\t" /* SEEK_SET */
      "pushl $0\n\t" /* off hi */
      "pushl $0\n\t" /* off lo */
      "pushl %2\n\t"
      "pushl $0\n\t"
      "int $0x80\n\t"
      "leal 20(%%esp), %%esp\n\t"
      "setc %1\n\t"
      : "=a"(ret), "=m"(cf)
      : "r"((uint32_t)fd), "0"((uint32_t)SYS_LSEEK)
      : "cc", "edx", "ecx", "memory");
  *err = cf;
  return ret;
}

static inline int32_t sc_mmap_fixed(uint32_t addr, uint32_t len, uint32_t prot, uint32_t flags, uint32_t *err) {
  int32_t ret;
  uint8_t cf = 0;
  uint32_t clob_d = flags, clob_c = prot;
  __asm__ volatile(
      "pushl $0\n\t"  /* off hi */
      "pushl $0\n\t"  /* off lo */
      "pushl $-1\n\t" /* fd */
      "pushl %2\n\t"
      "pushl %3\n\t"
      "pushl %4\n\t"
      "pushl %5\n\t"
      "pushl $0\n\t"
      "int $0x80\n\t"
      "leal 32(%%esp), %%esp\n\t"
      "setc %1\n\t"
      : "=a"(ret), "=m"(cf), "+d"(clob_d), "+c"(clob_c)
      : "r"(len), "r"(addr), "0"((uint32_t)SYS_MMAP)
      : "cc", "memory");
  *err = cf;
  return ret;
}

static inline int32_t read_i32(const uint8_t *p) {
  return (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24));
}

static inline uint16_t read_u16(const uint8_t *p) {
  return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static inline uint64_t read_u64(const uint8_t *p) {
  uint32_t lo = (uint32_t)read_i32(p);
  uint32_t hi = (uint32_t)read_i32(p + 4);
  return (uint64_t)lo | ((uint64_t)hi << 32);
}

static inline int streq_n(const char *a, const char *b, uint32_t n) {
  for (uint32_t i = 0; i < n; i++) {
    if (a[i] != b[i]) return 0;
  }
  return a[n] == 0 && b[n] == 0;
}

int main(int argc, char **argv) {
  if (argc < 3) return 2;
  const char *dir = argv[1];
  const char *file = argv[2];
  uint32_t cf = 0;
  int32_t r;

  /* Map a 16K region at 0x40000000 with page 1 (0x40001000) PROT_NONE to create a mixed 16K host page. */
  const uint32_t mixed = 0x40000000u;
  r = sc_mmap_fixed(mixed, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED | MAP_ANON, &cf);
  if (cf || (uint32_t)r != mixed) return 10;
  r = sc(SYS_MPROTECT, mixed + 0x1000, 0x1000, PROT_NONE, 0, &cf);
  if (cf || r != 0) return 11;

  /* Open test file for readv/writev/utimes/futimes. */
  int32_t fd = sc(SYS_OPEN, (uint32_t)file, O_RDWR | O_CREAT | O_TRUNC, 0600, 0, &cf);
  if (cf || fd < 3) return 12;

  /* writev across two buffers on the SAME mixed 16K host page (page 0 and page 2) with a {NULL, 0} middle entry. */
  uint8_t *p0 = (uint8_t *)mixed;
  uint8_t *p2 = (uint8_t *)(mixed + 0x2000);
  p0[0] = 'H'; p0[1] = 'e'; p0[2] = 'l'; p0[3] = 'l'; p0[4] = 'o';
  p2[0] = ','; p2[1] = ' '; p2[2] = 'A'; p2[3] = 'B'; p2[4] = 'I'; p2[5] = '3'; p2[6] = '2'; p2[7] = '!';
  struct iov32 wiov[3] = {
      {(uint32_t)p0, 5},
      {0, 0},
      {(uint32_t)p2, 8},
  };
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)wiov, 3, 0, &cf);
  if (cf || r != 13) return 20;

  /* readv back with different split sizes across mixed page 0 and page 2 plus {NULL, 0}. */
  r = sc_lseek0(fd, &cf);
  if (cf || r != 0) return 21;
  uint8_t *r0 = p0 + 64;
  uint8_t *r2 = p2 + 64;
  for (int i = 0; i < 16; i++) { r0[i] = 0; r2[i] = 0; }
  struct iov32 riov[3] = {
      {(uint32_t)r0, 4},
      {0, 0},
      {(uint32_t)r2, 9},
  };
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)riov, 3, 0, &cf);
  if (cf || r != 13) return 22;
  const char expect[13] = {'H','e','l','l','o',',',' ','A','B','I','3','2','!'};
  for (int i = 0; i < 4; i++) { if (r0[i] != (uint8_t)expect[i]) return 23; }
  for (int i = 0; i < 9; i++) { if (r2[i] != (uint8_t)expect[4 + i]) return 24; }

  /* Single zero-length iovec succeeds returning 0. */
  struct iov32 ziov = {0, 0};
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)&ziov, 1, 0, &cf);
  if (cf || r != 0) return 25;
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)&ziov, 1, 0, &cf);
  if (cf || r != 0) return 26;

  /* readv/writev error paths. */
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)wiov, 0, 0, &cf);
  if (!cf || r != EINVAL) return 27;
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)wiov, (uint32_t)-1, 0, &cf);
  if (!cf || r != EINVAL) return 28;
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)wiov, 1025, 0, &cf);
  if (!cf || r != EINVAL) return 29;
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)riov, 0, 0, &cf);
  if (!cf || r != EINVAL) return 30;
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)riov, (uint32_t)-1, 0, &cf);
  if (!cf || r != EINVAL) return 31;
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)riov, 1025, 0, &cf);
  if (!cf || r != EINVAL) return 32;
  r = sc(SYS_WRITEV, 99, (uint32_t)wiov, 1, 0, &cf);
  if (!cf || r != EBADF) return 33;
  r = sc(SYS_READV, 99, (uint32_t)riov, 1, 0, &cf);
  if (!cf || r != EBADF) return 34;
  r = sc(SYS_WRITEV, (uint32_t)fd, HOLE_4K, 1, 0, &cf);
  if (!cf || r != EFAULT) return 35;
  r = sc(SYS_READV, (uint32_t)fd, HOLE_4K, 1, 0, &cf);
  if (!cf || r != EFAULT) return 36;
  struct iov32 badbuf[2] = {{(uint32_t)p0, 4}, {HOLE_4K, 4}};
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)badbuf, 2, 0, &cf);
  if (!cf || r != EFAULT) return 37;
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)badbuf, 2, 0, &cf);
  if (!cf || r != EFAULT) return 38;
  struct iov32 roiov = {0x1000u, 4};
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)&roiov, 1, 0, &cf);
  if (!cf || r != EFAULT) return 39;
  struct iov32 ovfiov[2] = {{(uint32_t)p0, 0x7fffffffu}, {(uint32_t)p2, 2u}};
  r = sc(SYS_WRITEV, (uint32_t)fd, (uint32_t)ovfiov, 2, 0, &cf);
  if (!cf || r != EINVAL) return 40;
  r = sc(SYS_READV, (uint32_t)fd, (uint32_t)ovfiov, 2, 0, &cf);
  if (!cf || r != EINVAL) return 41;

  /* getrusage (117): 72B struct + canary check past byte 72. */
  uint8_t ru[96];
  for (int i = 0; i < 96; i++) ru[i] = 0xA5;
  r = sc(SYS_GETRUSAGE, RUSAGE_SELF, (uint32_t)ru, 0, 0, &cf);
  if (cf || r != 0) return 50;
  for (int i = 72; i < 96; i++) {
    if (ru[i] != 0xA5) return 51;
  }
  int32_t ut_usec = read_i32(ru + 4);
  int32_t st_usec = read_i32(ru + 12);
  int32_t maxrss = read_i32(ru + 16);
  if (ut_usec < 0 || ut_usec >= 1000000 || st_usec < 0 || st_usec >= 1000000 || maxrss <= 0) return 52;
  r = sc(SYS_GETRUSAGE, 99, (uint32_t)ru, 0, 0, &cf);
  if (!cf || r != EINVAL) return 53;
  r = sc(SYS_GETRUSAGE, RUSAGE_SELF, HOLE_4K, 0, 0, &cf);
  if (!cf || r != EFAULT) return 54;
  r = sc(SYS_GETRUSAGE, RUSAGE_SELF, 0x1000u, 0, 0, &cf);
  if (!cf || r != EFAULT) return 55;
  r = sc(SYS_GETRUSAGE, RUSAGE_SELF, mixed + 0x1000 - 32, 0, 0, &cf);
  if (!cf || r != EFAULT) return 56;

  /* utimes (138) and futimes (139) round-trip via stat/fstat. */
  uint8_t st[108];
  struct tv32 tv1[2] = {{1700000000, 123456}, {1700001234, 654321}};
  r = sc(SYS_UTIMES, (uint32_t)file, (uint32_t)tv1, 0, 0, &cf);
  if (cf || r != 0) return 60;
  r = sc(SYS_STAT, (uint32_t)file, (uint32_t)st, 0, 0, &cf);
  if (cf || r != 0) return 61;
  if (read_i32(st + 28) != 1700000000 || read_i32(st + 32) != 123456000) return 62;
  if (read_i32(st + 36) != 1700001234 || read_i32(st + 40) != 654321000) return 63;

  struct tv32 tv2[2] = {{1600000000, 111000}, {1600002222, 222000}};
  r = sc(SYS_FUTIMES, (uint32_t)fd, (uint32_t)tv2, 0, 0, &cf);
  if (cf || r != 0) return 64;
  r = sc(SYS_FSTAT, (uint32_t)fd, (uint32_t)st, 0, 0, &cf);
  if (cf || r != 0) return 65;
  if (read_i32(st + 28) != 1600000000 || read_i32(st + 32) != 111000000) return 66;
  if (read_i32(st + 36) != 1600002222 || read_i32(st + 40) != 222000000) return 67;

  r = sc(SYS_UTIMES, (uint32_t)file, 0, 0, 0, &cf);
  if (cf || r != 0) return 68;
  r = sc(SYS_FSTAT, (uint32_t)fd, (uint32_t)st, 0, 0, &cf);
  if (cf || r != 0 || read_i32(st + 36) < 1700000000) return 69;
  r = sc(SYS_FUTIMES, (uint32_t)fd, 0, 0, 0, &cf);
  if (cf || r != 0) return 76;

  r = sc(SYS_UTIMES, (uint32_t)file, HOLE_4K, 0, 0, &cf);
  if (!cf || r != EFAULT) return 71;
  r = sc(SYS_UTIMES, (uint32_t)file, mixed + 0x1000 - 8, 0, 0, &cf);
  if (!cf || r != EFAULT) return 72;
  r = sc(SYS_FUTIMES, 99, (uint32_t)tv1, 0, 0, &cf);
  if (!cf || r != EBADF) return 73;
  r = sc(SYS_FUTIMES, (uint32_t)fd, HOLE_4K, 0, 0, &cf);
  if (!cf || r != EFAULT) return 74;
  r = sc(SYS_UTIMES, HOLE_4K, 0, 0, 0, &cf);
  if (!cf || r != EFAULT) return 75;

  /* getrlimit (194): 16B struct + canary check past byte 16. */
  uint8_t rl[32];
  for (int i = 0; i < 32; i++) rl[i] = 0x5A;
  r = sc(SYS_GETRLIMIT, RLIMIT_NOFILE, (uint32_t)rl, 0, 0, &cf);
  if (cf || r != 0) return 80;
  for (int i = 16; i < 32; i++) {
    if (rl[i] != 0x5A) return 81;
  }
  uint64_t rcur = read_u64(rl);
  uint64_t rmax = read_u64(rl + 8);
  if (rcur == 0 || rmax < rcur) return 82;
  r = sc(SYS_GETRLIMIT, 99, (uint32_t)rl, 0, 0, &cf);
  if (!cf || r != EINVAL) return 83;
  r = sc(SYS_GETRLIMIT, RLIMIT_NOFILE, HOLE_4K, 0, 0, &cf);
  if (!cf || r != EFAULT) return 84;
  r = sc(SYS_GETRLIMIT, RLIMIT_NOFILE, 0x1000u, 0, 0, &cf);
  if (!cf || r != EFAULT) return 85;
  r = sc(SYS_GETRLIMIT, RLIMIT_NOFILE, mixed + 0x1000 - 8, 0, 0, &cf);
  if (!cf || r != EFAULT) return 86;

  /* getdirentries64 (344): real directory entries + 8B basep + canary. */
  int32_t dfd = sc(SYS_OPEN, (uint32_t)dir, O_RDONLY, 0, 0, &cf);
  if (cf || dfd < 3) return 90;
  uint8_t dbuf[4096];
  uint8_t basewrap[16];
  for (int i = 0; i < 8; i++) basewrap[i] = (uint8_t)(0x11 + i);
  for (int i = 8; i < 16; i++) basewrap[i] = 0xC3;
  int32_t n = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, (uint32_t)dbuf, sizeof dbuf, (uint32_t)basewrap, &cf);
  if (cf || n <= 0 || (uint32_t)n > sizeof dbuf) return 91;
  for (int i = 8; i < 16; i++) {
    if (basewrap[i] != 0xC3) return 92;
  }
  if (read_u64(basewrap) != 0) return 93;

  const char name_a[8] = {'e','n','t','r','y','_','a',0};
  const char name_b[8] = {'e','n','t','r','y','_','b',0};
  int found_a = 0, found_b = 0;
  uint32_t off = 0;
  while (off + 21 <= (uint32_t)n) {
    uint16_t reclen = read_u16(dbuf + off + 16);
    uint16_t namlen = read_u16(dbuf + off + 18);
    if (reclen < 21 || off + reclen > (uint32_t)n || 21u + namlen >= reclen) return 94;
    const char *nm = (const char *)(dbuf + off + 21);
    if (namlen == 7 && streq_n(nm, name_a, 7)) found_a = 1;
    if (namlen == 7 && streq_n(nm, name_b, 7)) found_b = 1;
    off += reclen;
  }
  if (!found_a || !found_b) return 95;

  r = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, (uint32_t)dbuf, sizeof dbuf, (uint32_t)basewrap, &cf);
  if (cf || r != 0) return 96;
  r = sc(SYS_GETDIRENTRIES64, 99, (uint32_t)dbuf, 16, (uint32_t)basewrap, &cf);
  if (!cf || r != EBADF) return 97;
  r = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, HOLE_4K, 16, (uint32_t)basewrap, &cf);
  if (!cf || r != EFAULT) return 98;
  r = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, (uint32_t)dbuf, 16, 0, &cf);
  if (!cf || r != EFAULT) return 99;
  r = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, (uint32_t)dbuf, 16, HOLE_4K, &cf);
  if (!cf || r != EFAULT) return 100;
  /* Straddle 4 bytes into PROT_NONE: catches a 4-byte instead of 8-byte basep check. */
  r = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, (uint32_t)dbuf, sizeof dbuf, mixed + 0x1000 - 4, &cf);
  if (!cf || r != EFAULT) return 101;
  r = sc(SYS_GETDIRENTRIES64, (uint32_t)dfd, (uint32_t)dbuf, 0x80000000u, (uint32_t)basewrap, &cf);
  if (!cf || r != EINVAL) return 102;
  r = sc(SYS_GETDIRENTRIES64, (uint32_t)fd, (uint32_t)dbuf, 4096, (uint32_t)basewrap, &cf);
  if (!cf || (r != ENOTDIR && r != EINVAL)) return 103;

  sc(SYS_CLOSE, (uint32_t)dfd, 0, 0, 0, &cf);
  sc(SYS_CLOSE, (uint32_t)fd, 0, 0, 0, &cf);

  const char ok[9] = {'a','b','i','3','2',' ','o','k','\n'};
  r = sc(SYS_WRITE, 1, (uint32_t)ok, sizeof ok, 0, &cf);
  if (cf || r != (int32_t)sizeof ok) return 110;
  return 0;
}
