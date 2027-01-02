/* Hand-written replacement for the autoconf-generated config.h of protobuf 2.5.0
 * (libc++ on Darwin, pthreads, no zlib). Original work, not derived from any Apple file. */
#define HAVE_PTHREAD 1
#define HAVE_HASH_MAP 1
#define HAVE_HASH_SET 1
#define HASH_MAP_H <unordered_map>
#define HASH_MAP_CLASS unordered_map
#define HASH_SET_H <unordered_set>
#define HASH_SET_CLASS unordered_set
#define HASH_NAMESPACE std
#define HASH_FUN_H <functional>
#define HASH_FUN_CLASS hash
