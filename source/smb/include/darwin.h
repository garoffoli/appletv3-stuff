/* The part of Darwin's C library that libsmb2 and share.c use, for building on the Apple TV with gcc 4.2 and no SDK.
 * 32-bit ARM, iOS 8. mkinclude.sh makes the usual header names (<stdlib.h>, <sys/socket.h>...) point here. */
#ifndef DARWIN_H
#define DARWIN_H
#include <stddef.h>
#include <stdarg.h>
#define CHAR_BIT 8
#define INT_MAX 2147483647
#define INT_MIN (-INT_MAX - 1)
#define UINT_MAX 4294967295U
#define LONG_MAX 2147483647L
#define ULONG_MAX 4294967295UL
#define USHRT_MAX 65535
#define UCHAR_MAX 255

typedef signed char int8_t; typedef unsigned char uint8_t;
typedef short int16_t; typedef unsigned short uint16_t;
typedef int int32_t; typedef unsigned int uint32_t;
typedef long long int64_t; typedef unsigned long long uint64_t;
typedef long intptr_t; typedef unsigned long uintptr_t;
typedef int64_t int_fast64_t; typedef uint64_t uint_fast64_t; typedef int32_t int_least32_t; typedef uint32_t uint_least32_t; typedef uint16_t uint_least16_t; typedef uint8_t uint_least8_t; typedef uint64_t uint_least64_t; typedef int16_t int_least16_t;
typedef int64_t intmax_t; typedef uint64_t uintmax_t;
typedef unsigned char u_char; typedef unsigned short u_short; typedef unsigned int u_int; typedef unsigned long u_long;
typedef long ssize_t; typedef long long off_t; typedef int pid_t; typedef unsigned uid_t, gid_t; typedef unsigned short mode_t;
#define INT32_MAX 2147483647
#define UINT8_MAX 255
#define UINT16_MAX 65535
#define UINT32_MAX 4294967295U
#define UINT64_MAX 18446744073709551615ULL
#define INT64_MAX 9223372036854775807LL
#define SIZE_MAX UINT32_MAX
#define UINT64_C(x) x##ULL
#define INT64_C(x) x##LL
#define PRIu64 "llu"
#define PRIx64 "llx"

/* stdlib, string, ctype, stdio */
extern void *malloc(size_t), *calloc(size_t, size_t), *realloc(void *, size_t); extern void free(void *), exit(int), abort(void), qsort(void *, size_t, size_t, int (*)(const void *, const void *));
extern int atoi(const char *), abs(int); extern long strtol(const char *, char **, int); extern unsigned long strtoul(const char *, char **, int); extern long long strtoll(const char *, char **, int); extern unsigned long long strtoull(const char *, char **, int);
extern char *getenv(const char *); extern long random(void); extern void srandom(unsigned); extern int rand(void); extern void srand(unsigned);
extern void *memcpy(void *, const void *, size_t), *memmove(void *, const void *, size_t), *memset(void *, int, size_t); extern int memcmp(const void *, const void *, size_t);
extern size_t strlen(const char *); extern char *strcpy(char *, const char *), *strncpy(char *, const char *, size_t), *strcat(char *, const char *), *strncat(char *, const char *, size_t), *strchr(const char *, int), *strrchr(const char *, int), *strstr(const char *, const char *), *strdup(const char *), *strerror(int), *strtok(char *, const char *);
extern int strcmp(const char *, const char *), strncmp(const char *, const char *, size_t), strcasecmp(const char *, const char *), strncasecmp(const char *, const char *, size_t); extern char *strcasestr(const char *, const char *);
extern int isalnum(int), isdigit(int), isspace(int), isalpha(int), tolower(int), toupper(int);
typedef struct FILE FILE; extern FILE *__stderrp, *__stdoutp;
#define stderr __stderrp
#define stdout __stdoutp
#define EOF (-1)
extern FILE *fopen(const char *, const char *); extern int fclose(FILE *), fprintf(FILE *, const char *, ...), printf(const char *, ...), sprintf(char *, const char *, ...), snprintf(char *, size_t, const char *, ...), vsnprintf(char *, size_t, const char *, va_list), sscanf(const char *, const char *, ...), fflush(FILE *), feof(FILE *);
extern char *fgets(char *, int, FILE *); extern size_t fread(void *, size_t, size_t, FILE *), fwrite(const void *, size_t, size_t, FILE *); extern void perror(const char *);
#define alloca(n) __builtin_alloca(n)

/* errno */
extern int *__error(void);
#define errno (*__error())
#define EPERM 1
#define ENOENT 2
#define EINTR 4
#define EIO 5
#define ENXIO 6
#define E2BIG 7
#define ENOEXEC 8
#define EBADF 9
#define ECHILD 10
#define EDEADLK 11
#define ENOMEM 12
#define EACCES 13
#define EFAULT 14
#define EBUSY 16
#define EEXIST 17
#define EXDEV 18
#define ENODEV 19
#define ENOTDIR 20
#define EISDIR 21
#define EINVAL 22
#define ENFILE 23
#define EMFILE 24
#define ENOTTY 25
#define ETXTBSY 26
#define EFBIG 27
#define ENOSPC 28
#define ESPIPE 29
#define EROFS 30
#define EMLINK 31
#define EPIPE 32
#define EDOM 33
#define ERANGE 34
#define EAGAIN 35
#define EWOULDBLOCK EAGAIN
#define EINPROGRESS 36
#define EALREADY 37
#define ENOTSOCK 38
#define EMSGSIZE 40
#define EPROTONOSUPPORT 43
#define ENOTSUP 45
#define EAFNOSUPPORT 47
#define EADDRINUSE 48
#define ENETDOWN 50
#define ENETUNREACH 51
#define ENETRESET 52
#define ECONNABORTED 53
#define ECONNRESET 54
#define ENOBUFS 55
#define EISCONN 56
#define ENOTCONN 57
#define ETIMEDOUT 60
#define ECONNREFUSED 61
#define ENAMETOOLONG 63
#define EHOSTDOWN 64
#define EHOSTUNREACH 65
#define ENOTEMPTY 66
#define ENOLCK 77
#define ENOSYS 78
#define EOVERFLOW 84
#define ECANCELED 89
#define EILSEQ 92
#define EBADMSG 94
#define ENODATA 96
#define ENOLINK 97
#define EPROTO 100
#define ETIME 101
#define EOPNOTSUPP 102

/* time */
typedef long time_t; typedef int suseconds_t; typedef unsigned long clock_t;
struct timeval { time_t tv_sec; suseconds_t tv_usec; };
struct timespec { time_t tv_sec; long tv_nsec; };
struct tm { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; char *tm_zone; };
extern time_t time(time_t *), mktime(struct tm *); extern struct tm *localtime(const time_t *), *gmtime(const time_t *); extern int gettimeofday(struct timeval *, void *);

/* files and sockets */
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_ACCMODE 3
#define O_NONBLOCK 4
#define O_SYNC 0x80
#define O_DSYNC 0x400000
#define O_CREAT 0x200
#define O_TRUNC 0x400
#define O_EXCL 0x800
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define FD_CLOEXEC 1
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
extern int open(const char *, int, ...), close(int), fcntl(int, int, ...), ioctl(int, unsigned long, ...), unlink(const char *), usleep(unsigned), getlogin_r(char *, size_t), gethostname(char *, size_t), chmod(const char *, mode_t); extern unsigned sleep(unsigned); extern pid_t getpid(void);
extern ssize_t read(int, void *, size_t), write(int, const void *, size_t);
struct iovec { void *iov_base; size_t iov_len; };
extern ssize_t readv(int, const struct iovec *, int), writev(int, const struct iovec *, int);
struct pollfd { int fd; short events, revents; };
typedef unsigned nfds_t; extern int poll(struct pollfd *, nfds_t, int);
#define POLLIN 1
#define POLLPRI 2
#define POLLOUT 4
#define POLLERR 8
#define POLLHUP 0x10
#define POLLNVAL 0x20
typedef unsigned socklen_t; typedef uint8_t sa_family_t; typedef uint32_t in_addr_t; typedef uint16_t in_port_t;
struct sockaddr { uint8_t sa_len; sa_family_t sa_family; char sa_data[14]; };
struct in_addr { in_addr_t s_addr; };
struct sockaddr_in { uint8_t sin_len; sa_family_t sin_family; in_port_t sin_port; struct in_addr sin_addr; char sin_zero[8]; };
struct in6_addr { uint8_t s6_addr[16]; };
struct sockaddr_in6 { uint8_t sin6_len; sa_family_t sin6_family; in_port_t sin6_port; uint32_t sin6_flowinfo; struct in6_addr sin6_addr; uint32_t sin6_scope_id; };
struct sockaddr_storage { uint8_t ss_len; sa_family_t ss_family; char pad[6]; int64_t align; char more[112]; };
struct addrinfo { int ai_flags, ai_family, ai_socktype, ai_protocol; socklen_t ai_addrlen; char *ai_canonname; struct sockaddr *ai_addr; struct addrinfo *ai_next; };
struct linger { int l_onoff, l_linger; };
#define AF_UNSPEC 0
#define AF_INET 2
#define AF_INET6 30
#define PF_INET AF_INET
#define SOCK_STREAM 1
#define SOL_SOCKET 0xffff
#define SO_REUSEADDR 4
#define SO_LINGER 0x80
#define SO_SNDTIMEO 0x1005
#define SO_RCVTIMEO 0x1006
#define SO_ERROR 0x1007
#define SO_NOSIGPIPE 0x1022
#define IPPROTO_TCP 6
#define TCP_NODELAY 1
#define INADDR_ANY 0
#define INADDR_LOOPBACK 0x7f000001
#define EAI_AGAIN 2
#define EAI_FAIL 4
#define EAI_MEMORY 6
#define EAI_NONAME 8
#define EAI_SERVICE 9
#define AI_PASSIVE 1
#define SHUT_RDWR 2
extern int socket(int, int, int), connect(int, const struct sockaddr *, socklen_t), bind(int, const struct sockaddr *, socklen_t), listen(int, int), accept(int, struct sockaddr *, socklen_t *), setsockopt(int, int, int, const void *, socklen_t), getsockopt(int, int, int, void *, socklen_t *), shutdown(int, int);
extern int getaddrinfo(const char *, const char *, const struct addrinfo *, struct addrinfo **); extern void freeaddrinfo(struct addrinfo *); extern const char *gai_strerror(int);

typedef struct { int bits[32]; } fd_set;
#define FD_ZERO(s) memset(s, 0, sizeof(fd_set))
#define FD_SET(n, s) ((s)->bits[(n) / 32] |= 1 << (n) % 32)
#define FD_CLR(n, s) ((s)->bits[(n) / 32] &= ~(1 << (n) % 32))
#define FD_ISSET(n, s) ((s)->bits[(n) / 32] >> (n) % 32 & 1)
extern int select(int, fd_set *, fd_set *, fd_set *, struct timeval *);
struct protoent { char *p_name; char **p_aliases; int p_proto; }; extern struct protoent *getprotobyname(const char *);

/* byte order */
#define LITTLE_ENDIAN 1234
#define BIG_ENDIAN 4321
#define PDP_ENDIAN 3412
#define BYTE_ORDER LITTLE_ENDIAN
static __inline__ uint16_t swap16(uint16_t x) { return (uint16_t)(x << 8 | x >> 8); }
static __inline__ uint32_t swap32(uint32_t x) { return x << 24 | (x & 0xff00) << 8 | (x >> 8 & 0xff00) | x >> 24; }
static __inline__ uint64_t swap64(uint64_t x) { return (uint64_t)swap32((uint32_t)x) << 32 | swap32((uint32_t)(x >> 32)); }
#define htons(x) swap16(x)
#define ntohs(x) swap16(x)
#define htonl(x) swap32(x)
#define ntohl(x) swap32(x)
#define OSSwapHostToBigInt16(x) swap16(x)
#define OSSwapBigToHostInt16(x) swap16(x)
#define OSSwapHostToBigInt32(x) swap32(x)
#define OSSwapBigToHostInt32(x) swap32(x)
#define OSSwapHostToBigInt64(x) swap64(x)
#define OSSwapBigToHostInt64(x) swap64(x)
#define OSSwapHostToLittleInt16(x) ((uint16_t)(x))
#define OSSwapLittleToHostInt16(x) ((uint16_t)(x))
#define OSSwapHostToLittleInt32(x) ((uint32_t)(x))
#define OSSwapLittleToHostInt32(x) ((uint32_t)(x))
#define OSSwapHostToLittleInt64(x) ((uint64_t)(x))
#define OSSwapLittleToHostInt64(x) ((uint64_t)(x))

/* for libsmb2 */
typedef int t_socket;
#ifndef _U_
#define _U_ __attribute__((unused))
#endif

/* threads, signals */
typedef struct _opaque_pthread_t *pthread_t; typedef struct { long sig; char opaque[40]; } pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER {0x32AAABA7, {0}}
extern int pthread_create(pthread_t *, const void *, void *(*)(void *), void *), pthread_detach(pthread_t), pthread_mutex_lock(pthread_mutex_t *), pthread_mutex_unlock(pthread_mutex_t *);
#define SIGPIPE 13
#define SIG_IGN ((void (*)(int))1)
extern void (*signal(int, void (*)(int)))(int);
#endif
