// ImageIO's HEIF reader asks the host (libdarling-heif.so) through _elfcalls, which Darling's libSystem fills in for a Linux host. A macOS guest has no such host: the
// pointer stays NULL, and ImageIOHEIF.m then answers that HEIF is not supported (its own check "if (!_elfcalls)").
struct elf_calls;
struct elf_calls *_elfcalls = 0;
